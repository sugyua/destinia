// Nucleo portatil do log de crash (C++17, sem UIKit, sem Objective-C).
// Compila e testa neste Linux com g++ -std=c++17. A casca iOS (handlers
// do sistema, NSException, tela) fica em DestiniaCrashLog.mm.
//
// HONESTIDADE TECNICA — o que o handler de sinal pode e nao pode fazer:
//  * SÓ operacoes async-signal-safe (lista POSIX): write() num fd
//    pre-aberto, time(), localtime_r(), sigaction(), raise(). NADA de
//    malloc, nada de Objective-C, nada de NSLog, nada de std::string,
//    nada de fstream dentro do handler.
//  * Por isso o registro e montado num buffer fixo NA PILHA (2048 bytes)
//    com funcoes proprias de append (sem snprintf — snprintf nao e
//    garantido async-signal-safe; inteiros e hex sao formatados a mao).
//  * backtrace(): usa malloc e NAO e async-signal-safe — NAO e usado.
//    No lugar, _Unwind_Backtrace (ate 8 enderecos) com a ressalva
//    explicita: NAO e garantido async-signal-safe. Na pratica os
//    coletores de crash o usam no handler, mas se o crash acontecer
//    dentro do proprio desenrolador de pilha (ou dentro do malloc), o
//    handler pode travar e nada ser gravado. Por isso existe o marcador
//    de sessao (session_running): ele e a rede de seguranca — a tela de
//    "fechou sem desligar" aparece mesmo sem registro nenhum.
//  * PC e endereco de falha (si_addr) vem de siginfo/ucontext: esses
//    dois estao SEMPRE no registro quando o handler roda.
//  * SIGKILL (inclui jetsam — o iPhone matando o app por memoria) nao
//    passa por handler nenhum: so o marcador detecta.
//  * Sem sigaltstack: um crash por estouro de pilha pode nao conseguir
//    rodar o handler (sem pilha para ele). O marcador cobre esse caso.

#include "DestiniaCrashLog.h"

#include <csignal>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <unwind.h>

#if defined(__linux__) || defined(__APPLE__)
#include <sys/ucontext.h>
#endif

namespace destinia {

// ---------------------------------------------------------------------------
// Estado global (só o handler lê/escreve em contexto de sinal; o resto e
// escrito pelo AppDelegate em codigo normal).
// ---------------------------------------------------------------------------
namespace {
std::atomic<uint32_t> g_frame{0};
std::atomic<uint32_t> g_phase{0};
std::atomic<uint32_t> g_fpsX100{0};
std::atomic<uint32_t> g_armPeakX100{0};
std::atomic<uint32_t> g_ramMiB{0};
std::atomic<uint32_t> g_lastStallMs{0};
std::atomic<uint32_t> g_lastGuestPc{0};
std::atomic<uint32_t> g_watchdogPhase{0};

int g_fd = -1;                 // fd pre-aberto de crash_last.json
int g_build = 0;
char g_version[16] = {};
char g_session[40] = {};
char g_started[32] = {};
char g_dir[1024] = {};
volatile sig_atomic_t g_exceptionRecorded = 0;
volatile sig_atomic_t g_handlerActive = 0;
bool g_installed = false;

// Formata "2026-12-07T17:32:10-03:00". time()+localtime_r() sao
// async-signal-safe (lista POSIX), entao pode ser chamada no handler.
void isoNow(char *out, size_t cap) {
    if (!out || cap < 26) { if (out && cap) out[0] = '\0'; return; }
    const time_t t = time(nullptr);
    struct tm tmv {};
    if (!localtime_r(&t, &tmv)) { out[0] = '\0'; return; }
    const long off = tmv.tm_gmtoff; // segundos a leste de UTC
    const char sign = off < 0 ? '-' : '+';
    const long a = off < 0 ? -off : off;
    // snprintf AQUI e fora do handler? Nao: esta funcao TAMBEM roda no
    // handler. Por isso a formatacao e manual, digito a digito.
    auto two = [out, cap](size_t &i, int v) {
        if (i + 2 >= cap) return;
        out[i++] = static_cast<char>('0' + (v / 10) % 10);
        out[i++] = static_cast<char>('0' + v % 10);
    };
    auto four = [out, cap](size_t &i, int v) {
        if (i + 4 >= cap) return;
        out[i++] = static_cast<char>('0' + (v / 1000) % 10);
        out[i++] = static_cast<char>('0' + (v / 100) % 10);
        out[i++] = static_cast<char>('0' + (v / 10) % 10);
        out[i++] = static_cast<char>('0' + v % 10);
    };
    size_t i = 0;
    four(i, tmv.tm_year + 1900);
    if (i < cap) out[i++] = '-';
    two(i, tmv.tm_mon + 1);
    if (i < cap) out[i++] = '-';
    two(i, tmv.tm_mday);
    if (i < cap) out[i++] = 'T';
    two(i, tmv.tm_hour);
    if (i < cap) out[i++] = ':';
    two(i, tmv.tm_min);
    if (i < cap) out[i++] = ':';
    two(i, tmv.tm_sec);
    if (i < cap) out[i++] = sign;
    two(i, static_cast<int>(a / 3600));
    if (i < cap) out[i++] = ':';
    two(i, static_cast<int>((a % 3600) / 60));
    out[i < cap ? i : cap - 1] = '\0';
}

const char *signalName(int signo) {
    switch (signo) {
        case SIGSEGV: return "SIGSEGV";
        case SIGBUS: return "SIGBUS";
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
        case SIGFPE: return "SIGFPE";
        case SIGTRAP: return "SIGTRAP";
        default: return "SIG?";
    }
}

} // namespace anon

// Explicacao em portugues simples, para a tela e o relatorio.
// Publica (ver o .h): a tela no .mm usa o mesmo texto do relatorio.
const char *crashSignalPlainPt(int signo) {
    switch (signo) {
        case SIGSEGV: return "erro de memoria (o jogo tentou ler um endereco invalido)";
        case SIGBUS: return "erro de acesso a memoria (endereco desalinhado ou invalido)";
        case SIGILL: return "instrucao invalida (o processador nao reconheceu o comando)";
        case SIGABRT: return "o aplicativo se encerrou por um erro interno";
        case SIGFPE: return "erro de conta (divisao por zero ou conta invalida)";
        case SIGTRAP: return "parada de depuracao (trap)";
        default: return "erro interno";
    }
}

const char *crashPhaseName(CrashPhase phase) {
    switch (phase) {
        case CrashPhase::Menu: return "menu";
        case CrashPhase::Walking: return "andando";
        case CrashPhase::Fighting: return "lutando";
        case CrashPhase::Loading: return "carregando";
        default: return "indefinida";
    }
}

void crashNoteFrame(uint32_t frame) { g_frame.store(frame, std::memory_order_relaxed); }
void crashNotePhase(CrashPhase phase) { g_phase.store(static_cast<uint32_t>(phase), std::memory_order_relaxed); }
void crashNoteStats(uint32_t fpsX100, uint32_t armPeakX100, uint32_t ramMiB) {
    g_fpsX100.store(fpsX100, std::memory_order_relaxed);
    g_armPeakX100.store(armPeakX100, std::memory_order_relaxed);
    g_ramMiB.store(ramMiB, std::memory_order_relaxed);
}
void crashNoteStall(uint32_t stallMs) { g_lastStallMs.store(stallMs, std::memory_order_relaxed); }
void crashNoteGuestPc(uint32_t pc) { g_lastGuestPc.store(pc, std::memory_order_relaxed); }
void crashNoteWatchdogPhase(uint32_t phase) { g_watchdogPhase.store(phase, std::memory_order_relaxed); }

// ---------------------------------------------------------------------------
// Escritor seguro (só pilha, sem malloc): monta o JSON num buffer fixo.
// ---------------------------------------------------------------------------
namespace {
struct SafeBuf {
    char buf[2048];
    size_t len = 0;
    void ch(char c) { if (len + 1 < sizeof(buf)) buf[len++] = c; }
    void str(const char *s) { if (!s) return; while (*s) ch(*s++); }
    void u64(uint64_t v) {
        char tmp[20]; int n = 0;
        if (v == 0) { ch('0'); return; }
        while (v > 0) { tmp[n++] = static_cast<char>('0' + (v % 10)); v /= 10; }
        while (n > 0) ch(tmp[--n]);
    }
    void hex(uint64_t v) { // "0x..." sem zeros a esquerda
        str("0x");
        if (v == 0) { ch('0'); return; }
        char tmp[16]; int n = 0;
        while (v > 0) {
            const unsigned d = static_cast<unsigned>(v & 0xf);
            tmp[n++] = static_cast<char>(d < 10 ? '0' + d : 'a' + d - 10);
            v >>= 4;
        }
        while (n > 0) ch(tmp[--n]);
    }
    void jsonStr(const char *s) { // com escape de " \ e controles
        ch('"');
        if (s) {
            for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) {
                const unsigned char c = *p;
                if (c == '"') str("\\\"");
                else if (c == '\\') str("\\\\");
                else if (c == '\n') str("\\n");
                else if (c == '\r') str("\\r");
                else if (c == '\t') str("\\t");
                else if (c < 0x20) {
                    str("\\u00");
                    ch(static_cast<char>('0' + ((c >> 4) & 0xf)));
                    ch(static_cast<char>(c & 0xf) < 10 ? static_cast<char>('0' + (c & 0xf))
                                                        : static_cast<char>('a' + (c & 0xf) - 10));
                } else ch(static_cast<char>(c));
            }
        }
        ch('"');
    }
};

// Monta o JSON do registro no buffer. type: "signal" ou "exception".
// Para excecao, signal/signo/faultAddr/pc vao vazios/zero e entram
// exceptionName/exceptionReason.
void buildRecordJson(SafeBuf &b, const char *type, int signo,
                     uint64_t faultAddr, uint64_t pc,
                     const uint64_t *trace, int traceCount,
                     const char *excName, const char *excReason) {
    char when[32] = {};
    isoNow(when, sizeof(when));
    b.str("{\"v\":1,\"build\":"); b.u64(static_cast<uint64_t>(g_build));
    b.str(",\"version\":"); b.jsonStr(g_version);
    b.str(",\"session\":"); b.jsonStr(g_session);
    b.str(",\"time\":"); b.jsonStr(when);
    b.str(",\"type\":"); b.jsonStr(type);
    if (signo != 0) {
        b.str(",\"signal\":"); b.jsonStr(signalName(signo));
        b.str(",\"signo\":"); b.u64(static_cast<uint64_t>(signo));
        b.str(",\"fault_addr\":"); b.hex(faultAddr);
        b.str(",\"pc\":"); b.hex(pc);
    }
    if (excName && *excName) { b.str(",\"exception_name\":"); b.jsonStr(excName); }
    if (excReason && *excReason) { b.str(",\"exception_reason\":"); b.jsonStr(excReason); }
    b.str(",\"backtrace\":[");
    for (int i = 0; i < traceCount; ++i) {
        if (i) b.ch(',');
        b.hex(trace[i]);
    }
    b.str("],\"frame\":"); b.u64(g_frame.load(std::memory_order_relaxed));
    b.str(",\"phase\":"); b.jsonStr(crashPhaseName(static_cast<CrashPhase>(g_phase.load(std::memory_order_relaxed))));
    b.str(",\"watchdog_phase\":"); b.u64(g_watchdogPhase.load(std::memory_order_relaxed));
    b.str(",\"last_guest_pc\":"); b.hex(g_lastGuestPc.load(std::memory_order_relaxed));
    b.str(",\"fps_x100\":"); b.u64(g_fpsX100.load(std::memory_order_relaxed));
    b.str(",\"arm_peak_x100\":"); b.u64(g_armPeakX100.load(std::memory_order_relaxed));
    b.str(",\"ram_mib\":"); b.u64(g_ramMiB.load(std::memory_order_relaxed));
    b.str(",\"last_stall_ms\":"); b.u64(g_lastStallMs.load(std::memory_order_relaxed));
    b.str("}\n");
}

// Escreve tudo com write() (pode escrever em partes: repete ate acabar).
// So write() e fsync(): ambos async-signal-safe.
bool writeAllSafe(int fd, const char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        const ssize_t n = write(fd, data + off, len - off);
        if (n <= 0) return false;
        off += static_cast<size_t>(n);
    }
    fsync(fd);
    return true;
}

struct UnwindState {
    uint64_t out[8];
    int count = 0;
};
_Unwind_Reason_Code unwindCb(_Unwind_Context *ctx, void *arg) {
    auto *s = static_cast<UnwindState *>(arg);
    if (s->count >= 8) return _URC_END_OF_STACK;
    s->out[s->count++] = _Unwind_GetIP(ctx);
    return _URC_NO_REASON;
}

uint64_t faultPcFromContext(void *context) {
#if defined(__APPLE__) && defined(__aarch64__)
    if (!context) return 0;
    const auto *uc = static_cast<const ucontext_t *>(context);
    return uc->uc_mcontext->__ss.__pc;
#elif defined(__linux__) && defined(__x86_64__)
    if (!context) return 0;
    const auto *uc = static_cast<const ucontext_t *>(context);
    return static_cast<uint64_t>(uc->uc_mcontext.gregs[REG_RIP]);
#elif defined(__linux__) && defined(__aarch64__)
    if (!context) return 0;
    const auto *uc = static_cast<const ucontext_t *>(context);
    return static_cast<uint64_t>(uc->uc_mcontext.pc);
#else
    (void)context;
    return 0;
#endif
}

// Handler de sinal. Roda em contexto de sinal: NADA alem do que esta
// nesta funcao pode ser chamado (nem malloc, nem ObjC, nem NSLog).
void crashSignalHandler(int signo, siginfo_t *info, void *context) {
    // Se uma excecao ja gravou o registro, nao sobrescrever: so devolver
    // o sinal ao comportamento padrao para o iOS gerar o .ips.
    if (g_exceptionRecorded || g_handlerActive) {
        signal(signo, SIG_DFL);
        raise(signo);
        return;
    }
    g_handlerActive = 1;
    const uint64_t faultAddr = info ? reinterpret_cast<uint64_t>(info->si_addr) : 0;
    const uint64_t pc = faultPcFromContext(context);
    // Pilha (melhor esforco, nao garantido — ver o cabecalho do arquivo).
    UnwindState st;
    _Unwind_Backtrace(unwindCb, &st);
    if (g_fd >= 0) {
        SafeBuf b;
        buildRecordJson(b, "signal", signo, faultAddr, pc, st.out, st.count, nullptr, nullptr);
        writeAllSafe(g_fd, b.buf, b.len);
    }
    // Devolve o sinal ao padrao e levanta de novo: o processo morre do
    // jeito normal e o iOS gera o relatorio .ips (o log do iPhone).
    signal(signo, SIG_DFL);
    raise(signo);
}
} // namespace

bool crashInstall(const char *dir, int build, const char *version,
                  const char *sessionId) {
    if (!dir || !*dir) return false;
    std::snprintf(g_dir, sizeof(g_dir), "%s", dir);
    g_build = build;
    std::snprintf(g_version, sizeof(g_version), "%s", version ? version : "");
    std::snprintf(g_session, sizeof(g_session), "%s", sessionId ? sessionId : "");
    const std::string path = std::string(g_dir) + "/" + kCrashLastFile;
    g_fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (g_fd < 0) return false;
    struct sigaction sa {};
    sa.sa_sigaction = crashSignalHandler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    const int signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP};
    for (int s : signals) {
        if (sigaction(s, &sa, nullptr) != 0) return false;
    }
    g_installed = true;
    return true;
}

void crashUninstall() {
    if (!g_installed) return;
    for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP})
        signal(s, SIG_DFL);
    if (g_fd >= 0) { close(g_fd); g_fd = -1; }
    g_exceptionRecorded = 0;
    g_handlerActive = 0;
    g_installed = false;
}

bool crashWriteExceptionRecord(const char *name, const char *reason) {
    if (g_fd < 0) return false;
    g_exceptionRecorded = 1; // o SIGABRT que vem depois nao sobrescreve
    // Motivo: so a primeira linha, no maximo 200 caracteres.
    char shortReason[208] = {};
    if (reason) {
        size_t i = 0;
        while (reason[i] && reason[i] != '\n' && i < sizeof(shortReason) - 1) {
            shortReason[i] = reason[i];
            ++i;
        }
        shortReason[i] = '\0';
    }
    SafeBuf b;
    buildRecordJson(b, "exception", 0, 0, 0, nullptr, 0, name, shortReason);
    return writeAllSafe(g_fd, b.buf, b.len);
}

bool crashWriteSignalRecordForTest(int signo, uint64_t faultAddr, uint64_t pc) {
    if (g_fd < 0) return false;
    SafeBuf b;
    buildRecordJson(b, "signal", signo, faultAddr, pc, nullptr, 0, nullptr, nullptr);
    return writeAllSafe(g_fd, b.buf, b.len);
}

// ---------------------------------------------------------------------------
// Leitura do registro (codigo normal, pode alocar).
// ---------------------------------------------------------------------------
namespace {
std::string readFile(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

bool findStr(const std::string &json, const char *key, char *out, size_t cap) {
    const std::string pat = std::string("\"") + key + "\":\"";
    const size_t p = json.find(pat);
    if (p == std::string::npos) return false;
    size_t i = p + pat.size(), o = 0;
    while (i < json.size() && json[i] != '"' && o + 1 < cap) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            ++i;
            switch (json[i]) {
                case 'n': out[o++] = '\n'; break;
                case 'r': out[o++] = '\r'; break;
                case 't': out[o++] = '\t'; break;
                default: out[o++] = json[i]; break;
            }
            ++i;
        } else out[o++] = json[i++];
    }
    out[o] = '\0';
    return true;
}

bool findNum(const std::string &json, const char *key, uint64_t &out) {
    const std::string pat = std::string("\"") + key + "\":";
    const size_t p = json.find(pat);
    if (p == std::string::npos) return false;
    size_t i = p + pat.size();
    while (i < json.size() && (json[i] == ' ')) ++i;
    if (i >= json.size()) return false;
    if (json[i] == '"') return false; // e texto, nao numero
    uint64_t v = 0;
    bool any = false;
    if (json[i] == '0' && i + 1 < json.size() && (json[i + 1] == 'x' || json[i + 1] == 'X')) {
        i += 2;
        while (i < json.size() && std::isxdigit(static_cast<unsigned char>(json[i]))) {
            const char c = json[i++];
            v = v * 16 + static_cast<uint64_t>(c <= '9' ? c - '0' : (c <= 'F' ? c - 'A' + 10 : c - 'a' + 10));
            any = true;
        }
    } else {
        while (i < json.size() && std::isdigit(static_cast<unsigned char>(json[i]))) {
            v = v * 10 + static_cast<uint64_t>(json[i++] - '0');
            any = true;
        }
    }
    if (!any) return false;
    out = v;
    return true;
}

CrashPhase phaseFromName(const std::string &s) {
    if (s == "menu") return CrashPhase::Menu;
    if (s == "andando") return CrashPhase::Walking;
    if (s == "lutando") return CrashPhase::Fighting;
    if (s == "carregando") return CrashPhase::Loading;
    return CrashPhase::Unknown;
}

std::string fmtFps(uint32_t fpsX100) {
    char b[16];
    std::snprintf(b, sizeof(b), "%u,%02u", fpsX100 / 100, fpsX100 % 100);
    return b;
}
std::string fmtMs(uint32_t x100) { // centesimos de ms -> "5,50 s" ou "550 ms"
    if (x100 >= 100000) {
        char b[24];
        std::snprintf(b, sizeof(b), "%u,%02u s", x100 / 100000, (x100 / 1000) % 100);
        return b;
    }
    char b[24];
    std::snprintf(b, sizeof(b), "%u ms", x100 / 100);
    return b;
}
} // namespace

bool crashReadRecord(const char *dir, const char *fileName, CrashRecord &out) {
    out = CrashRecord{};
    if (!dir || !fileName) return false;
    const std::string text = readFile(std::string(dir) + "/" + fileName);
    if (text.empty() || text.find("\"v\":1") == std::string::npos) return false;
    uint64_t n = 0;
    findStr(text, "type", out.type, sizeof(out.type));
    findStr(text, "signal", out.signal, sizeof(out.signal));
    findStr(text, "exception_name", out.exceptionName, sizeof(out.exceptionName));
    findStr(text, "exception_reason", out.exceptionReason, sizeof(out.exceptionReason));
    if (findNum(text, "signo", n)) out.signo = static_cast<int>(n);
    findStr(text, "fault_addr", out.faultAddr, sizeof(out.faultAddr));
    findStr(text, "pc", out.pc, sizeof(out.pc));
    // backtrace: lista de "0x..." dentro de [...]
    {
        const size_t p = text.find("\"backtrace\":[");
        if (p != std::string::npos) {
            size_t i = p;
            while (i < text.size() && text[i] != ']') {
                if (text[i] == '"' && i + 1 < text.size() && text[i + 1] == '0') {
                    size_t j = i + 1, o = 0;
                    while (j < text.size() && text[j] != '"' && o + 1 < sizeof(out.backtrace[0]))
                        out.backtrace[out.backtraceCount][o++] = text[j++];
                    out.backtrace[out.backtraceCount][o] = '\0';
                    if (++out.backtraceCount >= 8) break;
                    i = j;
                } else ++i;
            }
        }
    }
    findStr(text, "session", out.session, sizeof(out.session));
    findStr(text, "time", out.timeIso, sizeof(out.timeIso));
    if (findNum(text, "build", n)) out.build = static_cast<int>(n);
    findStr(text, "version", out.version, sizeof(out.version));
    if (findNum(text, "frame", n)) out.frame = static_cast<uint32_t>(n);
    char ph[16] = {};
    if (findStr(text, "phase", ph, sizeof(ph))) out.phase = phaseFromName(ph);
    if (findNum(text, "watchdog_phase", n)) out.watchdogPhase = static_cast<uint32_t>(n);
    if (findNum(text, "last_guest_pc", n)) out.lastGuestPc = static_cast<uint32_t>(n);
    if (findNum(text, "fps_x100", n)) out.fpsX100 = static_cast<uint32_t>(n);
    if (findNum(text, "arm_peak_x100", n)) out.armPeakX100 = static_cast<uint32_t>(n);
    if (findNum(text, "ram_mib", n)) out.ramMiB = static_cast<uint32_t>(n);
    if (findNum(text, "last_stall_ms", n)) out.lastStallMs = static_cast<uint32_t>(n);
    out.valid = true;
    return true;
}

// ---------------------------------------------------------------------------
// Marcador de sessao.
// ---------------------------------------------------------------------------
PreviousSession crashCheckPreviousSession(const char *dir) {
    PreviousSession prev;
    if (!dir) return prev;
    const std::string marker = readFile(std::string(dir) + "/" + kCrashSessionFile);
    if (!marker.empty()) {
        prev.markerPresent = true;
        findStr(marker, "session", prev.markerSession, sizeof(prev.markerSession));
        findStr(marker, "started", prev.markerStarted, sizeof(prev.markerStarted));
        uint64_t n = 0;
        if (findNum(marker, "build", n)) prev.markerBuild = static_cast<int>(n);
        if (findNum(marker, "frame", n)) prev.markerFrame = static_cast<uint32_t>(n);
        if (findNum(marker, "fps_x100", n)) prev.markerFpsX100 = static_cast<uint32_t>(n);
        if (findNum(marker, "arm_peak_x100", n)) prev.markerArmPeakX100 = static_cast<uint32_t>(n);
        if (findNum(marker, "ram_mib", n)) prev.markerRamMiB = static_cast<uint32_t>(n);
        if (findNum(marker, "last_stall_ms", n)) prev.markerLastStallMs = static_cast<uint32_t>(n);
    }
    CrashRecord rec;
    if (crashReadRecord(dir, kCrashLastFile, rec)) {
        // Registro so vale se for da mesma sessao do marcador (ou se nao
        // houver marcador: registro orfao, ainda assim mostrado).
        if (!prev.markerPresent || rec.session[0] == '\0' ||
            std::string(rec.session) == std::string(prev.markerSession)) {
            prev.hasRecord = true;
            prev.record = rec;
        }
    }
    return prev;
}

void crashRotate(const char *dir) {
    if (!dir) return;
    const std::string base = std::string(dir) + "/";
    std::error_code ec;
    std::filesystem::remove(base + "crash_3.json", ec);
    std::filesystem::rename(base + "crash_2.json", base + "crash_3.json", ec);
    ec.clear();
    std::filesystem::rename(base + "crash_1.json", base + "crash_2.json", ec);
    ec.clear();
    std::filesystem::rename(base + kCrashLastFile, base + "crash_1.json", ec);
}

bool crashWriteSessionMarker(const char *dir, int build, const char *version,
                             const char *sessionId, const char *startedIso) {
    if (!dir) return false;
    const std::string path = std::string(dir) + "/" + kCrashSessionFile;
    char when[32] = {};
    if (startedIso && *startedIso) std::snprintf(when, sizeof(when), "%s", startedIso);
    else isoNow(when, sizeof(when));
    std::snprintf(g_started, sizeof(g_started), "%s", when);
    std::string json = "{\"status\":\"running\",\"session\":\"";
    json += sessionId ? sessionId : "";
    json += "\",\"build\":";
    json += std::to_string(build);
    json += ",\"version\":\"";
    json += version ? version : "";
    json += "\",\"started\":\"";
    json += when;
    json += "\",\"frame\":0,\"fps_x100\":0,\"arm_peak_x100\":0,\"ram_mib\":0,\"last_stall_ms\":0}\n";
    const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    const bool ok = writeAllSafe(fd, json.data(), json.size());
    close(fd);
    return ok;
}

bool crashUpdateSessionMarker(const char *dir) {
    if (!dir || !g_session[0]) return false;
    const std::string path = std::string(dir) + "/" + kCrashSessionFile;
    std::string json = "{\"status\":\"running\",\"session\":\"";
    json += g_session;
    json += "\",\"build\":";
    json += std::to_string(g_build);
    json += ",\"version\":\"";
    json += g_version;
    json += "\",\"started\":\"";
    json += g_started;
    json += "\",\"frame\":";
    json += std::to_string(g_frame.load(std::memory_order_relaxed));
    json += ",\"fps_x100\":";
    json += std::to_string(g_fpsX100.load(std::memory_order_relaxed));
    json += ",\"arm_peak_x100\":";
    json += std::to_string(g_armPeakX100.load(std::memory_order_relaxed));
    json += ",\"ram_mib\":";
    json += std::to_string(g_ramMiB.load(std::memory_order_relaxed));
    json += ",\"last_stall_ms\":";
    json += std::to_string(g_lastStallMs.load(std::memory_order_relaxed));
    json += "}\n";
    const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    const bool ok = writeAllSafe(fd, json.data(), json.size());
    close(fd);
    return ok;
}

bool crashClearSessionMarker(const char *dir) {
    if (!dir) return false;
    return unlink((std::string(dir) + "/" + kCrashSessionFile).c_str()) == 0;
}

// ---------------------------------------------------------------------------
// Texto para o relatorio e a tela.
// ---------------------------------------------------------------------------
namespace {
std::string recordPlainText(const CrashRecord &r, bool withHeader) {
    std::string t;
    if (withHeader) {
        t += "ULTIMO FECHAMENTO (build ";
        t += r.version[0] ? r.version : "?";
        t += ".";
        t += std::to_string(r.build);
        t += ", ";
        t += r.timeIso[0] ? r.timeIso : "data desconhecida";
        t += ")\n";
    }
    if (std::string(r.type) == "exception") {
        t += "Tipo: excecao ";
        t += r.exceptionName[0] ? r.exceptionName : "?";
        if (r.exceptionReason[0]) { t += " — "; t += r.exceptionReason; }
        t += "\n";
    } else if (std::string(r.type) == "signal") {
        t += "Tipo: sinal ";
        t += r.signal[0] ? r.signal : "?";
        t += " (";
        t += crashSignalPlainPt(r.signo);
        t += ")\n";
        t += "Endereco da falha: ";
        t += r.faultAddr[0] ? r.faultAddr : "0x0";
        t += " · PC: ";
        t += r.pc[0] ? r.pc : "0x0";
        t += "\n";
    } else {
        t += "Tipo: desconhecido\n";
    }
    t += "Quadro: " + std::to_string(r.frame);
    t += " · FPS: " + fmtFps(r.fpsX100);
    t += " · pico ARM: " + fmtMs(r.armPeakX100);
    t += " · RAM: " + std::to_string(r.ramMiB) + " MiB\n";
    if (r.lastStallMs > 0)
        t += "Ultimo travamento: " + std::to_string(r.lastStallMs) + " ms\n";
    t += "O que o jogo estava fazendo: ";
    t += crashPhaseName(r.phase);
    t += " (fase do guest nao identificada pelo host = \"indefinida\")\n";
    if (r.backtraceCount > 0) {
        t += "Pilha (enderecos, melhor esforco):";
        for (int i = 0; i < r.backtraceCount; ++i) { t += " "; t += r.backtrace[i]; }
        t += "\n";
    }
    return t;
}
} // namespace

std::string crashReportText(const char *dir) {
    if (!dir) return {};
    std::string out;
    const char *files[] = {kCrashLastFile, "crash_1.json", "crash_2.json", "crash_3.json"};
    const char *labels[] = {"CRASH_LAST", "CRASH_1", "CRASH_2", "CRASH_3"};
    for (int i = 0; i < 4; ++i) {
        CrashRecord r;
        if (!crashReadRecord(dir, files[i], r)) continue;
        out += labels[i];
        out += " ";
        out += recordPlainText(r, true);
        out += "\n";
    }
    return out;
}

std::string crashSummaryLine(const CrashRecord &r) {
    if (!r.valid) return {};
    std::string s = "Ultimo fechamento: ";
    if (std::string(r.type) == "exception") {
        s += "excecao ";
        s += r.exceptionName[0] ? r.exceptionName : "?";
    } else if (std::string(r.type) == "signal") {
        s += "sinal ";
        s += r.signal[0] ? r.signal : "?";
    } else {
        s += "motivo desconhecido";
    }
    s += " no quadro " + std::to_string(r.frame);
    s += " · FPS " + fmtFps(r.fpsX100);
    s += " · pico ARM " + fmtMs(r.armPeakX100);
    return s;
}

} // namespace destinia

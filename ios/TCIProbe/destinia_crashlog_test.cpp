// Teste de host do log de crash (Linux, sem iOS, sem Objective-C):
//   g++ -std=c++17 -O2 -Wall -Wextra -Werror DestiniaCrashLog.cpp destinia_crashlog_test.cpp -o /tmp/destinia-crashlog-test
//   /tmp/destinia-crashlog-test
// O que e testado aqui: escritor seguro do registro, leitura de volta,
// rotacao dos 3, marcador de sessao (presente/ausente/atualizado),
// deteccao de saida anormal e o handler de sinal DE VERDADE (num processo
// filho que levanta SIGSEGV e morre por ele — o pai confere o arquivo).
// O que NAO e testado aqui: DestiniaCrashLog.mm (UIKit/Objective-C++ nao
// existe neste Linux) e a tela — a compilacao real e o CI (build 43).
#include "DestiniaCrashLog.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { ++failures; std::printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); } \
} while (0)

static std::string readFile(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return {};
    std::string s;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

static void writeFile(const std::string &path, const std::string &content) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) { ++failures; std::printf("FALHOU: nao consegui escrever %s\n", path.c_str()); return; }
    fwrite(content.data(), 1, content.size(), f);
    fclose(f);
}

static std::string mkDir() {
    char tmpl[] = "/tmp/destinia-crashlog-XXXXXX";
    if (!mkdtemp(tmpl)) { ++failures; std::printf("FALHOU: mkdtemp\n"); return "/tmp"; }
    return tmpl;
}

// --- 1. Handler de sinal de verdade, num filho que morre por SIGSEGV ---
static void testLiveSignalHandler() {
    const std::string dir = mkDir();
    const pid_t pid = fork();
    if (pid == 0) {
        // Filho: instala, anota a foto do jogo e crasha de verdade.
        destinia::crashNoteFrame(47);
        destinia::crashNoteStats(1218, 550000, 123);
        destinia::crashNoteStall(2214);
        destinia::crashNoteGuestPc(0x12345678);
        destinia::crashNoteWatchdogPhase(1);
        if (!destinia::crashInstall(dir.c_str(), 43, "0.5.7", "sessao-teste-sigsegv")) _exit(2);
        raise(SIGSEGV);
        _exit(3); // nunca deve chegar aqui: o handler levanta o sinal de novo
    }
    int status = 0;
    waitpid(pid, &status, 0);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
    const std::string text = readFile(dir + "/crash_last.json");
    CHECK(text.find("\"signal\":\"SIGSEGV\"") != std::string::npos);
    CHECK(text.find("\"session\":\"sessao-teste-sigsegv\"") != std::string::npos);
    CHECK(text.find("\"frame\":47") != std::string::npos);
    CHECK(text.find("\"fps_x100\":1218") != std::string::npos);
    CHECK(text.find("\"last_stall_ms\":2214") != std::string::npos);
    CHECK(text.find("\"build\":43") != std::string::npos);
    destinia::CrashRecord r;
    CHECK(destinia::crashReadRecord(dir.c_str(), "crash_last.json", r));
    CHECK(r.valid && std::string(r.signal) == "SIGSEGV" && r.signo == SIGSEGV);
    CHECK(r.frame == 47 && r.fpsX100 == 1218 && r.armPeakX100 == 550000);
    CHECK(r.ramMiB == 123 && r.lastStallMs == 2214 && r.watchdogPhase == 1);
    CHECK(r.lastGuestPc == 0x12345678);
    CHECK(r.backtraceCount >= 0 && r.backtraceCount <= 8);
    std::printf("OK: handler de SIGSEGV gravou o registro e o filho morreu pelo sinal\n");
}

int main() {
    testLiveSignalHandler();

    // --- 2. Registro de excecao + leitura de volta + texto do relatorio ---
    {
        const std::string dir = mkDir();
        CHECK(destinia::crashInstall(dir.c_str(), 43, "0.5.7", "sessao-exc"));
        destinia::crashNoteFrame(470);
        destinia::crashNoteStats(1500, 30000, 200);
        CHECK(destinia::crashWriteExceptionRecord("NSInvalidArgumentException",
              "addObject:nil — primeira linha\nsegunda linha ignorada"));
        destinia::crashUninstall();
        destinia::CrashRecord r;
        CHECK(destinia::crashReadRecord(dir.c_str(), "crash_last.json", r));
        CHECK(r.valid && std::string(r.type) == "exception");
        CHECK(std::string(r.exceptionName) == "NSInvalidArgumentException");
        CHECK(std::string(r.exceptionReason).find("segunda linha") == std::string::npos);
        CHECK(r.frame == 470 && r.fpsX100 == 1500);
        const std::string report = destinia::crashReportText(dir.c_str());
        CHECK(report.find("CRASH_LAST") != std::string::npos);
        CHECK(report.find("NSInvalidArgumentException") != std::string::npos);
        CHECK(report.find("Quadro: 470") != std::string::npos);
        const std::string line = destinia::crashSummaryLine(r);
        CHECK(line.find("excecao NSInvalidArgumentException") != std::string::npos);
        CHECK(line.find("quadro 470") != std::string::npos);
        std::printf("OK: registro de excecao, leitura e texto do relatorio\n");
    }

    // --- 3. Rotacao dos 3 ---
    {
        const std::string dir = mkDir();
        writeFile(dir + "/crash_last.json", "{\"v\":1,\"session\":\"novo\"}");
        writeFile(dir + "/crash_1.json", "{\"v\":1,\"session\":\"um\"}");
        writeFile(dir + "/crash_2.json", "{\"v\":1,\"session\":\"dois\"}");
        writeFile(dir + "/crash_3.json", "{\"v\":1,\"session\":\"tres\"}");
        destinia::crashRotate(dir.c_str());
        CHECK(readFile(dir + "/crash_last.json").empty());
        CHECK(readFile(dir + "/crash_1.json").find("\"novo\"") != std::string::npos);
        CHECK(readFile(dir + "/crash_2.json").find("\"um\"") != std::string::npos);
        CHECK(readFile(dir + "/crash_3.json").find("\"dois\"") != std::string::npos);
        CHECK(readFile(dir + "/crash_3.json").find("\"tres\"") == std::string::npos);
        std::printf("OK: rotacao crash_last -> 1 -> 2 -> 3 (o mais antigo some)\n");
    }

    // --- 4. Marcador: saida anormal (presente) e saida limpa (ausente) ---
    {
        const std::string dir = mkDir();
        // Sem marcador e sem registro: nada para mostrar.
        destinia::PreviousSession none = destinia::crashCheckPreviousSession(dir.c_str());
        CHECK(!none.markerPresent && !none.hasRecord);
        // Escreve o marcador (abertura) e atualiza a cada 2 s.
        CHECK(destinia::crashInstall(dir.c_str(), 43, "0.5.7", "sessao-marcador"));
        CHECK(destinia::crashWriteSessionMarker(dir.c_str(), 43, "0.5.7",
                                                "sessao-marcador", "2026-12-07T17:30:00-03:00"));
        destinia::crashNoteFrame(470);
        destinia::crashNoteStats(1218, 455000, 150);
        destinia::crashNoteStall(2214);
        CHECK(destinia::crashUpdateSessionMarker(dir.c_str()));
        destinia::crashUninstall();
        // Abertura seguinte: marcador presente, sem registro = saida anormal.
        destinia::PreviousSession prev = destinia::crashCheckPreviousSession(dir.c_str());
        CHECK(prev.markerPresent && !prev.hasRecord);
        CHECK(std::string(prev.markerSession) == "sessao-marcador");
        CHECK(prev.markerFrame == 470 && prev.markerFpsX100 == 1218);
        CHECK(prev.markerArmPeakX100 == 455000 && prev.markerLastStallMs == 2214);
        // Saida limpa: apaga o marcador; na abertura seguinte nao ha nada.
        CHECK(destinia::crashClearSessionMarker(dir.c_str()));
        destinia::PreviousSession clean = destinia::crashCheckPreviousSession(dir.c_str());
        CHECK(!clean.markerPresent && !clean.hasRecord);
        std::printf("OK: marcador detecta saida anormal e some na saida limpa\n");
    }

    // --- 5. Marcador + registro da mesma sessao = crash confirmado ---
    {
        const std::string dir = mkDir();
        CHECK(destinia::crashInstall(dir.c_str(), 43, "0.5.7", "sessao-crash"));
        CHECK(destinia::crashWriteSessionMarker(dir.c_str(), 43, "0.5.7",
                                                "sessao-crash", "2026-12-07T17:30:00-03:00"));
        destinia::crashNoteFrame(47);
        CHECK(destinia::crashWriteSignalRecordForTest(SIGBUS, 0x1000, 0x2000));
        destinia::crashUninstall();
        destinia::PreviousSession prev = destinia::crashCheckPreviousSession(dir.c_str());
        CHECK(prev.markerPresent && prev.hasRecord);
        CHECK(std::string(prev.record.signal) == "SIGBUS");
        CHECK(prev.record.frame == 47);
        CHECK(std::string(destinia::crashSignalPlainPt(SIGBUS)).find("memoria") != std::string::npos);
        std::printf("OK: crash confirmado quando registro e marcador sao da mesma sessao\n");
    }

    if (failures == 0) {
        std::printf("\nTODOS OS TESTES PASSARAM\n");
        return 0;
    }
    std::printf("\n%d FALHA(S)\n", failures);
    return 1;
}

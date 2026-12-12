// Log de crash na tela (pedido do Marcio, 2026-12-07 17:15):
// "Faca o jogo informar um log de erro na tela caso ele feche sozinho
// e diga o motivo do crash".
//
// Divisao em dois arquivos (por que):
//   * DestiniaCrashLog.h / DestiniaCrashLog.cpp — nucleo portatil em C++17,
//     sem UIKit e sem Objective-C. E o que roda no Linux para teste
//     (g++ -std=c++17) e o que faz o trabalho pesado: registro do crash,
//     rotacao, marcador de sessao e leitura do registro para a tela.
//   * DestiniaCrashLog.mm — casca fina so para iOS: resolve o diretorio
//     ($HOME/Documents/Destinia), instala o NSSetUncaughtExceptionHandler
//     e desenha a tela de crash (DestiniaCrashScreen). Objective-C++ nao
//     compila neste Linux; a compilacao real e o CI (build 43).
//
// Regras duras respeitadas:
//   * nao muda o jogo, nao muda o save, nao muda o ritmo de 16 FPS;
//   * custo por quadro: algumas escritas em atomicos na memoria, sem I/O;
//   * o handler de sinal usa SO operacoes async-signal-safe (write() num
//     fd pre-aberto, sem malloc, sem Objective-C, sem NSLog — ver o .cpp).
//
// Arquivos em $HOME/Documents/Destinia (mesma pasta dos saves, padrao do
// SafeSaveManager e do resolvePath do runtime):
//   crash_last.json   registro do crash mais recente (ou da excecao)
//   crash_1.json      o anterior, crash_2.json, crash_3.json (rotacao)
//   session_running   marcador "estou rodando" da sessao atual
#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace destinia {

// Fase do jogo no momento do crash. O host NAO tem fonte confiavel para
// menu/andando/lutando no build 43 (nao ha leitura do estado do guest),
// por isso o valor padrao e Unknown ("indefinida") e a tela diz isso com
// honestidade. O campo e a funcao crashNotePhase existem para um hook do
// guest alimenta-los no futuro (ex.: o hook de combate sabe "lutando").
// O que o host SABE de verdade vai em watchdogPhase + lastGuestPc.
enum class CrashPhase : uint32_t {
    Unknown = 0,  // "indefinida"
    Menu = 1,     // "menu"
    Walking = 2,  // "andando"
    Fighting = 3, // "lutando"
    Loading = 4   // "carregando"
};

// Fase do vigia de travamento (stall_watchdog.h) no momento do crash:
// dado real do host, nao adivinhacao. 0=parado, 1=ARM32, 2=pixels,
// 3=diagnostico. Guardado como numero no registro.
const char *crashPhaseName(CrashPhase phase);

// Um registro de crash (ou de excecao). Textos em buffers fixos: o
// handler de sinal nao pode alocar memoria, entao nada aqui usa malloc
// no caminho do crash.
struct CrashRecord {
    bool valid = false;
    char type[16] = {};       // "signal" ou "exception"
    char signal[16] = {};     // "SIGSEGV", "SIGBUS", ... (vazio p/ excecao)
    char exceptionName[64] = {}; // ex. "NSInvalidArgumentException"
    char exceptionReason[208] = {}; // primeira linha do motivo, truncada
    int signo = 0;
    char faultAddr[20] = {};  // "0x00000000..." ou "0x0"
    char pc[20] = {};         // PC do ucontext no momento do sinal
    char backtrace[8][20] = {}; // ate 8 enderecos (melhor esforco, ver .cpp)
    int backtraceCount = 0;
    char session[40] = {};
    char timeIso[32] = {};    // "2026-12-07T17:32:10-03:00"
    int build = 0;
    char version[16] = {};    // "0.5.7"
    uint32_t frame = 0;
    CrashPhase phase = CrashPhase::Unknown;
    uint32_t watchdogPhase = 0;
    uint32_t lastGuestPc = 0;
    uint32_t fpsX100 = 0;     // FPS * 100 (12,18 -> 1218)
    uint32_t armPeakX100 = 0; // pico ARM32 em centesimos de ms
    uint32_t ramMiB = 0;
    uint32_t lastStallMs = 0; // ultimo travamento em ms (0 = nenhum)
};

// ---------------------------------------------------------------------------
// Foto instantanea do jogo, atualizada pelo AppDelegate (main.mm).
// Custo por quadro: escritas em atomicos. NENHUM I/O aqui.
// ---------------------------------------------------------------------------
void crashNoteFrame(uint32_t frame);
void crashNotePhase(CrashPhase phase);
void crashNoteStats(uint32_t fpsX100, uint32_t armPeakX100, uint32_t ramMiB);
void crashNoteStall(uint32_t stallMs);
void crashNoteGuestPc(uint32_t pc);
void crashNoteWatchdogPhase(uint32_t phase);

// ---------------------------------------------------------------------------
// Instalacao (chamar na abertura, ANTES do initGame — ver RELATORIO).
// dir e o diretorio Documents/Destinia (sem barra no fim).
// Abre crash_last.json (cria/trunca) e guarda o fd para o handler.
// Instala sigaction p/ SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP.
// Devolve false se nao conseguiu abrir o arquivo ou instalar os handlers
// (o jogo continua normal, so sem registro de crash; o marcador de
// sessao continua funcionando como rede de seguranca).
// ---------------------------------------------------------------------------
bool crashInstall(const char *dir, int build, const char *version,
                  const char *sessionId);
void crashUninstall(); // restaura os handlers padrao (uso em testes)

// Escreve um registro de EXCECAO (chamado pelo NSSetUncaughtException-
// Handler do .mm, fora do contexto de sinal). Depois dele, o runtime
// levanta SIGABRT; o handler de sinal ve a marca e NAO sobrescreve o
// registro — fica um registro so, o da excecao.
bool crashWriteExceptionRecord(const char *name, const char *reason);

// Auxiliar de teste/diagnostico: formata e grava um registro de sinal
// com os valores dados, sem precisar crashar de verdade. Nao usado pelo app.
bool crashWriteSignalRecordForTest(int signo, uint64_t faultAddr, uint64_t pc);

// ---------------------------------------------------------------------------
// Marcador de sessao (o coracao do pedido): detecta saida anormal mesmo
// quando NENHUM sinal foi gerado (jetsam, fechamento forcado, guest
// travado sem sinal no host).
// ---------------------------------------------------------------------------
// Le o marcador antigo + o registro antigo, ANTES de girar e de escrever
// o marcador novo. markerPresent=true quer dizer "a sessao anterior nao
// saiu limpa". hasRecord=true quer dizer que ha registro de sinal/excecao
// dessa sessao (record.session == marker.session).
// Explicacao em portugues simples de um sinal, para a tela e o relatorio.
const char *crashSignalPlainPt(int signo);

struct PreviousSession {
    bool markerPresent = false;
    bool hasRecord = false;
    CrashRecord record;
    char markerSession[40] = {};
    char markerStarted[32] = {};
    int markerBuild = 0;
    // Ultima foto do jogo gravada no marcador (atualizada a cada 2 s pelo
    // AppDelegate — ver crashUpdateSessionMarker). E o que a tela mostra
    // quando NAO ha registro de crash ("fechou no quadro X").
    uint32_t markerFrame = 0;
    uint32_t markerFpsX100 = 0;
    uint32_t markerArmPeakX100 = 0;
    uint32_t markerRamMiB = 0;
    uint32_t markerLastStallMs = 0;
};
PreviousSession crashCheckPreviousSession(const char *dir);

// Rotacao: crash_last -> crash_1 -> crash_2 -> crash_3 (o mais antigo some).
// Chamar na abertura, DEPOIS de crashCheckPreviousSession.
void crashRotate(const char *dir);

// Grava o marcador da sessao atual ("running"). Chamar na abertura,
// DEPOIS de crashRotate + crashInstall.
bool crashWriteSessionMarker(const char *dir, int build, const char *version,
                             const char *sessionId, const char *startedIso);
// Atualiza o marcador com a foto mais recente do jogo (quadro, FPS, pico
// ARM, RAM, ultimo travamento). Chamar no bloco SAMPLE de 2 s do gameTick:
// 1 escrita pequena a cada 2 s, ZERO custo por quadro. Sem isso, a tela
// de saida anormal nao saberia dizer em que quadro o jogo parou.
bool crashUpdateSessionMarker(const char *dir);
// Apaga o marcador (saida limpa). Chamar em applicationWillTerminate e no
// fim normal do jogo (nextMs==0). No iOS o willTerminate nem sempre roda
// (fechar na lista de apps mata sem avisar) — por isso um marcador
// presente na abertura NAO prova crash: a tela diz isso com honestidade.
bool crashClearSessionMarker(const char *dir);

// ---------------------------------------------------------------------------
// Leitura (codigo normal, pode alocar) — para a tela e o relatorio.
// ---------------------------------------------------------------------------
bool crashReadRecord(const char *dir, const char *fileName, CrashRecord &out);
// Texto do registro para o relatorio exportado (exportReportFromView).
// Devolve "" quando nao ha nenhum registro. Uma secao por arquivo
// (crash_last, crash_1..3), com o motivo em portugues simples.
std::string crashReportText(const char *dir);
// Uma linha-resumo do ultimo crash, para a tela de relatorio
// (_lastPerfSummary). Devolve "" quando nao ha registro.
std::string crashSummaryLine(const CrashRecord &record);

// Nomes dos arquivos (nao mudar sem avisar: a tela e o relatorio usam).
constexpr const char *kCrashLastFile = "crash_last.json";
constexpr const char *kCrashSessionFile = "session_running";

} // namespace destinia

#ifdef __OBJC__
// Tela de crash (so no .mm / main.mm). Subclasse da base da Fase 5, mas
// com layout proprio: os ajudantes de layout da base (setupScreenWithTitle,
// addButton, addLabel) vivem numa extensao PRIVADA em DestiniaScreens.mm e
// nao podem ser chamados daqui — ver RELATORIO-CRASHLOG.md.
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

@interface DestiniaCrashScreen : DestiniaScreenBase
// Textos prontos, montados pelo AppDelegate a partir do PreviousSession
// (o .mm nao precisa conhecer o formato do registro).
@property (nonatomic, copy, nullable) NSString *headlineText; // titulo curto
@property (nonatomic, copy, nullable) NSString *bodyText;    // motivo simples
@property (nonatomic, copy, nullable) NSString *detailText;  // dados tecnicos
@property (nonatomic, copy, nullable) void (^openReport)(void);
@end

// Casca iOS (implementada no .mm): resolve Documents/Destinia, instala os
// handlers e o NSSetUncaughtExceptionHandler. Devolve NO se falhar.
BOOL DestiniaCrashLogInstallIOS(int build, NSString * _Nonnull sessionId);
// Diretorio Documents/Destinia desta instalacao.
NSString * _Nonnull DestiniaCrashLogDirectory(void);
// Monta a tela a partir da sessao anterior (nil = nada para mostrar).
DestiniaCrashScreen * _Nullable DestiniaCrashScreenForSession(const destinia::PreviousSession &prev);
#endif

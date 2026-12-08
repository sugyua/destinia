# Log de crash na tela — Destinia iOS (build 43, só local)

Pedido do Marcio, 2026-12-07 17:15: "Faça o jogo informar um log de erro na tela caso ele feche sozinho e diga o motivo do crash".

**Status: pronto só local, em `~/workspace/destinia-diagnostico/crashlog-work/`. Nada enviado ao GitHub, nenhum build disparado, build 42 e workflow dele não tocados.**

## 1. Arquivos criados

| Arquivo | Linhas | O quê |
|---|---|---|
| `DestiniaCrashLog.h` | 206 | API do núcleo (C++17 portátil) + interface ObjC da tela e da casca iOS (`#ifdef __OBJC__`) |
| `DestiniaCrashLog.cpp` | 699 | Núcleo: handler de sinal, escritor seguro, rotação, marcador de sessão, leitura do registro, texto do relatório |
| `DestiniaCrashLog.mm` | 222 | Casca só-iOS: diretório, `NSSetUncaughtExceptionHandler`, tela `DestiniaCrashScreen` |
| `destinia_crashlog_test.cpp` | 181 | Teste de host (Linux) |
| `RELATORIO-CRASHLOG.md` | — | este relatório |

Destino no repo (build 43): `ios/TCIProbe/` — os 3 arquivos novos entram na lista do `clang++` do IPA (ver §6).

## 2. Como funciona

### 2.1 Captura do crash (host)

Na abertura, antes do `initGame`, o AppDelegate instala handlers para **SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP** (`sigaction`, `SA_SIGINFO`) e `NSSetUncaughtExceptionHandler` para NSExceptions. O handler grava um registro compacto em `$HOME/Documents/Destinia/crash_last.json`:

```json
{"v":1,"build":43,"version":"0.5.7","session":"...","time":"2026-12-07T20:22:23+00:00","type":"signal","signal":"SIGSEGV","signo":11,"fault_addr":0x98b,"pc":0x7569be63ebec,"backtrace":[0x634f287aa704,0x7569be5e5330,0x7569be63ebec,0x7569be5e527e,0x634f287a7cbe,0x7569be5ca1ca,0x7569be5ca28b,0x634f287a82e5],"frame":47,"phase":"indefinida","watchdog_phase":1,"last_guest_pc":0x12345678,"fps_x100":1218,"arm_peak_x100":550000,"ram_mib":123,"last_stall_ms":2214}
```

(Exemplo real, gerado pelo teste no Linux — §5. No iPhone a hora vem com `-03:00` e os endereços são ARM64.)

Regras do handler de sinal (cumpridas no código, não só prometidas):

- **Só operações async-signal-safe**: `write()` num fd **pré-aberto** na instalação, `time()` + `localtime_r()` para a hora, `sigaction()`/`raise()`. **Sem malloc, sem Objective-C, sem NSLog, sem `snprintf`** (inteiros e hex são formatados à mão num buffer fixo de 2048 bytes na pilha).
- **`backtrace()` não é usado** — usa malloc e não é async-signal-safe. No lugar, `_Unwind_Backtrace` (até 8 endereços), com a ressalva explícita de que **não é garantido** async-signal-safe: se o crash acontecer dentro do próprio desenrolador de pilha (ou dentro do malloc), o handler pode travar e nada ser gravado. O PC e o `si_addr` estão **sempre** no registro quando o handler roda — a pilha é extra.
- Depois de gravar, o handler **restaura o comportamento padrão e levanta o sinal de novo**: o processo morre do jeito normal e o iOS gera o relatório `.ips` (o log do iPhone) como sempre. O registro local não substitui o `.ips` — ele é o resumo legível na hora.
- **Exceção**: o handler de `NSException` grava o registro com `type:"exception"` (nome + primeira linha do motivo, máx. 200 caracteres) e marca uma flag; o SIGABRT que o runtime levanta depois **não sobrescreve** — fica um registro só, o da exceção.
- **Rotação**: na abertura, `crash_last.json` → `crash_1.json` → `crash_2.json` → `crash_3.json` (o mais antigo some). `crash_last.json` é sempre o mais recente. A rotação roda em código normal, antes de instalar os handlers — nunca dentro do handler.

### 2.2 Detecção de saída anormal — o coração do pedido

Um arquivo pequeno, `session_running`, em `Documents/Destinia/`, com `{"status":"running","session":"...","build":43,"version":"0.5.7","started":"..."}`:

- **Na abertura**: checa o marcador antigo **antes** de girar os registros e de escrever o marcador novo. Marcador presente = "a sessão anterior não saiu limpa".
- **Na saída limpa**: apagado em `applicationWillTerminate` e no fim normal do jogo (`nextMs==0`, "Destinia encerrou a execução").
- **Atualizado a cada 2 s** (no bloco SAMPLE do `gameTick`, junto com o envio de telemetria): quadro, FPS, pico ARM, RAM e último travamento. Custo zero por quadro — é 1 escrita pequena a cada 2 s, fora do caminho do quadro. Sem isso, a tela de saída anormal não saberia dizer em que quadro o jogo parou.
- **Por quadro, o custo é só escrita em memória**: `crashNoteFrame()` e `crashNoteGuestPc()` são escritas em `std::atomic` — nenhum I/O por quadro. O ritmo de 16 FPS não muda; o jogo e o save não mudam.

Na abertura seguinte, o AppDelegate decide:

| Situação | O que aparece |
|---|---|
| Sem marcador e sem registro | Nada — abertura normal |
| Marcador + registro da **mesma sessão** | Tela de crash com o motivo (sinal ou exceção) |
| Marcador, **sem registro** | Tela de saída anormal, dizendo com honestidade que não há registro de erro interno |
| Registro sem marcador (órfão) | Tela de crash com o registro (não deveria acontecer, mas não é ignorado) |

A tela aparece **depois que o jogo abre** (`_ready=true`), por cima do jogo pausado — usa o mesmo `presentNativeScreen`/`closeNativeScreen` da Fase 5 (o jogo pausa e volta sozinho ao fechar). Ela aparece **mesmo com as telas nativas desligadas** no ajuste: é um aviso de segurança, não um extra de diagnóstico.

**Ligação com o relatório (Fase 5)**: o botão "Ver relatório" abre a tela de relatório existente (`openPerformanceScreenFrom:`). O resumo do último fechamento é **prependido ao `_lastPerfSummary`**, então fica visível toda vez que o RELATÓRIO abre — não só na abertura após o crash. E o relatório exportado (`exportReportFromView:`) ganha as seções `CRASH_LAST` / `CRASH_1` / `CRASH_2` / `CRASH_3` com o texto completo (ver §3.4).

### 2.3 Telemetria — decisão: SÓ LOCAL, não vai para a nuvem

Verifiquei no código do servidor (`~/workspace/destinia-diagnostico/Codigo.gs`, cópia local v1.0; o implantado v2 tem as mesmas duas abas, conforme `SERVIDOR.md`): o servidor só tem as abas **Amostras** e **Travamentos**, e classifica cada amostra com `kind: s.kind === "stall" ? "stall" : "sample"`. Um `kind:"crash"` cairia como **"sample"** numa linha da aba Amostras com as colunas de desempenho em branco — os campos do crash (sinal, endereço, PC) **não têm coluna nenhuma** e o dado se perderia, poluindo a aba. Não inventei campos novos na planilha.

**Decisão: o registro de crash fica só local (arquivos + tela + relatório exportado).** Se o Marcio quiser o crash na nuvem depois, o servidor precisa de uma terceira aba ("Crashes") — isso é uma mudança no Apps Script, não no cliente, e fica para outra tarefa.

### 2.4 Por que dois arquivos (.cpp + .mm)

- `DestiniaCrashLog.h/.cpp`: C++17 puro, sem UIKit. É o que compila e testa neste Linux e o que faz o trabalho pesado. Segue o padrão do projeto (`DestiniaSafeSave.h/.cpp`, `stall_watchdog.h` — núcleo portátil + casca).
- `DestiniaCrashLog.mm`: casca fina só-iOS (resolver `Documents/Destinia` via `NSHomeDirectory`, `NSSetUncaughtExceptionHandler`, tela). Objective-C++ não compila neste Linux — a compilação real é o CI.
- A tela ficou no `.mm` (e não em `DestiniaScreens.mm`) porque os ajudantes de layout da base (`setupScreenWithTitle`, `addButton`, `addLabel`) vivem numa **extensão privada** em `DestiniaScreens.mm` e não podem ser chamados de fora. A `DestiniaCrashScreen` é subclasse pública de `DestiniaScreenBase` (fundo preto, rolagem, botões de 44 pt, texto branco — mesmo visual da Fase 5), com layout próprio no `.mm`. Se a equipe preferir, a classe pode migrar para `DestiniaScreens.mm` depois, usando os ajudantes privados — sem mudar comportamento.

## 3. Textos exatos da tela (português simples)

Título em todos os casos: **"O jogo fechou sozinho"**. Botões: **"Fechar"** e **"Ver relatório"**.

### 3.1 Caso A — crash com sinal (ex.: SIGSEGV)

Corpo:

> Na última vez, o jogo fechou por causa de um erro interno enquanto você jogava.
>
> O que aconteceu: erro de memória (o jogo tentou ler um endereço inválido).
>
> Seu progresso continua guardado — o jogo faz cópia de segurança do save.

Detalhes (mono, abaixo do corpo):

> Build 0.5.7.43 · 07/12/2026 17:32
> Sinal: SIGSEGV · endereço 0x… · PC 0x…
> Quadro: 47 · FPS 12,18 · pico ARM 5,50 s
> Último travamento: 2214 ms
> O que o jogo estava fazendo: não foi possível saber

A frase "O que aconteceu" muda com o sinal (mesmo texto do relatório): SIGSEGV → "erro de memória (o jogo tentou ler um endereço inválido)"; SIGBUS → "erro de acesso a memória (endereço desalinhado ou inválido)"; SIGILL → "instrução inválida (o processador não reconheceu o comando)"; SIGABRT → "o aplicativo se encerrou por um erro interno"; SIGFPE → "erro de conta (divisão por zero ou conta inválida)"; SIGTRAP → "parada de depuração (trap)".

### 3.2 Caso B — exceção (NSException)

Corpo:

> Na última vez, o jogo fechou por causa de um erro interno do aplicativo.
>
> O que aconteceu: NSInvalidArgumentException — addObject:nil.
>
> Seu progresso continua guardado — o jogo faz cópia de segurança do save.

Detalhes:

> Build 0.5.7.43 · 07/12/2026 17:32
> Exceção: NSInvalidArgumentException
> Quadro: 47 · FPS 12,18 · pico ARM 5,50 s
> Último travamento: 2214 ms
> O que o jogo estava fazendo: não foi possível saber

(O motivo mostrado é só a primeira linha, truncada em 200 caracteres.)

### 3.3 Caso C — saída anormal sem registro (fechamento forçado ou jetsam)

Corpo — **sem inventar motivo**:

> Na última vez, o jogo fechou sem desligar direito.
>
> Não foi registrado um erro interno — o app foi fechado pelo sistema ou à força. Isso pode acontecer quando o iPhone precisa de memória ou quando o app é fechado na lista de apps.
>
> Seu progresso continua guardado — o jogo faz cópia de segurança do save.

Detalhes:

> Build 0.5.7.43 · 07/12/2026 17:32
> Sem registro de erro interno
> Quadro: 470 · FPS 12,18 · pico ARM 4,55 s
> Último travamento: 2214 ms

(Se o marcador não tiver quadro — sessão muito curta, antes do primeiro SAMPLE de 2 s — a linha vira "Quadro: não registrado".)

### 3.4 Trecho no relatório (tela RELATÓRIO + exportação)

No topo da tela de relatório, sempre visível:

> Último fechamento: sinal SIGSEGV no quadro 47 · FPS 12,18 · pico ARM 5,50 s

No relatório exportado (`.txt`), seção completa:

> CRASH_LAST ULTIMO FECHAMENTO (build 0.5.7.43, 2026-12-07T17:32:10-03:00)
> Tipo: sinal SIGSEGV (erro de memória (o jogo tentou ler um endereço inválido))
> Endereço da falha: 0x… · PC: 0x…
> Quadro: 47 · FPS: 12,18 · pico ARM: 5,50 s · RAM: 123 MiB
> Último travamento: 2214 ms
> O que o jogo estava fazendo: indefinida (fase do guest não identificada pelo host = "indefinida")
> Pilha (endereços, melhor esforço): 0x… 0x… …

## 4. Limitações honestas (o que NÃO dá para garantir)

1. **Guest travado sem sinal no host**: se o tradutor ARM32 travar internamente (loop infinito no guest, como o quadro 47 dos builds 39–41) sem gerar sinal no host, o handler **não roda** e não há registro. O que aparece é a tela do caso C ("fechou sem desligar direito"), com o quadro e o último travamento do marcador. É exatamente para isso que o marcador existe.
2. **Jetsam / SIGKILL**: o iPhone matando o app por memória, ou um `kill -9`, não passa por handler nenhum. Só o marcador detecta — tela do caso C.
3. **Fechar na lista de apps**: no iOS, `applicationWillTerminate` **nem sempre roda** (o sistema mata o app sem avisar). Por isso "marcador presente" **não prova crash** — a tela do caso C diz "fechado pelo sistema ou à força" e não inventa um erro interno. Um fechamento normal pelo usuário (swipe na lista) também deixa o marcador e mostra a tela do caso C na próxima abertura. Isso é o comportamento correto do desenho, não um bug — mas o Marcio vai ver essa tela depois de fechar o app à força, e precisa saber que ela não significa "crash".
4. **Estouro de pilha**: sem `sigaltstack`, um crash por stack overflow pode não conseguir rodar o handler (sem pilha para ele). O marcador cobre o caso.
5. **Pilha incompleta**: `_Unwind_Backtrace` é melhor esforço, não garantido async-signal-safe. Pode voltar vazia — o registro continua válido com PC + `si_addr`.
6. **Fase do jogo (menu/andando/lutando)**: o host **não tem fonte confiável** no build 43 — não há leitura do estado do guest. O campo existe (`crashNotePhase`, enum `Menu/Walking/Fighting/Loading`) e a tela mostra "não foi possível saber". Um hook do guest pode alimentá-lo no futuro (ex.: o hook de combate sabe "lutando"). **Não foi inventado nenhum valor.**
7. **Crash antes da instalação**: um crash durante o lançamento do UIKit, antes de `didFinishLaunching`, não é capturado (o handler ainda não existe). O marcador da sessão anterior, se houver, ainda mostra a tela do caso C.
8. **Exceção em thread secundária**: o handler de `NSException` cobre a exceção não tratada; se ela vier de thread secundária, o processo ainda morre via SIGABRT — coberto pela flag (o registro da exceção não é sobrescrito).
9. **`.mm` nunca compilado aqui**: Objective-C++ não existe neste Linux. A primeira compilação real da tela e da casca é o CI do build 43. O núcleo C++ está testado (§5).

## 5. Testes (neste Linux)

```sh
cd ~/workspace/destinia-diagnostico/crashlog-work
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fsyntax-only DestiniaCrashLog.cpp
g++ -std=c++17 -O2 -Wall -Wextra -Werror -I. DestiniaCrashLog.cpp destinia_crashlog_test.cpp -o /tmp/destinia-crashlog-test
/tmp/destinia-crashlog-test
```

Resultado (2026-12-07 ~20:22):

```
OK: handler de SIGSEGV gravou o registro e o filho morreu pelo sinal
OK: registro de excecao, leitura e texto do relatorio
OK: rotacao crash_last -> 1 -> 2 -> 3 (o mais antigo some)
OK: marcador detecta saida anormal e some na saida limpa
OK: crash confirmado quando registro e marcador sao da mesma sessao

TODOS OS TESTES PASSARAM
```

O primeiro teste é de verdade, não simulado: um processo filho instala os handlers, anota quadro 47 / FPS 12,18 / pico ARM 5,50 s / travamento 2214 ms e levanta `SIGSEGV` — o pai confere que o filho morreu pelo sinal e que o `crash_last.json` tem `SIGSEGV`, sessão, quadro e estatísticas. O `g++ -fsyntax-only` do núcleo e a checagem do header sozinho também passaram sem warnings (`-Wall -Wextra -Werror`).

Não testado aqui: `DestiniaCrashLog.mm` (UIKit) e a tela em si — ver limitação 9.

## 6. O que falta para o build 43 (instruções de patch — NÃO aplicadas ao clone)

Clone lido (não editado): `~/workspace/destinia-diagnostico/destinia-repo/`, ramo `ios/oficial`, HEAD `a2cf214`. Todas as âncoras abaixo são linhas desse HEAD em `ios/TCIProbe/main.mm`.

### 6.1 Arquivos novos no repo

Copiar para `ios/TCIProbe/`: `DestiniaCrashLog.h`, `DestiniaCrashLog.cpp`, `DestiniaCrashLog.mm`.

### 6.2 `main.mm` — patch por passos

**Passo 1 — import** (depois da linha `#import "DestiniaScreens.h"`):

```objc
#import "DestiniaCrashLog.h"
```

**Passo 2 — ivars** (perto da linha 369, `NSString *_lastPerfSummary;`):

```objc
NSString *_crashSessionId;
NSString *_lastCrashSummary;
destinia::PreviousSession _prevSession;
BOOL _hasPrevSession;
```

**Passo 3 — abertura** (em `didFinishLaunchingWithOptions:`, linha 875; logo depois da linha 878, `_cloudTelemetry=[[DestiniaCloudTelemetry alloc] init];`). **A ordem é obrigatória**: checar → girar → instalar → escrever o marcador novo.

```objc
_crashSessionId = NSUUID.UUID.UUIDString;
NSString *crashDir = DestiniaCrashLogDirectory();
_prevSession = destinia::crashCheckPreviousSession([crashDir UTF8String]);
_hasPrevSession = _prevSession.markerPresent || _prevSession.hasRecord;
destinia::crashRotate([crashDir UTF8String]);
if (!DestiniaCrashLogInstallIOS(43, _crashSessionId))
    NSLog(@"Destinia crash log: install falhou");
destinia::crashWriteSessionMarker([crashDir UTF8String], 43, "0.5.7",
                                  [_crashSessionId UTF8String], nullptr);
if (_prevSession.hasRecord)
    _lastCrashSummary = [NSString stringWithUTF8String:
        destinia::crashSummaryLine(_prevSession.record).c_str()];
else if (_prevSession.markerPresent)
    _lastCrashSummary = _prevSession.markerFrame > 0
        ? [NSString stringWithFormat:
            @"Último fechamento: sem registro de erro interno — o app foi fechado pelo sistema ou à força (quadro %u)",
            _prevSession.markerFrame]
        : @"Último fechamento: sem registro de erro interno — o app foi fechado pelo sistema ou à força";
else
    _lastCrashSummary = nil;
```

**Passo 4 — por quadro** (em `gameTick`, linha 482; logo depois da linha 510, `_stallWatchdog.begin(_frameIndex+1,_previousGuestDelayMs);`):

```cpp
destinia::crashNoteFrame(_frameIndex + 1);
destinia::crashNoteGuestPc(destinia::g_lastGuestFunctionEntryPc.load(std::memory_order_relaxed));
```

(Escrever `g_lastGuestFunctionEntryPc` ali é o mesmo valor que o bloco `DeepFrame` já lê mais abaixo no tick — nenhum custo novo.)

**Passo 5 — travamento** (em `startFreezeMonitor`, linha 430; junto da linha 447, o `enqueue` de `kind:@"stall"`):

```cpp
destinia::crashNoteStall(static_cast<uint32_t>(stall.elapsedMs));
```

**Passo 6 — a cada 2 s** (no bloco SAMPLE, depois da linha 617, o `enqueue` de `kind:@"sample"`):

```cpp
destinia::crashNoteStats(static_cast<uint32_t>(fps * 100),
                         static_cast<uint32_t>(_peakArmMs * 100),
                         static_cast<uint32_t>(DestiniaResidentMemoryMiB()));
destinia::crashUpdateSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
```

**Passo 7 — fim normal do jogo** (no `if (nextMs==0)`, linha 691; antes da linha 694, `[self showStatus:@"Destinia encerrou a execucao."];`):

```objc
destinia::crashClearSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
```

**Passo 8 — saída limpa** (em `applicationWillTerminate:`, linha 1028; no início do método):

```objc
destinia::crashClearSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
```

**Passo 9 — mostrar a tela** (no bloco `dispatch_async(_gameQueue,^{...})` da abertura; depois da linha 1006, `_ready=true;` e da linha 1011, `_frameIndex=4;` — ou seja, com o jogo já aberto):

```objc
dispatch_async(dispatch_get_main_queue(), ^{
    if (!self->_hasPrevSession) return;
    DestiniaCrashScreen *screen = DestiniaCrashScreenForSession(self->_prevSession);
    if (!screen) return;
    __weak AppDelegate *weakSelf = self;
    __weak DestiniaCrashScreen *weakScreen = screen;
    screen.openReport = ^{
        AppDelegate *owner = weakSelf;
        DestiniaCrashScreen *from = weakScreen;
        if (owner && from) [owner openPerformanceScreenFrom:from];
    };
    screen.closeHandler = ^{
        AppDelegate *owner = weakSelf;
        DestiniaCrashScreen *s = weakScreen;
        if (owner && s) [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:self->_controller];
});
```

(Atenção: `openPerformanceScreenFrom:` (linha 837) apresenta a tela de relatório **por cima** da tela de crash; fechar o relatório volta para a tela de crash, e "Fechar" volta ao jogo. É o mesmo encadeamento da tela de telemetria → relatório da Fase 5.)

**Passo 10 — resumo na tela de relatório** (no bloco que monta `_lastPerfSummary`, linha 630): se `_lastCrashSummary` existir, ele vai no topo do texto, seguido de uma linha em branco e do resumo de desempenho atual. Sem `_lastCrashSummary`, o texto fica exatamente como hoje.

**Passo 11 — relatório exportado** (em `exportReportFromView:`, linha 712; depois do bloco `SAVE_STATUS`, antes de `text+=_diagnosticLog.text();`):

```objc
std::string crashText = destinia::crashReportText([DestiniaCrashLogDirectory() UTF8String]);
if (!crashText.empty()) { text += crashText; text += "\n"; }
```

**Passo 12 — número do build** (dívida antiga, não criada por este trabalho): o literal do build está espalhado — `main.mm` linha 714 (`"Destinia iOS 0.5.7 build 41"`), `DestiniaCloudTelemetry.mm` (payload `@"0.5.7"`, `build:@41` em dois lugares: `send` e `testEndpoint`). Trocar os três para **43**. O módulo de crash recebe o build como parâmetro (`43` nos passos 3 e 6.3), então não tem literal próprio para atualizar — só o `"0.5.7"` em `DestiniaCrashLog.mm`, que é o mesmo literal do `DestiniaCloudTelemetry.mm` (comentário no código avisa).

### 6.3 Workflow do build 43 (cópia do `ios-device-diagnostics-b42.yml`)

- Versão `0.5.7.42` → `0.5.7.43` (linha 416) e `CFBundleVersion` `42` → `43` (linha 418). Atualizar também o cabeçalho de comentários (linhas 1–12) para 43.
- **Lista do `clang++` do IPA**: depois da linha 388 (`ios/TCIProbe/DestiniaCloudTelemetry.mm`), acrescentar:
  ```
  ios/TCIProbe/DestiniaCrashLog.cpp \
  ios/TCIProbe/DestiniaCrashLog.mm \
  ```
- **Passo de testes** (depois da linha do `destinia-combat-test`, ~linha 347): acrescentar o teste do crash log, no mesmo padrão dos outros:
  ```
  clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_crashlog_test.cpp ios/TCIProbe/DestiniaCrashLog.cpp -o /tmp/destinia-crashlog-test
  /tmp/destinia-crashlog-test
  ```
- **Não** colocar `DestiniaCrashLog.mm` no teste de host macOS (mesmo motivo do `DestiniaSound.mm` no comentário da linha 18 do b42: UIKit só existe no iOS). O `.cpp` vai nos dois lugares (teste + IPA); o `.mm` só no IPA.
- O combate continua desligado no 43 (sem `-DDESTINIA_NATIVE_COMBAT=1`), como no 42 — este trabalho não muda isso.

### 6.4 Checklist antes de publicar o 43

1. Copiar os 3 arquivos novos para `ios/TCIProbe/` no ramo `ios/oficial`.
2. Aplicar os passos 1–12 do §6.2 (o passo 3 tem ordem obrigatória).
3. Colar o workflow b43 no navegador, conferir o run verde (inclui o teste novo).
4. Teste no iPhone (só o Marcio): (a) abrir o jogo, jogar 1 min, fechar na lista de apps, abrir de novo → deve aparecer a tela do caso C ("fechou sem desligar direito", quadro ~960); (b) depois, jogar normal e fechar pelo botão do jogo / saída limpa → na próxima abertura **não** deve aparecer tela nenhuma; (c) RELATÓRIO deve mostrar "Último fechamento: …" no topo; (d) exportar o relatório e conferir a seção `CRASH_LAST` (só aparece depois de um fechamento anormal — no primeiro teste do 43 ainda não há `crash_last.json`, então a seção só aparece a partir do segundo fechamento anormal).

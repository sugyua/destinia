# Destinia build 43 (0.5.7.43) — pronto só local

Data: 2026-12-07 ~23:00. **Nada enviado ao GitHub, nenhum build disparado,
nenhum arquivo fora de `~/workspace/destinia-diagnostico/b43-work/` tocado.
O clone `destinia-repo/` está limpo (`git status` vazio) e a pasta `b42/` intacta.**

O build 43 junta duas coisas, ambas já investigadas: (1) efeitos de som mudos
(`.ogg` que o AVAudioPlayer não decodifica) e (2) log de crash na tela (pedido
do Marcio). O combate nativo continua **DESLIGADO**, como no 42. Nada muda no
jogo, nada muda no save, 16 FPS como sempre.

## Base usada — atenção: não é o HEAD do clone

O clone local está no HEAD `a2cf214` (build 41). O HEAD real do `ios/oficial`
no GitHub já é `589bb77` (bump do build 42). Para o patch valer no HEAD real,
a base foi **`b42-work/stage/ios/TCIProbe/main.mm` e `DestiniaCloudTelemetry.mm`**,
que são as cópias do HEAD real guardadas na preparação do 42. Conferido:
a única diferença entre o stage e o clone são os 3 literais de build
(`build 42` no `main.mm:714`, `@42` nos 2 payloads da telemetria — no clone
são `41`). Ou seja: **todas as âncoras do RELATORIO-CRASHLOG.md §6.2 bateram
pelo conteúdo, nenhuma mudou de lugar por causa do bump 42**. O diff
`main.mm.patch` foi gerado contra a base real (42 → 43), então aplica direto
no HEAD `589bb77`.

## O que mudou, arquivo por arquivo

Tudo em `~/workspace/destinia-diagnostico/b43-work/`:

| Arquivo | Origem | O quê |
|---|---|---|
| `DestiniaSound.h` | clone `ios/TCIProbe/` | Mapa `eff%02d.ogg` → `eff%02d.m4a` (1 linha) + comentários explicando o porquê (AVAudioPlayer não decodifica OGG; conversão no workflow). `bg*.mp3` não muda. |
| `destinia_sound_test.cpp` | clone `ios/TCIProbe/` | Expectativas `.ogg` → `.m4a` nos 6 efeitos (0, 1, 9, 25, 50, 99). `bg100/bg107.mp3` não mudam. |
| `DestiniaCrashLog.h` | `crashlog-work/` | Cópia idêntica, sem alteração. |
| `DestiniaCrashLog.cpp` | `crashlog-work/` | Cópia idêntica, sem alteração. |
| `DestiniaCrashLog.mm` | `crashlog-work/` | 1 comentário atualizado: `build @41 lá` → `build @43 lá` (linha 66). O literal `"0.5.7"` não muda. |
| `destinia_crashlog_test.cpp` | `crashlog-work/` | Cópia idêntica, sem alteração (só para rodar o teste aqui). |
| `main.mm` | base real 589bb77 | Os 12 passos do RELATORIO-CRASHLOG.md §6.2 aplicados. Ver `main.mm.patch` (164 linhas). |
| `DestiniaCloudTelemetry.mm` | base real 589bb77 | `@41` → `@43` nos 2 payloads (linhas 135 e 207). É o passo 12 do §6.2. |
| `ios-device-diagnostics-b43.yml` | cópia do b42 | Versão `0.5.7.43`, CFBundleVersion `43`, cabeçalho atualizado; `DestiniaCrashLog.cpp` + `.mm` na lista do `clang++` do IPA (depois de `DestiniaCloudTelemetry.mm`); teste do crash log no passo de testes; passo novo de conversão OGG → M4A antes do build do IPA; `cp -R game/res/raw` trocado pelo staging com os `.m4a` + conferência de contagem. |
| `main.mm.orig`, `DestiniaCloudTelemetry.mm.orig` | base real | Cópias da base, só para gerar e conferir o diff. |
| `main.mm.patch` | gerado | `diff -u main.mm.orig main.mm`. |
| `apply-patch.py` | novo | Script que aplicou os 12 passos com verificação de âncora por conteúdo (aborta se a âncora não aparecer exatamente 1x). Reutilizável. |

### Os 12 passos no main.mm (todos conferidos por conteúdo, não por número)

1. `#import "DestiniaCrashLog.h"` depois de `DestiniaScreens.h`.
2. Ivars depois de `_lastPerfSummary;`: `_crashSessionId`, `_lastCrashSummary`, `_prevSession`, `_hasPrevSession`.
3. Abertura (`didFinishLaunching`, depois de `_cloudTelemetry=...`): checar → girar → instalar (43) → marcador novo, na ordem obrigatória; monta `_lastCrashSummary` (registro / marcador / nil).
4. `gameTick`, depois de `_stallWatchdog.begin(...)`: `crashNoteFrame` + `crashNoteGuestPc` (mesmo valor que o `DeepFrame` já lê).
5. `startFreezeMonitor`, junto do enqueue `kind:@"stall"`: `crashNoteStall`.
6. Bloco SAMPLE, depois do enqueue `kind:@"sample"`: `crashNoteStats(fps*100, _peakArmMs*100, RAM)` + `crashUpdateSessionMarker` (1 escrita a cada 2 s).
7. `if (nextMs==0)`, antes do `showStatus`: `crashClearSessionMarker`.
8. Início de `applicationWillTerminate`: `crashClearSessionMarker`.
9. Depois de `_frameIndex=4;` (jogo já aberto): mostra a tela de crash via `presentNativeScreen`, com `openReport` → relatório e `closeHandler` → fechar. Só roda se `_hasPrevSession`.
10. Tela de relatório: `_lastCrashSummary` vai no topo de `_lastPerfSummary` (prefixo + linha em branco); sem ele, o texto fica exatamente como hoje. Implementado com `crashPrefix` como primeiro argumento do `stringWithFormat` — ordem dos argumentos conferida no diff.
11. `exportReportFromView`, depois do bloco `SAVE_STATUS`: `crashReportText` (seções `CRASH_LAST` / `CRASH_1..3`).
12. `"Destinia iOS 0.5.7 build 42"` → `"build 43"` no cabeçalho do relatório exportado + `@42` → `@43` na telemetria.

### Conversão OGG → M4A no workflow — decisão documentada

**O runner macOS do GitHub Actions NÃO tem ffmpeg pré-instalado.** Conferido
em 2026-12-07 no README oficial da imagem `macos-15-arm64` do repositório
`actions/runner-images` (lista completa de software instalado — não há
`ffmpeg` nela). **Homebrew vem pré-instalado** (7.0.17 na mesma lista).
Caminho escolhido, o confiável: `command -v ffmpeg || brew install ffmpeg`
(bottle, ~1-2 min; o `command -v` deixa o passo rápido se um dia o ffmpeg
passar a vir na imagem). `afconvert` **não serve**: o Core Audio do macOS
também não decodifica OGG Vorbis.

O passo converte só `eff*.ogg` → `eff*.m4a` (`ffmpeg -c:a aac -b:a 96k`,
mesmo comando do teste do relatório) num staging `/tmp/destinia-raw-m4a`,
apaga os `.ogg` **só do staging** (os originais do repo não são tocados) e
confere: 27 `.m4a`, 0 `.ogg`, 8 `bg*.mp3`. O IPA monta `res/raw` a partir
do staging, e o passo do IPA confere as contagens de novo dentro do app.

## Testes rodados (neste Linux) — todos passaram

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fsyntax-only DestiniaCrashLog.cpp
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fsyntax-only destinia_crashlog_test.cpp
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fsyntax-only destinia_sound_test.cpp
g++ ... DestiniaCrashLog.cpp destinia_crashlog_test.cpp -o /tmp/destinia-crashlog-test && /tmp/destinia-crashlog-test
g++ ... destinia_sound_test.cpp -o /tmp/destinia-sound-test && /tmp/destinia-sound-test
python3 -c "import yaml; yaml.safe_load(...)"   # workflow b43
```

Resultado do teste de crash log (igual ao relatório original):

```
OK: handler de SIGSEGV gravou o registro e o filho morreu pelo sinal
OK: registro de excecao, leitura e texto do relatorio
OK: rotacao crash_last -> 1 -> 2 -> 3 (o mais antigo some)
OK: marcador detecta saida anormal e some na saida limpa
OK: crash confirmado quando registro e marcador sao da mesma sessao
TODOS OS TESTES PASSARAM
```

Teste de som: passou sem assert falhar (mapa `.m4a` certo, `bg*.mp3` intactos).

**Conversão real com ffmpeg (prova do comando):** os 27 `eff*.ogg` do repo
foram convertidos aqui no Linux com o mesmo comando do workflow:
27 `.m4a` AAC (ffprobe confirma `codec_name=aac`), 0 `.ogg` restantes,
8 `bg*.mp3` intactos. Efeitos: 381.041 bytes (`.ogg`) → 288.258 bytes
(`.m4a`), economia de ~93 KB, como previsto no relatório de som.

**Conferência de arquivos do workflow b43 (obrigatória):** todos os 33
caminhos `ios/...` e `game/...` referenciados existem — no clone, ou em
`b43-work/` no caso dos 4 arquivos novos (`DestiniaCrashLog.h/.cpp/.mm`,
`destinia_crashlog_test.cpp`). Os 3 únicos "faltantes" do grep automático
são falsos positivos: `ios/oficial` e `ios/unicorn-poc` são **nomes de ramo**
(lista de `push.branches` e `git fetch`), não arquivos. `ios/AppIcons/*.png`
casa com 9 PNGs. `game/res/raw` tem 27 `eff*.ogg` + 8 `bg*.mp3`, nenhum
outro arquivo. **Nenhum erro de nome (hífen vs underline) encontrado.**

Outras conferências: YAML válido (21 passos; b42 tinha 20, +1 conversão);
`-DDESTINIA_NATIVE_COMBAT=1` aparece **só** num comentário do cabeçalho
dizendo que foi removida — o combate continua desligado; `0.5.7.43`
aparece 2x (Info.plist + comentário do cabeçalho), `0.5.7.42` restante só
no "de → para" do cabeçalho; `CFBundleVersion 43` certo; `git status` do
clone limpo.

## O que NÃO foi testado aqui (limitação honesta)

- `DestiniaCrashLog.mm` e o `main.mm` patchado: Objective-C++/UIKit não
  existem neste Linux. A primeira compilação real é o CI do build 43.
  O núcleo C++ está testado; as chamadas do patch foram conferidas contra
  a API do `DestiniaCrashLog.h` (todas as funções usadas existem com a
  assinatura usada) e contra o `main.mm` real (todos os símbolos usados
  — `g_lastGuestFunctionEntryPc`, `DestiniaResidentMemoryMiB`,
  `openPerformanceScreenFrom:`, `closeHandler` — existem).
- O `brew install ffmpeg` no runner macOS não foi executado aqui (não há
  macOS neste Linux). O risco é baixo (Homebrew pré-instalado, pacote
  `ffmpeg` é bottle padrão), mas só o run verde prova.
- Som e tela de crash no iPhone: só o Marcio prova (ver pendências).

## O que ficou pendente (só depois do "sim" do Marcio)

1. Enviar ao GitHub, ramo `ios/oficial` (o Marcio precisa aprovar):
   - Copiar para `ios/TCIProbe/`: `DestiniaCrashLog.h`, `DestiniaCrashLog.cpp`,
     `DestiniaCrashLog.mm`, `destinia_crashlog_test.cpp` (novos);
     `DestiniaSound.h`, `destinia_sound_test.cpp`, `main.mm`,
     `DestiniaCloudTelemetry.mm` (substituir pelas versões de `b43-work/`).
   - **Não** enviar os `.orig`, o `.patch` nem o `apply-patch.py` (são
     material de trabalho local; o `.patch` serve só de conferência).
2. Colar o workflow `ios-device-diagnostics-b43.yml` no navegador, em
   `.github/workflows/ios-device-diagnostics.yml`, e conferir o run verde
   (inclui o teste novo do crash log e o passo de conversão).
3. Baixar o IPA e publicar na loja como `0.5.7.43` (mesmo ritual dos builds
   anteriores; manter a 0.5.7.42 abaixo).
4. Teste no iPhone (só o Marcio), com cópia do save antes:
   - **Som:** entrar no jogo e ouvir um efeito (hit/morte). Conferir que
     sumiu o `Destinia som: nao abriu effXX.ogg` do log; a música continua.
   - **Crash log (§6.4 do RELATORIO-CRASHLOG.md):** (a) jogar 1 min, fechar
     na lista de apps, abrir de novo → tela do caso C ("fechou sem desligar
     direito", quadro ~960); (b) jogar normal e fechar pela saída limpa →
     na próxima abertura **não** aparece tela nenhuma; (c) RELATÓRIO mostra
     "Último fechamento: …" no topo; (d) exportar o relatório e conferir a
     seção `CRASH_LAST` (só aparece a partir do segundo fechamento anormal).
   - Lembrar o Marcio: fechar o app à força (swipe) também mostra a tela
     do caso C — isso é o comportamento correto, não é crash.

## Divergências encontradas (nenhuma bloqueante)

- Base do patch: o clone local está no HEAD `a2cf214` (build 41), mas o
  HEAD real é `589bb77` (build 42). Resolvido usando `b42-work/stage/`
  como base — ver seção "Base usada" acima. Se alguém reaplicar o patch
  sobre o clone `a2cf214`, os 3 literais de build lerão `41` em vez de
  `42`; o resultado final é o mesmo (`43`).
- O comentário no `DestiniaCrashLog.mm:66` dizia `build @41 lá`; atualizado
  para `@43` na cópia de `b43-work/`.
- O cabeçalho do workflow b42 dizia "Base: workflow do build 41...";
  atualizado para o build 42 (run 47908485703).

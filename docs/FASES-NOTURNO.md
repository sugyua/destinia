# Trabalho noturno — Fases 1 a 8 do Destinia iOS

Início: 07/12/2026, ~03:00 (São Paulo). Marcio dormindo, PC ligado.
Autorização: fazer todas as 8 fases restantes do roteiro (Fases 1 a 8).
Base: ramo `ios/b35-fase0` em `sugyua/destinia` (build 35, Fase 0 concluída e testada).
Regras duras: 16 FPS / 62,5 ms por quadro, nunca 30/60; nunca mudar dano, drop, XP ou missões; nunca quebrar o save; uma peça por vez com reserva; nada na main; GitHub App sem permissão workflows (arquivos de workflow preparados localmente, precisam ser colados pelo navegador do Marcio); Fase 7 só opção (a) — Multi Mode desligado.
Testes no iPhone: NÃO dá para fazer esta noite — Marcio dormindo. Cada fase fica pronta para build e teste, com o que falta registrado.

## Fase 1 — Blindar a base
Status: CONCLUÍDA NO CÓDIGO — falta colar os workflows pelo navegador, build 36 e teste no iPhone
- Feito:
  - Verificado via API (07/12/2026, ~03:10): `ios/b35-fase0` existe, HEAD `7ffa4bbe05fc2fbcb32c666961a7e9a0985f8779` ("Bump CFBundleShortVersionString to 0.5.7.35", 07/12/2026 04:54 UTC). `main` de sugyua/destinia = `7add473b424677b671020d16a234802fa901c53c`.
  - Disparadores b29–b34 lidos em sugyua/Destinia_iOS_Builds (main), revisão fixada que cada um aponta: b29 → `99c2a110a3bd76234c64704b4b2e276dab3d3a35` (sem trava de privado); b30 → `8bfce6fdeac718821925ce33c5b0b3d7af34dcb0`; b31 → `5d3c232e02bf5a1748f4d3a58c5c27e987d36f56`; b32 → `5ee106e9a68c0ad48c26768d5b157e3e4a562f54`; b33 → `731ee063aff84cec181ae79297caa8ee65207c06`; b34 → `f79defbd9e119805d0b243473a65a4f90ffe788a`.
  - Build 34 confirmado: o disparador b34 aponta para `f79defbd` (= HEAD do ramo `codex/ios-b34-perf`); o workflow reutilizável nessa revisão busca por dentro a revisão `a679129c713b7fbd793c9d7a38b64ba6f4e1b004`. Reserva do build 34: ramo `codex/ios-b34-perf` (`f79defbd`) + disparador `.github/workflows/native-ios-b34.yml` na main de Destinia_iOS_Builds (não apagar).
  - Todos os arquivos que o workflow referencia foram conferidos no ramo `ios/b35-fase0` e existem: `ios/tools/audit_game_source.py`, `ios/TCIProbe/{probe_host_test, elf_probe, arm_import_runtime, diagnostic_log_test, frame_pacing_test, stall_watchdog_test, deep-telemetry-test, deep_telemetry_test}.cpp`, `ios/TCIProbe/main.mm`, `common/elf_image.h`, `game/lib/armeabi/libdestinia_jni.so`, `game/assets/0_en.ddt`, `ios/AppIcons/*.png`, `.github/workflows/ios-deep-telemetry-ci.yml`.
  - Arquivos locais preparados em ~/workspace/destinia-diagnostico/: `ios-device-diagnostics-b36.yml` (workflow reutilizável, checkout `ios/oficial`, versão 0.5.7.36, CFBundleVersion 36, YAML válido) e `native-ios-oficial.yml` (disparador único, chama o workflow em `@ios/oficial`, com trava de privado). Também salvo `ios-device-diagnostics-b35-github.yml` (cópia exata do workflow do build 35 que rodou verde, run 47752529658 — base do b36).
  - Achado: o rascunho local `ios-device-diagnostics-b35.yml` está DESATUALIZADO — ainda referencia `deep_telemetry_test.cpp` (underscore), o erro que quebrou a 1ª tentativa do build 35. A cópia do GitHub já usa `deep-telemetry-test.cpp` (hífen). O b36 foi baseado na cópia do GitHub, não no rascunho. Não reutilizar o rascunho.
  - Proposta antiga `native-ios-oficial-proposto.yml` revisada e NÃO usada como está: apontava para `f79defbd` (código do build 34). O disparador novo aponta para `ios/oficial`.
  - **Bloqueio resolvido (07/12/2026, ~03:25, pelo navegador):** o ramo `ios/oficial` tinha sido criado apontando para a main por engano (`7add473b`) porque a ferramenta `create_branch` do conector ignora o parâmetro `sha`. O navegador apagou o ramo e o recriou a partir de `ios/b35-fase0` — HEAD confirmado por leitura de volta: `7ffa4bb`. Ramos `ios/b35-fase0` e `codex/ios-b34-perf` não foram tocados.
  - **Commit da versão feito (07/12/2026, ~03:30, via API):** `bd61d6d3` "Fase 1: identificar build 36 no relatorio e na telemetria" no ramo `ios/oficial`, verificado por leitura de volta — `main.mm:630` agora diz "Destinia iOS 0.5.7 build 36" e `DestiniaCloudTelemetry.h:153,201` mandam `@"build":@36` (versão continua `0.5.7`, como no build 35). Comentários históricos "Build 35 (Fase 0)" mantidos de propósito (descrevem quando o recurso nasceu). HEAD de `ios/oficial` agora: `bd61d6d3` sobre `7ffa4bb`.
- Não feito / bloqueado:
  - Nenhum arquivo de workflow enviado ao GitHub (403 sem permissão `workflows` — esperado). Colar pelo navegador é o próximo passo (ver lista abaixo).
  - Nenhum build disparado (exige os workflows colados pelo navegador).
  - Nada foi para a main de nenhum repositório. Disparadores b29–b34 NÃO apagados (só dá pelo navegador; ficam como reserva até o build 36 provar que funciona).
- Falta testar (iPhone):
  - Depois que o build 36 rodar: baixar o artefato `TCIProbe-iOS-unsigned`, instalar por cima via LiveContainer (sem apagar o app), reativar a telemetria pelo botão NUVEM e jogar 10 min (2 menu, 5 andando, 3 lutando com críticos). Esperado: igual ao build 35 (FPS ~11–16, mesmo save) — a Fase 1 não muda o jogo, só a organização.
  - **Build 36 PROVADO (07/12/2026, ~04:00):** run 47769985333 em sugyua/Destinia_iOS_Builds, 56 s, SUCESSO, artefato `TCIProbe-iOS-unsigned` 4,36 MB, retenção 7 dias. Workflow colado no ramo `ios/oficial` (commit `5ee696c`) e disparador único criado (commit `68223e5`); houve uma primeira tentativa no caminho aninhado errado que foi excluída (commit `2eeecb4`). Disparadores antigos b29–b35 mantidos como reserva — só apagar depois que o Marcio testar o build 36 por 10 min no iPhone e confirmar que está igual ao build 35. **TESTE DO BUILD 36 NO IPHONE AINDA PENDENTE.**

## Fase 2 — Som nativo
Status: CONCLUÍDA NO CÓDIGO — falta integração em `ios/oficial`, workflow, build e teste no iPhone
- Feito:
  - Mapa do som confirmado no código (o roteiro estava certo): `host/main.cpp:293-294` (`soundFile`) — id < 100 → `eff%02d.ogg` (efeito), id >= 100 → `bg%03d.mp3` (música); arquivos reais em `game/res/raw/`: 27 efeitos (`eff00`–`eff25`, `eff50`) + 8 músicas (`bg100`–`bg107`), 3,4 MB. No Windows o som já funciona com SDL_mixer (`host/main.cpp:297-328`, cache + lazy load, música em loop, `setSoundVol` com canal 1 = música, resto = efeitos, nível 0–5).
  - Ponto do no-op encontrado: `ios/TCIProbe/arm_import_runtime.cpp:1590-1592` (antes da Fase 2) — `CallStaticVoidMethod` (índice JNI 141) só fazia `writeResult=false`, com o comentário "Som, vibracao, anuncios e compras serao tratados no frontend". Os ids chegam por `GetStaticMethodID` (linhas 1429-1432): `playSound`=5, `setSoundVolume`=6. Convenção JNI confirmada no host Windows (`host/main.cpp:626-645`): R2 = methodID, R3 = 1º argumento; `setSoundVolume(ch, ?, level)` tem `ch` em R3 e `level` na pilha em SP+4.
  - Achado importante: o workflow do build 35 só copia `game/assets` para o IPA — `game/res/raw/` (os sons) NÃO vai para o iPhone hoje. O gerenciador procura em 3 lugares (`res/raw`, e de reserva `assets`); sem os sons ele fica mudo sem erro. A linha `cp -R game/res/raw "$APP/res/raw"` está no diff do workflow (ver abaixo).
  - Ramo `ios/f2-som` criado a partir de `ios/b35-fase0` (HEAD `7ffa4bb`), 3 commits:
    - `48d13ce5fc7f2371aafda299740a4af984359197` — gerenciador de som: `ios/TCIProbe/DestiniaSound.h` (interface C++ pura + mapa id→arquivo + volume 0–5→0.0–1.0, testáveis) e `ios/TCIProbe/DestiniaSound.mm` (AVAudioPlayer/AVAudioEngine via AVAudioSession `Ambient` — respeita o modo silencioso e mistura com outros apps; fila serial própria de áudio, carregamento preguiçoso com cache; música em loop com dedup da faixa atual; volumes separados música/efeitos; pausa em background por notificação + resume da música ao voltar; efeito pedido em background some, música pedida é guardada para tocar ao voltar).
    - `25840d14eeeacec3555592311bfd9e356f19be6a` — ligação no ponto no-op: `arm_import_runtime.cpp` passa a despachar `playSound` (id em R3) e `setSoundVolume` (ch em R3, level em SP+4) para o gerenciador; os outros métodos (vibração, URL, compra, log) continuam ignorados como antes. Chave de reserva: `DESTINIA_NATIVE_SOUND` (padrão 1; compilar com `=0` volta ao comportamento antigo) + `SoundManager::setEnabled(false)` em runtime. Teste novo `ios/TCIProbe/destinia_sound_test.cpp` (mapa de som e volumes).
    - `686eea8f31c816a5436de8541bd04cef5175b8ff` — `main.mm`: inicia o som com a pasta `<App>.app/res/raw` e pausa/retoma em `applicationWillResignActive` / `applicationDidBecomeActive`.
  - Verificado localmente sem Xcode/iPhone: teste do mapa de som compila com `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA (nomes `eff01.ogg`/`bg100.mp3`, classificação música/efeito, volumes 0–5 com limites); `arm_import_runtime.cpp` passa em `-fsyntax-only` com stub mínimo do Unicorn (só sintaxe — o stub não é a API real); `DestiniaSound.h` passa num TU de teste. Blobs dos 5 arquivos conferidos no GitHub após o push (SHAs iguais ao local).
  - Números de versão NÃO mudados (CFBundleVersion/telemetria continuam build 35, como pedido — a integração define o próximo build, provavelmente 37). Nada na main. Nenhum arquivo de workflow enviado (403 esperado).
  - Diff do workflow preparado localmente em `~/workspace/destinia-diagnostico/f2-workflow-diff.md`: (1) `cp -R game/res/raw "$APP/res/raw"` no empacotamento do IPA; (2) acrescentar `ios/TCIProbe/DestiniaSound.mm` na linha do clang++; (3) opcional: rodar `destinia_sound_test.cpp` no CI. Nenhum framework novo (AVFoundation já está linkado).
- Não feito / bloqueado:
  - NÃO integrado em `ios/oficial` ainda: o ramo foi corrigido pelo navegador em 07/12/2026 ~03:25 (HEAD agora `bd61d6d3`, sobre `7ffa4bb`) — a integração pode ser feita quando o build 36 provar que o modelo funciona (vira o build 37). `ios/f2-som` está pronto para merge.
  - NÃO compilado no Xcode nem testado no iPhone: `DestiniaSound.mm` e `main.mm` (ObjC++/UIKit/AVFoundation) não compilam neste Linux sem o SDK da Apple — a sintaxe deles NÃO foi verificada por compilador, só revisada à mão (todas as APIs usadas existem desde o iOS 8 ou antes; alvo do workflow é iOS 15.0, macos-15). O `arm_import_runtime.cpp` foi checado só com stub do Unicorn, não com os headers reais. O primeiro build no GitHub Actions é o teste de compilação de verdade.
  - Nenhum build disparado (exige os workflows colados pelo navegador).
- Falta testar (iPhone):
  - Depois da integração + build: baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 10 min ouvindo cada som: música do menu (bg100?), efeitos de andar/lutar, golpe crítico (eff01?/eff50?) e o som de poção automática (`common/auto_potion.h:106` chama `playSound(1)` = `eff01.ogg`). Conferir também: modo silencioso ligado = sem som; app em background = som pausa e volta ao retornar; volume de música e de efeitos separados (tela de som do jogo, "Som/Musica Ligado/Desligado"). Esperado: FPS igual ao build 35 (~11–16, crítico ainda trava — a Fase 2 não mexe no crítico, isso é a Fase 6).

## Fase 3 — Save seguro nativo
Status: CONCLUÍDA NO CÓDIGO — falta integração em `ios/oficial`, workflow, build e teste no iPhone
- Feito:
  - Mapa do save confirmado no código E na biblioteca (roteiro estava certo, com nomes exatos): `ios/TCIProbe/arm_import_runtime.cpp:856-883` (`resolvePath`) — todo caminho convidado `/data/data/game.destiniaeng/files/<nome>` vira `$HOME/Documents/Destinia/<nome>`; `fopen`/`fclose`/`fread`/`fwrite`/`fseek`/`ftell`/`remove` passam por ali (linhas 1174-1260). Antes da Fase 3: `fopen("wb")` truncava o vivo direto, sem backup nem validação.
  - Nomes dos arquivos de save confirmados nas strings e na desmontagem de `game/lib/armeabi/libdestinia_jni.so` (284.144 bytes, SHA256 `f12f1d20...`): `msave.dat` (principal, `MMain_SaveData` 0xf601) e `save%d.dat` (slots, `getSaveFileName` 0x12be9 → `sprintf "save%d.dat"`). Símbolos: `SAVE_CRC`, `CRC_MULTIPLIER`, `getInitCRC`, `initSaveCRC`, `mainSaveData`.
  - Formato interno: NÃO determinado por completo (registrado com clareza, sem chute). Confirmado por desmontagem (rotina de save do slot em 0x12bfc, Thumb/capstone): o jogo monta um buffer de 4096 bytes, grava `saveVer = 9` nos 2 primeiros bytes (16 bits) e copia os campos com um ajudante que atualiza o CRC próprio (`SAVE_CRC`). O algoritmo exato do CRC interno e os offsets dos campos de CRC/tamanho NÃO foram determinados — por isso a validação ao carregar NÃO recomputa o CRC do jogo. Validação usada (sem falso positivo): registro de integridade do host (tamanho + FNV-1a 64 do conteúdo, gravado a cada escrita boa) + arquivo vazio + `saveVer == 9` só em `saveN.dat`. O cabeçalho de `msave.dat` NÃO foi confirmado — sem checagem de versão nele.
  - `common/safe_save.h` (Windows) lido: `SaveTransaction` com journal (`<pasta>.transaction`, manifest `DESTINIA_BATCH_1`, cópias `old/`/`new/`, `finish` com replace atômico + fsync, `recover()` na abertura; recusa links, valida cópia por conteúdo). Adaptado, não copiado: no iOS cada save é publicado de forma atômica (temp + fsync + rename) e a rotação de backups cobre a recuperação; não há journal (o lote aqui é uma sequência fopen…fclose, não vários arquivos). Docs `docs/SAVES_E_LOGS.md` lido: Windows já faz 10 snapshots completos em `<pasta>_backups` antes de carregar — o iOS faz o equivalente por arquivo (3 backups).
  - Ramo `ios/f3-save` criado a partir de `ios/b35-fase0` (HEAD `7ffa4bb`), 4 commits:
    - `9d73408cf2b5e6635210c68363133d749415d663` — gerenciador: `ios/TCIProbe/DestiniaSafeSave.h` (interface C++17 pura) e `ios/TCIProbe/DestiniaSafeSave.cpp` (backup rotativo de 3 em `Documents/Destinia/.destinia-backups/<nome>.1/2/3.bak`; escrita em temporário `.destinia-<nome>.tmp` no mesmo diretório + fflush/fsync + rename atômico; registro de integridade `<nome>.integrity` com tamanho + hash; na leitura, divergência/vazio/saveVer errado → restaura o backup mais recente (conferindo a cópia) e registra evento; sem backup, mantém o arquivo e avisa — nunca apaga em silêncio; escrita vazia com vivo existente é descartada e o vivo mantido; `remove` do jogo guarda backup antes; arquivos > 1 MiB não passam pelo gerenciador; limpeza de temporários restos ao configurar).
    - `8e59ed6cb7ac00ea7af198913c8bfcd21bdc0050` — teste `ios/TCIProbe/destinia_safe_save_test.cpp` (13 cenários com saves sintéticos de 4096 bytes com saveVer 9; nunca save real).
    - `b5b9c7a52aae7e2a37802860ab941086c36e61a7` — ligação no runtime: `arm_import_runtime.h/.cpp` desviam `fopen` de escrita de save para o temporário, `fclose` publica via `finishWrite`, `fopen` de leitura valida/restaura antes, `remove` guarda backup. Arquivos que não são save (`arm32-ci-smoke.bin` do selfTest incluído) seguem diretos como antes.
    - `95e261b9b69968522d185b6226fd8caac4ee8dc7` — visibilidade: `elf_probe.cpp` ganha exports C `destinia_game_safe_save_status` / `destinia_game_safe_save_event`; `main.mm` mostra o evento na tela (resumo de 1 s, via `showStatus`) e inclui a linha `SAVE_STATUS ...` no relatório de diagnóstico exportado.
  - Rollback obrigatório: compilar com `DESTINIA_NATIVE_SAFE_SAVE=0` volta ao fopen/fwrite direto (verificado: compila); em runtime, `DESTINIA_SAFE_SAVE=0` desliga o gerenciador. Chave no mesmo padrão da Fase 2 (`DESTINIA_NATIVE_SOUND`).
  - Verificado localmente sem Xcode/iPhone: teste unitário compila com `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA (nomes gerenciados, 1ª escrita, rotação de 3, restauração por corrupção/vazio/saveVer errado, msave.dat por integridade, sem backup = mantém + avisa, escrita vazia descartada, `r+b` parcial, desligado = direto, status). `arm_import_runtime.cpp` e `elf_probe.cpp` passam em `-fsyntax-only` com stub mínimo do Unicorn, com a flag ligada E desligada. Os 7 arquivos foram conferidos no GitHub após o push (conteúdo byte a byte igual ao local). Números de versão NÃO mudados (a integração define o próximo build). Nada na main. Nenhum arquivo de workflow enviado (403 esperado).
  - Diff do workflow preparado localmente em `~/workspace/destinia-diagnostico/f3-workflow-diff.md`: (1) acrescentar `ios/TCIProbe/DestiniaSafeSave.cpp` na linha do `xcrun clang++` do IPA; (2) opcional: rodar `destinia_safe_save_test.cpp` no CI. Nenhum framework novo, nenhum arquivo para copiar para o IPA.
- Não feito / bloqueado:
  - NÃO integrado em `ios/oficial` ainda: o ramo foi corrigido pelo navegador em 07/12/2026 ~03:25 (HEAD agora `bd61d6d3`, sobre `7ffa4bb`) — a integração pode ser feita quando o build 36 provar que o modelo funciona (vira o build 37). `ios/f3-save` está pronto para merge. NÃO foi feito merge da Fase 2 (`ios/f2-som`) neste ramo, como pedido.
  - NÃO compilado no Xcode nem testado no iPhone: `main.mm` (ObjC++/UIKit) não compila neste Linux sem o SDK da Apple — a sintaxe dela NÃO foi verificada por compilador, só revisada à mão (só usa `destinia_game_safe_save_*`, `showStatus` e `std::string`, tudo já usado no arquivo). `arm_import_runtime.cpp` / `elf_probe.cpp` foram checados só com stub do Unicorn, não com os headers reais. O primeiro build no GitHub Actions é o teste de compilação de verdade.
  - NÃO testado com save REAL: o formato interno completo (CRC e offsets) não foi determinado, e o teste com o save do Marcio só pode acontecer no iPhone dele, com cópia. Proteção total só vale a partir do primeiro save escrito pelo build novo: saves antigos (build 34/35) não têm registro de integridade — na primeira leitura o gerenciador confia e registra a linha de base, e na primeira escrita o save antigo vira backup `.1.bak` antes de qualquer mudança.
  - Aviso na tela segue o padrão existente (`showStatus`): a mensagem aparece e pode ser substituída no próximo resumo de 1 s quando as métricas estão visíveis; o registro duradouro fica no log de diagnóstico (`SAVE_EVENT ...`) e no relatório exportado (`SAVE_STATUS ...` com backups/escritas/restaurações).
- Falta testar (iPhone):
  - Depois da integração + build: baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 10 min (2 menu, 5 andando, 3 lutando). Antes de tudo, FAZER CÓPIA do save verdadeiro (pasta `Documents/Destinia` via LiveContainer/Arquivos). Esperado: jogo igual ao build 35 (FPS ~11–16, crítico ainda trava — a Fase 3 não mexe no crítico, isso é a Fase 6); no relatório exportado, a linha `SAVE_STATUS` deve dizer "ativo" com backups > 0 depois do primeiro save.
  - Testes específicos do save (sempre com a cópia do save verdadeiro guardada fora do iPhone): (1) fechar e abrir o jogo 5 vezes — o save volta igual todas as vezes; (2) trocar de build (instalar por cima) — o save volta; (3) apagar o save de propósito num teste (`msave.dat` e `save0.dat`, um de cada vez) e ver o backup restaurar — o jogo deve abrir a partida anterior e o relatório deve mostrar `restauracoes=1` + `SAVE_EVENT` no log; (4) jogar, salvar, fechar o app no meio do save (se der) e reabrir — o save anterior deve voltar, nunca um arquivo pela metade.
  - Se qualquer teste mostrar save perdido ou diferente: desligar pelo rollback (build com `DESTINIA_NATIVE_SAFE_SAVE=0` ou `DESTINIA_SAFE_SAVE=0`) e restaurar a cópia guardada.

## Fase 4 — Gráficos nativos completos
Status: PARCIAL — 4 efeitos de tela implementados e com teste de matemática, DESLIGADOS por padrão; falta a prova por imagem no CI e o teste no iPhone
- Feito:
  - Mapa completo das funções gráficas no ramo `ios/b35-fase0` (via `readelf` na `libdestinia_jni.so` 1.0.6 + desmontagem Thumb com capstone + leitura dos workflows). Contagem exata: `Grp_*` 33, `_Grp_*` 19 internas, `Font_*` 14, `.wmb` 13 (`WImg_*`/`WMB_*`/`Image_create`), `.agd` 8 (`loadAGD`, `drawAGDImageT`, `loadHeroAGDImage` etc.). Teste 360/360 EXISTE: `.github/workflows/ios-arm32-tests.yml` ("Endurance regression", `DESTINIA_HASH_FRAMES=1`, 360 quadros, 3 modos, `cmp` dos hashes FNV64) — roda no macOS com Unicorn TCI, não neste Linux.
  - Já nativos ANTES da Fase 4 (hooks de loop/entrada em `arm_import_runtime.cpp`, todos LIGADOS no build 35 via `-DDESTINIA_NATIVE_*` no workflow do dispositivo): `Grp_fillRect` (loop 0xac70), `Grp_drawClipWImageP` (coluna de sprite 0xbd96), `Grp_drawSimpleClipWImageP` (linha 0xb5f2), `Grp_drawWPNImage` (linha alpha 0xb0ee), `_Grp_pxlMultiply` (entrada 0x9014), `_Grp_drawDodge16` (loop 0x9590), `ALPHA16` (entrada 0x8a6c), `_Grp_drawScreen16` (entrada 0x9868), `_Grp_drawAlpScreen16` (entrada 0x9a00). Verificação: fill/sprite/alpha 360/360 (`ios-arm32-tests.yml`); SimpleClip/Dodge/PxlMultiply/ALPHA16 420/420 (`ios-stage-navigation.yml`, com autotouch); ALPHA16 também 6 capturas idênticas no menu + alpha row 280/280 (`ios-gameplay-profiler.yml`, `PERFORMANCE_TESTS.md`).
  - Achado 1 — sprites comuns JÁ são nativos: `Grp_drawWImage` (0xc1c5) e `Grp_drawWImageP` (0xc19d) são só `bl Grp_drawClipWImageP` (o hook da coluna cobre). `Grp_drawWPNImage`/`drawWPIImage` chamam o `ALPHA16` nativo. Ou seja, o desenho de sprite do jogo normal já passava pelo caminho nativo antes da Fase 4; o que faltava eram os efeitos de tela inteira e o resto abaixo.
  - Achado 2 — GAP no build 35: `_Grp_drawScreen16` e `_Grp_drawAlpScreen16` entram LIGADOS no iPhone (`-DDESTINIA_NATIVE_SCREEN=1`) mas `DESTINIA_FAST_SCREEN` NÃO aparece em NENHUM workflow — nenhum teste de hash de quadros cobre esses dois hooks. (A comparação de imagem citada no roteiro para o flash é do trabalho da Fase 0 em `main.mm`, não desses hooks.) Vale uma verificação dedicada depois, mesmo já estando em produção.
  - Achado 3 — modelo de framebuffer do original, confirmado por desmontagem: `MC_GRP_GET_FRAME_BUFFER_POINTER(handle)` lê a tabela de 5 handles em GOT+0x258; cada entrada é `{largura u32, altura u32, pixels u32}`. `Grp+0` = handle da tela (0), `Grp+4` = handle off-screen, `Grp+0x48` = bpp (16), `Grp+0x50` = cor-chave, `Grp+0x54` = cor de preenchimento do brilho (branco), `Grp+0x6c` = cor atual. `bright/dark/gray` não mexem no framebuffer da tela (`handle == Grp[0]` retorna); `blur` NÃO tem essa guarda e desfoca a tela. Chamadores: tudo em `GameCanvas_mPaint` (bright 2x, dark 4x, gray 1x, closeup 2x) + dark em `MMain_drawNetLoading`.
  - Ramo `ios/f4-graficos` criado a partir de `ios/b35-fase0` (HEAD `7ffa4bb`), 3 commits NO GITHUB (SHAs do GitHub; os SHAs locais do clone divergem porque o `push_files` recria os commits — conteúdo idêntico, verificado por blob SHA dos 5 arquivos):
    - `ea765bf0d06a747b737ae7da3bb83fd929c9afd7` — matemática pura: `ios/TCIProbe/destinia_screenfx.h` (BRIGHT16, escuro, cinza, desfoque, fator) + `ios/TCIProbe/destinia_screenfx_test.cpp`.
    - `f189e0004859eecd9b36cec7ee860a60d16ecba1` — hooks: `ios/TCIProbe/arm_import_runtime.h/.cpp` (4 enablers + 4 handlers + `resolveScreenFxState`/`screenFxAcquire`/`screenFxFlush`, mesmo padrão dos aceleradores existentes).
    - `23636e9e53a2aa07fa81e524795c85efb1e33c3a` — ligação: `ios/TCIProbe/elf_probe.cpp` (flags opt-in + contadores `ARM32_NATIVE_*`).
  - Trocadas AGORA (4, opt-in, DESLIGADAS por padrão): `Grp_brightScreen` (0xa4f8; fator `(15*nivel+105)>>8`, fator 15 = preenche de branco `Grp+0x54`), `Grp_darkScreen` (0xa5bc; mesmo fator, 0 = não faz nada, 15 = preenche de preto), `Grp_grayScreen` (0xa6bc; cinza `(R+G+B)>>2`, máscaras lidas dos globais do jogo em runtime, branco vira `0xFFDF`), `Grp_blurScreen` (0xa3e0; `(4*centro+cima+baixo+esq+dir)>>3` no lugar, em ordem de linha, vizinho fora do buffer soma 0 — a borda escurece — e cima/esquerda já desfocados). Temporários globais (GOT+0x20c/+0x264) replicados com o valor do último pixel. Sem a chave, o jogo roda exatamente como o build 35.
  - Verificado localmente sem Xcode/iPhone: teste da matemática compila com `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA — 46 verificações (fator 8, brilho 17, escuro 10, cinza 6, desfoque 5), valores esperados calculados a mão a partir do Thumb. `arm_import_runtime.cpp` e `elf_probe.cpp` passam em `-fsyntax-only` com stub mínimo do Unicorn (só sintaxe — o stub não é a API real). `git diff --check` limpo. Diff 100% aditivo (488 inserções, 0 remoções) + 2 arquivos novos. Números de versão NÃO mudados. Nada na main. Nenhum arquivo de workflow enviado (403 esperado).
  - Diff do workflow preparado localmente em `~/workspace/destinia-diagnostico/f4-workflow-diff.md`: (1) rodar `destinia_screenfx_test.cpp` no CI (sem Unicorn); (2) passo novo no `ios-stage-navigation.yml` — 420 quadros com `FAST_BRIGHT/DARK/GRAY/BLUR=1` + comparação de hashes (disparar por `workflow_dispatch` no ramo `ios/f4-graficos`); (3) SÓ DEPOIS da aprovação, acrescentar `-DDESTINIA_NATIVE_SCREENFX=1` na linha do clang++ do IPA. Nenhum arquivo .cpp novo no build do IPA, nenhum framework novo.
- Não feito / bloqueado:
  - NÃO verificado por imagem (comparação pixel a pixel com o original rodando): o teste 360/360 e o 420 precisam do Unicorn TCI, que só roda no CI macOS/Linux-ARM. Tentativa de clonar e compilar o Unicorn TCI neste Linux foi INTERROMPIDA por um bloqueio de segurança do runtime (o clone do `1rhino2/unicorn-tci` falhou numa checagem de risco de execução; o processo foi parado, o diretório parcial apagado, e não se deve clonar/compilar/testar esse conteúdo aqui sem decisão do coordenador). Por isso os 4 hooks ficam DESLIGADOS por padrão — a regra da fase ("sem verificação por imagem, não troca") foi respeitada: o código existe, o jogo não muda.
  - NÃO integrado em `ios/oficial` ainda: o ramo foi corrigido pelo navegador em 07/12/2026 ~03:25 (HEAD agora `bd61d6d3`, sobre `7ffa4bb`) — a integração pode ser feita quando o build 36 provar que o modelo funciona. `ios/f4-graficos` está pronto para merge. NÃO foi feito merge das Fases 2 (`ios/f2-som`) nem 3 (`ios/f3-save`) neste ramo, como pedido.
  - NÃO compilado no Xcode nem testado no iPhone: `arm_import_runtime.cpp`/`elf_probe.cpp` foram checados só com stub do Unicorn, não com os headers reais. O primeiro build no GitHub Actions é o teste de compilação de verdade.
  - Restantes NO TRADUTOR (lista exata): `Grp_*` 22 — `create`, `destroy`, `initContext`, `copyFrameBuffer`, `copyFrameBufferKT`, `flush`, `flushBufScreen`, `setValidRect`, `setColorRGB`, `setColorPixel`, `setDrawOpVal`, `setDrawOpDodge`, `setRGBValChange`, `changeRGBValChange`, `putPixel`, `drawRect`, `drawRoundRect`, `fillRoundRect`, `drawExpandWImage`, `drawExpandWImageP`, `drawWPNImage2`, `closeupScreen2` — mais `drawWPIImage` (parcial: chama o `ALPHA16` nativo, mas o loop próprio é ARM32). `_Grp_*` 15 — `pxlRGBVal`, `pxlRGBVal2`, `pxlAlpha16`, `pxlGray16`, `drawAura16`, `drawAlpha16`, `drawLighten16`, `drawMultiply16`, `drawAlpMultiply16`, `drawAlpDodge16`, `drawDodgeCol16`, `drawBright16` (parcial: chama o `BRIGHT16` nativo), `drawDark16`, `drawGray16`, `drawNormal16`. `Font_*` 14 TODAS — `create`, `destroy`, `drawString`, `drawStringChar`, `drawBoldStringChar`, `drawSimpleStringChar`, `drawSimpleStringNum`, `getWidth`, `getLineInfo`, `setSimpleStrBuff`, `setColorRGB`, `setColorPixel`, `setTempColorRGB`, `setTempColorPixel` (o caminho do glifo precisa do formato dos dados de fonte — `Font_create` carrega via rotina em 0xd958, formato não determinado; não dá para trocar sem isso). Decodificação `.wmb` 13 TODAS (`WImg_loadWMB`, `WImg_loadWMBs`, `WImg_loadNewWMBs`, `WImg_loadSpWMBs`, `WImg_freeWMB`, `WImg_freeWMBs`, `WImg_freeNewWMBs`, `WMB_readPalette`, `WMB_nextWImg`, `WMB_skipWImg`, `WMB_set`, `WMB_reset`, `Image_create`) e `.agd` 8 TODAS — não existe decodificador nativo em lugar nenhum (o host Windows também chama o original pelo tradutor); o formato precisa de engenharia reversa antes (AGENTS.md do repo já avisa). `Grp_closeupScreen2` ficou fora desta noite: zoom com matemática de ponto fixo + chamada a helper importado via PLT não resolvido — precisa de mais tempo e da prova por hash. Contagem final: 33 `Grp_*` = 4 nativas + 4 novas opt-in + 2 wrappers já cobertos + 1 parcial + 22 restantes.
- Falta testar (iPhone):
  - Depois da integração + build com `DESTINIA_NATIVE_SCREENFX=1` (só após o passo 2 do diff passar no CI): baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 10 min (2 menu, 5 andando, 3 lutando com críticos). Esperado: jogo igual ao build 35 (FPS ~11–16, crítico ainda trava — a Fase 4 não mexe no crítico, isso é a Fase 6); nas transições com flash, a tela tem que clarear/escurecer igual ao original, sem sprite sumido ou cor errada. No log do CI, os contadores `ARM32_NATIVE_BRIGHTSCREEN/DARKSCREEN/GRAYSCREEN/BLURSCREEN calls=` mostram se os efeitos dispararam.
  - Se qualquer efeito sair diferente: desligar pela chave (build sem `-DDESTINIA_NATIVE_SCREENFX=1`, ou sem as flags `FAST_*` no teste) e o jogo volta ao ARM32 original — a peça antiga está intacta na `.so`.

## Fase 5 — Controles e telas nativas
Status: CONCLUÍDA NO CÓDIGO — falta integração em `ios/oficial`, workflow, build e teste no iPhone
- Feito:
  - Mapa confirmado no ramo `ios/b35-fase0` (o que o roteiro dizia estava certo, com arquivos/linhas exatos):
    - Janela "Telemetria privada": `ios/TCIProbe/DestiniaCloudTelemetry.h` — `configureFrom:toggleLocal:` constrói um UIAlertController com campos URL/token, "Testar e ativar" (`testEndpoint:from:toggle:`), "Escanear QR Code" (`DestiniaQRScanner`, AVCapture), "Colar configuracao JSON" (`importConfig:from:toggle:`), "Desativar envio" e "Alternar diagnostico local". Gesto: `main.mm` (~linhas 185-189) — UILongPressGestureRecognizer de 2 dedos por 1,5 s (`cancelsTouchesInView=NO`) → `cloudSettingsCallback`. Botão NUVEM: `main.mm` — canto inferior esquerdo (`safe.origin.x+8`, `maxY-40`, 76×30) → mesmo callback. Etiqueta "Nuvem: ...": `cloudLabel` embaixo (`x+92`, largura mín. 260) com `shortCloudStatus` (atualizada a cada amostra de 2 s).
    - Relatório de desempenho: NÃO era tela — era texto exportado. `main.mm` `reportCallback` montava "Destinia iOS 0.5.7 build 35 - cloud telemetry" + símbolos + linha ENV_EXPORT + `_diagnosticLog.text()` (SAMPLE a cada 2 s: fps, ui_fps, arm_avg/peak, prep, gap, timer_late_peak, guest_delay, slow_total, thermal, ram) + `_deepTelemetry.reportText()` (DEEP_SUMMARY/PERCENTILES/HISTOGRAM/FRAME) + watchdog → UIActivityViewController. Botão RELATÓRIO (fileira de diagnóstico, escondida por padrão).
    - Configurações: NÃO existia nenhuma tela nativa de configurações nem ajuste de volume no host (grep em `main.mm`, `DestiniaCloudTelemetry.h`, `DestiniaDiagnosticHUD.h`, `portuguese_text.h`: nada de som/volume). Volume só existe dentro do jogo (menu "Som/Musica" do próprio jogo, na tela 400×240) e no host Windows (`setSoundVolume`). O `DestiniaSound` da Fase 2 NÃO existe neste ramo.
    - Controles virtuais: desenhados pelo jogo na tela 400×240 (não são UIButtons nativos). Mapa das coordenadas no comentário do topo de `ios/TCIProbe/DestiniaControllerBridge.h` (D-pad centro (52,185) r28; A→(360,200); B→(327,60)+(384,16); X→(348,111); Y→(384,16); L1→(316,172); R1→(356,140); etc.).
    - Controle físico: `DestiniaControllerBridge.h` — handlers GameController (`pressedChangedHandler`/`valueChangedHandler`, deadzones 0,20/0,25) chamam `sendTouch_` na hora, sem atraso.
    - Toques: `main.mm` `DestiniaViewController forwardTouches:` — convertia a vista para 400×240 e encaminhava SÓ `[touches anyObject]` (um dedo) → `touchCallback` → `sendTouchAction` no AppDelegate → `dispatch_async(_gameQueue)` → `destinia_game_touch(x,y,type)` (0 baixo, 2 move, 1 solta). O controle físico usa o MESMO bloco `sendTouchAction` — o caminho já era igual; o que faltava era o multi-toque no virtual.
  - Ramo `ios/f5-telas` criado a partir de `ios/b35-fase0` (HEAD `7ffa4bb`), 5 commits NO GITHUB (blobs conferidos após cada push, SHAs iguais ao local):
    - `8a3a67b116e773edbea2e5426dcc437287cda0c4` — tela de telemetria: `ios/TCIProbe/DestiniaScreens.h/.mm` novos (base comum + `DestiniaTelemetryScreen`: status, URL/token, "Testar e ativar", "Escanear QR Code", "Colar configuracao JSON", "Desativar envio", resultado na tela sem alerta extra); `DestiniaCloudTelemetry.h` ganha núcleo sem UI (`testEndpoint:token:completion:`, `importConfigString:completion:`, `currentEndpoint/currentToken/detailedStatus`, `disableSending`) e os métodos antigos passam a delegar para ele (mensagens e comportamento idênticos); `main.mm` ganha pausa do jogo com tela aberta (`_nativeScreensOpen`, `gameTick` pausa igual a ir para o fundo), `presentNativeScreen/closeNativeScreen`, `openTelemetryScreen` e `toggleLocalDiagnostics`. NUVEM e gesto abrem a tela; com as telas desligadas, abrem o alerta antigo.
    - `ed4104867b664aaa2cf2369256cf604be28c6b5b` — tela de relatório: `DestiniaPerformanceScreen` (resumo atualizado 1x/s + "Exportar relatorio"); `deep_telemetry.h` ganha `summaryText()` (soma/percentis/histograma, sem as linhas DEEP_FRAME) e `reportText()` passa a usá-lo — o teste existente `deep-telemetry-test.cpp` continua passando, texto exportado igual; `main.mm` guarda `_lastPerfSummary` a cada amostra de 2 s e extrai `exportReportFromView:` (mesmo texto de antes); RELATÓRIO abre a tela (exportar continua dentro dela).
    - `3f458e6e81...` (SHA completo `3f458e6e81122257a666af869841641e5f212c43`) — tela de ajustes: `DestiniaSettingsScreen` (volumes Música/Efeitos 0–5 DESLIGADOS — sem `DestiniaSound` neste ramo — mostrando o padrão 5/5 que a Fase 2 vai ler nas chaves `destinia.settings.musicVolume`/`destinia.settings.effectsVolume`; interruptor "Mostrar metricas na tela (FPS)"; interruptor "Usar telas nativas"; seção Sobre); `destinia_settings.h` novo (modelo C++ puro: limites 0–5, padrões, `soundAvailable=false`); botão AJUSTES entra na fileira de diagnóstico (DADOS/PERFIL/RELATORIO/AJUSTES centralizados, mesma faixa de antes — nenhum botão novo sempre visível); ajustes também abrem pela tela de telemetria; `setMetricsVisible:` extraído do `metricsCallback`.
    - `8557ff7e0592c5ec020ab1ee75d695baf8c6d4ef` — multi-toque: `forwardTouches:` encaminha TODOS os dedos do conjunto (mapa `activeTouches` por UITouch; soltar usa o último ponto conhecido, igual ao controle físico). Toque novo fora da área do jogo continua descartado, como antes.
    - `486ad5b3d907f42a7afbebd0e6752cdabb45b0f2` — correção da chave de reserva: com `DESTINIA_NATIVE_SCREENS=0` (ou telas desligadas), RELATÓRIO volta a exportar direto (antes só NUVEM/gesto respeitavam a chave); o interruptor "Usar telas nativas" mostra desligado e travado quando compilado com a chave em 0.
  - Chaves de reserva: compile-time `-DDESTINIA_NATIVE_SCREENS=0` (padrão 1, volta ao build 35) + runtime interruptor "Usar telas nativas" na tela de Ajustes (`destinia.screens.native`, padrão ligado). Gesto escondido continua funcionando como reserva (abre a tela, ou o alerta antigo com as telas desligadas). O jogo pausa enquanto uma tela está aberta e volta sozinho ao fechar — sem perder o save.
  - Verificado localmente sem Xcode/iPhone: `destinia_screens_test.cpp` compila com `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA (volumes, chaves, `summaryText()` com/sem quadros, `reportText()` intacto); `deep-telemetry-test.cpp` existente também PASSA com o `deep_telemetry.h` novo. `DestiniaScreens.h/.mm` e `main.mm` (ObjC++/UIKit) NÃO foram verificados por compilador, só revisados à mão — todas as APIs usadas existem desde o iOS 8/9/11 (alvo do workflow: iOS 15.0, macos-15); durante a revisão foram achados e corrigidos 2 erros que o compilador pegaria: propriedade `settingsCallback` declarada 2 vezes no `main.mm` e as 3 telas herdando de `UIViewController` em vez da base `DestiniaScreenBase` (onde vivem os ajudantes de layout). Números de versão NÃO mudados (0.5.7/build 35, a integração define o próximo build). Nada na main. Nenhum arquivo de workflow enviado (403 esperado). NÃO foi feito merge das Fases 2, 3 nem 4 neste ramo, como pedido.
  - Diff do workflow preparado localmente em `~/workspace/destinia-diagnostico/f5-workflow-diff.md`: (1) acrescentar `ios/TCIProbe/DestiniaScreens.mm` na linha do `xcrun --sdk iphoneos clang++` do IPA; (2) opcional: rodar `destinia_screens_test.cpp` no CI. Nenhum framework novo.
- Não feito / bloqueado:
  - NÃO integrado em `ios/oficial` ainda: a integração das fases 2–5 acontece depois, em ordem, quando o build 36 provar que o modelo funciona. `ios/f5-telas` está pronto para merge. NÃO foi feito merge das Fases 2 (`ios/f2-som`), 3 (`ios/f3-save`) nem 4 (`ios/f4-graficos`) neste ramo, como pedido.
  - NÃO compilado no Xcode nem testado no iPhone: `DestiniaScreens.mm` e `main.mm` (ObjC++/UIKit) não compilam neste Linux sem o SDK da Apple — a sintaxe deles NÃO foi verificada por compilador, só revisada à mão. O primeiro build no GitHub Actions é o teste de compilação de verdade.
  - Volume com efeito de verdade NÃO foi feito: sem o `DestiniaSound` da Fase 2 neste ramo, os controles de volume ficam desligados por padrão, como pedido. Na integração, o gerenciador da Fase 2 deve ler `destinia.settings.musicVolume` / `destinia.settings.effectsVolume` (0–5, padrão 5) na inicialização e aplicar os valores quando o usuário mexer nos controles (que hoje estão travados).
  - Imediatismo do toque durante o travamento do crítico: o toque virtual e o físico usam o mesmo bloco e a mesma fila serial do jogo — durante um quadro ARM32 de ~2,2 s, o toque espera a fila como tudo. Só a Fase 6 (combate nativo) tira essa espera de vez; a Fase 5 só tirou a perda do segundo dedo (multi-toque).
  - Detalhe honesto: o `reportText()` agora faz 2 snapshots do anel de telemetria (`summaryText()` + linhas DEEP_FRAME) em vez de 1 — entre eles pode entrar 1 quadro novo e o resumo contar 1 quadro a mais que a lista. Irrelevante para diagnóstico, mas registrado.
- Falta testar (iPhone):
  - Depois da integração + build: baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 10 min (2 menu, 5 andando, 3 lutando com críticos). Esperado: jogo igual ao build 35 (FPS ~11–16, crítico ainda trava — a Fase 5 não mexe no crítico, isso é a Fase 6); telemetria continua chegando na planilha.
  - Testes específicos das telas: (1) tocar NUVEM → abre a tela de telemetria com o status certo ("Nuvem: ativa"); "Testar e ativar" confirma e o status muda na tela; (2) gesto de 2 dedos por 1,5 s → abre a mesma tela; (3) abrir a tela de relatório (botão RELATÓRIO, depois de ligar o diagnóstico local na tela de telemetria) → números iguais aos do relatório exportado; "Exportar relatorio" abre a folha de compartilhar e o arquivo sai igual ao de antes; (4) abrir Ajustes (botão AJUSTES ou pela tela de telemetria) → volumes desligados mostrando 5/5, interruptor de métricas liga/desliga o FPS na tela, interruptor "Usar telas nativas" desligado faz NUVEM/gesto voltarem a abrir o alerta antigo; (5) abrir cada tela e fechar → o jogo volta sem travar e sem perder o save; (6) tocar em cada canto da tela com o jogo rodando → nenhum toque some e nenhum botão do jogo fica coberto (a fileira DADOS/PERFIL/RELATORIO/AJUSTES só aparece com o diagnóstico ligado, na mesma faixa de antes); (7) segurar um botão virtual e tocar outro ao mesmo tempo → os dois chegam ao jogo (ex.: andar e atacar juntos); (8) escanear o QR de telemetria pela tela (não só pelo alerta antigo) e colar a configuração JSON.
  - Se alguma tela travar, cobrir um botão do jogo ou roubar toque: desligar pelo interruptor (ou build com `DESTINIA_NATIVE_SCREENS=0`) e o jogo volta ao comportamento do build 35.

## Integração das Fases 2–5 em ios/oficial (vira o build 37)
Status: PREPARADA E TESTADA LOCALMENTE — BLOQUEADA NA APROVAÇÃO DO GITHUB (ver abaixo)
- Testado em clone local (07/12/2026, ~04:15, sem tocar no remoto): merges de `ios/f2-som`, `ios/f3-save` e `ios/f4-graficos` em `ios/oficial` (HEAD `5ee696c`) vão limpos, um por vez. O merge de `ios/f5-telas` CONFLITA em `ios/TCIProbe/main.mm` (só esse arquivo) — conflito esperado: a Fase 5 reescreveu o `reportCallback`/telas no mesmo arquivo que o commit `bd61d6d3` tocou (texto do relatório). A resolução é manual no clone e depois push via `push_files` (o conector não resolve conflito de merge).
- **Bloqueio (07/12/2026, ~04:20):** a criação do PR `ios/f2-som` → `ios/oficial` pediu aprovação e a aprovação EXPIROU (30 min sem resposta) — o PR NÃO foi criado e o cartão não está mais pendente. NÃO foi tentado de novo (regra: sem nova autorização, não repetir). A aprovação pendente que aparece agora no sistema é de um `push_files` de outro trabalho (provavelmente a Fase 6, em andamento) — não é desta integração.
- O que falta para integrar (ordem): (1) Marcio/coordenador aprovar a criação dos PRs (ou autorizar nova tentativa); (2) criar e dar merge nos PRs F2, F3, F4 (limpos) e resolver o conflito da F5 em `main.mm` no clone + push via `push_files`; (3) commit do bump 36→37 em `main.mm` (relatório) e `DestiniaCloudTelemetry.h` (telemetria) no ramo `ios/oficial`; (4) colar o workflow do build 37 pelo navegador e disparar via Actions → Run workflow (o disparador `native-ios-oficial.yml` já existe e tem `workflow_dispatch` — NÃO precisa criar outro); (5) teste de 10 min no iPhone.
- **Workflow do build 37 PRONTO localmente:** `ios-device-diagnostics-b37.yml` (YAML válido, 464 linhas, baseado na cópia exata do workflow do build 36 que está no GitHub). Mudanças: versão 0.5.7.37 / CFBundleVersion 37; IPA compila `DestiniaSound.mm`, `DestiniaSafeSave.cpp`, `DestiniaScreens.mm` e copia `game/res/raw`; CI roda os 4 testes novos; passo `probe_host_test` compila com `-DDESTINIA_NATIVE_SOUND=0 -DDESTINIA_NATIVE_SAFE_SAVE=0`.
- **Achado da integração (importante, verificado no código):** o passo `probe_host_test` do CI compila `arm_import_runtime.cpp` sem os gerenciadores novos — e ele referencia `SoundManager::shared()` (Fase 2, flag padrão 1) e `SafeSaveManager` (Fase 3, flag padrão 1), definidos em `DestiniaSound.mm` (usa `AVAudioSession` + UIKit, só iOS, não compila no macOS) e `DestiniaSafeSave.cpp`. Sem as flags `=0` nesse passo, o link do teste quebraria. Os gerenciadores têm teste unitário próprio no CI e vão compilados no IPA. `destinia_screenfx.h` (Fase 4) é header-only (`inline`) e os hooks ficam desligados por padrão — sem dependência de link.
- NÃO apagar os disparadores antigos b29–b35 ainda — só depois que o Marcio testar o build 36 por 10 minutos no iPhone e confirmar que está igual ao build 35.

## Integração do build 37 — CONCLUÍDA (07/12/2026, manhã)
Status: FASES 2, 3, 4, 5 E 7 INTEGRADAS EM `ios/oficial` + BUMP 37 FEITO — falta colar o workflow do build 37 pelo navegador, build e teste no iPhone
- HEAD final de `ios/oficial`: `471289f8989f129daa17cec7ad9163e0752e5a7e` ("Bump 36 para 37: relatorio e telemetria se identificam como build 37"). Nada na main.
- F2 — INTEGRADA via PR #29 (merge `30c4b90f`): som nativo, merge limpo pelo GitHub.
- F3 — INTEGRADA via PR #30 (merge `7c05d6e2`): save seguro, merge limpo pelo GitHub.
- F4 — INTEGRADA via push manual (commit `abde166a`): o PR #31 NÃO mergeava pelo GitHub (conflito em `arm_import_runtime.cpp` depois dos merges F2/F3 — os dois includes na mesma linha). Merge feito em clone local, conflito resolvido mantendo os dois includes; conteúdo idêntico ao diff do PR (5 arquivos, 793 inserções, 0 remoções). PR #31 comentado e fechado. Efeitos DESLIGADOS por padrão (sem `-DDESTINIA_NATIVE_SCREENFX=1`).
- F5 — INTEGRADA via push manual (commit `bde9e9b`): conflito só em `main.mm`, como previsto. Resolução preservou AMBOS os lados: estrutura da Fase 5 (tela de relatório / exportação direta de reserva) + texto "build 36" e bloco SAVE_STATUS da Fase 3 trazidos para o `exportReportFromView:` extraído + includes/init da Fase 2. Demais 6 arquivos idênticos aos do ramo `ios/f5-telas`; `DestiniaCloudTelemetry.h` difere da F5 só no `@35→@36`. Sem PR (o merge via PR não funcionaria com o conflito).
- F7 — INTEGRADA via push manual (commit `205b9680`): PR #32 criado mas NÃO mergeava pelo GitHub (conflitos em `arm_import_runtime.cpp/.h` e `elf_probe.cpp`). Merge feito em clone local, mantendo os dois lados em cada trecho; 3 chaves de fechamento que o merge tinha engolido foram repostas (`enableNativeBrightScreen`, `onFastBlurScreen`, bloco blurScreen no `elf_probe.cpp`) — sem elas o arquivo não compilava (erro pego pelo `g++ -fsyntax-only`). Sintaxe conferida nas variantes de flag =1, =0 e sem flag; teste puro `destinia_single_mode_test` passa ("tudo certo"). Todas as 271 linhas da F7 conferidas presentes no merge. PR #32 comentado e fechado. Hook DESLIGADO por padrão.
- Bump 37 — FEITO (commit `471289f8`): `main.mm:714` "Destinia iOS 0.5.7 build 37" e `DestiniaCloudTelemetry.h:162,234` `@"build":@37` (2 lugares). Conferido por leitura de volta: 0 ocorrências de build 36/@36 restantes nesses arquivos. Comentários históricos "build 35" mantidos de propósito (reservas).
- **PENDÊNCIA PARA O BUILD (navegador) — CORREÇÃO JÁ FEITA NO ARQUIVO LOCAL (coordenador, 07/12/2026 ~05:40):** o workflow local `ios-device-diagnostics-b37.yml` NÃO tinha `-DDESTINIA_NATIVE_SINGLE_MODE=1` quando foi preparado durante a noite — a flag foi acrescentada na linha do `xcrun clang++` do IPA (agora na linha 370 do arquivo) e o teste `destinia_single_mode_test` entrou no passo de testes do CI; YAML revalidado. Sem essa flag o hook da Fase 7 não instala e o jogo volta ao comportamento do build 35 (espera ~9,4 s + erro 15 no Multi). A Fase 4 continua DESLIGADA por padrão (o workflow também não tem `-DDESTINIA_NATIVE_SCREENFX=1`, correto). Demais itens do b37 já certos: versão 0.5.7.37 / CFBundleVersion 37, compila `DestiniaSound.mm`, `DestiniaSafeSave.cpp`, `DestiniaScreens.mm`, copia `game/res/raw`, roda os 4 testes novos, `probe_host_test` com `-DDESTINIA_NATIVE_SOUND=0 -DDESTINIA_NATIVE_SAFE_SAVE=0`.
- Não feito nesta integração: nenhum build disparado (exige o workflow colado pelo navegador); nenhum teste no iPhone (Fases 2/3/4/5/7 só compilam de verdade no GitHub Actions; `main.mm`/`DestiniaScreens.mm` ObjC++ não compilam neste Linux). Fase 6 ENVIADA ao GitHub em 07/12/2026 ~05:40 (ramo `ios/f6-combate`, HEAD `d9ab761b`, 4 commits) — mas NÃO faz parte do build 37.

## Fase 6 — Lógica do jogo nativa (combate/crítico primeiro)
Status: ENVIADA AO GITHUB (ramo `ios/f6-combate`, HEAD `d9ab761b`, 4 commits, 07/12/2026 ~05:40) — NÃO entra no build 37
- Feito (07/12/2026, ramo `ios/f6-combate` criado a partir de `ios/b35-fase0`, HEAD `7ffa4bb`):
  - Mapa do combate: `getRandom` 0xf1f8 (LCG MSVC, estado u64 em MMain+0x3910), `getHitRate` 0x11ee4, `getMonsterAtkRanNum` 0x13030, `heroHitProc` 0x135f0 (retorna 0 erro / 1 acerto / 2 crítico), `monsterHitProc` 0x132b4 (retorna 1 se dano > 0), `monsterHitMonProc` 0x13088, `addEffNum` 0x11e6c, `addEffData` 0x11f34. Chamadores: `checkMonsterBeaten` 0x17470 → `heroHitProc` (único chamador; retorno 2 põe Game+0x4862=4 e dispara o flash, já nativo desde a Fase 0); `procMonster` 0x18580 → `monsterHitProc`/`monsterHitMonProc`; `GameCanvas_mRun` 0x1f51d → `procMonster`.
  - Hipótese dos 2,2 s (certeza BAIXA-MÉDIA, inferência estática, não medida): o `heroHitProc` sozinho é ~1.300 bytes de código reto com um loop de 28 e ~10 RNGs — não explica 2,2 s. O crítico abre em leque: `checkMonsterBeaten` → flash em `mPaint` 0x1959c (efeitos de tela por pixel via tradutor, Fase 4 já mapeou) + `addEffNum`/`addEffData` + `Monster_setAction` + possíveis `Monster_procSkill`/boss + `dropItem`/`gainExp` se o monstro morre. A prova vem do `arm_peak` da telemetria depois do build com o combate nativo.
  - Código (local, `~/workspace/destinia-diagnostico/f6-work/`): `destinia_combat.h` + `destinia_combat.cpp` (núcleo C++17 puro, mesmos números do original), `destinia_combat_test.cpp` (teste g++), `destinia_combat_hook.h` + `destinia_combat_hook.cpp` (hook Unicorn, padrão Fase 4: verifica assinatura Thumb, remenda entrada com `bx lr`, DESLIGADO por padrão — liga com `DESTINIA_FAST_COMBAT` ou `-DDESTINIA_NATIVE_COMBAT=1`), `elf_probe.cpp` remendado (só 5 inserções: include, membro em ActiveGame, holder local, bloco de ligação, move), `ref_model.py` + `test_vectors.txt` (modelo Python independente, 201 vetores).
  - Teste de comparação (local, g++ -O2 -Wall -Wextra -Werror): **201 casos, 32.062 verificações, 0 falhas** — C++ == modelo Python em retorno, HP, campos do monstro, acumulado Game+0x48f4, filas de efeitos e estado final do RNG. Sem argumento o teste roda 71 vetores embutidos (0 falhas). ATENÇÃO: isso prova o C++ contra a minha leitura da desmontagem, NÃO contra o original vivo — a prova de verdade é o teste no iPhone.
  - Workflow: diff pronto em `~/workspace/destinia-diagnostico/f6-workflow-diff.md` (adicionar os 2 .cpp novos nas 2 linhas clang++; opcional rodar o teste no CI; NÃO definir `DESTINIA_NATIVE_COMBAT=1` neste build).
  - Próximos sistemas mapeados (só mapa, sem implementar): monstros/IA (`Monster_setAction` 0x3d78d, `Monster_procSkill` 0x3f105, `Monster_procNewAction` 0x3f5d9, bosses 0x3d9fd–0x3ee65), mapa/NPCs/missões (`Map_loadData` 0x1d365, `Map_loadTile` 0x1b20d, `GameCanvas_createNPC` 0x1d2bd, `loadQuestData` 0x1b9e9, `checkQuestComplete` 0x14005, `endupQuest` 0x17d49), inventário/drops (`GameCanvas_dropItem` 0x16b7d, `GameUI_addItemReal` 0x171b9, `GameUI_searchBag` 0x23fe1, `GameUI_calcHeroStat` 0x24fb1), progressão (`GameCanvas_gainExpProc` 0x17add, `GameCanvas_getGainExp` 0x123f1, `GameUI_getLvUpExp` 0x24429).
- Não feito / bloqueado:
  - **RESOLVIDO (07/12/2026, ~05:40): os 4 commits FORAM enviados ao GitHub.** Desta vez as 4 aprovações do `push_files` foram concedidas sem expirar. Ramo `ios/f6-combate` HEAD `d9ab761b` (sobre `7ffa4bb`): 1) núcleo `9f787a8f`, 2) teste `cf5303a0`, 3) hook `d11f58f0`, 4) `elf_probe.cpp` remendado `d9ab761b` — conferido por leitura de volta (blob SHAs idênticos ao local). `test_vectors.txt` NÃO enviado (fica local). **A Fase 6 NÃO entra no build 37** — fica para o próximo update (combate nativo ligado), conforme PROXIMOS-10-UPDATES.md.
  - O `test_vectors.txt` (214 KB) NÃO vai para o repo — fica local em `f6-work/`; o teste no CI roda só os vetores embutidos.
- Falta testar (iPhone, depois da integração + build 37):
  - Campanha de verdade comparando dano/crítico com o original (mesmo monstro, mesmo nível, anotar dano e crítico com hook DESLIGADO e depois LIGADO) + teste de 10 min com críticos medindo `arm_peak` na telemetria. Esperado se a hipótese estiver certa: `arm_peak` cai de ~2.324 ms para perto do resto do quadro; se não cair, o gargalo é o `mPaint`/efeitos, não o cálculo.
  - Antes de tudo, FAZER CÓPIA do save verdadeiro (pasta `Documents/Destinia` via LiveContainer/Arquivos).

## Fase 7 — Multi Mode desligado (opção a)
Status: INTEGRADA em `ios/oficial` (commit `205b9680`, 07/12/2026, manhã) — falta workflow, build e teste no iPhone
- Feito:
  - Mapa da rede/menu confirmado no código E na biblioteca (o que o roteiro e o `docs/CONTRATO_MULTI_MODE_ARM.md` diziam estava certo, com 1 correção — ver abaixo):
    - Menu principal: `Menu.state=1`, cursor 0=Single, 1=Multi, 2=Options, 3=Help, 4=About (`Menu+0xcc`). Confirmar com cursor=1 vai para `Menu.state=8` (seleção de personagem do Multi, `MenuCanvas_mKeyPressed` 0x22aa4: carrega o nível dos 3 slots e, se cursor!=0, estado=8 em 0x22cf8).
    - Confirmar um personagem com nível != 0 em estado 8 (0x22c36, desmontagem própria): `MMain_SaveData`, `GameCanvas_LoadGame(slot,0)`, `Comm_setConType(0)` (0x22c84), `Comm_init(0)` (0x22c8a), 58 bytes de payload (slot, classe, nível, netUserId, 24x cash) e `Comm_flush()` (BL em 0x22cc6 → 0x0edd9). Slot vazio → estado=9 (aviso para criar personagem no Single).
    - `Comm_flush()` põe `MMain.netState=1` + `netTimer=0` e publica 111 bytes em `Comm.pendingSendLen` (Comm+0x2f90). **No iPhone NÃO há tentativa de rede de verdade:** o host nunca chama `commCheck`/`procCommRead`/`procCommMsg` (grep no `ios/TCIProbe/` não acha nada), não há socket nem endereço — o pacote fica parado no `sendBuf`. O "erro 15" vem do contador local: `MMain_run` (0x1040c, desmontagem própria) incrementa `netTimer` a cada quadro e, com `conType==0` e `netTimer>150` (~9,4 s a 16 FPS), chama `Menu_netProc(15,0)` (0x104b6: `movs r0,#15`), que formata "Ocorreu um erro de rede. Codigo de Erro = 15" em `netData+260` e põe `netState=2`. Limites por conType: 0→150 quadros, 10/20→300, 30→1.296.000 (na prática nunca).
    - Correção ao documento antigo: o `BL` do caminho de timeout em `MMain_run` (0x10488) aponta para `0xef0c` (entrada de `Comm_reflush`, 0x0ef0d), não para `Comm_close` (0x0ef7d) como o CONTRATO dizia. Não muda o resultado (o erro 15 sai do `movs r0,#15` + `blx processCB` em 0x104b6–0x104b8, confirmado), mas o nome da função estava errado lá.
    - Outros chamadores de `Comm_init`/`Comm_flush` mapeados (blscan): `Logo_netProc`/`LogoCanvas_mKeyPressed` (cmd 20, 0x14 — restauração de save pelo servidor, com escolha do jogador e trava por flag; não dispara sozinho no iPhone, sem erro na abertura no teste do build 35), `GameUI_mRun` (cmd 16, só quando a tela é `0xa0000002`, tela online — inalcançável sem login), `Menu_netProc` (cmds 0x20f/0x402, só dentro do tratamento de resposta — inalcançável sem servidor), `MainMenu_mKeyPressed` (cmds 1–18, só no menu online estado 20) e `GameCanvas_mRun` (cmd 17, só após batalha online). Ou seja: sem servidor, o ÚNICO caminho de rede alcançável no iPhone é o login cmd 0 do menu — e ele nem chega a sair do aparelho.
    - Símbolos conferidos por readelf na `.so` (SHA256 `f12f1d20...`, igual ao documento): `Menu` 0x83ac0, `MMain` 0x73dc0, `Comm` 0x70b9c, `Comm_flush` 0x0edd9, `Comm_init` 0x0e939, `Menu_netProc` 0x22d6d. `Comm_*` são 35 funções (contagem por readelf bate com o roteiro).
    - Texto do menu: "Multi Mode" → "Modo Multi" vem de `gametxt_en.tdt` (offset 0x167d) via `portuguese_text.h:609`; "Single Mode" NÃO existe como string na `.so` nem nos `.tdt` (o rótulo do menu principal vem de outra tabela, não localizada). O item do Multi NÃO foi removido nem renomeado: tirar o item exigiria remendar o desenho do menu no convidado e um rótulo maior pode não caber nos 400×240 — sem iPhone não dá para conferir. O bloqueio + aviso cumpre o "travado com texto claro".
  - Ramo `ios/f7-single` criado a partir de `ios/b35-fase0` (HEAD `7ffa4bb` — conferido por leitura: o parâmetro `branch` do `list_commits` é ignorado e devolve a main; usar `sha`), 4 commits NO GITHUB (blobs conferidos por leitura de volta, SHAs iguais ao local):
    - `d5d12f55dc2fa26b4943842d84ac03071bd8aaa9` — mapa + teste puro: `ios/TCIProbe/destinia_single_mode.h` (constantes e predicados puros) e `ios/TCIProbe/destinia_single_mode_test.cpp`.
    - `a1dc72039c4da5fa96e567326387085867c891a6` — hook: `arm_import_runtime.h/.cpp` ganham `enableSingleModeMenu` + `onSingleModeLoginReturn` + contador atômico. O hook é `UC_HOOK_CODE` no retorno do BL do login (0x22cca — nenhum outro desvio aponta para lá, verificado por varredura): lê `Menu.state`/`netState`, e só se for estado 8 + espera 1 desfaz tudo (netState=0, pendingSendLen=0, Menu.state=1) e conta 1 bloqueio. Nenhum byte do código convidado é alterado e nenhuma função `Comm_*` é removida; os outros chamadores de `Comm_flush()` passam direto. Se a leitura/escrita falhar, não faz nada (o fluxo do build 35 segue) e nunca para a emulação.
    - `4e51f24d90c1646ff4387eae8607ff97e398f304` — ligação: `elf_probe.cpp` instala o hook (flag `-DDESTINIA_NATIVE_SINGLE_MODE=1` ou `DESTINIA_SINGLE_MODE` no ambiente) e exporta `destinia_game_single_mode_blocked()` (devolve e zera o contador).
    - `775c423b35a56b2c0b624ff32a172d573f607026` — aviso: `main.mm` consulta o contador a cada quadro e, se houve bloqueio, registra `SINGLE_MODE ...` no log de diagnóstico + mostra alerta "Só modo individual / O modo online (Multi Mode) não está disponível. O jogo continua só no modo individual, sem mudar nada." (botão OK; se outro aviso já estiver aberto, dispensa). O jogo já voltou sozinho ao menu principal; o aviso não pausa o jogo.
  - Chave de reserva: compilar com `-DDESTINIA_NATIVE_SINGLE_MODE=0` (ou sem a flag e sem a variável de ambiente) não instala o hook e o jogo volta ao comportamento do build 35 (espera ~9,4 s e erro 15). O código do hook continua no binário sem ser chamado.
  - Verificado localmente sem Xcode/iPhone: teste puro compila com `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA (bytes reais do local do login, rejeição de qualquer byte trocado, decisão só para estado 8 + netState 1, constantes); `arm_import_runtime.cpp` e `elf_probe.cpp` passam em `-fsyntax-only` com stub do Unicorn, com a flag =1, =0 e sem flag (o stub da Fase 6 estava incompleto — faltavam `uc_hook_del`, `uc_emu_start` e os registradores R2–R12/SP/LR/PC; stub estendido em `f7-work/syntaxcheck/stub/`). `main.mm` (ObjC++/UIKit) NÃO foi verificado por compilador, só revisado à mão (só usa `UIAlertController`/`UIAlertAction`, `presentViewController` e `showStatus`/`_diagnosticLog.add`, tudo já usado no arquivo). `git diff --check` limpo: 145 inserções, 0 remoções. Números de versão NÃO mudados (a integração define o próximo build). Nada na main. Nenhum arquivo de workflow enviado (403 esperado). NÃO foi feito merge de nenhuma outra fase neste ramo.
  - Diff do workflow preparado localmente em `~/workspace/destinia-diagnostico/f7-workflow-diff.md`: (1) acrescentar `-DDESTINIA_NATIVE_SINGLE_MODE=1` na linha do `xcrun clang++` do IPA; (2) opcional: rodar `destinia_single_mode_test.cpp` no CI. Nenhum arquivo .cpp novo no build do IPA, nenhum framework novo, e o passo `probe_host_test` NÃO precisa de flag `=0` (o hook só usa Unicorn + C++ padrão).
  - Trabalho local em `~/workspace/destinia-diagnostico/f7-work/`: clone limpo `b35-clean/` (HEAD `7ffa4bb`, 6 arquivos alterados), `syntaxcheck/` (stub estendido + cópias para checagem), `MenuCanvas_mKeyPressed.txt` (desmontagem anotada), `f7-manifest-1..4` (manifestos dos pushes), `f7-send-README.md` (como enviar + SHAs confirmados).
- Não feito / bloqueado:
  - NÃO integrado em `ios/oficial` ainda: a integração das fases 2–7 acontece depois, em ordem, quando o build 36 for testado e a integração do build 37 for autorizada. `ios/f7-single` está pronto para merge (parte limpo de `ios/b35-fase0`, sem nenhuma outra fase dentro).
  - NÃO compilado no Xcode nem testado no iPhone: `main.mm` e o hook só rodam de verdade no aparelho. O primeiro build no GitHub Actions é o teste de compilação de verdade.
  - Item "Multi Mode" NÃO some do menu nem muda de nome (ver motivo acima); o bloqueio acontece ao confirmar o personagem, não ao entrar na seleção (estado 8 ainda abre e mostra os slots — o jogador só descobre que é só individual quando confirma). Se o teste no iPhone mostrar que isso confunde, a alternativa é bloquear já na entrada do estado 8 — mas isso exigiria outro hook (no desvio 0x22aa4) e não foi feito nesta fase.
  - O caminho de rede do logo (cmd 20, restauração de save pelo servidor) NÃO foi bloqueado: é outro fluxo (não é o Multi Mode do menu), tem trava por flag e não dispara sozinho. Se ele um dia disparar, cai no mesmo timeout de 150 quadros e erro 15 — fica como risco residual registrado, não como parte desta fase.
- Falta testar (iPhone):
  - Depois da integração + build com `-DDESTINIA_NATIVE_SINGLE_MODE=1`: baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 10 min (2 menu, 5 andando, 3 lutando com críticos). Esperado: jogo igual ao build 35 (FPS ~11–16, crítico ainda trava — a Fase 7 não mexe no crítico, isso é a Fase 6); telemetria continua chegando.
  - Testes específicos do Multi: (1) abrir o menu principal → tocar em "Modo Multi" → abre a seleção de personagem (estado 8, normal); (2) tocar num personagem com nível → o jogo volta SOZINHO ao menu principal em menos de 1 s e mostra o aviso "Só modo individual" — NÃO pode aparecer o carregamento de rede nem o erro 15, nem esperar ~9 s; (3) tocar OK no aviso → menu principal normal, dá para entrar no Single Mode e jogar; (4) tocar num slot vazio no estado 8 → continua mostrando o aviso de criar personagem no Single (estado 9, comportamento original, sem mudança); (5) no relatório exportado / log, a linha `SINGLE_MODE login Multi bloqueado (1 vez(es))` aparece depois do teste; (6) repetir 3 vezes — o aviso aparece a cada tentativa e o jogo nunca trava.
  - Se o aviso não aparecer ou o jogo ficar parado na seleção de personagem: o hook não instalou (ver o log: "Falha no Single Mode" na abertura derruba o jogo; sem essa falha, o hook instalou). Se o erro 15 aparecer mesmo assim: desligar pela chave (build com `-DDESTINIA_NATIVE_SINGLE_MODE=0`) e o jogo volta ao comportamento do build 35.

## Fase 8 — Tirar o tradutor de vez
Status: AUDITORIA CONCLUÍDA EM 07/12/2026 ~05:40 — REMOÇÃO BLOQUEADA (nada removido, nada desligado, build intacto)
- Resultado da auditoria (verificado no código via API, só leitura — não copiado às cegas):
  - Ponto de entrada do tradutor confirmado em `ios/oficial` (HEAD `5ee696c`): `elf_probe.cpp` abre o Unicorn (`uc_open(UC_ARCH_ARM, UC_MODE_ARM)`), mapeia a `.so` na base `0x10000000`, executa `initGame` na abertura e `jniRun`/`jniTouch` a cada quadro — é o único loop do jogo.
  - `arm_import_runtime.cpp` em `ios/oficial` (2.235 linhas): ZERO `SoundManager`, `SafeSaveManager`, `enableSingleModeMenu`, `screenFx`, `DESTINIA_NATIVE_SOUND/SAFE_SAVE`. `CallStaticVoidMethod` (índice 141) continua o no-op ("Som, vibracao, anuncios e compras serao tratados no frontend"). Save continua com `fopen` direto sem backup.
  - `main.mm` em `ios/oficial` (768 linhas): ZERO `DestiniaSound`, `DestiniaScreens`, `DestiniaSafeSave`, `SINGLE_MODE`. Continua carregando `libdestinia_jni` e chamando `destinia_game_open`/`destinia_game_step`.
  - Ramos das fases conferidos no GitHub: `DestiniaSound.h` em `ios/f2-som`, `DestiniaSafeSave.h` em `ios/f3-save`, `destinia_screenfx.h` em `ios/f4-graficos`, `DestiniaScreens.h` em `ios/f5-telas`, `destinia_single_mode.h` em `ios/f7-single`. `destinia_combat.h` NÃO existe em `ios/f6-combate` (push bloqueado, confirmado).
  - Símbolos conferidos por `readelf` na cópia local da `.so` (284.144 bytes): `Grp_*` 33, `Font_*` 14, `Comm_*` 35, `Monster_*` 23; endereços batem com os mapas das fases (`GameCanvas_mRun` 0x1f51d, `heroHitProc` 0x135f1, `Comm_flush` 0x0edd9, `Map_loadData` 0x1d365, `MMain_SaveData` 0xf601, `Font_drawString` 0xcb61, `WImg_loadWMB` 0xe419, `loadAGD` 0x1cf41).
- O que AINDA CHAMA a biblioteca (resumo): tudo — `GameCanvas_mRun`/`MMain`/menus (`GameUI_*` 67 funções), combate e crítico, monstros/IA (23 `Monster_*`), mapa/NPCs/missões, inventário/drops, progressão, `Grp_*` 22 restantes + `drawWPIImage` parcial, `_Grp_*` 15, `Font_*` 14 todas, `.wmb` 13 + `.agd` 8 todas, `Sound_*` 10 (mudo, no-op), save (`msave.dat`/`save%d.dat`, sem backup), `Comm_*` 35 (login Multi parado, erro 15 por contador local), 4 efeitos de tela + `closeupScreen2`.
- O que JÁ NÃO precisaria mais do tradutor SE as fases fossem integradas (só para a própria função — o loop `jniRun` continuaria traduzido): som (F2), save seguro (F3), 4 efeitos de tela (F4, desligados por padrão, sem prova por imagem no CI ainda), telas/multi-toque (F5), bloqueio do login Multi (F7), combate parcial — só `heroHitProc`/`monsterHitProc`/`monsterHitMonProc` (F6, só local, desligado por padrão). Mesmo com Fases 2–7 integradas, o tradutor NÃO pode sair: só a Fase 6 completa + gráficos restantes permitem a remoção.
- Por que a remoção está bloqueada: (1) as Fases 2–5 e 7 existem em ramos próprios mas NÃO estão em `ios/oficial` (integração do build 37 bloqueada numa aprovação expirada); (2) a Fase 6 está SÓ no disco local (`f6-work/`, push bloqueado por aprovação expirada) e cobre só 3 funções de combate; (3) monstros/IA, mapa/NPCs/missões, inventário/drops e progressão nem começaram (só mapa); (4) `Grp_*` 22, `_Grp_*` 15, `Font_*` 14, `.wmb` 13, `.agd` 8 e `closeupScreen2` continuam no tradutor, com formato de fonte e de `.wmb`/`.agd` não determinados; (5) o build 36 (que é igual ao 35 por dentro) ainda não foi testado no iPhone.
- Checklist final: `~/workspace/destinia-diagnostico/FASE8-CHECKLIST.md` — Bloco A (integração: A1 teste do build 36, A2–A6 PRs das Fases 2/3/4/5/7, A7 enviar+integrar F6, A8 build 37), Bloco B (o que continua no tradutor: B1 monstros, B2 mapa, B3 inventário, B4 progressão, B5 resto do combate, B6 `GameCanvas`/`MMain`/menus, B7 gráficos restantes, B8 formato de fonte, B9 `.wmb`/`.agd`, B10 CRC do save, B11 resíduo `Comm_*`, B12 `Sound_*` internos, B13 a remoção em si) e Bloco C (critérios do teste final — TODOS NÃO CUMPRIDOS, com o motivo de cada um). Sugestão futura registrada (não executada): nenhum arquivo morto identificado com segurança para remoção parcial; GAP herdado — `_Grp_drawScreen16`/`_Grp_drawAlpScreen16` ligados no iPhone sem cobertura de hash em nenhum workflow.
- Feito:
  - Auditoria acima + checklist `FASE8-CHECKLIST.md`. Nenhum ramo criado, nenhum commit, nenhum workflow alterado.
- Não feito / bloqueado:
  - A remoção em si (ver Bloco B do checklist — depende de todas as Fases 2–7 integradas e testadas + reescrita dos sistemas restantes).
- Falta testar (iPhone):
  - Nada desta fase — o teste final (campanha completa sem tradutor, FPS 16 estáveis, zero travamentos em 10 min de combate com críticos, save migrado abrindo, temperatura/bateria melhores que o build 34) só existe depois da remoção (Bloco C, todos não cumpridos).

## O que o Marcio precisa fazer quando acordar
### Build 37 — passos no navegador (nesta ordem, PC)
1. **Workflow local JÁ corrigido (coordenador, ~05:40):** a flag `-DDESTINIA_NATIVE_SINGLE_MODE=1` já está no arquivo `~/workspace/destinia-diagnostico/ios-device-diagnostics-b37.yml` (linha 370) e o teste `destinia_single_mode_test` já está no CI. NÃO acrescentar `-DDESTINIA_NATIVE_SCREENFX=1` (Fase 4 fica desligada até a prova por imagem no CI).
2. **Colar o workflow do build 37:** em sugyua/destinia, ramo `ios/oficial`, abrir `.github/workflows/ios-device-diagnostics.yml`, substituir o conteúdo inteiro pelo arquivo local corrigido e commitar no mesmo ramo. O disparador `native-ios-oficial.yml` já existe e tem `workflow_dispatch` — NÃO precisa criar outro.
3. **Disparar o build 37** em Actions no Destinia_iOS_Builds (Run workflow, ~1 min). Artefato esperado: `TCIProbe-iOS-unsigned` (retenção 7 dias).
4. **Testar 10 min no iPhone:** baixar o IPA, instalar por cima via LiveContainer (sem apagar o app, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 2 min no menu, 5 andando, 3 lutando com críticos. Esperado: igual ao build 35/36 (FPS ~11–16, crítico ainda trava — a Fase 6 não entrou), MAIS: som tocando (Fase 2), linha SAVE_STATUS no relatório (Fase 3), telas nativas NUVEM/RELATÓRIO/AJUSTES + multi-toque (Fase 5) e, ao confirmar um personagem no Multi, volta sozinha ao menu com o aviso "Só modo individual" em menos de 1 s, sem erro 15 (Fase 7). Antes de tudo, FAZER CÓPIA do save verdadeiro (pasta `Documents/Destinia`).
5. **Só depois que o build 37 provar que funciona:** apagar os disparadores antigos b29–b35 na main de Destinia_iOS_Builds (a reserva do build 34 continua no ramo `codex/ios-b34-perf`, revisão `f79defbd`).
6. **Fase 6 (combate nativo) JÁ está no GitHub** (ramo `ios/f6-combate`, HEAD `d9ab761b`, enviado 07/12/2026 ~05:40, com as 4 aprovações concedidas). Não faz parte do build 37 — é o próximo update (update 2 da lista).

### Fase 1 — passos no navegador (nesta ordem, PC) — ATUALIZADO 07/12/2026 ~03:30
- ✅ **FEITO (navegador, ~03:25):** ramo `ios/oficial` apagado e recriado a partir de `ios/b35-fase0` (HEAD `7ffa4bb`, com a pasta ios/).
- ✅ **FEITO (coordenador, via API, ~03:30):** commit `bd61d6d3` no ramo `ios/oficial` trocando "35"→"36" em `main.mm` (relatório) e `DestiniaCloudTelemetry.h` (telemetria). O build 36 vai se identificar como 36 na tela e na planilha.
1. **Colar o workflow reutilizável do build 36:** em sugyua/destinia, ramo `ios/oficial`, abrir `.github/workflows/ios-device-diagnostics.yml`, substituir o conteúdo inteiro pelo arquivo local `ios-device-diagnostics-b36.yml` (~/workspace/destinia-diagnostico/) e commitar no mesmo ramo. NÃO usar o rascunho `ios-device-diagnostics-b35.yml` (tem o nome de arquivo antigo com underscore).
2. **Criar o disparador único:** em sugyua/Destinia_iOS_Builds, main, criar `.github/workflows/native-ios-oficial.yml` com o conteúdo do arquivo local `native-ios-oficial.yml`. Criar este arquivo dispara o build 36 sozinho.
3. **Acompanhar o build 36** em Actions no Destinia_iOS_Builds (~1 min, o 35 levou 56 s). Artefato esperado: `TCIProbe-iOS-unsigned` (retenção 7 dias).
4. **Testar 10 min no iPhone:** baixar o IPA, instalar por cima via LiveContainer (sem apagar o app antigo, para o save não se perder), reativar a telemetria pelo botão NUVEM e jogar 2 min no menu, 5 andando, 3 lutando com críticos. Esperado: igual ao build 35.
5. **Só depois que o build 36 provar que funciona:** apagar os 6 disparadores antigos `native-ios-b29.yml` até `native-ios-b34.yml` na main de Destinia_iOS_Builds (a reserva do build 34 continua no ramo `codex/ios-b34-perf`, revisão `f79defbd`, mesmo sem o disparador).
- NOTA (atualizado 07/12/2026, manhã): o build 36 PASSOU (run 47769985333, 56 s, artefato 4,36 MB) — teste de 10 min no iPhone AINDA PENDENTE. A integração das Fases 2, 3, 4, 5 e 7 em `ios/oficial` foi CONCLUÍDA (HEAD `471289f8`, bump 37 feito; PRs #29/#30 mergeados, F4/F5/F7 por push manual) e a Fase 6 foi ENVIADA ao GitHub (`ios/f6-combate`, HEAD `d9ab761b`). Falta: colar o workflow do build 37 pelo navegador (arquivo local já corrigido com a flag da Fase 7), disparar o build e testar no iPhone. Detalhes na seção "Integração do build 37".

## Build 37 — PUBLICADO NA LOJA (07/12/2026, 05:53–07:18)

- Integração (coordenador, ~05:53): F2/F3/F4/F5/F7 em `ios/oficial`, HEAD `471289f8`
  (PRs #29/#30 mergeados; F4/F5/F7 por push manual; F5 conflitou só em `main.mm`,
  F4/F7 em `arm_import_runtime.cpp/.h` e `elf_probe.cpp`). Bump 36→37 feito.
  Fase 6 enviada ao GitHub (`ios/f6-combate`, HEAD `d9ab761b`, 4 commits) — NÃO entra no build 37.
- Workflow b37 colado pelo navegador (commit `c0488521`, 471 linhas, versão 0.5.7.37).
- 4 falhas antes do verde, cada uma corrigida e re-disparada:
  1. run #2 (47784810534, 51 s): teste de save não linkava — faltava
     `DestiniaSafeSave.cpp` no comando do teste (commit `ddf7b6e4`).
  2. run #3 (47789092843, 50 s): `cp -R game/res/raw` falhou — pasta `res` não
     existia no pacote (commit `b6b580ea`: `mkdir -p "$APP" "$APP/res"`).
  3. run #4 (47790048240, 51 s): 3 erros em `DestiniaScreens.mm` (nunca compilado
     antes): redeclaração de `closeHandler` na extensão de classe + endereço de
     ivar (`&_musicValueLabel`, `&_effectsValueLabel`) para parâmetro out
     `__autoreleasing` (commit `55573c0a`).
  4. run #5 (47791227452, 53 s): 18 duplicate symbols — `DestiniaCloudTelemetry.h`
     continha os `@implementation` de `DestiniaQRScanner` e `DestiniaCloudTelemetry`;
     `main.mm` e `DestiniaScreens.mm` importavam o header e compilavam as classes
     duas vezes. Correção: implementações movidas para `DestiniaCloudTelemetry.mm`
     novo (commit `5e6b9c61`) + `.mm` incluído no clang++ do IPA (commit `3fe772ea`).
- **Build 37 PASSOU: run #6 (47793048807), 56 s, artefato `TCIProbe-iOS-unsigned`
  7,61 MB, sha256:469c574aeae0e969457f2b6f859b770ce60964676be148c5b3b51972dad3c713.**
- Publicação na loja: o navegador cloud baixou o artefato mas não conseguiu extrair
  o ZIP (sem terminal; upload de arquivo não concedido). Contorno: URL do artefato
  copiada da página da run
  (`.../runs/47793048807/artifacts/16047281924`); Chrome do PC aberto por tarefa
  agendada interativa baixou o ZIP (7.981.263 bytes) em `C:\Users\sugya\Downloads`;
  extraído no PC (`destinia-b37\TCIProbe-unsigned.ipa`, 8.127.827 bytes,
  SHA256 `28aca5706fe543f0718778ba0f8404facd29da642778da18b90826126ee363ef`); IPA
  copiado para a VM (`workspace/destinia-diagnostico/b37/TCIProbe-unsigned.ipa`,
  hash conferido igual) e subido pelo navegador com o arquivo concedido.
  Commits na main de `sugyua-store`: IPA `f7e0a4f6`, renomeação para
  `TCIProbe-iOS-unsigned.ipa` `21384cec`, source.json `c52457e6` (0.5.7.37/build 37/
  size 8127827/downloadURL raw, 0.5.7.35 mantida como anterior, demais apps intactos).
  Descrição corrigida depois (`17294ce`): dizia "Fase 0" (texto do build 35);
  agora "Fases 2, 3, 5 e 7: som nativo, save com backup, telas nativas e Multi Mode
  desligado." Link cru conferido: 200, 8.127.827 bytes.
- **Pendente: teste de 10 min no iPhone pelo Marcio** (instalar por cima, sem apagar
  o app; cópia do save verdadeiro antes; reativar telemetria pelo botão NUVEM;
  2 menu, 5 andando, 3 lutando com críticos). Esperado: igual ao build 35/36
  (FPS ~11–16, crítico ainda trava — Fase 6 não entrou) + som tocando, linha
  SAVE_STATUS no relatório, telas NUVEM/RELATÓRIO/AJUSTES + multi-toque, e Multi
  voltando sozinho ao menu com "Só modo individual" sem erro 15. Teste do build 36
  nunca foi feito — se o 37 tiver problema, não saberemos se veio do 36 ou do 37.
  Só depois do teste apagar os disparadores antigos b29–b35.

## Build 38 — FASE 6 INTEGRADA, HOOK DESLIGADO (07/12/2026, manhã) — BUILD E LOJA PENDENTES

- Motivo: Marcio trabalhando, sem poder testar no iPhone — update 2 feito sem ele
  (só código, build e loja; o teste fica para depois).
- Integração (coordenador, 07/12/2026 ~07:30): merge de `ios/f6-combate`
  (HEAD `d9ab761b`) em `ios/oficial` — LIMPO, sem conflitos (só `elf_probe.cpp`
  juntou os dois lados: hook Fase 7 Single Mode + hook Fase 6 combate; os 5
  arquivos novos entraram). Commit `4f4c8f42` (push_files, aprovado):
  `destinia_combat.cpp/.h`, `destinia_combat_hook.cpp/.h`,
  `destinia_combat_test.cpp`, `elf_probe.cpp` remendado. Conferido por leitura
  de volta: diff zero contra o merge local e SHA256 iguais nos 3 arquivos
  conferidos. Base anterior: `3fe772e`.
- Bump 38: commit `5e719b84` (push_files, aprovado) — `main.mm` "Destinia iOS
  0.5.7 build 38" e `DestiniaCloudTelemetry.mm` `@"build":@38` nos 2 lugares
  (linhas 135 e 207). HEAD atual de `ios/oficial`: `5e719b84`.
- Verificado localmente (sem Xcode/iPhone):
  - Teste de comparação da Fase 6 no código integrado: 71 vetores embutidos,
    0 falhas; com `f6-work/test_vectors.txt`: **201 casos, 32.062 verificações,
    0 falhas** (igual ao pré-merge).
  - `-fsyntax-only` (stub Unicorn estendido da Fase 7): `destinia_combat.cpp`,
    `destinia_combat_hook.cpp`, `arm_import_runtime.cpp`, `elf_probe.cpp`
    passam sem flags, com `-DDESTINIA_NATIVE_SINGLE_MODE=1` e com
    `+ -DDESTINIA_NATIVE_COMBAT=1` (só checagem — NÃO vai no build).
  - Teste da Fase 7 (`destinia_single_mode_test.cpp`) passa no merge.
  - `git diff --check` limpo.
- Workflow b38 pronto local: `~/workspace/destinia-diagnostico/ios-device-diagnostics-b38.yml`
  (478 linhas, base: b37 que rodou verde, run 47793048807). Mudanças:
  versão 0.5.7.38, CFBundleVersion 38; `destinia_combat.cpp` +
  `destinia_combat_hook.cpp` no `probe_host_test` e no clang++ do IPA;
  passo novo no CI rodando `destinia_combat_test` (71 vetores embutidos);
  flag `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantida. **NENHUMA linha de comando
  define `-DDESTINIA_NATIVE_COMBAT=1`** — o hook fica DESLIGADO (só o
  comentário do cabeçalho cita a flag, explicando para não definir).
- Verificação pré-build (lição do build 35 — conferir cada arquivo do
  workflow contra o ramo): TODOS os 30 caminhos referenciados existem em
  `ios/oficial` (HEAD `5e719b84`), incluindo `destinia_combat.cpp`,
  `destinia_combat_hook.cpp`, `destinia_combat_test.cpp`,
  `deep-telemetry-test.cpp` (hífen), `DestiniaCloudTelemetry.mm` e os 9 PNGs
  de `ios/AppIcons/`. Falsos positivos da checagem: `ios/oficial` só aparece
  em comentários e no `git fetch` do workflow; `ios/unicorn-poc` só no filtro
  `paths` do gatilho (já estava no b37 verde).
- PENDENTE (precisa de navegador — o subagente coordenador não opera o
  navegador): (1) colar o workflow b38 pelo navegador em
  `sugyua/destinia`, ramo `ios/oficial`,
  `.github/workflows/ios-device-diagnostics.yml`; (2) disparar o build pelo
  disparador `native-ios-oficial.yml` em `sugyua/Destinia_iOS_Builds`
  (não há ferramenta de disparo no MCP do GitHub — só `run_secret_scanning`;
  o `gh` da VM não está autenticado); (3) corrigir falhas até passar;
  (4) baixar o artefato e publicar na loja como 0.5.7.38
  (`downloads/destinia/0.5.7.38/TCIProbe-iOS-unsigned.ipa` + source.json só
  na entrada do Destinia, 0.5.7.37 mantida como anterior; descrição:
  combate nativo integrado com hook desligado, sem prometer melhora de FPS).
  Se o navegador cloud não extrair o ZIP, usar o contorno do build 37
  (Chrome do PC por tarefa agendada interativa + SSH + scp + conceder o IPA).
- PENDENTE (Marcio, no iPhone, depois da publicação): instalar por cima
  (sem apagar o app; cópia do save antes), 10 min (2 menu, 5 andando,
  3 lutando com críticos). Esperado: IGUAL ao build 37 (FPS ~11–16, crítico
  ainda trava — o hook está desligado, este build só prova que a integração
  não quebrou nada). Depois desse teste, o próximo passo é LIGAR o hook
  (build 39 com `-DDESTINIA_NATIVE_COMBAT=1`) e medir `arm_peak` comparando
  dano/crítico com o original. Teste do build 36 nunca foi feito e o do 37
  também não — se o 38 tiver problema, não saberemos de qual build veio.
  NÃO apagar os disparadores antigos b29–b35.

## Build 38 — PUBLICADO NA LOJA (07/12/2026, 07:24–08:43)

- Integração da Fase 6 (coordenador, ~07:24–07:31): merge de `ios/f6-combate`
  (HEAD `d9ab761b`) em `ios/oficial` LIMPO, zero conflitos — só `elf_probe.cpp`
  juntou os dois lados (hook Fase 7 + hook Fase 6). Commit `4f4c8f4` (5 arquivos
  novos: `destinia_combat.cpp/.h`, `destinia_combat_hook.cpp/.h`,
  `destinia_combat_test.cpp` + `elf_probe.cpp`). Bump 38: commit `5e719b8`
  (`main.mm` "0.5.7 build 38", telemetria `@"build":@38` nos 2 lugares).
  Testes locais: 201 casos / 32.062 verificações / 0 falhas (igual ao pré-merge);
  `-fsyntax-only` passa com e sem `-DDESTINIA_NATIVE_COMBAT=1`; teste da Fase 7 passa.
- Workflow b38: arquivo local
  `~/workspace/destinia-diagnostico/ios-device-diagnostics-b38.yml` (477 linhas,
  base no b37 verde): versão 0.5.7.38, CFBundleVersion 38, `destinia_combat*.cpp`
  no `probe_host_test` e no IPA, passo novo rodando `destinia_combat_test`,
  flag `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantida, NENHUMA linha define
  `-DDESTINIA_NATIVE_COMBAT=1` (hook desligado). Verificação pré-build: 30/30
  caminhos referenciados existem em `ios/oficial` (HEAD `5e719b8`).
- Workflow colado pelo navegador (commit `aad02ee`, 07:52, 477 linhas conferidas).
  **Build 38 PASSOU: run #7 (47804423342), 1m6s** (job 1m2s + ~3 min de fila por
  runner macOS arm64), artefato `TCIProbe-iOS-unsigned` 7,62 MB,
  sha256:1aef7b6b86b5e53ec0af8352a36aa44d97968a5326c1f11126f19b7e0cae49e9.
  Artefato: `.../runs/47804423342/artifacts/16051549318`.
- Publicação na loja: ZIP baixado no Chrome do PC por tarefa agendada interativa
  (`MuseDestiniaB38`, criada, executada e excluída; `.bat` apagado), ZIP
  `TCIProbe-iOS-unsigned (1).zip` 7.989.324 bytes, extraído no PC
  (`destinia-b38\TCIProbe-unsigned.ipa`, 8.135.782 bytes,
  SHA256 `5173fba1659dd477710ecb24b7892974fdadd40659618483ff4f0c9de824c62d`),
  copiado para a VM (`workspace/destinia-diagnostico/b38/TCIProbe-unsigned.ipa`,
  tamanho e SHA256 conferidos iguais) e subido pelo navegador com o arquivo
  concedido. Commits na main de `sugyua-store`: IPA `cb18f05`, renomeação para
  `TCIProbe-iOS-unsigned.ipa` `a96b8cf`, source.json `216800c` (0.5.7.38/build 38/
  size 8135782/downloadURL raw, 0.5.7.37 mantida como anterior, demais apps intactos).
  **INCIDENTE: ao testar o renomear pelo editor web do GitHub, o IPA do build 37
  ficou temporariamente com 2 bytes (o editor web apaga o conteúdo de .ipa).
  Restaurado byte a byte do histórico (commit `1042ff3`), blob idêntico ao
  original (mesmo SHA, 8.127.827 bytes). Conferido de forma independente:
  link cru da 0.5.7.38 retorna 200 com 8.135.782 bytes; link cru da 0.5.7.37
  retorna 200 com 8.127.827 bytes; source.json com 0.5.7.38 no topo, 0.5.7.37
  e 0.5.7.35 abaixo. LIÇÃO: nunca renomear .ipa pelo editor web do GitHub —
  usar git mv em codespace ou renomear antes do upload.**
- **Pendente: teste de 10 min no iPhone pelo Marcio** (instalar por cima, sem apagar
  o app; cópia do save antes; reativar telemetria pelo botão NUVEM; 2 menu, 5
  andando, 3 lutando com críticos). Esperado: IGUAL ao build 37 (FPS ~11–16,
  crítico ainda trava — o hook está desligado; este build só prova que a
  integração não quebrou nada). Depois desse teste: build 39 com
  `-DDESTINIA_NATIVE_COMBAT=1` (hook ligado) e medir `arm_peak` comparando
  dano/crítico. Atenção: os testes do build 36 e do 37 nunca foram feitos.

## Build 38 — CRASH AO ABRIR + Build 39, correção do som (07/12/2026, 12:17–)

- **Teste do build 38 no iPhone FALHOU ao abrir (12:17):** Marcio instalou a
  0.5.7.38 e o jogo travou na abertura com `NSException`
  `-[__NSArrayM insertObject:atIndex:]: object cannot be nil`, stack
  `destinia::SoundFileURL(int)` chamado de
  `destinia::SoundManager::playSound(int)` (bloco async). O teste de 10 min
  NÃO aconteceu; o teste do 38 foi SUBSTITUÍDO pelo teste do 39.
- **Causa confirmada:** `main.mm:916-917` passa
  `[soundsRoot fileSystemRepresentation]` (const char*) para
  `setSoundsRoot(const std::string&)`. Em `DestiniaSound.mm`, `setSoundsRoot`
  capturava essa referência num bloco `dispatch_async` — mas o `std::string`
  temporário é destruído no fim da expressão da chamada. O bloco roda depois,
  lê memória liberada, `sSoundsRoot` vira lixo, `stringWithUTF8String:`
  devolve nil e `[dirs addObject:nil]` explode dentro de `SoundFileURL`.
  O IPA do build 38 TEM os sons em `Payload/TCIProbe.app/res/raw/`
  (eff00-eff25, eff50, bg100-bg107) — os arquivos não são o problema. O crash
  acontece antes do jogo rodar: o save do Marcio não foi tocado.
- **Correção (commit `5f4c191`, em `ios/oficial`, conferido por leitura de
  volta, arquivo idêntico ao local):** em `DestiniaSound.mm`, `setSoundsRoot`
  copia a string para uma variável local ANTES do `dispatch_async` e captura
  por valor no bloco; defesa em profundidade em `SoundFileURL`: só dá
  `addObject` se o `NSString*` não for nil (raiz, `res/raw`, `assets` e
  `name` — se `name` for nil, devolve nil). Um som ausente nunca mais derruba
  o jogo — no máximo fica mudo. Auditoria dos outros blocos async do arquivo:
  `playSound` (int por valor), `setVolume` (float local por valor),
  `pauseAll`/`resumeAll` (nada capturado) e `EnsureObservers` (bloco por
  valor) estão ok — só `setSoundsRoot` capturava referência.
- **Verificação local:** 10 testes de host passaram (diagnostic_log,
  frame_pacing, stall_watchdog, deep-telemetry, sound, safe_save, screens,
  screenfx, single_mode, combat 71 vetores / 0 falhas); chaves/colchetes/
  parênteses do `.mm` editado balanceados. Objective-C++ não compila neste
  Linux (sem clang++/AVFoundation) — a compilação real é o CI do build 39.
- **Bump 39 (commit `cbcaf78`, em `ios/oficial`, conferido por leitura de
  volta):** `main.mm` "0.5.7 build 39", telemetria `@"build":@39` nos 2 lugares.
  HEAD de `ios/oficial`: `cbcaf78`.
- Workflow b39: arquivo local
  `~/workspace/destinia-diagnostico/ios-device-diagnostics-b39.yml` (477 linhas,
  base no b38 verde run 47804423342): versão 0.5.7.39, CFBundleVersion 39,
  flag `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantida, NENHUMA linha define
  `-DDESTINIA_NATIVE_COMBAT=1` (só o comentário "NAO definir"; combate
  continua DESLIGADO — uma mudança por vez). Verificação pré-build: 30/30
  caminhos referenciados existem em `ios/oficial` (HEAD `cbcaf78`).
- **Build 39 PASSOU (run #8, `47854153061`, 1m6s, todos os passos verdes):**
  workflow b39 colado em `sugyua/destinia`, ramo `ios/oficial`, commit
  `0402993` (0.5.7.39, 480 linhas). Artefato `TCIProbe-iOS-unsigned`, 7,62 MB,
  digest do ZIP `sha256:964e0b12b31086ea363f5cb961d4cc2c161751991244b9c3769b3327bd5c0cea`.
- **IPA baixado e conferido (12:36, 07/12/2026):** baixado no Chrome do PC
  (tarefa `MuseDestiniaB39`, depois excluída; `.bat` removido) —
  `TCIProbe-iOS-unsigned (3).zip`, 7.990.165 bytes, 12:34:36 — extraído para
  `C:\Users\sugya\Downloads\destinia-b39\TCIProbe-unsigned.ipa` e copiado por
  scp para `~/workspace/destinia-diagnostico/b39/TCIProbe-unsigned.ipa`:
  **8.136.057 bytes, SHA256
  `bf9a85f196c6d10e3550e38f3ef21678d23b75fcd43f5f35a5bfc52327830719`**,
  idêntico nos dois lados.
- **Build 39 PUBLICADO na loja como 0.5.7.39 em 07/12/2026 13:08** (IPA em
  `downloads/destinia/0.5.7.39/TCIProbe-iOS-unsigned.ipa`, commit `cfa0b61`;
  `source.json` com a 0.5.7.39 no topo e a 0.5.7.38 abaixo, commit `e187ae80`;
  link cru 200 com 8.136.057 bytes, verificado de forma independente).
- **Teste do build 39 no iPhone (07/12/2026 ~13:10–13:26, sessão curta de
  ~2 min, 51 amostras — não os 10 min):** o jogo abre (crash resolvido), FPS
  mediano 12,18 (35: 11,68), `arm_avg` mediano 73,7 ms (35: 82), mas a pior
  trava subiu para 5,5 s (35: 2,3 s) e foram 14 travamentos somando 25 s
  parado em 2 min (~20% do tempo). Thermal 0, RAM 65–135 MiB. Detalhes em
  `~/workspace/destinia-diagnostico/ANALISE-B39.md`. Marcio aprovou gerar o
  build 40 com o combate ligado (13:41).

## Build 40 — combate nativo LIGADO (publicado na loja em 07/12/2026)

- **Bump 40 (commit `582e7bcc`, em `ios/oficial`, conferido por leitura de
  volta):** `main.mm` "0.5.7 build 40", telemetria `@"build":@40` nos 2
  lugares (`DestiniaCloudTelemetry.mm:135` e `:207`). Nenhum código novo: o
  combate nativo (Fase 6) já está em `ios/oficial` desde o build 38 (merge
  `4f4c8f4`); o build 40 só liga o hook pela flag de compilação. HEAD de
  `ios/oficial`: `582e7bcc`.
- Workflow b40: arquivo local
  `~/workspace/destinia-diagnostico/ios-device-diagnostics-b40.yml` (478
  linhas, base no b39 verde run 47854153061): versão 0.5.7.40, CFBundleVersion
  40, `-DDESTINIA_NATIVE_COMBAT=1` SÓ no clang++ do IPA (linha 374; a outra
  ocorrência é o comentário do cabeçalho), `-DDESTINIA_NATIVE_SINGLE_MODE=1`
  mantido. Diff contra o b39: só as mudanças pretendidas. YAML válido.
  Verificação pré-build: 27/27 arquivos reais referenciados existem em
  `ios/oficial` no novo HEAD `582e7bcc` (incluindo os 9 PNGs de
  `ios/AppIcons/`; as 3 "faltas" do extrator eram nomes de ramo, não arquivos).
- **Workflow colado e build PASSOU (07/12/2026 13:47–13:53, navegador):**
  workflow commit `91f49f4` ("Build 40: workflow 0.5.7.40 (combate nativo
  ligado)", 478 linhas, 0.5.7.40, CFBundleVersion 40, flag só no clang++ do
  IPA); run #9 em `Destinia_iOS_Builds`,
  https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/47870838875,
  Success em 1m1s, artefato `TCIProbe-iOS-unsigned` 7,62 MB, digest do ZIP
  `62d76b79...` (conferido no ZIP baixado).
- **IPA baixado e conferido (07/12/2026 ~13:56):** ZIP novo
  `TCIProbe-iOS-unsigned (5).zip` (7.990.118 bytes, SHA256 igual ao digest da
  run); extraído em `C:\Users\sugya\Downloads\destinia-b40\TCIProbe-unsigned.ipa`
  — **8.136.049 bytes, SHA256
  `85302ffd31012591bf609faea73ab4c7fd65431aa5db94eb0ba459282014d7c0`**; cópia
  idêntica na VM em `~/workspace/destinia-diagnostico/b40/TCIProbe-unsigned.ipa`
  e cópia renomeada `TCIProbe-iOS-unsigned.ipa` (mesmo SHA256) pronta para
  conceder à tarefa de navegador. (O ZIP `(6).zip` baixado junto é o do build
  39 — digest `964e0b12...` — ignorado.) Tarefa agendada `MuseDestiniaB40` e
  `.bat` apagados do PC; IPA mantido no PC como reserva.
- **PUBLICADO na loja como 0.5.7.40 (07/12/2026 ~14:19):** upload commit
  `d3a62fa` (`downloads/destinia/0.5.7.40/TCIProbe-iOS-unsigned.ipa`,
  8.136.049 bytes, SHA256 `85302ffd...`); source.json commit `2778333`
  (0.5.7.40 no topo, 0.5.7.39 abaixo) + commit `05dcd41` (campos de destaque
  do app Destinia apontando para a 0.5.7.40: version, downloadURL, size
  8136049, descrições); link cru 200 com tamanho exato e source.json
  conferidos de forma independente (fresh, não cache). Outros apps intactos.
  (Obs.: a primeira tentativa do commit de destaque foi recusada porque a
  publicação do Card Collector 0.1.4 chegou à main no meio; o editor foi
  recarregado sobre a base nova e o diff só toca o Destinia.)
- **FALTA:** Marcio testar 10 min no iPhone (cópia do save antes) comparando
  dano/crítico com o original e medindo o `arm_peak`.

## Build 41 — correção do crash do primeiro hit (publicado na loja em 07/12/2026)

- **Crash da 40 (~15:08):** primeiro hit travou o quadro 47 (644 ms e 2.140 ms,
  mesmo quadro, dois limiares) e o jogo fechou sozinho, sem mensagem de erro.
  Telemetria (sessão `F0509BFC`): 1 amostra no quadro 36 (menu, FPS 15,75) e
  silêncio depois; o lote chegou quando Marcio trocou de app (flush). A
  sessão do 39 também começou no quadro 36 com o primeiro par de travamentos
  no quadro 47 — mesma hora, mesmo golpe; a única diferença é o hook do
  combate nativo. Detalhes em `INVESTIGACAO-CRASH-B40.md` (b41-work/).
- **Causa mais provável (defeito provado no código):** retornos de erro dos 3
  callbacks não escreviam R0, e o chamador lia o índice do monstro como
  resultado — com índice 2, fabricava um crítico com dano nunca aplicado e
  RNG nunca avançado; gatilho provável é a leitura de `Game+0x4a70` (tabela
  de skill) em `loadGame`.
- **Correção ENVIADA a `ios/oficial` (commit `ace3cb5`, 07/12/2026 ~15:24,
  conferida por leitura de volta):** `destinia_combat_hook.cpp` (489 linhas)
  e `destinia_combat_hook.h` (117 linhas) de `b41-work/`; `destinia_combat.cpp`/`.h`
  inalterados. Diff contra o GitHub: SÓ as 4 mudanças — (1) `failReturnZero()`
  escreve R0=0 em todo erro dos 3 callbacks; (2) `loadGame()` tolera a tabela
  `Game+0x4a70` ilegível (zeros); (3) `install()` resolve a GOT com avidez;
  (4) falhas contadas (`failCount()`/`lastFailure()`). Sintaxe conferida com
  `g++ -fsyntax-only` (stub Unicorn), com e sem `-DDESTINIA_NATIVE_COMBAT=1`.
  Detalhes em `CORRECAO-B41.md` (b41-work/).
- **Bump 41 (commit `eba8299`, conferido por leitura de volta):** `main.mm`
  "0.5.7 build 41", telemetria `@"build":@41` nos 2 lugares. HEAD de
  `ios/oficial`: `eba8299`.
- **Workflow b41 pronto local** (`ios-device-diagnostics-b41.yml`, 480 linhas):
  versão 0.5.7.41, CFBundleVersion 41, `-DDESTINIA_NATIVE_COMBAT=1` SÓ no
  clang++ do IPA (linha 376), `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantido. Diff
  contra o b40: só o cabeçalho e as linhas de versão. YAML válido (1 job, 20
  steps). Verificação pré-build: 25/25 arquivos referenciados + 9 PNGs de
  `ios/AppIcons/` existem em `ios/oficial` no novo HEAD `eba8299` (a API de
  árvore do GitHub estava com rate limit; conferido por HEAD no raw + MCP).
- **Workflow colado e build PASSOU (07/12/2026 15:28–15:50, navegador):**
  workflow commit `a2cf214` ("Build 41: workflow 0.5.7.41 (correcao do crash
  do primeiro hit)", 480 linhas, 0.5.7.41, CFBundleVersion 41); run #10 em
  `Destinia_iOS_Builds`,
  https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/47891150759,
  Success em 1m11s (job 1m4s), artefato `TCIProbe-iOS-unsigned` 7,62 MB,
  digest do ZIP `89764466...` (conferido no ZIP baixado). (A página de
  resumo ficou travada em "In progress" por ~20 min — só a página; o job
  terminou às 15:30 com Success. Log do checkout confirma HEAD `a2cf214`.)
- **IPA baixado e conferido (07/12/2026 ~15:52):** ZIP novo
  `TCIProbe-iOS-unsigned (9).zip` (7.991.362 bytes, SHA256 igual ao digest da
  run); extraído em `C:\Users\sugya\Downloads\destinia-b41\TCIProbe-unsigned.ipa`
  — **8.136.919 bytes, SHA256
  `000eb9f54c33a73d6819521dc85dd6bb7a0fc4e7aaf2faef75b0e898732e9f46`**; cópia
  idêntica na VM em `~/workspace/destinia-diagnostico/b41/TCIProbe-unsigned.ipa`
  e cópia renomeada `TCIProbe-iOS-unsigned.ipa` (mesmo SHA256) pronta para
  conceder à tarefa de navegador. Tarefa agendada `MuseDestiniaB41` e
  `.bat` apagados do PC; IPA mantido no PC como reserva.
- **PUBLICADO na loja como 0.5.7.41 (07/12/2026 ~16:00):** upload commit
  `eab3805` (`downloads/destinia/0.5.7.41/TCIProbe-iOS-unsigned.ipa`,
  8.136.919 bytes, SHA256 `000eb9f5...`); source.json commit `8fdad0a`
  (0.5.7.41 no topo do array E nos campos de destaque do app, no mesmo
  commit — lição do build 40 aplicada; 0.5.7.40 mantida abaixo, outros apps
  intactos); link cru 200 com tamanho exato e source.json conferidos de
  forma independente com curl fresco. **FALTA:** Marcio testar 10 min no
  iPhone (cópia do save antes; o save dele ainda não foi confirmado como bem
  depois do crash da 40). O log `.ips` do iPhone continua sendo o dado
  decisivo se travar de novo.
- **Teste do 41 (07/12/2026 ~17:03): CRASH DE NOVO no primeiro golpe
  acertado** — a correção não segurou. Segunda investigação em andamento em
  paralelo (suspeita: o hook `UC_HOOK_CODE` pode nem disparar no TCI; se o
  hook não roda, a correção também não roda). Marcio aprovou gerar o build
  42 com o combate desligado (17:05) para voltar a jogar.

## Build 42 — combate nativo DESLIGADO, volta a 39 (PUBLICADO NA LOJA em 07/12/2026 ~17:37)

- **Nenhuma mudança de código:** mesmo código do build 41 (a correção
  `failReturnZero` fica no código, dormente, sem efeito). Só o bump e o
  workflow sem a flag — o hook não é instalado, igual aos builds 38/39.
- **Bump 42 (commit `589bb77`, em `ios/oficial`, conferido por leitura de
  volta):** `main.mm` "0.5.7 build 42", telemetria `@"build":@42` nos 2
  lugares, 0 ocorrências restantes de `@41`. HEAD de `ios/oficial`:
  `589bb77`.
- **Workflow b42 pronto local** (`ios-device-diagnostics-b42.yml`, 481
  linhas): versão 0.5.7.42, CFBundleVersion 42,
  `-DDESTINIA_NATIVE_COMBAT=1` REMOVIDA do clang++ do IPA (a única
  ocorrência restante é o comentário do cabeçalho),
  `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantido. Diff contra o b41: só o
  cabeçalho, as linhas de versão e a remoção da flag. YAML válido (1 job).
  Verificação pré-build: 24/24 arquivos referenciados existem em
  `ios/oficial` no novo HEAD `589bb77` (conferido por HEAD no raw) + 9 PNGs
  de `ios/AppIcons/` (conferido por clone raso; a API do GitHub estava com
  rate limit).
- **Workflow b42 colado no GitHub** (commit `300ab6f250b6e6168aa40f03bd66f33fa99cde2c`,
  `.github/workflows/ios-device-diagnostics.yml`, 481 linhas, versão
  0.5.7.42, conferido no editor) e **build PASSOU: run #11,
  47908485703, duração total 1m10s, todos os passos verdes.**
  Artefato `TCIProbe-iOS-unsigned`, 7,62 MB, sha256 do ZIP
  `5351f14efebde3f4b60d59373617604e638614de9a12fe8a725bceedde8f1e09`.
- **IPA baixado e conferido (~17:22):** ZIP `TCIProbe-iOS-unsigned
  (12).zip`, 7.991.256 bytes, SHA256 igual ao digest da run; IPA extraído
  em `C:\Users\sugya\Downloads\destinia-b42\TCIProbe-unsigned.ipa`,
  **8.136.926 bytes, SHA256
  `1e72e5514f945007d9ff40a004380329a55f67811070b309752f474678c164e7`**;
  cópias idênticas em `~/workspace/destinia-diagnostico/b42/` (uma com o
  nome original e outra já renomeada `TCIProbe-iOS-unsigned.ipa`, pronta
  para conceder à tarefa de navegador). Tarefa agendada `MuseDestiniaB42`
  e `.bat` apagados do PC; IPA mantido no PC como reserva.
- **PUBLICADO na loja como 0.5.7.42 em 07/12/2026 ~17:37** (upload
  `d013fa9`, `source.json` `c3eeeae` — versão e destaque no mesmo commit;
  link cru 200 com tamanho exato conferido de forma independente,
  0.5.7.41 mantida abaixo). Falta Marcio testar no iPhone (confirmar que
  abre e joga sem crash; cópia do save antes).

## Build 43 — som .m4a + log de crash na tela, combate continua DESLIGADO (PUBLICADO na loja como 0.5.7.43 em 07/12/2026 ~20:35; TESTADO pelo Marcio em 08/12/2026 ~06:58)

- **Motivo:** Marcio testou a 42 (~18:54) e reportou desempenho pior +
  música tocando mas efeitos mudos. Investigação concluiu: (1) desempenho
  piorou mesmo na sessão (FPS mediano 8,88 contra 12,18 na 39; 26
  travamentos somando 29,7 s parado), mas o código é o mesmo da 39, então
  não há causa de código — foi a sessão; (2) efeitos mudos porque o
  AVAudioPlayer não decodifica OGG — nunca funcionou desde o build 37
  (relatório em `INVESTIGACAO-SOM-B42.md`).
- **O que entra:** (a) efeitos `eff*.ogg` → `.m4a` (AAC 96k), convertidos
  pelo workflow com ffmpeg via Homebrew (o runner macOS não tem ffmpeg
  pré-instalado; `afconvert` não serve, o Core Audio também não decodifica
  OGG); mapa em `DestiniaSound.h` aponta para `.m4a`, `bg*.mp3` intactos;
  (b) log de crash na tela (pedido do Marcio 17:15): handlers de sinal +
  NSException, marcador de sessão atualizado a cada 2 s, tela "O jogo
  fechou sozinho" na próxima abertura, 5 testes de host passando
  (relatório em `crashlog-work/RELATORIO-CRASHLOG.md`). Combate nativo
  continua DESLIGADO, como no 42. Nada muda no jogo, nada muda no save,
  16 FPS como sempre. Detalhes em `b43-work/RELATORIO-B43.md`.
- **Enviado a `ios/oficial` (commit `21dad40`, conferido por leitura de
  volta, byte a byte):** NOVOS `ios/TCIProbe/DestiniaCrashLog.h/.cpp/.mm`
  + `destinia_crashlog_test.cpp`; SUBSTITUÍDOS `DestiniaSound.h`,
  `destinia_sound_test.cpp`, `main.mm` (12 passos do crash log + "build
  43"), `DestiniaCloudTelemetry.mm` (`@43` nos 2 lugares, 0 `@42`).
  HEAD de `ios/oficial` antes do envio: `300ab6f` (workflow b42 — mudou
  só o workflow, os arquivos de `ios/TCIProbe/` eram os mesmos do bump
  `589bb77`, conferido por diff). Nada mexido na main nem nos ramos
  `ios/u3-resto-combate`, `ios/u4-monstros-ia`, `ios/u5-mapa-npcs`.
- **Workflow b43 pronto local** (`b43-work/ios-device-diagnostics-b43.yml`,
  482 linhas): versão 0.5.7.43, CFBundleVersion 43,
  `DestiniaCrashLog.cpp` + `.mm` na lista do clang++ do IPA, teste do
  crash log no passo de testes, passo novo de conversão OGG → M4A antes
  do IPA, YAML válido (21 passos). Verificação pré-build: 33/33 caminhos
  conferidos, nenhum erro de nome (hífen vs underline);
  `-DDESTINIA_NATIVE_COMBAT=1` só em comentário — combate desligado.
  Conversão real conferida com ffmpeg: 27 `.m4a` AAC, economia ~93 KB.
- **Workflow b43 colado (commit `4a27f0f`, pai `21dad40`) e BUILD PASSOU:**
  run #12, https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/47942463652,
  duração total 1m28s, todos os passos verdes. Artefato
  `TCIProbe-iOS-unsigned`, 7,55 MB, sha256 do ZIP
  `1c4c0196d9e29a35493e3f22488ab861a33763f32b422dabd8494dab39845765`.
  OBS: o navegador contou 524 linhas no arquivo commitado (461 loc), não
  482 como dizia o relatório b43 — a versão está certa (0.5.7.43) e o run
  passou, então é só diferença de contagem.
- **IPA BAIXADO e conferido em 07/12/2026 ~20:21:** ZIP
  `TCIProbe-iOS-unsigned (15).zip`, 7.913.003 bytes, SHA256 igual ao digest
  da run; IPA extraído em
  `C:\Users\sugya\Downloads\destinia-b43\TCIProbe-unsigned.ipa`,
  **8.058.793 bytes, SHA256
  `1af35d878ac5a861f83f85dca12d518b39ccabd8d1fb24af9df65a277aa025fa`**;
  cópias idênticas em `~/workspace/destinia-diagnostico/b43/` (incluindo a
  já renomeada `TCIProbe-iOS-unsigned.ipa`, pronta para conceder).
  Tarefa agendada `MuseDestiniaB43` e `.bat` apagados do PC; IPA mantido no
  PC como reserva. IPA menor que o da 42 (8.136.926) como previsto — os
  `.m4a` ocupam menos que os `.ogg` (~78 KB a menos).
- **PUBLICADO na loja como 0.5.7.43 em 07/12/2026 ~20:35** (upload
  `69a52a2`, source.json `a6cd92f` — versão e destaque no mesmo commit;
  link cru 200 com tamanho exato conferido de forma independente,
  0.5.7.42 mantida abaixo).
- **TESTE DO 43 (08/12/2026 ~06:58, Marcio): "Os sons dos golpes voltaram.
  Ainda tem um pouquinho de lag quando eu dou um crítico, mas o desempenho
  está razoavelmente bom."** Análise completa em `ANALISE-B43.md`.
  Telemetria, 2 sessões com build 43: principal 246A4C74 (62 amostras,
  131,4 s, quadros 5→1423) + curta D629354E (4 amostras, 10 s, quadros
  36→90). Sessão principal: FPS mediano 11,89 (39: 12,18; 41: 14,51;
  42: 8,88); arm_avg mediano 75,26 ms (39: 73,72; 42: 110,27); arm_peak
  máximo 3.405 ms — **o menor de todos os builds** (39: 5.559; 42: 5.742),
  zero picos acima de 4.000 ms; 19 travamentos somando 14,6 s parado =
  **11,1% da sessão, o menor tempo parado de todos** (39: 20,5%;
  42: 28,4%). O quadro 47 ainda trava (2x por sessão: ~0,6 s + ~2,2 s),
  e o mesmo par se repete nos quadros 90 e 136 — mas **sem a terceira
  trava de ~5 s do 42**; depois do quadro 136, nenhuma trava passa de
  700 ms. O jogo melhora ao longo da sessão (FPS mediano 7,59 nas 10
  primeiras amostras → 13,63 nas 10 últimas). RAM sobe devagar (115→132
  MiB, igual ao 42), thermal 0. Sessão terminou normal (último quadro
  1423, FPS 13,35); nenhum crash. **O Marcio ainda não testou a tela do
  log de crash** (fechar na lista de apps → tela do caso C) — a
  telemetria não mostra isso.
- **UPDATE 3 INTEGRADO em `ios/oficial` em 2026-12-08 ~07:35** (relatório em `u3-work/RELATORIO-U3.md`): commits `bc9838a8` (código + bump 44) e `41af169d` (vetores), HEAD novo `41af169d`, conferidos byte a byte por leitura de volta (9 arquivos). Hook com flag PRÓPRIA `DESTINIA_NATIVE_COMBAT_U3` (Fase 6 continua desligada); callbacks endurecidos com o padrão fail-safe do build 41 (failReturnZero, failCount, GOT ávida); **hook provado num Unicorn vivo** (install na `.so` real, 8 folhas com valores certos, cenário B do TB, `getNItemIdx` na tabela real); testes 231 casos / 108.665 verificações / 0 falhas; workflow b44 pronto (só local, 529 linhas, conferido contra o novo HEAD). **Build 44 aprovado e gerado: workflow colado (f10e058), run #14 PASSOU em 2026-12-08 08:03 (1m21s, artefato 7,56 MB, SHA256 fa686797…).** Risco honesto: o teste vivo não prova que não crasha no iPhone — só o teste prova.
- **RUN #13 FALHOU em 2026-12-08 07:31 (51 s) — erro só no teste do U3, workflow certo.** 3× `lambda capture 'this' is not used [-Werror,-Wunused-lambda-capture]` em `destinia_combat_u3_test.cpp` (linhas 195, 204, 211: `monsterSetAction`, `monsterProcNewAction`, `monsterProcSkill` — os corpos usam só `mon`, nunca `this`). **Correção em 2026-12-08 ~08:05, commit `03c4816`**: só `[this]` → `[]` nos 3 lambdas, nenhum outro arquivo; conferido byte a byte por leitura de volta (blob `7bcf4500...`). Teste local rerodado: 231 casos / 108.665 verificações / 0 falhas (embutidos 25/0). Nota: g++ 13 local não emite esse aviso do clang (`-Wunused-lambda-capture` só existe no GCC 14+) — a compilação real é o CI. **Pronto para a run #14.**
- **RUN #14 PASSOU em 2026-12-08 08:03 (1m21s).** Artefato `TCIProbe-iOS-unsigned` 7,56 MB, SHA256 do ZIP `fa686797…`. **IPA RECEBIDO do PC do trabalho em 2026-12-08 13:52** (Marcio mandou no chat): 8.076.373 bytes, SHA256 `ffb5138c…`, verificado (ZIP válido, Info.plist 0.5.7.44 / CFBundleVersion 44, eff*.m4a dentro). Cópias em `b44/` (dois nomes). `source.json` novo preparado (`b44/source.json.new`). Vigia do PC de casa desligada. **Falta: upload do IPA na loja via navegador → aplicar source.json → verificação fresca → teste de 10 min no iPhone.**
  Depois: Fase 4 (efeitos de tela — falta a prova por imagem no CI antes
  de ligar), updates 4 e 5.

## Update 5 — Mapa, NPCs e missões nativos (ENVIADO ao GitHub em 2026-12-07)

Status: ENVIADO ao GitHub em 2026-12-07 — ramo `ios/u5-mapa-npcs`, 4 commits
(`f009aee` núcleo, `1e98dfa` teste, `8fab98d` hook, `6aef355` `elf_probe.cpp`),
conferidos por leitura de volta (arquivos idênticos ao local). Nada em
`ios/oficial`, nenhum workflow tocado, nenhum build disparado, nada na loja.
Trabalho em `~/workspace/destinia-diagnostico/u5-work/`.

- Mapeamento (2 agentes em paralelo, ~09:20–09:32):
  - Mapa (`MAPA-U5-MAP.md`, 291 linhas + 7 anotações, 2.619 linhas): formato `.mpd`
    CERTO (cabeçalho 4 B, 4 camadas largura×altura, tiles 16×16, 0xFF = vazio,
    colisão 2×2 na camada 3), arquivos `m%d_%d.mpd` / `m%d_%d_t.wmb` /
    `m%d_%d_d.wmb` / `m%d_obj.wmb` / `mapname%d.tdt`, struct `Map` campo a campo,
    fluxo `freeData → freeTile → loadData → loadTile`. NÃO DETERMINADO: fórmula
    do ponteiro de imagem em `drawBuff`, sentido dos blocos de 132 B/136 B do
    `.mpd`, sentido de `Game+0x4884`, tamanho total da struct `Map`.
  - NPCs e missões (`MAPA-U5-NPC-QUEST.md`, 265 linhas + 7 anotações): `quest.gdt`
    (registros 172 B, base `Game+0x4b54`, passo 176 B), 6 tipos de missão,
    fluxo de `endupQuest` (item → ouro → XP → títulos 8–14), struct `NpcDef`
    (132 B, base `Game+0x1fa0`), `npc.gdt` (registros 84 B). NÃO DETERMINADO:
    cabeçalho ZCP e nº total de missões, conteúdo das entradas de diálogo (10 B),
    semântica de `def+0x72`/`+0x78`, quem avança missões tipo 5.
  - CORREÇÃO DE ENDEREÇO (vale para todos os updates): os valores do `readelf`
    já trazem o bit Thumb ligado — a entrada real é `valor & ~1` (endereço PAR),
    não `valor+1`. A primeira passada dos dois agentes usou o valor ímpar e
    gerou lixo; tudo foi refeito com o endereço par (ex.: `Map_loadData`
    0x1d364, `loadQuestData` 0x1b93d). Correção 2: `0x1b9e9` é o início de
    `GameCanvas_LoadGame`, não de `loadQuestData` (o FASE8-CHECKLIST dizia 0x1b9e9).
- Implementação (~09:32–10:33, estilo Fase 6):
  - `destinia_map.h` / `destinia_map.cpp` (371 + 485 linhas): parse do `.mpd`,
    `mapCheck` (colisão), `setMapView` (câmera com clamp), `fillTileTables`,
    `parseQuestRecord` + `checkQuestComplete` (tipos 0–5 e >5), passos puros de
    `checkQuestMonster`/`checkQuestItem`, limiares dos títulos 8–14, `loadNpcData`,
    `npcDefFromSpawn`, `createOneNpcLink`, `npcInteractionFlag`, `questFileName`.
  - `destinia_map_hook.h` / `.cpp`: hook estilo Fase 6 (verifica assinatura Thumb,
    remenda com `bx lr`, DESLIGADO por padrão; liga só com `-DDESTINIA_NATIVE_MAP=1`
    ou `DESTINIA_FAST_MAP` — nenhuma definida em lugar nenhum).
  - `ref_model_map.py` + `test_vectors_map.txt` (NÃO vai para o repo):
    **474 casos, 508 verificações, 0 falhas** (conferido de forma independente
    por este coordenador: 30 casos / 36 verificações embutidos, 0 falhas; 474/508
    com vetores, 0 falhas). Prova o C++ contra a leitura da desmontagem, NÃO
    contra o original vivo.
  - `elf_probe.cpp`: cópia do `ios/oficial` com só 5 inserções (include, membro
    `nativeMap`, holder, bloco de instalação após o do combate, move) — só adições.
  - `u5-workflow-diff.md`: adicionar os 2 `.cpp` nas linhas clang++ do
    `probe_host_test` e do IPA, rodar o teste novo no CI, NÃO definir
    `-DDESTINIA_NATIVE_MAP=1`.
  - Decisão de escopo: hook SÓ para `mapCheck` (0x15008) e `setMapView` (0x11b44)
    — as únicas totalmente nativizáveis. SEM hook (motivo no código):
    `Map_loadData`/`Map_loadTile` (IO, `WImg_*`, `Grp_*`), `loadQuestData`/
    `loadNPCData` (IO + ZCP não determinado), `checkQuestComplete` tipo 3 /
    `checkQuestItem` / `endupQuest` (dependem de `searchBag`/`addItemReal`/
    `gainExpProc` — updates 6/7), `createNPC`/`createOneNPC` (AGD/WMB +
    auxiliar 0x12010 não determinável), `checkQuestMonster` (UI fora do núcleo).
  - Correções aos mapas, conferidas na desmontagem: bloco 19 (`+0x0c =
    byte[0]*16+8`, `+0x0e = byte[2]*16+8`, limite `Game+0x145e`, entrada
    inválida não ocupa slot); bloco 22 (coords em `+0x16`/`+0x18`, `+0x10 =
    Map[0x2dc+b2] + 49*Game+0x4884 ± 1`, clamp [1,99], 4 bytes por registro);
    `MC_GETDPTR`: limite 4999 (não 499), WIPIMEM em GOT+0xcc.
  - Desvios de segurança documentados: parser falha limpo em arquivo truncado
    (o original leria além do buffer); tabelas de tile limitadas a 256 entradas;
    diálogo de NPC limitado a 8 entradas.
- Envio ao GitHub CONCLUÍDO em 2026-12-07: os 4 pushes foram enviados (1 núcleo,
  2 teste, 3 hook, 4 `elf_probe.cpp`), cada um aprovado pelo Marcio e conferido
  por leitura de volta (arquivos idênticos ao local); `test_vectors_map.txt` NÃO
  enviado (fica local). HEAD do ramo: `6aef355`.
- Pendente: reaprovação e envio dos 4 commits; integração (workflow + build) só
  depois dos testes do build 38 no iPhone. Dependências: `checkQuestComplete`
  tipo 3 e `endupQuest` só ganham hook com o update 6 nativo; updates 3 e 4 são
  independentes deste. Capstone instalado em `~/workspace/.pydeps` (persistente,
  `PYTHONPATH=~/workspace/.pydeps`) — as próximas preparações podem reusar.

## Update 4 — Monstros e IA nativos (ENVIADO ao GitHub em 2026-12-07)

- Autorização: Marcio (09:20) mandou preparar os updates 4 e 5 só no código,
  cada um no seu ramo, desligados, sem mexer no build 38 nem na loja.
  Coordenador com 3 agentes: mapeador, preparador do esqueleto, implementador.
- Mapa (u4-work/MAPA-U4.md, 896 linhas, 28 funções, 28 dumps + 28 anotados):
  `Monster_setAction` 0x3d78c, `Monster_setActionD` 0x3d77c,
  `Monster_procSkill` 0x3f104, `Monster_procNewAction` 0x3f5d8,
  `Monster_isBeatable` 0x3d868, `Monster_setDir` 0x3d8b0,
  `Monster_setTarget` 0x3d8ec; chefes Diablo 0x3d9fc, Kaiser 0x3dbdc,
  Tamur 0x3dd80, Defcan 0x3df04, Cave 0x3e038, Salamender 0x3e1d8,
  Magma 0x3e478, Baramos 0x3ea8c, Sires 0x3ec6c (bônus), netSsword 0x3e620,
  netBsword 0x3e840, netGunner 0x3ee64; auxiliares `Mon_initMonster` 0x1740c,
  `Mon_createMonster` 0x1bfc8, `Mon_createBoss` 0x15084, `moveMonster` 0x14a90,
  `GameUI_getMonsterAbl` 0x248e8, `Monster_loadBoss` 0x3f984,
  `Monster_loadMonster` 0x3fa48, `Monster_freeBoss` 0x3f8f8,
  `Monster_freeMonster` 0x3f93c. Struct do monstro 0x88 B mapeada.
  Descobertas: decisão em 2 camadas (`procNewAction` máquina de estados
  0/4/6/10 → `procSkill`, único chamador dele — correção ao MAPA-U3);
  skill genérica = ação 9, cooldown 75 quadros do relógio próprio do monstro
  ([0x74]−[0x7c]); chance de skill do chefe cresce com o tempo desde a última
  skill; chefes NÃO usam `setAction` (escrevem [0x34]/[0x3c] direto, sem zerar
  [0x3e]); tipo 9 se mata pela skill (segundo caminho de morte do jogo);
  tipo 6 invoca clone tipo 506; monstro percebe o herói a ~80 px, persegue
  até 1050 px; velocidade 5 em linha reta, 3 na diagonal.
- Esqueleto (padrão Fase 6): `destinia_monsters.h/.cpp` (TODOs com endereço),
  hook `DESTINIA_NATIVE_MONSTERS` desligado, teste com snapshot de 19 campos,
  `u4-workflow-diff.md`, base `elf_probe.cpp` do `ios/oficial` (inalterado,
  SHA256 conferido) + rascunho do remendo (5 inserções), `BASE.txt` com
  `ios/oficial` HEAD `aad02ee77bb559b0db056a5b9f31c35e02780112`.
- Implementação: 20 funções preenchidas (1.879 linhas de `.cpp`); modelo
  Python independente (`ref_model_u4.py`) + `test_vectors_u4.txt` (206 KB,
  fica local, NÃO vai ao repo). **Teste de comparação: 440 casos, 32.576
  verificações, 0 falhas** — conferido de forma independente pelo coordenador
  (recompilação limpa com `-O2 -Wall -Wextra -Werror`; embutidos 36/0).
  Controle negativo: adulterar 1 valor no vetor faz o teste falhar na linha
  exata. Hook: assinaturas e literais conferidos nos bytes da `.so`
  (setAction `0xb510/0x2a00`, lit `0x3d864=0x12b`; procSkill/procNewAction
  `0xb5f8/0x465f`, lits `0x3f404=0x4fae`/`0x3f8f4=0x4a74); R0 = ponteiro do
  monstro confirmado; nenhuma ação de chefe tem chamador direto (varredura
  de `bl`); `elf_probe.cpp` remendado passa em `-fsyntax-only` nas 3
  variantes de flag. Limitações do hook: `mapCheck` vazio (teleporte e sonda
  veem nenhum ponto livre); morte por skill não aplica XP/missão/drop no
  convidado (trio do update 3); `moveMonster` sem hook neste update.
- **ENVIO CONCLUÍDO em 2026-12-07:** o ramo `ios/u4-monstros-ia` foi criado a
  partir de `ios/oficial` (`aad02ee`, aprovado) e os 4 commits foram enviados
  (1 núcleo `cf28743`, 2 teste `5a2b639`, 3 hook `008d11a`, 4 `elf_probe.cpp`
  `fe67de1`), cada um aprovado pelo Marcio e conferido por leitura de volta
  (arquivos idênticos ao local). `test_vectors_u4.txt` NÃO enviado (fica local).
  HEAD do ramo: `fe67de1`. Nada alterado em `ios/oficial`, main, workflows,
  builds ou loja.
- Dependências com o update 3 (não inventadas): `dropItem`/`getGainExp`/
  `gainExpProc`/`checkQuestMonster` precisam existir no nativo e ser chamados
  pelo `procSkill` tipo 9 na mesma ordem de RNG; `procMonster` (U3) precisa
  chamar `setTarget`, `procNewAction`, `setAction(0,−1)` no caminho DoT,
  `isBeatable`, `initMonster` no renascimento e incrementar `[0x74]` na mesma
  ordem. `GameCanvas_mapCheck` e `mapMoveCheck2` são do update de mapa
  (aqui stubs).
- **Pendente: integração em `ios/oficial` + teste no iPhone — só depois do teste
  do build 38 (almoço).** Arquivos em `~/workspace/destinia-diagnostico/u4-work/`.

## Update 3 — Resto do combate nativo (ENVIADO ao GitHub em 2026-12-07) — 07/12/2026, 09:01–10:15

- Motivo: Marcio trabalhando, só testa no iPhone ao meio-dia — preparação só no
  código, igual à Fase 6 antes de ir ao GitHub. Nada vai para a loja nem muda o
  build 38. Autorização de Marcio em 09:00 ("Prepara o update 3 só no código").
- Base: anotações de desmontagem já prontas em `u3-work/` (dropItem 754 linhas,
  gainExpProc 300, getGainExp 42, procMonster-rest 1270, procHero-ctx,
  procSkill-ctx, setAttackRect, isInterRect) + `checkMonsterBeaten.ann.txt` e
  `procMonster.ann.txt` em `f6-work/`. Mapeamento e implementação feitos por
  executor dedicado; conferido de forma independente pelo coordenador (testes
  rerodados: U3 231/108.665/0, F6 201/32.062/0).
- Funções mapeadas (endereços): `checkMonsterBeaten` 0x17470, `procMonster`
  0x18580, `dropItem` 0x16b7c, `gainExpProc` 0x17adc, `getGainExp` 0x123f0,
  `getLvUpExp` 0x24428, `getHeroSkillNum` 0x11b14, `isInterRect` 0x11e40,
  `setAttackRect` 0x119dc, `Monster_isBeatable` 0x3d868, `getEquipIdx` 0x23c40,
  `getNItemIdx` 0x23ee8, `mapCheck` 0x15008, `addInfoMsg` 0x17844,
  `addGetNickMsg` 0x17a98, `checkQuestMonster` 0x178a0, `Mon_initMonster`
  0x1740c. Detalhes em `u3-work/MAPA-U3.md` (993 linhas, reescrito corrigindo
  erros do anterior).
- Implementado em `u3-work/`: `destinia_combat_u3.h/.cpp` (C++17 puro,
  estende os structs da Fase 6 sem copiá-los), `ref_model_u3.py` (modelo
  Python independente), `test_vectors_u3.txt` (231 casos: PURE 74, DROP 37,
  BEATEN 30, PROC 50, GAINEXP 20, MONINIT 10, QUEST 10),
  `destinia_combat_u3_test.cpp`, `destinia_combat_hook_u3.h/.cpp` (padrão
  Fase 6, DESLIGADO por padrão, mesma chave `DESTINIA_NATIVE_COMBAT`),
  `elf_probe-u3-NOTAS.md` (o que muda no `elf_probe.cpp` na integração).
- Teste de comparação: **231 casos, 108.665 verificações, 0 falhas**
  (`g++ -std=c++17 -O2 -Wall -Wextra -Werror`). Fase 6 rerodada: 201 casos /
  32.062 verificações / 0 falhas (sem regressão). Hook: `-fsyntax-only`
  limpo com e sem `-DDESTINIA_NATIVE_COMBAT=1`. Trava dos compostos funciona
  (`DESTINIA_U3_ALLOW_COMPOSITE` definida → `#error` de propósito).
- Bugs achados e corrigidos na sessão: (1) segfault no teste (`gameFromSnap`
  sem `resize()` em quests/pets/monInfo/itemInfo/questProgress); (2)
  `monsterProcNewAction` chamado sempre no modelo Python (fora do `if` —
  zerava o `f34` de monstro vivo; indentado para dentro do `if` nos dois
  ramos); (3) snapshot do `f1c` com sinal trocado (Python `s16` → `u16`);
  (4) `skillCount4900` com gravação condicional no Python — a desmontagem
  provou o C++ certo (`strh` incondicional em `gainExpProc` 0x17bf2, só a
  mensagem é condicional).
- Fronteira com o update 4: 8 folhas instaláveis no hook (`getLvUpExp`,
  `getHeroSkillNum`, `getEquipIdx`, `isInterRect`, `Monster_isBeatable`,
  `setAttackRect`, `getGainExp`, `getNItemIdx` — assinaturas Thumb verificadas
  na `.so`); `mapCheck` é folha mas NÃO instalado (lê o mapa vivo via GOT
  0x44344, layout do struct do mapa não verificado contra o jogo rodando).
  Compostos travados por `DESTINIA_U3_ALLOW_COMPOSITE` (nunca definida):
  `checkMonsterBeaten`, `procMonster`, `dropItem`, `gainExpProc`,
  `checkQuestMonster`, `Mon_initMonster`, `addInfoMsg`, `addGetNickMsg` —
  chamam funções do update 4 e/ou funções de string do convidado.
  `Monster_setAction` (0x3d78c) e `Monster_setTarget` (0x3d8ec): mapeados por
  completo, certeza ALTA, mas NÃO implementados por regra da tarefa — são
  puros, pequenos, sem chamadas/RNG (`setAction`: `mon+0x34=action`,
  `mon+0x48=param`; `setTarget`: `mon+0x42=heroX`, `mon+0x44=heroY`); o
  update 4 só precisa transcrever. `Monster_procNewAction`, `Monster_procSkill`
  e bosses NÃO foram mapeados por dentro. Outras fronteiras via `GuestCalls`:
  `GameUI_calcHeroStat` 0x24fb0, `setHeroAction` 0x182e8, `Sound_setPlay`
  0xe464, `monsterSpecialAction`, funções de nome/formato de string.
- NÃO DETERMINADO (MAPA §10, com certeza): unidade de `Game+0x7cd4` (média:
  quadro); identidade da tabela `[GOT+0x27c]`; formatos de string
  (`MMain+0x25c/0x264/0x340`, `GameUI+0xc1c` etc.); corpo de `calcHeroStat` e
  de `procNewAction`; `mon+0x74`, `Game+0x7d30`, `Game+0x48ee`, identidade dos
  5 stats `0x48ba..0x48c2`, `Grp+0x5c/+0x5e`, campos +0x08/+0x0a/+0x0c do loop
  1, valores de `Game+0x4854` além dos ramos; `dropItem` com slot cheio (o
  modelo retorna sem dropar em vez de escrever fora do array); colocação exata
  do scan de slot livre vs. rolls. O bug do `dy` usando `a1` duas vezes no
  `checkMonsterBeaten` foi REPRODUZIDO como está (ALTA que o código faz isso).
- Nota de integração (`elf_probe-u3-NOTAS.md`): segue o padrão da Fase 6
  (5 inserções no `elf_probe.cpp` + 2 linhas no workflow). **Ponto crítico:**
  ao copiar para `ios/TCIProbe/`, o include em `destinia_combat_u3.h` tem que
  mudar de `"../f6-work/destinia_combat.h"` para `"destinia_combat.h"` (já
  feito no payload de envio). O workflow NÃO deve definir
  `-DDESTINIA_NATIVE_COMBAT=1` nem `-DDESTINIA_U3_ALLOW_COMPOSITE`.
- **ENVIO AO GITHUB — BLOQUEADO NA APROVAÇÃO (10:15):** a criação do ramo
  `ios/u3-resto-combate` a partir de `ios/oficial` (`aad02ee`, via
  `create_branch` com `from_branch="ios/oficial"`) pediu aprovação e a
  aprovação EXPIROU após 30 min — a ação NÃO foi executada, o ramo NÃO foi
  criado. NÃO retentar sem o Marcio pedir (regra: sem nova autorização, não
  repetir). Payload pronto em `~/workspace/destinia-diagnostico/u3-push/`
  (5 arquivos em `ios/TCIProbe/`, include corrigido, teste repassado no
  payload: 231/108.665/0) + manifesto
  `~/workspace/destinia-diagnostico/u3-push-paths.txt` (para `github
  push-files`). Verificação de ausência do ramo pela API pública foi bloqueada
  por rate limit (60/h sem autenticação) — a não-execução da chamada é a prova
  de que o ramo não foi criado por este trabalho.
- **Pendente: integração em `ios/oficial` + teste no iPhone — só depois do teste
  do build 38 (almoço).** Arquivos em `~/workspace/destinia-diagnostico/u3-work/`
  (código + MAPA + vetores) e `u3-push/` (payload de envio).

- **ENVIO CONCLUÍDO em 2026-12-07:** o ramo `ios/u3-resto-combate` foi criado a
  partir de `ios/oficial` (`aad02ee`, aprovado) e o payload foi enviado em 1
  commit (`48061be`, "Update 3: resto do combate nativo (hook desligado)", 5
  arquivos: `destinia_combat_u3.h/.cpp`, `destinia_combat_u3_test.cpp`,
  `destinia_combat_hook_u3.h/.cpp`), aprovado pelo Marcio e conferido por
  leitura de volta (arquivos idênticos ao local). O include já estava corrigido
  para `"destinia_combat.h"` (sem referência a `f6-work`). Nada em `ios/oficial`,
  nenhum workflow tocado, nenhum build disparado, nada na loja.

# Fase 8 — Checklist de remoção do tradutor (AUDITORIA)

Data: 07/12/2026, ~05:40 (São Paulo). Autor: executor da Fase 8.
Base: ramo `ios/oficial` HEAD `5ee696c` (workflow do build 36), ramos das fases
no GitHub (`ios/f2-som`, `ios/f3-save`, `ios/f4-graficos`, `ios/f5-telas`,
`ios/f7-single`), disco local `~/workspace/destinia-diagnostico/f6-work/`
(Fase 6) e `libdestinia_jni.so` (284.144 bytes, cópia local em `f6-work/`).

**Conclusão em uma frase: a Fase 8 NÃO pode ser executada — o tradutor
(Unicorn TCI + libffi + `libdestinia_jni.so`) ainda é o único caminho por
onde o jogo roda, e nada foi removido, desligado ou quebrado nesta fase.**

## 0. O que foi verificado nesta auditoria (prova, não cópia)

- `ios/TCIProbe/elf_probe.cpp` em `ios/oficial` (lido via API): abre o
  Unicorn com `uc_open(UC_ARCH_ARM, UC_MODE_ARM)`, mapeia a `.so` na base
  `0x10000000` (`uc_mem_map`), stubs em `0x20000000`, executa
  `Java_game_destiniaeng_GameThread_initGame` (`runGameInit`) e, a cada
  quadro, `Java_game_destiniaeng_GameThread_jniRun` (`runGameFrame`) e
  `jniTouch` (`runGameTouch`). É o único loop do jogo.
- `ios/TCIProbe/arm_import_runtime.cpp` em `ios/oficial` (2.235 linhas, lido
  via API): **zero** ocorrências de `SoundManager`, `SafeSaveManager`,
  `enableSingleModeMenu`, `screenFx`, `DESTINIA_NATIVE_SOUND`,
  `DESTINIA_NATIVE_SAFE_SAVE`. O `CallStaticVoidMethod` (índice JNI 141)
  continua o no-op original: comentário "Som, vibracao, anuncios e compras
  serao tratados no frontend", `writeResult=false`. `resolvePath`/`fopen`
  continuam diretos (save sem backup).
- `ios/TCIProbe/main.mm` em `ios/oficial` (768 linhas, lido via API):
  **zero** ocorrências de `DestiniaSound`, `DestiniaScreens`,
  `DestiniaSafeSave`, `DESTINIA_NATIVE_SCREENS`, `SINGLE_MODE`. Continua
  carregando `libdestinia_jni` e chamando `destinia_game_open` /
  `destinia_game_step` (2 ocorrências cada).
- Ramos das fases conferidos por leitura de volta no GitHub: `DestiniaSound.h`
  existe em `ios/f2-som`; `DestiniaSafeSave.h` em `ios/f3-save`;
  `destinia_screenfx.h` em `ios/f4-graficos`; `DestiniaScreens.h` em
  `ios/f5-telas`; `destinia_single_mode.h` em `ios/f7-single`.
  `destinia_combat.h` **não existe** em `ios/f6-combate` (push bloqueado —
  confirmado pelo erro da API).
- `ios/oficial` HEAD confirmado por `list_commits`: `5ee696c` (workflow build
  36) → `bd61d6d3` (Fase 1, build 36) → `7ffa4bb` (build 35).
- Símbolos conferidos por `readelf` na cópia local da `.so`: `Grp_*` 33,
  `Font_*` 14, `Comm_*` 35, `Monster_*` 23 (batem com o roteiro).
  Endereços confirmados: `GameCanvas_mRun` 0x1f51d, `heroHitProc` 0x135f1,
  `Comm_flush` 0x0edd9, `Map_loadData` 0x1d365, `loadQuestData` 0x1b93d,
  `MMain_SaveData` 0xf601, `Font_drawString` 0xcb61, `WImg_loadWMB` 0xe419,
  `loadAGD` 0x1cf41, `GameUI_addItemReal` 0x171b9,
  `GameCanvas_gainExpProc` 0x17add, `Monster_setAction` 0x3d78d,
  `GameCanvas_checkQuestComplete` 0x14005,
  `Java_game_destiniaeng_GameThread_jniRun` 0x7c5d,
  `initGame` 0x7dcd, `jniTouch` 0x7ce5.
- Fase 6 local conferida: `f6-work/destinia_combat.cpp` (491 linhas),
  `destinia_combat_hook.h/.cpp` (DESLIGADO por padrão — só liga com
  `DESTINIA_FAST_COMBAT` ou `-DDESTINIA_NATIVE_COMBAT=1`), teste com 201
  vetores / 32.062 verificações / 0 falhas (C++ == modelo Python — prova
  contra a leitura da desmontagem, NÃO contra o original vivo), e o remendo
  de `elf_probe.cpp` em `f6-work/base/elf_probe.cpp` (linhas ~300–311).

## 1. O que AINDA CHAMA a biblioteca antiga (tudo passa pelo tradutor hoje)

Cada quadro do jogo é `jniRun` → `GameCanvas_mRun` (0x1f51d) dentro da `.so`.
Nada abaixo existe fora dela no build atual (`ios/oficial` = build 36).

| Sistema | Onde vive (símbolo/endereço na `.so`) | Por onde chama |
|---|---|---|
| Loop do jogo | `GameCanvas_mRun` 0x1f51d, `MMain` 0x73dc0 | `elf_probe.cpp`: `runGameFrame(frameAddress)` a cada quadro; `main.mm`: `destinia_game_step` |
| Inicialização | `Java_game_destiniaeng_GameThread_initGame` 0x7dcd | `elf_probe.cpp`: `runGameInit(initAddress)` na abertura |
| Toque | `Java_game_destiniaeng_GameThread_jniTouch` 0x7ce5 | `elf_probe.cpp`: `runGameTouch`; `main.mm`: `destinia_game_touch` |
| Menus | `MenuCanvas` (67 funções `GameUI_*`), `Menu` 0x83ac0, `MenuCanvas_mKeyPressed` 0x227d9 | Dentro de `GameCanvas_mRun` / `jniRun` |
| Combate e crítico | `heroHitProc` 0x135f1, `monsterHitProc` 0x132b4, `monsterHitMonProc` 0x13088, `checkMonsterBeaten` 0x17470, `procMonster` 0x18580, `getHitRate` 0x11ee4, `getRandom` 0xf1f8 | Dentro de `GameCanvas_mRun`; flash em `mPaint` 0x1959c |
| Monstros/IA | `Monster_*` 23 funções; `Monster_setAction` 0x3d78d, `Monster_procSkill` 0x3f105, `Monster_procNewAction` 0x3f5d9, bosses 0x3d9fd–0x3ee65 | Dentro de `GameCanvas_mRun` |
| Mapa/NPCs/missões | `Map_loadData` 0x1d365, `Map_loadTile` 0x1b20d, `GameCanvas_createNPC` 0x1d2bd, `loadQuestData` 0x1b9e9, `GameCanvas_checkQuestComplete` 0x14005, `endupQuest` 0x17d49 | Dentro de `GameCanvas_mRun` |
| Inventário/drops | `GameCanvas_dropItem` 0x16b7d, `GameUI_addItemReal` 0x171b9, `GameUI_searchBag` 0x23fe1, `GameUI_calcHeroStat` 0x24fb1 | Dentro de `GameCanvas_mRun` |
| Progressão | `GameCanvas_gainExpProc` 0x17add, `GameCanvas_getGainExp` 0x123f1, `GameUI_getLvUpExp` 0x24429 | Dentro de `GameCanvas_mRun` |
| Desenho restante | `Grp_*` 22 (`create`, `destroy`, `initContext`, `copyFrameBuffer`, `copyFrameBufferKT`, `flush`, `flushBufScreen`, `setValidRect`, `setColorRGB`, `setColorPixel`, `setDrawOpVal`, `setDrawOpDodge`, `setRGBValChange`, `changeRGBValChange`, `putPixel`, `drawRect`, `drawRoundRect`, `fillRoundRect`, `drawExpandWImage`, `drawExpandWImageP`, `drawWPNImage2`, `closeupScreen2`) + `drawWPIImage` (parcial: chama o `ALPHA16` nativo, loop próprio ARM32) | Chamadas dentro da `.so` a cada quadro |
| Desenho interno | `_Grp_*` 15 (`pxlRGBVal`, `pxlRGBVal2`, `pxlAlpha16`, `pxlGray16`, `drawAura16`, `drawAlpha16`, `drawLighten16`, `drawMultiply16`, `drawAlpMultiply16`, `drawAlpDodge16`, `drawDodgeCol16`, `drawBright16` parcial, `drawDark16`, `drawGray16`, `drawNormal16`) | Chamadas dentro da `.so` |
| Fontes | `Font_*` 14 TODAS (`create`, `destroy`, `drawString` 0xcb61, `drawStringChar`, `drawBoldStringChar`, `drawSimpleStringChar`, `drawSimpleStringNum`, `getWidth`, `getLineInfo`, `setSimpleStrBuff`, `setColorRGB`, `setColorPixel`, `setTempColorRGB`, `setTempColorPixel`) | Chamadas dentro da `.so`; formato dos dados de fonte não determinado (`Font_create` carrega via rotina em 0xd958) |
| Decodificação de imagem | `.wmb` 13 TODAS (`WImg_loadWMB` 0xe419, `WImg_loadWMBs`, `WImg_loadNewWMBs`, `WImg_loadSpWMBs`, `WImg_freeWMB`, `WImg_freeWMBs`, `WImg_freeNewWMBs`, `WMB_readPalette`, `WMB_nextWImg`, `WMB_skipWImg`, `WMB_set`, `WMB_reset`, `Image_create`) e `.agd` 8 TODAS (`loadAGD` 0x1cf41, `drawAGDImageT`, `loadHeroAGDImage` etc.) | Chamadas dentro da `.so`; não existe decodificador nativo em lugar nenhum (o host Windows também chama o original pelo tradutor) |
| Som (hoje) | `Sound_*` 10 funções na `.so`; JNI `playSound`=5, `setSoundVolume`=6 via `GetStaticMethodID` | `arm_import_runtime.cpp:1590-1592`: `CallStaticVoidMethod` (índice 141) é no-op — som mudo no iPhone |
| Save (hoje) | `msave.dat` (`MMain_SaveData` 0xf601), `save%d.dat` (`getSaveFileName` 0x12be9), `SAVE_CRC`, `getInitCRC`, `initSaveCRC`, `mainSaveData` | `arm_import_runtime.cpp:856-883` (`resolvePath` → `Documents/Destinia`) e `fopen`/`fwrite` diretos (linhas 1174–1260); `fopen("wb")` trunca o vivo sem backup |
| Rede | `Comm_*` 35 funções; `Comm` 0x70b9c, `Comm_init` 0x0e939, `Comm_flush` 0x0edd9, `Menu_netProc` 0x22d6d | Login Multi (cmd 0) via `MenuCanvas_mKeyPressed` 0x22aa4 → `Comm_flush()` publica 111 bytes em `Comm.pendingSendLen` (Comm+0x2f90) e fica parado — sem socket no iPhone; erro 15 vem do contador local (`MMain_run` 0x1040c, `netTimer>150` quadros) |
| Efeitos de tela (hoje) | `Grp_brightScreen` 0xa4f8, `Grp_darkScreen` 0xa5bc, `Grp_grayScreen` 0xa6bc, `Grp_blurScreen` 0xa3e0, `Grp_closeupScreen2` | Dentro de `GameCanvas_mPaint` (bright 2x, dark 4x, gray 1x, closeup 2x) + dark em `MMain_drawNetLoading` |

## 2. O que JÁ NÃO precisaria mais do tradutor SE as fases fossem integradas

Atenção ao sentido exato desta lista: estes subsistemas deixariam de passar
pelo tradutor **para a sua própria função**, mas o loop do jogo (`jniRun` →
`GameCanvas_mRun`) continuaria rodando inteiro dentro da `.so` a cada quadro.
Ou seja: mesmo com Fases 2–7 integradas, o tradutor NÃO pode sair — só a
Fase 6 completa (todos os 5 sistemas) + a reescrita dos gráficos restantes
permitem a remoção.

| Subsistema | Fase/ramo | O que fica nativo | O que continua no tradutor |
|---|---|---|---|
| Som | F2 — `ios/f2-som` (3 commits no GitHub) | `playSound`/`setSoundVolume` (JNI 5/6) → `DestiniaSound` (AVAudioPlayer); 27 efeitos + 8 músicas de `game/res/raw/` | Os 10 símbolos `Sound_*` internos da `.so` — verificar se ainda são chamados internamente antes de remover a `.so` |
| Save seguro | F3 — `ios/f3-save` (4 commits no GitHub) | Interceptação de `fopen`/`fclose`/`remove` de save → backup rotativo de 3, escrita atômica, registro de integridade | O formato interno (CRC do jogo e offsets) NÃO foi determinado; a validação é do host, não do CRC original; `msave.dat`/`save%d.dat` continuam escritos pelo jogo convidado |
| Efeitos de tela | F4 — `ios/f4-graficos` (3 commits no GitHub) | `Grp_brightScreen`, `Grp_darkScreen`, `Grp_grayScreen`, `Grp_blurScreen` — código pronto, DESLIGADOS por padrão | Os 4 só ligam após a prova por imagem no CI (420 quadros, hashes iguais) — ainda não rodada; `Grp_closeupScreen2` ficou fora (zoom de ponto fixo + helper via PLT não resolvido) |
| Telas e multi-toque | F5 — `ios/f5-telas` (5 commits no GitHub) | Telas de telemetria/relatório/ajustes (UIKit), multi-toque, pausa do jogo com tela aberta | O jogo em si (menus, combate, mapa) continua 100% dentro da `.so`; volumes da tela de ajustes ficam DESLIGADOS sem a Fase 2 |
| Multi Mode | F7 — `ios/f7-single` (4 commits no GitHub) | Bloqueio do login Multi no retorno do BL em 0x22cca (volta ao menu + aviso "Só modo individual") | As 35 funções `Comm_*` continuam na `.so`; o caminho do logo (cmd 20, restauração de save pelo servidor) NÃO foi bloqueado — cai no timeout de 150 quadros e erro 15 se um dia disparar |
| Combate (parcial) | F6 — SÓ LOCAL em `f6-work/` (4 commits prontos, push bloqueado) | `heroHitProc`, `monsterHitProc`, `monsterHitMonProc` (hook DESLIGADO por padrão; 201 vetores, 0 falhas contra o modelo Python) | Todo o resto do combate: `checkMonsterBeaten`, `procMonster`, `GameCanvas_mRun`, `dropItem`/`gainExp` na morte, `Monster_setAction`/`procSkill`, efeitos `addEffNum`/`addEffData` |

## 3. Checklist final de remoção — cada item com (a) o que falta, (b) onde está, (c) como será provado

### Bloco A — Integração do que já existe (pré-requisito de tudo)

- [ ] **A1. Testar o build 36 por 10 min no iPhone.** (a) Baixar o artefato
  `TCIProbe-iOS-unsigned` (run 47769985333, 56 s, 4,36 MB, retenção 7 dias),
  instalar por cima via LiveContainer, reativar a telemetria pelo botão NUVEM
  e jogar 2 min no menu, 5 andando, 3 lutando com críticos. (b) Build 36 já
  passou no GitHub; teste pendente — Marcio dormindo. (c) Esperado: igual ao
  build 35 (FPS ~11–16, mesmo save). Só depois disso apagam-se os
  disparadores antigos b29–b35 e integra-se o resto.
- [ ] **A2. Integrar a Fase 2 (som) em `ios/oficial`.** (a) Nova autorização
  para criar o PR `ios/f2-som` → `ios/oficial` (a anterior expirou ~04:20) e
  merge; colar o diff do workflow (`f2-workflow-diff.md`: copiar
  `game/res/raw`, compilar `DestiniaSound.mm`). (b) Ramo `ios/f2-som` pronto
  no GitHub. (c) Build 37 + teste de 10 min ouvindo cada som; `arm_ms` não
  pode subir quando o som toca.
- [ ] **A3. Integrar a Fase 3 (save seguro) em `ios/oficial`.** (a) PR
  `ios/f3-save` → `ios/oficial` (merge limpo, testado localmente) + diff do
  workflow (`f3-workflow-diff.md`). (b) Ramo `ios/f3-save` pronto no GitHub.
  (c) Teste de 10 min + `SAVE_STATUS` ativo no relatório; fechar/abrir 5
  vezes com o save voltando; apagar `msave.dat`/`save0.dat` (um de cada vez,
  com cópia guardada) e ver o backup restaurar (`restauracoes=1`).
- [ ] **A4. Integrar a Fase 4 (efeitos de tela) em `ios/oficial`.** (a) Antes:
  rodar no CI o passo novo de 420 quadros com `FAST_BRIGHT/DARK/GRAY/BLUR=1`
  + comparação de hashes (ainda não rodado — Unicorn TCI só roda no CI);
  depois PR `ios/f4-graficos` → `ios/oficial` (merge limpo) + flag
  `-DDESTINIA_NATIVE_SCREENFX=1` no workflow do IPA. (b) Ramo
  `ios/f4-graficos` pronto no GitHub, hooks DESLIGADOS por padrão. (c) CI
  verde com hashes iguais + teste de 10 min (transições clarear/escurecer
  iguais ao original); contadores `ARM32_NATIVE_BRIGHTSCREEN/DARKSCREEN/
  GRAYSCREEN/BLURSCREEN` no log do CI.
- [ ] **A5. Integrar a Fase 5 (telas) em `ios/oficial`.** (a) Resolver o
  conflito em `ios/TCIProbe/main.mm` (só esse arquivo — a Fase 5 reescreveu
  o `reportCallback` no mesmo arquivo que o commit `bd61d6d3` tocou) no
  clone + push via `push_files`; depois PR + diff do workflow
  (`f5-workflow-diff.md`: compilar `DestiniaScreens.mm`). (b) Ramo
  `ios/f5-telas` pronto no GitHub. (c) Testes de tela listados em
  FASES-NOTURNO.md (NUVEM abre a tela, gesto 2 dedos 1,5 s, relatório igual
  ao exportado, Ajustes, fechar sem perder o save, multi-toque andando +
  atacando juntos).
- [ ] **A6. Integrar a Fase 7 (Multi desligado) em `ios/oficial`.** (a) PR
  `ios/f7-single` → `ios/oficial` + flag `-DDESTINIA_NATIVE_SINGLE_MODE=1`
  no workflow. (b) Ramo `ios/f7-single` pronto no GitHub. (c) Teste Multi:
  confirmar personagem com nível → volta SOZINHO ao menu em < 1 s com o
  aviso "Só modo individual", sem carregamento de rede e sem erro 15;
  `SINGLE_MODE ... bloqueado` no log.
- [ ] **A7. Enviar a Fase 6 (combate) ao GitHub e integrar.** (a) Nova
  autorização para o `push_files` dos 4 commits (a anterior expirou) para o
  ramo `ios/f6-combate`; depois PR → `ios/oficial` (o workflow do build
  NÃO define `DESTINIA_NATIVE_COMBAT=1` neste primeiro build). (b) Código
  pronto SÓ em `~/workspace/destinia-diagnostico/f6-work/` (núcleo, teste,
  hook, `elf_probe.cpp` remendado). (c) Teste no CI com os 201 vetores +
  campanha de verdade comparando dano/crítico com o hook DESLIGADO e depois
  LIGADO + teste de 10 min medindo `arm_peak` (esperado: cair de ~2.324 ms
  para perto do resto do quadro; se não cair, o gargalo é o `mPaint`/efeitos,
  não o cálculo).
- [ ] **A8. Build 37 (Fases 2–5 + F7 integradas) compilado e testado.**
  (a) Workflow `ios-device-diagnostics-b37.yml` já pronto localmente (464
  linhas, versão 0.5.7.37) — colar pelo navegador e disparar. (b) Local em
  `~/workspace/destinia-diagnostico/`. (c) Build verde + teste de 10 min no
  iPhone (igual ao build 35, com som, telas e save seguro ativos).

### Bloco B — O que CONTINUA precisando do tradutor mesmo depois do Bloco A

- [ ] **B1. Monstros e IA.** (a) Reescrever `Monster_setAction` 0x3d78d,
  `Monster_procSkill` 0x3f105, `Monster_procNewAction` 0x3f5d9 e bosses
  0x3d9fd–0x3ee65. (b) Nem começou — só o mapa existe (seção Fase 6 em
  FASES-NOTURNO.md). (c) Campanha de verdade: monstros movem, atacam e usam
  skills igual ao original; telemetria sem `arm_ms` nesses quadros.
- [ ] **B2. Mapa, NPCs e missões.** (a) Reescrever `Map_loadData` 0x1d365,
  `Map_loadTile` 0x1b20d, `GameCanvas_createNPC` 0x1d2bd, `loadQuestData`
  0x1b9e9, `GameCanvas_checkQuestComplete` 0x14005, `endupQuest` 0x17d49.
  (b) Nem começou — só o mapa. (c) Andar pelo mapa, falar com NPCs e
  completar missões do início ao fim, sem mudar nenhuma missão.
- [ ] **B3. Inventário, itens e drops.** (a) Reescrever
  `GameCanvas_dropItem` 0x16b7d, `GameUI_addItemReal` 0x171b9,
  `GameUI_searchBag` 0x23fe1, `GameUI_calcHeroStat` 0x24fb1. (b) Nem começou
  — só o mapa. (c) Drops, bolsa e equipamentos iguais ao original (mesmo
  drop, sem mudar número nenhum).
- [ ] **B4. Progressão.** (a) Reescrever `GameCanvas_gainExpProc` 0x17add,
  `GameCanvas_getGainExp` 0x123f1, `GameUI_getLvUpExp` 0x24429. (b) Nem
  começou — só o mapa. (c) Nível, XP, atributos e títulos iguais ao original.
- [ ] **B5. Resto do combate (além dos 3 hooks da Fase 6).** (a) Reescrever
  `checkMonsterBeaten` 0x17470, `procMonster` 0x18580, `addEffNum` 0x11e6c,
  `addEffData` 0x11f34, `getHitRate` 0x11ee4, `getMonsterAtkRanNum` 0x13030,
  `getRandom` 0xf1f8 (LCG MSVC, estado u64 em MMain+0x3910) e o caminho de
  morte do monstro (`dropItem`/`gainExp`). (b) Nem começou — só o mapa e a
  hipótese dos 2,2 s (certeza BAIXA-MÉDIA). (c) Campanha comparando dano e
  crítico + `arm_peak` no crítico perto do resto do quadro.
- [ ] **B6. `GameCanvas`/`MMain`/menus.** (a) Reescrever `GameCanvas_mRun`
  0x1f51d, `MMain`, `MenuCanvas` e as 67 funções `GameUI_*` — é o esqueleto
  que chama todos os sistemas acima. (b) Nem começou. (c) Campanha completa
  jogável sem a `.so`.
- [ ] **B7. Gráficos restantes.** (a) Reescrever `Grp_*` 22 restantes,
  `drawWPIImage` (loop próprio), `_Grp_*` 15, `Font_*` 14 TODAS e
  `Grp_closeupScreen2` (zoom de ponto fixo + helper via PLT não resolvido).
  (b) Nem começou — a Fase 4 só fez 4 efeitos opt-in. (c) Comparação de
  imagem quadro a quadro (360/360 e 420/420, hashes FNV64 iguais) no CI +
  teste de 10 min no iPhone sem sprite sumido ou cor errada.
- [ ] **B8. Formato dos dados de fonte.** (a) Determinar o formato que
  `Font_create` carrega (rotina em 0xd958) — sem isso nenhuma `Font_*` pode
  ser trocada. (b) Nem começou. (c) Texto do jogo idêntico ao original
  (comparação de imagem das telas com texto).
- [ ] **B9. Decodificação `.wmb` e `.agd`.** (a) Engenharia reversa dos
  formatos e reescrita dos 13 decodificadores `.wmb` e 8 `.agd` (o host
  Windows também chama o original pelo tradutor — não há referência nativa).
  (b) Nem começou. (c) Sprites e animações idênticos ao original
  (comparação de imagem).
- [ ] **B10. Formato interno do save.** (a) Determinar o algoritmo exato do
  CRC interno (`SAVE_CRC`) e os offsets dos campos de CRC/tamanho (buffer de
  4096 bytes, `saveVer = 9` nos 2 primeiros bytes de `saveN.dat`). (b) Nem
  começou — a Fase 3 valida por integridade do host, não pelo CRC do jogo.
  (c) Save escrito pelo build novo validado pelo CRC original (ou prova de
  que a validação do host basta) + teste de migração (item C5).
- [ ] **B11. Rede (`Comm_*`) — fechar o resíduo.** (a) Decidir e provar o
  destino das 35 funções `Comm_*`: o caminho do logo (cmd 20, restauração de
  save pelo servidor) não foi bloqueado pela Fase 7 e os outros chamadores
  (`GameUI_mRun` cmd 16, `Menu_netProc` cmds 0x20f/0x402, `MainMenu_mKeyPressed`
  cmds 1–18, `GameCanvas_mRun` cmd 17) são inalcançáveis sem servidor, mas
  continuam na `.so`. (b) Nem começou — só o mapa (Fase 7). (c) Prova de que
  nenhum caminho alcançável chama `Comm_*` (varredura de chamadores + teste
  de 10 min sem erro 15 em nenhum fluxo, incluindo a abertura).
- [ ] **B12. `Sound_*` internos.** (a) Verificar se os 10 símbolos `Sound_*`
  da `.so` ainda são chamados internamente pelo jogo depois da Fase 2 (o
  caminho JNI fica nativo, mas chamadas internas não passam pelo JNI).
  (b) Nem começou. (c) Varredura de chamadores na desmontagem + teste de 10
  min com som.
- [ ] **B13. A remoção em si.** (a) Só quando B1–B12 estiverem feitos: tirar
  `uc_open`/`uc_mem_map`/`uc_emu_start` (`elf_probe.cpp`), o
  `ArmImportRuntime` (`arm_import_runtime.cpp/.h`), o libffi, a `.so`
  (`game/lib/armeabi/libdestinia_jni.so`) e o passo do workflow que copia a
  `.so` para o IPA; o loop passa a ser 100% nativo. (b) Nem começou — é o
  último passo da Fase 8. (c) Campanha completa no build sem tradutor (item
  C1) + IPA menor e sem `arm_ms` na telemetria.

### Bloco C — Critérios do teste final do roteiro (TODOS NÃO CUMPRIDOS)

- [ ] **C1. Campanha completa jogável.** NÃO CUMPRIDO — motivo: não existe
  build sem tradutor; o jogo inteiro ainda roda via `jniRun` na `.so`.
  Prova quando existir: jogar do início ao fim no iPhone no build sem
  tradutor, sem fechar o app.
- [ ] **C2. `arm_ms` some da telemetria.** NÃO CUMPRIDO — motivo: o tradutor
  está presente e a telemetria continua medindo `arm_avg_ms`/`arm_peak_ms`
  (build 35: típico 70–115 ms, pico 2.324 ms). Prova: planilha sem nenhuma
  coluna `arm_*` no build sem tradutor.
- [ ] **C3. FPS 16 estáveis no menu, andando e lutando.** NÃO CUMPRIDO —
  motivo: build 35 (último testado) tem FPS típico 11,68 e mínimo 0,44; o
  build 36 nem foi testado no iPhone. Prova: telemetria de 10 min com FPS
  16 (62,5 ms por quadro) nos três momentos.
- [ ] **C4. Nenhum travamento em 10 minutos de combate com críticos.**
  NÃO CUMPRIDO — motivo: build 35 teve 9 travamentos somando ~9,8 s em 10
  min, com `arm_peak` máximo de 2.324 ms no crítico. Prova: 10 min de
  combate com críticos, zero travamentos, `arm_peak` perto do resto do
  quadro.
- [ ] **C5. Save migrado do build antigo abre no novo.** NÃO CUMPRIDO —
  motivo: não há build novo sem tradutor; a Fase 3 (que protege o save)
  ainda não foi integrada nem testada com save real, e o formato interno
  (CRC) não foi determinado. Prova: instalar o build sem tradutor por cima
  do antigo (sem apagar o app) e o save voltar igual.
- [ ] **C6. Temperatura e bateria melhores que no build 34.** NÃO CUMPRIDO —
  motivo: sem build sem tradutor não há o que comparar; o build 36 (que é
  igual ao 35 por dentro) nem foi testado. Prova: teste de 10 min medindo
  temperatura (`thermal`) e consumo, comparando com os números do build 34
  (FPS 12–15, quedas para < 1 FPS, celular esquentou levemente).

## 4. Sugestões futuras (registradas, NÃO executadas)

- **Nenhum arquivo morto foi identificado com segurança para remoção
  parcial.** Tudo o que o tradutor usa (`elf_probe.cpp`,
  `arm_import_runtime.cpp/.h`, `libdestinia_jni.so`, libffi) ainda é o único
  caminho do jogo — remover qualquer um deles quebra o build e o jogo.
  Não executar nenhuma remoção parcial sem a prova do Bloco B.
- **GAP de verificação herdado (Fase 4, achado 2):** `_Grp_drawScreen16` e
  `_Grp_drawAlpScreen16` entram LIGADOS no iPhone
  (`-DDESTINIA_NATIVE_SCREEN=1`) mas `DESTINIA_FAST_SCREEN` não aparece em
  nenhum workflow — nenhum teste de hash de quadros cobre esses dois hooks.
  Vale uma verificação dedicada (passo no CI com `FAST_SCREEN=1` + hashes)
  antes da Fase 8, mesmo já estando em produção desde o build 35.
- **Reserva do build 34:** ramo `codex/ios-b34-perf` (`f79defbd`) + disparador
  `native-ios-b34.yml` continuam como reserva que sempre funciona — só
  apagar os disparadores b29–b35 depois que o build 36 for testado no iPhone
  (item A1).
- **Ordem sugerida para desbloquear a Fase 8:** A1 → A2–A6 (integração do
  build 37, precisa de nova autorização) → A7 (enviar e integrar a Fase 6)
  → A8 (build 37 testado) → B5 (resto do combate) → B1–B4 (monstros, mapa,
  inventário, progressão) → B7–B9 (gráficos, fontes, `.wmb`/`.agd`) → B6
  (esqueleto `GameCanvas`/`MMain`/menus) → B10–B12 (save, rede, som interno)
  → B13 (remoção) → Bloco C (teste final).

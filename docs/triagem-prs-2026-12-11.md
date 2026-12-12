# Triagem dos PRs abertos — 2026-12-11 (DES-1)

Triagem documental dos PRs abertos de `sugyua/destinia`, feita em 2026-12-11.
**Nenhum PR foi fechado nesta tarefa** — as classificações abaixo são
recomendação para decisão do Marcio. Evidência coletada via API do GitHub:
lista de PRs abertos, detalhe de cada PR (`mergeable_state`, base/head,
adições/remoções), lista de arquivos tocados de cada PR, commits recentes da
`main` e leitura pontual de arquivos da `main` (`VERSION`,
`common/auto_potion.h`, `.github/workflows/windows-candidate.yml`, listagem de
`docs/` e `.github/workflows/`; `ios/` **não existe** na `main`).

Contexto da `main` na data: `VERSION` = **0.17.4**; commit mais recente
`db2dcb9` (2026-12-07) "docs: acrescentar secao iOS nativo build 35 com
resultado do teste no iPhone". Datas abaixo são as da API (UTC).
`mergeable_state`: `dirty` = conflito com a base; `clean` = sem conflito com a
base (nos PRs empilhados a base **não** é a `main`); `unknown` = GitHub não
calculou; `unstable` = sem conflito, mas checks não verdes.

## Direção do projeto (lente PC × iOS)

Definido pelo Marcio em 2026-12-11: são **duas versões** — PC (este repo,
`destinia`) e iOS (`Destinia_IOS` / `Destinia_iOS_Builds`). Objetivo: iOS
**100% nativo** rodando no desempenho ideal de **16 fps** e, depois, receber
todas as novidades da versão PC (paridade PC → iOS). Cada PR abaixo também é
classificado por essa lente: (a) serve à nativização/performance 16 fps do
iOS; (b) é novidade do PC que depois precisa portar para o iOS; (c) superado.

### Onde mora hoje o código-fonte nativo do iOS (verificado / lacuna)

- **Não está na `main` deste repo**: a leitura de `ios/` na `main` retornou
  "path does not point to a file or directory".
- O código iOS nativo aparece nas **branches dos PRs #24/#26/#27/#28**, sob
  `ios/TCIProbe/` (`main.mm`, `elf_probe.cpp`, `arm_import_runtime.cpp`,
  telemetria etc.), empilhadas sobre `ios/unicorn-poc` (#24) e
  `codex/ios-diagnostico-botoes` (#26). Ou seja: a fonte nativa vive em
  branches não mergeadas deste repo, não numa branch principal.
- Os corpos dos PRs #26/#28 indicam que a **compilação/IPA** roda no repo
  privado `sugyua/Destinia_iOS_Builds` (GitHub Actions), com Bundle ID
  `com.destinia.tcidiagnostic` — build privado, não redistribuível.
- A `main` só **documenta** o iOS nativo (README, build 35 testado no iPhone
  em 2026-12-07, commit `db2dcb9`), sem conter o código.
- **Lacuna a confirmar**: qual branch/repo é a fonte canônica atual do iOS
  nativo pós-build 35 (a cadeia #24→#28 para no build 31, 2026-11-17), e se
  `Destinia_IOS` contém código nativo ou só o legado WebView. Não foi lido
  nesta triagem para não estourar o orçamento de chamadas.

## Resumo

| PR | Título | Autor | Draft | Base | Última atualização | Conflito c/ base | Classificação | Lente PC × iOS |
|---|---|---|---|---|---|---|---|---|
| #7 | Corrige o gatilho da auto-poção de PV | sugyua | sim | main | 2026-10-29 | unknown | **Fechar como superado** | (c) superado |
| #8 | Destinia 0.16.1: versão no menu e correção da auto-poção | sugyua | não | main | 2026-10-29 | unknown | **Fechar como superado** | (c) superado |
| #17 | Afasta rastreador de missoes da vida dos monstros no Zoom | sugyua | não | fix/autopotion-native-0174 | 2026-11-01 | **dirty (conflito)** | **Fechar como superado** | (c) superado |
| #18 | Atualiza INSTALL.md para 0.17.3 e expande triggers do CI | sugyua | não | main | 2026-11-01 | unstable (sem conflito) | **Manter / revisar** | infra PC; indireto p/ paridade |
| #21 | PC 0.17.5: titulos no menu original e teste do Fungo | sugyua | sim | main | 2026-11-03 | **dirty (conflito)** | **Revisar** (não fechar) | (b) novidade PC → portar depois |
| #24 | perf(ios): reduzir fila de imagens e diagnosticar travamentos da v0.5.4 | sugyua | sim | ios/unicorn-poc | 2026-11-16 | clean (vs base empilhada) | **Revisar / extrair** (DES-4) | (a) performance iOS 16 fps |
| #26 | diag(ios): watchdog independente para congelamentos — 0.5.5 Build 29 | sugyua | sim | codex/ios-diagnostico-botoes | 2026-11-16 | clean (vs base empilhada) | **Revisar / extrair** (DES-4) | (a) diagnóstico p/ 16 fps |
| #27 | diag(ios): identificar checkpoints ARM32 no relatório e separar atraso de próximo quadro | sugyua | sim | codex/ios-055-freeze-watchdog-b29 | 2026-11-16 | clean (vs base empilhada) | **Revisar / extrair** (DES-4) | (a) diagnóstico p/ 16 fps |
| #28 | diag(ios): Build 31 — telemetria aprofundada de quadros, filas UIKit e térmico | sugyua | sim | codex/ios-055-checkpoint-symbols-20261116 | 2026-11-17 | clean (vs base empilhada) | **Revisar / extrair** (DES-4) | (a) diagnóstico p/ 16 fps |

A lista atual confere com o backlog: exatamente os 9 PRs
#7, #8, #17, #18, #21, #24, #26, #27, #28, todos do autor `sugyua`.

## Evidência por PR

### #7 — Corrige o gatilho da auto-poção de PV → fechar como superado
- Draft, base `main`, head `fix/autopotion-50-percent` (`4862d0f`), +48/−9,
  5 arquivos, 2 commits, atualizado 2026-10-29, `mergeable_state=unknown`.
- Arquivos: `CHANGELOG.md`, `README.md`, `common/auto_potion.h`,
  `web/dist/auto-potion.mjs`, `web/tests/features-0110.test.mjs`. Diff lido:
  limiar 35%→50%, remove fallback de PV máximo, guards de PV cheio/ausente.
- **Superado por**: a `main` atual já tem `hpThresholdPercent = 50` em
  `common/auto_potion.h`, mas reescrito sobre o adaptador ARM32 verificado
  (commit `d0cceee`, 2026-11-06, "restore checked ARM auto-potion"), com
  offsets diferentes dos do PR e `enabled=false` por IDs placeholder. O PR
  parte de código que não existe mais nessa forma. Os trechos só-web do PR
  (`web/dist/auto-potion.mjs`, `web/tests/features-0110.test.mjs`) estão
  superados também pela decisão do Marcio (2026-12-11) de apagar a versão
  web — era só teste; a pasta `web/` deste repo será removida por frente
  separada (branch `muse/destinia/remover-versao-web`, PR próprio). Não
  propor tarefas para a versão web; o teste de regressão da auto-poção é o
  DES-10, no código nativo.

### #8 — Destinia 0.16.1: versão no menu e correção da auto-poção → fechar como superado
- Não-draft, base `main`, head `release/0161-menu-version` (`9152ef4`),
  +150/−25, 15 arquivos, 4 commits, atualizado 2026-10-29, `unknown`.
- Arquivos incluem `VERSION` (0.16.0→0.16.1), `common/version_stamp.h` (novo),
  `common/auto_potion.h` (mesmo diff do #7), `host/` e `host_zoom/`
  (CMake + main), `release/NOTAS_0.16.1.md`, testes.
- **Superado por**: `main` está em **0.17.4** (`VERSION` lido na `main`;
  commit `c27169d`, 2026-11-05, "Atualizacao do README para versao 0.17.4") —
  a release 0.16.1 e a correção de auto-poção já foram absorvidas/ultrapassadas
  (ver #7). Mergear regrediria versão e manifesto.

### #17 — Afasta rastreador de missões no Zoom → fechar como superado
- Não-draft, base empilhada `fix/autopotion-native-0174` (sobre o PR #15, já
  fora da lista de abertos), head `fix/zoom-quest-on-0174` (`c1c5f1b`),
  +13/−3, 4 arquivos, 1 commit, atualizado 2026-11-01, **`dirty` (conflito)**.
- Arquivos: `common/quest_tracker_ui.h`, `docs/VERIFICACAO_TRACKER_ZOOM.md`
  (novo), `release/manifest.json`, `tests/original_quest_cases.cpp`.
- **Superado por**: commits na `main` `bf75427` (2026-11-05, "mover
  QuestTracker para canto inferior esquerdo") e `0da9abb` (2026-11-07,
  "evitar sobreposicao do rastreador de missoes no zoom"), e
  `docs/VERIFICACAO_TRACKER_ZOOM.md` **já existe** na `main` (listagem de
  `docs/`). O problema foi resolvido por outra rota.

### #18 — INSTALL.md 0.17.3 + triggers do CI → manter / revisar
- Não-draft, base `main`, head `fix/docs-ci-0173` (`bb03b05`), +19/−8,
  2 arquivos (`.github/workflows/windows-candidate.yml`, `INSTALL.md`),
  1 commit, atualizado 2026-11-01, `unstable` (sem conflito; checks não verdes).
- **Não superado**: lido na `main`, `windows-candidate.yml` ainda só dispara
  em `push` para `release/v0.6-beta` (+ `workflow_dispatch`) — exatamente o
  problema que o PR corrige. É a base da tarefa DES-8.
- Revisão necessária antes do merge: atualizar a referência do `INSTALL.md`
  de 0.17.3 para a versão atual (0.17.4) e revalidar os triggers expandidos
  contra os workflows que surgiram depois (ex.: `verify-*.yml` na `main`).

### #21 — PC 0.17.5: títulos no menu original e teste do Fungo → revisar (não fechar)
- Draft, base `main`, head `fix/titulos-menu-original` (`b1dd1bd`),
  +1889/−102, **56 arquivos**, 2 commits, atualizado 2026-11-03,
  **`dirty` (conflito com a `main`)**.
- Arquivos: `common/title_menu_*.h` (novos), `common/titles.h`, `codex*.h`,
  `survival_host.h`, `safe_save.h`, hosts, `VERSION` (→0.17.5), ~20 testes.
- **Não superado**: a `main` segue em 0.17.4 e nenhum commit recente da `main`
  menciona títulos/Fungo; é funcionalidade PC ainda não entregue. O próprio
  corpo lista pendências (recompensa em memória em caso de encerramento,
  regras de Veterano/Mestre/Matador, CI pendente, validação em partida real).
- Próximo passo: rebase/resolver conflito sobre a `main` atual e tratar as
  pendências — PR grande, fatiar se possível. Lente: **(b) novidade do PC**
  que, depois de estabilizada, entra na fila de paridade PC → iOS.

### Cadeia iOS #24 → #26 → #27 → #28 → revisar / extrair (não fechar sem DES-4)
Todos draft, autor `sugyua`, `clean` **apenas contra a base empilhada** —
nenhum tem a `main` como base, e `ios/` não existe na `main`, portanto
"conflito com a main" não é calculável para eles; o merge direto não é o
caminho. São a única fonte versionada conhecida do código iOS nativo
(`ios/TCIProbe/`) e da instrumentação de performance.

- **#24** (base `ios/unicorn-poc`, head `perf/ios-054-frame-stall-telemetry-20261109`,
  `c9b21a3`, +105/−11, 5 arquivos, 8 commits, 2026-11-16): coalesce
  apresentações UIKit (máx. 1 `UIImage` pendente), reusa buffer de pixels,
  `@autoreleasepool` no tick, telemetria de stall; ritmo lógico de 16 Hz
  preservado. Medições reais citadas: 15,8 FPS cena leve, 13,9 FPS combate,
  travamento 1,3 FPS / pico 5.265 ms / térmico ALTO. Arquivos:
  `ios/TCIProbe/main.mm`, `frame_pacing.h` (+ teste), `DestiniaDiagnosticHUD.h`,
  workflow `ios-frame-stall-pr.yml`. Lente **(a)**: é a única mudança da cadeia
  que ataca performance de apresentação, não só diagnóstico.
- **#26** (base `codex/ios-diagnostico-botoes`, head
  `codex/ios-055-freeze-watchdog-b29`, `401177c`, +237/−11, 9 arquivos,
  12 commits, 2026-11-16): watchdog UIKit 500/2000/5000 ms, último
  `last_guest_entry_pc` via hooks seletivos, exportação de relatório mesmo com
  a fila de jogo presa. Build 29 de diagnóstico. Lente **(a)** diagnóstico.
- **#27** (base = head do #26, head `codex/ios-055-checkpoint-symbols-20261116`,
  `8bfce6f`, +91/−4, 5 arquivos, 7 commits, 2026-11-16): símbolos ELF dos
  8 checkpoints no relatório; separa `requested_ms=1000` (próximo quadro) do
  tempo do quadro atual. Lente **(a)** diagnóstico.
- **#28** (base = head do #27, head `codex/ios-056-deep-telemetry-b31-20261116`,
  `5d3c232`, +272/−7, 7 arquivos, 9 commits, 2026-11-17): histórico circular
  de 4096 quadros, histogramas P50/P95/P99, buffer de 2000 eventos
  WATCHDOG/SAMPLE, RAM/bateria/térmico. Build 31. Lente **(a)** diagnóstico.

- **Superados como build, não comprovadamente como código**: a `main`
  documenta **build 35** testado no iPhone (2026-12-07, `db2dcb9`), posterior
  aos builds 29–31 da cadeia — mas, sem o código do build 35 versionado numa
  branch principal conhecida, não dá para afirmar que watchdog/telemetria/
  coalescing já estão nele. Fechar a cadeia agora arrisca perder a única
  cópia da instrumentação.
- Próximo passo: **DES-4** — extrair métrica a métrica o que já está no
  código iOS atual / portar / descartar, confirmando antes onde mora a fonte
  do build 35 (lacuna acima). Só depois fechar os quatro como superados.

## Nota sobre a versão web e conflito com a frente de remoção

A versão web era só teste e será apagada (decisão do Marcio, 2026-12-11):
pasta `web/` deste repo, removida por frente separada na branch
`muse/destinia/remover-versao-web` com PR próprio. Nenhum repo será apagado
(`Destinia_IOS/Web/` é só `.keep`; `DestiniaIOS/` é o nativo). Esta triagem
não propõe tarefas para a versão web e toca um único arquivo novo em `docs/`,
sem editar `web/`, README ou workflows — sem conflito de arquivo esperado com
a frente de remoção. Se surgir conflito, registrar em vez de resolver na mão.

## Recomendação de ordem

1. Fechar como superados (decisão do Marcio): **#7, #8, #17** (os trechos
   só-web do #7/#8 caem junto com a remoção da versão web).
2. Revisar e mergear após ajuste: **#18** (DES-8; atualizar p/ 0.17.4).
3. Rebase + pendências: **#21** (novidade PC; paridade iOS depois).
4. Extrair antes de qualquer fechamento: **#24, #26, #27, #28** (DES-4),
   confirmando a fonte canônica do iOS nativo pós-build 35.

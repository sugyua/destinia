# CI do Destinia (DES-7, 2026-12-12)

Inventário gerado a partir dos 34 arquivos em `.github/workflows/` na `main`
(commit base `b908433`). Nenhum workflow foi alterado nesta tarefa; ela só
documenta o estado atual e as lacunas, para destravar a DES-8.

## O que roda automaticamente hoje

- **Pull requests para a `main`:** só dois workflows têm gatilho
  `pull_request` sem filtro de branch — `verify-codex-menu.yml`
  (jobs `regression-portable` + `windows`, com filtro de `paths` cobrindo
  `launcher/`, `scripts/`, `tests/`, `host/`, `host_zoom/`, `common/`,
  `VERSION`, `release/`) e `verify-catalog-regression.yml` (só quando
  `common/weapons_catalog*.h` ou o teste do catálogo mudam).
  Um PR que só mexa em `ios/`, `docs/` ou outros caminhos fora desses
  filtros **não dispara CI nenhum**.
- **Push na `main`:** `verify-codex-menu.yml`, `verify-catalog-regression.yml`,
  `verify-launchers.yml`, `organize-releases.yml`, `publish-launcher-fix.yml`
  e `release-assets.yml` (os três últimos publicam/organizam artefatos, não
  testam).
- **iOS:** nenhum workflow compila o iOS em PR ou push para a `main`. O build
  da build 47 (`ios-b45-candidate.yml`) só dispara em push na branch
  `codex/ios-b47-frame-timing` ou manualmente; a validação de PR iOS
  (`ios-frame-stall-pr.yml`) só vale para PRs contra `ios/unicorn-poc`.
  Os demais workflows iOS disparam em branches `codex/...`/`ios/unicorn-poc`
  específicas ou manualmente.
- **Releases/publicação:** 16 workflows são de release/publicação, quase todos manuais
  (`workflow_dispatch`), um por versão/correção (0.7 até 0.9.7, prévias e
  pacotes avulsos). Não há um workflow de release parametrizado único.

## Lacunas (entrada para a DES-8 e seguintes)

1. PR para a `main` mexendo só em `ios/` não tem CI — justamente a frente
   prioritária (iOS nativo, meta de 16 fps). Recomendado: workflow de
   sintaxe/build iOS em PR com `paths: ios/**`, reaproveitando os jobs de
   `ios-frame-stall-pr.yml`/`ios-deep-telemetry-ci.yml`.
2. Vários gatilhos apontam para branches antigas de experimento
   (`codex/ios-055-*`, `codex/ios-056-*`, `codex/ios-b45-u4-staging`,
   `release/v0.6-beta`): se as branches não existem mais, esses workflows
   só rodam manualmente. Vale confirmar e arquivar os mortos.
3. Workflows de release por versão acumulam duplicação (16 arquivos
   `release-*.yml`/`publish-*.yml` parecidos). Um workflow parametrizado
   por versão reduziria manutenção — mudança maior, fora do escopo da DES-7.
4. Sem cache/artefato compartilhado documentado entre `windows` e
   `regression-portable`; cada run recompila do zero (custo de minutos).

## Tabela completa (34 workflows)

| Arquivo | Nome | Gatilhos | Jobs |
|---|---|---|---|
| `candidate-artifacts.yml` | Guardar candidata Windows para download | workflow_dispatch; push (release/v0.6-beta) [paths] | `preserve` |
| `ios-arm32-tests.yml` | Destinia ARM32 Emulator Tests | push (ios/unicorn-poc) [paths]; workflow_dispatch | `arm32-regression` |
| `ios-b45-candidate.yml` | Destinia iOS Build 47 experimental | push (codex/ios-b47-frame-timing) [paths]; workflow_dispatch | `validate`, `build-ipa` |
| `ios-b45-staging-smoke.yml` | Destinia U4 U5 staging smoke tests | push (codex/ios-b45-u4-staging); workflow_dispatch | `smoke` |
| `ios-checkpoint-diagnostic-regression.yml` | iOS checkpoint diagnostic regression | push (codex/ios-055-checkpoint-symbols-20261116) [paths]; workflow_dispatch | `ios-checkpoint-syntax` |
| `ios-deep-telemetry-ci.yml` | iOS Build 31 deep telemetry regression | push (codex/ios-056-deep-telemetry-b31-20261116) [paths]; workflow_dispatch | `ios-arm64-syntax` |
| `ios-device-diagnostics.yml` | iOS Device Diagnostics | push (ios/unicorn-poc, codex/ios-055-diagnostico, codex/ios-diagnostico-exportavel, codex/ios-diagnostico-botoes) [paths]; workflow_dispatch; workflow_call | `ios-diagnostics` |
| `ios-frame-stall-pr.yml` | iOS frame-stall PR validation | pull_request (ios/unicorn-poc) [paths]; workflow_dispatch | `ios-objective-cpp` |
| `ios-gameplay-profiler.yml` | Destinia ARM32 Gameplay Profiling | push (ios/unicorn-poc) [paths]; workflow_dispatch | `menu-navigation-profile` |
| `ios-libffi-test.yml` | iOS ARM64 - libffi Test | workflow_dispatch | `build-libffi` |
| `ios-stage-navigation.yml` | Destinia ARM32 Stage Navigation | push (ios/unicorn-poc) [paths]; workflow_dispatch | `stage-probe` |
| `ios-unicorn-smoke.yml` | iOS Unicorn Smoke Test | workflow_dispatch | `unicorn-smoke` |
| `obsidian-source-backup.yml` | Destinia Obsidian source backup | push (ios/unicorn-poc) [paths]; workflow_dispatch | `export-source` |
| `organize-releases.yml` | Organizar releases Beta por lancamento | workflow_dispatch; push (main) [paths] | `organize` |
| `publish-codex-fix2.yml` | Publicar pacotes verificados da correcao Codex e camera 0.7 | workflow_dispatch | `upload` |
| `publish-codex-imagens.yml` | Publicar pacote verificado do Codex com imagens | workflow_dispatch | `publish` |
| `publish-launcher-fix.yml` | Anexar pacotes da correcao de abertura 0.7 | workflow_dispatch; push (main) [paths] | `upload` |
| `release-0.7.yml` | Compilar testar e publicar Destinia 0.7 Beta | workflow_dispatch | `windows` |
| `release-0.8.yml` | Publicar Destinia 0.8 Beta | workflow_dispatch | `windows` |
| `release-0.9.1.yml` | Publicar Destinia 0.9.1 Beta | workflow_dispatch | `publish` |
| `release-0.9.2.yml` | Publicar Destinia 0.9.2 Beta | workflow_run | `publish` |
| `release-0.9.3.yml` | Publicar Destinia 0.9.3 Beta | workflow_dispatch | `publish` |
| `release-0.9.4.yml` | Publicar Destinia 0.9.4 Beta | workflow_dispatch | `publish` |
| `release-0.9.5.yml` | Publicar Destinia 0.9.5 Beta | workflow_dispatch | `publish` |
| `release-0.9.6.yml` | Publicar Destinia 0.9.6 Beta | workflow_dispatch | `publish` |
| `release-0.9.7.yml` | Publicar Destinia 0.9.7 Beta | workflow_dispatch | `publish` |
| `release-0.9.yml` | Publicar Destinia 0.9 Beta | workflow_dispatch | `windows` |
| `release-091-dev1.yml` | Publicar previa tecnica 0.9.1 dev1 | workflow_dispatch | `publish` |
| `release-assets.yml` | Anexar ZIPs das releases | workflow_dispatch; push (main, release/v0.4-beta) [paths] | `upload` |
| `release-controls-fix1.yml` | Publicar correcao controles PC 0.9 | workflow_dispatch | `publish` |
| `verify-catalog-regression.yml` | Destinia weapon catalog regression | pull_request [paths]; push (main) [paths] | `catalog-cpp-regression` |
| `verify-codex-menu.yml` | Verificar hosts e pacotes do Destinia | workflow_dispatch; pull_request [paths]; push (main) [paths] | `regression-portable`, `windows` |
| `verify-launchers.yml` | Verificar inicializadores e diagnostico Windows | workflow_dispatch; push (main) [paths] | `windows` |
| `windows-candidate.yml` | Compilar e testar candidata Windows | workflow_dispatch; push (release/v0.6-beta) [paths] | `windows` |

`[paths]` = gatilho com filtro de caminhos; branches entre parênteses são o
filtro de branch do gatilho. Runners usados no conjunto: `windows-2022` (6
jobs), `macos-15` (10), `ubuntu-latest`/`ubuntu-24.04`/`ubuntu-24.04-arm`
(20).

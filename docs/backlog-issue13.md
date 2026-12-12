# Backlog atômico da issue #13 — Estabilização do Destinia

Quebra da issue #13 ("[Codex] Estabilização do Destinia — auto-poção, saves,
documentação, CI e paridade", aberta em 2026-10-31) em tarefas atômicas, com
estado e evidência conferidos na `main` em 2026-12-12 (tarefa DES-21 do ciclo
de melhorias; dependências DES-1, DES-7 e DES-9 concluídas).

Legenda: **feito** = evidência na main/CI; **parcial** = parte entregue,
resto nomeado; **pendente** = sem evidência de entrega; **obsoleto** = o
contexto mudou e o item não se aplica mais como escrito.

## P0 — Integridade da auto-poção

| # | Tarefa atômica | Estado | Evidência |
| --- | --- | --- | --- |
| 13.1 | Corrigir gatilho da auto-poção de PV no PC (limiar e PV máximo) | feito | `common/auto_potion.h` na main: limiar 50%, sem fallback que lia a palavra vizinha como PV máximo, guarda de PV cheio; PRs #7/#8 fechados como superados (`docs/des-10-regressao-auto-pocao-2026-12-12.md`) |
| 13.2 | Regressões nomeadas do bug original (50% exatos, 51%, PV cheio, máximo ausente) | feito | `tests/auto_potion_safe_cases.cpp` (códigos 20–24), prova por mutação local, roda no job `regression-portable` via `tests/test_auto_potion.py` (PR #44) |
| 13.3 | Cobertura de estoque zero / item desconhecido / consumo válido no fluxo ARM | parcial | Existem `tests/auto_potion_arm_native.cpp`, `tests/test_auto_potion_arm.py` e casos nativos; a matriz completa estoque×item×PV/PM pedida na issue não está documentada como executada |
| 13.4 | Auto-poção na Web (cura sem debitar item) | obsoleto | A versão Web foi removida da main (PR #34); restam só `tools/web-server.mjs` e planos históricos em `docs/` |

## P1 — Saves e recuperação

| # | Tarefa atômica | Estado | Evidência |
| --- | --- | --- | --- |
| 13.5 | Cobertura transacional de `safe_save` (commit, abort, interrupção, journal) | feito | `tests/test_safe_save.py` + `tests/safe_save_cases.cpp` / `safe_save_host_cases.cpp` |
| 13.6 | Round-trip completo salvar → fechar processo → carregar → comparar, fixture sintética | feito | `tests/test_save_roundtrip.py` + `tests/save_roundtrip_cases.cpp`, ligado no CI `verify-codex-menu` (PR #45, `docs/des-11-roundtrip-saves-2026-12-12.md`) |
| 13.7 | Matriz de falhas: truncado/corrompido, falha de escrita, duas instâncias, ACK inválido | parcial | Round-trip e safe_save cobrem interrupção/journal e 2 gerações com CAS; truncamento, duas instâncias simultâneas e ACK inválido não têm caso nomeado |
| 13.8 | Respostas de save Web (0.17.2) e sincronização PC/Web | obsoleto | Web removida (PR #34); nenhuma sincronização PC/Web prometida na documentação atual |
| 13.9 | Documentação de saves | feito | `docs/SAVES_E_LOGS.md` e `docs/in-progress/2026-10-23-save-transactions.md` |

## P1 — Coerência de documentação e entrega

| # | Tarefa atômica | Estado | Evidência |
| --- | --- | --- | --- |
| 13.10 | Fonte única de versão/status no README | feito | Seção "Status atual (fonte única)": PC 0.17.4 Beta × iOS 0.5.7 build 47 (PR #46) |
| 13.11 | README e CHANGELOG fatiados sem perda | feito | README 78.953 → 15.444 bytes (PR #47); CHANGELOG 73.046 → 2.793 bytes com arquivo em `docs/changelog/` (PR #48) |
| 13.12 | Atualizar `INSTALL.md` (ainda apresenta 0.9.2) para a versão atual | **pendente** | Conferido em 2026-12-12: título e pacotes do `INSTALL.md` citam 0.9.2 Beta, enquanto `VERSION` = `0.17.4`, `release/manifest.json` = `0.17.4` e o README aponta a release `v0.17.4-beta`. É a pendência mais visível desta issue |
| 13.13 | Procedimentos Windows/Zoom conferidos | parcial | `.bat` padronizados com ajuda e códigos de saída (PR #50) e equivalentes `.ps1` de Compilar/Testar (PR #52); campanha manual no Windows segue pendente (o próprio INSTALL.md a registra) |

## P2 — CI/CD e dependências

| # | Tarefa atômica | Estado | Evidência |
| --- | --- | --- | --- |
| 13.14 | Documentar o CI (workflows, gatilhos, o que roda em PR) | feito | `docs/ci.md` (PR #40): 34 workflows; PR para a main dispara `verify-codex-menu` (paths) e `verify-catalog-regression` |
| 13.15 | Triggers do `windows-candidate` em PR/push da main | feito | PR #42 mergeado com CI verde de ponta a ponta, incluindo empacotamento com launchers compilados no job |
| 13.16 | Suítes do CI Windows verdes na main | feito | PR #36 reduziu as 7 suítes falhando a zero; `regression-portable` verde |
| 13.17 | Auditoria de permissões de escrita e pinagem de ações (tag × SHA) dos 34 workflows | pendente | `docs/ci.md` mapeia gatilhos, mas não há auditoria de `permissions:`/pinagem registrada; 16 workflows de release/publicação quase todos manuais |
| 13.18 | CI de compilação iOS em PR para a main | pendente | Nenhum workflow compila iOS em PR/push para a main (builds iOS só em branches de experimento/manual) — registrado na DES-7 |
| 13.19 | Artefatos sem arquivos de terceiros/chaves/saves | parcial | Inventário de binários (PR #39): `release/` só notas + `manifest.json`; `.gitignore` auditado (PR #41). Sem verificação automatizada de conteúdo de artefato |

## P2 — Paridade e acessibilidade

| # | Tarefa atômica | Estado | Evidência |
| --- | --- | --- | --- |
| 13.20 | Matriz de paridade PC × iOS | parcial | Análise de paridade de 2026-12-11: nenhuma expansão do PC ligada no iOS; iOS build 35 medido a 11,68 fps típicos (meta 16). Matriz datada e versionada no repo ainda não existe (tarefa DES-20) |
| 13.21 | Divergências host normal × Zoom classificadas | pendente | Sem documento de classificação; hosts seguem como `host/` e `host_zoom/` separados |
| 13.22 | Acessibilidade Web (teclado, Escape, foco, zoom 200%) | obsoleto | Web removida da main (PR #34) |
| 13.23 | Baseline de desempenho comparável | parcial | Baseline iOS existe (build 35: 11,68 fps, `arm_peak` 2.324 ms, `docs/des-2-reconciliacao-fps-ios-2026-12-11.md`); sem baseline PC equivalente registrado |

## Leitura do conjunto

- Dos 23 itens atômicos: 10 feitos, 6 parciais, 4 pendentes e 3 obsoletos
  (13.4/13.8/13.22 são o mesmo fato — a remoção da Web — visto de três
  ângulos da issue original).
- Pendências acionáveis, em ordem sugerida: **13.12** (INSTALL.md 0.9.2 →
  0.17.4, pequeno e visível), **13.17** (auditoria de permissões/pinagem),
  **13.18** (CI iOS em PR), **13.21** (divergências normal × Zoom).
- A issue #13 continua aberta como rastreador; fechar ou reescrever o corpo
  dela a partir desta tabela é decisão do Marcio. Recomendado: manter aberta
  até 13.12 sair, depois fechar apontando para este documento — o restante
  já vive em tarefas próprias do backlog de melhorias.

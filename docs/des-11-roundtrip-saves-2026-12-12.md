# DES-11 — Teste round-trip de saves (2026-12-12)

Aceite da tarefa: salvar → carregar → comparar verde no CI, com fixture
sintética < 100 KB. Dependência DES-9 (inventário de `tests/`) concluída.

## O que faltava

A camada transacional já tinha cobertura (`test_safe_save.py`: commit,
abort, interrupção de processo, recuperação do journal) e cada sidecar
tinha casos próprios, mas nenhum teste fazia o ciclo inteiro de uma
partida: gravar todos os arquivos, **fechar o processo**, reabrir a
pasta e conferir que o estado carregado é exatamente o que foi salvo —
a lacuna registrada na DES-9 como "round-trip completo de save".

## O teste

- `tests/save_roundtrip_cases.cpp` — dois modos, um processo por etapa:
  - `write`: grava `save0.dat` (8 KiB) e `save1.dat` (4 KiB) binários
    determinísticos (incluindo bytes `0x00`/`0xff`) pela
    `SaveTransaction`, a mesma camada que o host usa para os arquivos
    opacos do ARM, e os sidecars pelos stores reais:
    `progression-v1.txt`, `survival-v1.txt`, `economy-v1.txt` e
    `inventory-protect-v1.txt`, com estado não trivial (dois
    personagens, onda 25 com título, kill de boss, missão concluída,
    item protegido).
  - `read`: processo novo, `recover()` do journal, lê os `.dat` pela
    transação e carrega cada sidecar pelo seu `load`, comparando bytes
    e `encode()` com o estado esperado.
  - Duas gerações: a segunda sobrescreve a primeira (bytes e campos
    diferentes, CAS dos stores de progressão/survival com o snapshot
    anterior), provando que salvar por cima de uma partida existente
    também faz round-trip.
- `tests/test_save_roundtrip.py` — compila o caso, roda
  write/read das duas gerações em processos separados, exige que não
  sobre pasta `.transaction`, que só existam os arquivos esperados
  (mais os `.lock` dos stores) e que a fixture total fique < 100 KB
  (na prática ~13 KB). Nenhum save real é lido; tudo é gerado em
  diretório temporário.
- CI: ligado no `verify-codex-menu.yml` nos dois jobs que já rodam os
  testes de save — `regression-portable` (Ubuntu) e a lista de suítes
  do job `windows`.

## Limites honestos

- Os `saveN.dat` do jogo são opacos para o host (formato do ARM); o
  round-trip prova preservação byte a byte pela camada de gravação,
  não a semântica interna do save nativo — essa só um teste com a
  biblioteca original carregada provaria.
- Sidecars fora deste ciclo: codex e bounties têm cobertura própria
  (`test_codex*`, `test_regression_economy_saves.py`); incluí-los aqui
  duplicaria sem ganho.

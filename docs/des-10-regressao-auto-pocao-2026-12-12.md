# DES-10 — Teste de regressão da auto-poção (2026-12-12)

## Contexto

Os PRs #7 e #8 corrigiam o gatilho da auto-poção de PV e foram fechados
como superados; a correção vigente está em `common/auto_potion.h` na main
(limiar de 50%, sem fallback que lia a palavra vizinha como PV máximo e com
guarda de PV cheio). Já existia cobertura em
`tests/auto_potion_safe_cases.cpp`, executada no CI pelo job
`regression-portable` de `.github/workflows/verify-codex-menu.yml`
(`test_auto_potion.py`), mas sem casos nomeados para o bug original.

## O que foi adicionado

Casos explícitos (códigos de saída 20–24) em
`tests/auto_potion_safe_cases.cpp`:

- limiar padrão de PV é 50%;
- 50% exatos (500/1000) consome poção;
- 51% (510/1000) não consome;
- PV cheio (1000/1000, limiar padrão) não consome;
- PV máximo ausente (0) com palavras vizinhas valendo 1 não consome —
  a vizinha não vira PV máximo.

## Evidência (mutação, local)

Compilado com `g++ -std=c++17 -O0 tests/auto_potion_threshold_cases.cpp`:

- código atual: exit 0 (passa);
- mutação limiar 50 → 35 (pré-correção): exit 1 (falha);
- mutação removendo a guarda `curHp<maxHp` do PV: exit 9 (falha).

Ou seja: o teste falha no comportamento pré-correção dos PRs #7/#8 e passa
no atual, como pede o aceite da DES-10. Nenhum código de produção mudou.

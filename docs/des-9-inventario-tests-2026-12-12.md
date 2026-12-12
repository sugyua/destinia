# DES-9 — Inventário de `tests/` e comando único (2026-12-12)

Inventário somente leitura da suíte de testes do Destinia na `main`
(commit `a69b4e2`), com o comando único para rodá-la e o mapa das áreas
sem cobertura automática. Nada foi removido ou alterado nos testes.

## Comando único

```bash
python -m unittest discover -s tests -p "test_*.py" -v
```

Não há `conftest.py`, `pytest.ini` nem `pyproject.toml`: a suíte é
`unittest` puro. Cada arquivo `tests/test_*.py` é um invólucro que
compila um ou mais casos C++ de `tests/*_cases.cpp` / `*_native.cpp`
com `g++ -std=c++17` numa pasta temporária e executa o binário —
nunca lê save pessoal (dados sintéticos).

Pré-requisitos para a suíte completa: Python 3, `g++`, e para os
testes que exercitam o jogo de verdade, SDL2/SDL2_mixer, Unicorn,
zlib e os dados originais em `game/`. Sem essas dependências os
testes correspondentes se pulam sozinhos (`skipped`), não falham.

Os 8 testes PowerShell (`tests/test_*.ps1`) são Windows-only e rodam
à parte; o roteiro manual/diagnóstico continua sendo
`Testar Destinia.bat` → `diagnostico/test_suite.ps1`
(ver `diagnostico/COMO_TESTAR.md`), que exige os executáveis
compilados e não faz parte desta suíte automática.

## Contagem (2026-12-12, `main` a69b4e2)

| Item | Quantidade |
|---|---|
| Arquivos em `tests/` | 115 |
| Casos C++ (`*.cpp`, 68 com `int main`) | 69 |
| Invólucros Python (`test_*.py`) | 38 |
| Métodos de teste Python (`def test_`) | 81 |
| Testes PowerShell (`test_*.ps1`, Windows) | 8 |

Execução local do comando único num ambiente Linux sem SDL2/Unicorn
nem dados originais (2026-12-12): **81 testes em 31 s — 34 sem erro
nem skip, 43 pulados por dependência ausente e 4 erros**, todos os 4 por
`pkg-config` não encontrar `sdl2`/`unicorn`/`zlib` naquele ambiente
(`test_loot_economy`, `test_preferences`, 2× `test_text_labels`) —
ou seja, falta de pré-requisito, não falha de lógica. Com as
dependências instaladas esses 4 devem rodar; confirmar no Windows
do Marcio ou num runner com SDL2/Unicorn.

## O que o CI roda hoje (e o que não roda)

- `windows-candidate.yml` (PR/push desde a DES-8): só 6 dos 38
  arquivos Python (`test_runtime`, `test_preferences`,
  `test_preferences_host`, `test_difficulty`, `test_difficulty_arm`,
  `test_package_windows`) e 5 dos 8 PowerShell.
- `verify-catalog-regression.yml`: compila e roda direto
  `weapons_catalog_test.cpp` e `weapons_catalog_ui_test.cpp`
  (por caminho alterado).
- Os outros ~32 arquivos Python — incluindo auto-poção e saves —
  **não rodam em nenhum CI de PR**; só quando alguém executa o
  comando único localmente. Ligar a suíte inteira (ou ao menos os
  testes sem dependência de dados originais) num workflow é o
  próximo passo natural (relacionado à DES-21).

## Áreas mapeadas

Cobertas por teste automático (amostra pelo nome do invólucro):
auto-poção (`test_auto_potion`, `test_auto_potion_arm` + 5 casos
C++), saves transacionais (`test_safe_save`, `test_save_modes`,
`test_regression_economy_saves`), economia/loot, codex, dificuldade,
inventário, preferências, progressão, empacotamento Windows/release,
touch, zoom/câmera, rótulos de texto PT.

Sem cobertura automática identificada neste inventário:

- **iOS nativo**: `ios/tests/` tem 1 arquivo e nenhum workflow de PR
  compila o iOS (ver `docs/ci.md`, DES-7) — desempenho (16 fps) e
  paridade PC→iOS seguem sem teste automático.
- **Round-trip completo de save** (salvar→fechar→carregar→comparar
  estado do jogo): há testes da camada transacional, mas não do
  ciclo inteiro — é a DES-11.
- **Regressão histórica da auto-poção** (falhar no código
  pré-correção dos PRs #7/#8): os testes atuais cobrem o
  comportamento novo; a demonstração antes/depois é a DES-10.
- **Hosts** (`host/`, `host_zoom/`): cobertos só indiretamente pelos
  casos C++ e pelo roteiro manual de diagnóstico; sem suíte própria.
- **Launcher** (`launcher/`): só `test_launchers.ps1` (Windows, fora
  do CI de PR).

## Próximos passos sugeridos

1. DES-10 e DES-11 (destravadas por este inventário).
2. Workflow de PR rodando o comando único com SDL2/Unicorn/zlib
   instalados, para os 81 testes (menos os que exigem dados
   originais) rodarem a cada PR.

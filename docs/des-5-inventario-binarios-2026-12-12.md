# DES-5 — Inventário de binários e arquivos grandes (2026-12-12)

Fonte: árvore recursiva da `main` via API do GitHub em 2026-12-12, tree `ef22b757ea77e8d6b663e5cc06086e88d24c3a63` (sem truncamento). Reproduzir localmente com `python scripts/inventario_binarios.py .` num checkout da main. Nada foi removido, movido ou reescrito nesta tarefa.

## Resumo

- Arquivos versionados: **1422**, total **13614584 bytes (12.98 MiB)** na árvore atual.
- Arquivos > 1 MiB: **1** (1436487 bytes).
- Arquivos > 512 KiB: 3 (2830865 bytes, 2.70 MiB).
- Arquivos > 256 KiB: 10 (5479630 bytes, 5.23 MiB).
- Arquivos > 100 KiB: 18 (6908480 bytes, 6.59 MiB).
- Tamanho do repositório reportado pela API: 14.039 KB, compatível com a árvore atual — não há um binário gigante escondido na `main` de hoje. Histórico antigo não foi auditado nesta tarefa (isso seria varredura de histórico, decisão separada).

## Arquivos > 1 MiB

| Bytes | MiB | Caminho |
|---:|---:|---|
| 1436487 | 1.37 | `ios/AppIcons/AppIcon1024x1024.png` |

O único arquivo acima de 1 MiB é o ícone 1024×1024 do app iOS. Otimizar/recomprimir é possível, mas é decisão visual do Marcio; não foi alterado.

## 30 maiores arquivos

| Bytes | Caminho |
|---:|---|
| 1436487 | `ios/AppIcons/AppIcon1024x1024.png` |
| 849650 | `ios/TCIProbe/test_vectors_u3.txt` |
| 544728 | `game/res/raw/bg107.mp3` |
| 512963 | `game/res/raw/bg103.mp3` |
| 461554 | `game/res/raw/bg101.mp3` |
| 439821 | `game/res/raw/bg106.mp3` |
| 325300 | `game/res/raw/bg102.mp3` |
| 316820 | `game/classes.dex` |
| 308163 | `game/res/raw/bg105.mp3` |
| 284144 | `game/lib/armeabi/libdestinia_jni.so` |
| 256754 | `game/res/raw/bg100.mp3` |
| 243571 | `game/res/drawable-hdpi/grade.png` |
| 240077 | `game/res/drawable-hdpi/grade_en.png` |
| 192807 | `game/res/raw/bg104.mp3` |
| 143729 | `game/assets/effect_total.wmb` |
| 121604 | `docs/FASES-NOTURNO.md` |
| 115543 | `host_zoom/main.cpp` |
| 114765 | `ios/TCIProbe/arm_import_runtime.cpp` |
| 89208 | `host/main.cpp` |
| 83821 | `game/assets/m0_obj.wmb` |
| 80520 | `ios/AppIcons/AppIcon60x60@3x.png` |
| 78160 | `README.md` |
| 75660 | `docs/README_HISTORICO_2026-11-01.md` |
| 73046 | `CHANGELOG.md` |
| 67254 | `ios/TCIProbe/portuguese_text.h` |
| 67243 | `common/portuguese_text.h` |
| 64588 | `game/assets/gvimg.wpn` |
| 64250 | `game/assets/dlgillu0.wmb` |
| 63042 | `game/assets/title.wmb` |
| 62166 | `ios/TCIProbe/destinia_monsters.cpp` |

Leitura: depois do ícone, o peso está em áudio do jogo (`game/res/raw/bg*.mp3`), vetores de teste iOS (`ios/TCIProbe/test_vectors_u3.txt`), binários do jogo original (`game/classes.dex`, `game/lib/armeabi/libdestinia_jni.so`) e documentação monolítica (`docs/FASES-NOTURNO.md`, `README.md`, `CHANGELOG.md` — fatiar é DES-13/DES-14). Assets de terceiros são matéria do DES-3, não deste inventário.

## Por pasta de topo

| Pasta | Arquivos | Bytes | MiB |
|---|---:|---:|---:|
| `game` | 888 | 7343657 | 7.00 |
| `ios` | 81 | 3482141 | 3.32 |
| `docs` | 120 | 1045969 | 1.00 |
| `common` | 77 | 534282 | 0.51 |
| `tests` | 115 | 365558 | 0.35 |
| `(raiz)` | 20 | 188973 | 0.18 |
| `.github` | 34 | 145363 | 0.14 |
| `host_zoom` | 2 | 116909 | 0.11 |
| `scripts` | 26 | 91273 | 0.09 |
| `host` | 2 | 90574 | 0.09 |
| `release` | 37 | 88061 | 0.08 |
| `diagnostico` | 5 | 51435 | 0.05 |
| `tools` | 11 | 50747 | 0.05 |
| `Claude` | 3 | 16075 | 0.02 |
| `launcher` | 1 | 3567 | 0.00 |

## Por extensão (15 maiores)

| Extensão | Arquivos | Bytes | MiB |
|---|---:|---:|---:|
| `.mp3` | 8 | 3042090 | 2.90 |
| `.png` | 20 | 2175045 | 2.07 |
| `.wmb` | 418 | 1417215 | 1.35 |
| `.md` | 168 | 1334216 | 1.27 |
| `.cpp` | 102 | 1034585 | 0.99 |
| `.txt` | 6 | 858930 | 0.82 |
| `.h` | 102 | 766411 | 0.73 |
| `.wpn` | 52 | 514112 | 0.49 |
| `.ogg` | 27 | 381041 | 0.36 |
| `.dex` | 1 | 316820 | 0.30 |
| `.so` | 1 | 284144 | 0.27 |
| `.mpd` | 172 | 219750 | 0.21 |
| `.agd` | 132 | 196831 | 0.19 |
| `.py` | 57 | 165424 | 0.16 |
| `.yml` | 34 | 145363 | 0.14 |

## `release/` arquivo a arquivo (37 arquivos, 88061 bytes)

Só notas de release em Markdown e o `manifest.json` — nenhum binário de release versionado aqui.

| Bytes | Caminho |
|---:|---|
| 8794 | `release/manifest.json` |
| 5583 | `release/NOTAS_0.11.0.md` |
| 3822 | `release/NOTAS_0.7_CODEX_IMAGENS.md` |
| 3676 | `release/NOTAS_0.9.md` |
| 3644 | `release/NOTAS_0.8.md` |
| 3622 | `release/NOTAS_0.6.md` |
| 3188 | `release/NOTAS_0.3.md` |
| 2801 | `release/NOTAS_0.9.1.md` |
| 2694 | `release/NOTAS_0.7.md` |
| 2655 | `release/NOTAS_0.10.3.md` |
| 2596 | `release/NOTAS_0.7_FIX1.md` |
| 2581 | `release/NOTAS_0.9.9.md` |
| 2569 | `release/NOTAS_0.9.1_DEV1.md` |
| 2360 | `release/NOTAS_0.10.md` |
| 2352 | `release/NOTAS_0.9.8.md` |
| 2236 | `release/NOTAS_0.9_CONTROLES_FIX1.md` |
| 2227 | `release/NOTAS_0.9.3.md` |
| 2117 | `release/NOTAS_0.5.md` |
| 2029 | `release/NOTAS_0.10.2.md` |
| 2009 | `release/NOTAS_0.12.0.md` |
| 1984 | `release/NOTAS_0.2.md` |
| 1909 | `release/NOTAS_0.10.1.md` |
| 1798 | `release/NOTAS_0.9.7.md` |
| 1789 | `release/NOTAS_0.4.md` |
| 1729 | `release/NOTAS_0.9.2.md` |
| 1631 | `release/NOTAS_0.9.6.md` |
| 1553 | `release/NOTAS_0.9.5.md` |
| 1552 | `release/NOTAS_0.16.0.md` |
| 1548 | `release/NOTAS_0.9.4.md` |
| 1516 | `release/NOTAS_0.16.1.md` |
| 1434 | `release/NOTAS_0.12.1.md` |
| 1336 | `release/NOTAS_0.17.4.md` |
| 1245 | `release/NOTAS_0.17.2.md` |
| 1058 | `release/NOTAS_0.17.0.md` |
| 929 | `release/NOTAS_0.17.1.md` |
| 906 | `release/NOTAS_0.15.0.md` |
| 589 | `release/NOTAS_0.17.3.md` |

## Conclusão / próximo passo

- Critério DES-5 cumprido: script reproduzível em `scripts/inventario_binarios.py`, arquivos >1 MB listados e `release/` detalhado arquivo a arquivo.
- Nenhuma remoção recomendada como urgente: a árvore atual é pequena (~13 MiB). Candidatos futuros, só com decisão do Marcio: recomprimir o ícone 1024, mover vetores de teste grandes para fixture comprimida e fatiar docs monolíticas (DES-13/DES-14).
- Pré-condição do DES-3 (licença/terceiros) atendida no que depende de inventário de binários.

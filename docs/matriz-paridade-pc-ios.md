# Matriz de paridade PC × iOS — Destinia (DES-20)

**Data:** 2026-12-12 (America/Sao_Paulo) · **Ligação:** issue #13
(estabilização/paridade) e issue #25 (FPS iOS).
**Direção:** PC = este repositório (`VERSION=0.17.4`); iOS nativo =
`ios/` neste repositório (build 47 oficializada na `main` em
2026-12-12, PR #37; builds 48–50 publicadas depois — fonte além da
`main` **não verificada** nesta matriz). Meta: iOS 100% nativo a
16 fps estáveis, depois portar as novidades do PC.
**Método:** leitura da árvore/arquivos da `main` e dos documentos
citados; nenhuma célula afirma paridade sem fonte. Atualiza a análise
de 2026-12-11, quando o iOS ainda vivia fora da `main`.

Legenda: ✅ paridade · 🟡 parcial/equivalente · ❌ ausente no iOS ·
⚪ específico de plataforma · ❓ não verificado.

## Conclusão em uma frase

O iOS nativo roda o jogo original Android 1.0.6 (ARM32 via Unicorn
TCI) com host próprio (PT-BR, controle físico, som, safe-save, telas,
telemetria, combate nativo), mas **nenhuma expansão de gameplay do PC
0.9–0.17.4 está ligada no executável iOS** — confirmado por
`ios/PORTING_0174.md`, por `ios/CHANGELOG.md` ("o iOS ainda não
executa os adaptadores das expansões Windows") e pela ausência dos
módulos de feature no runtime `ios/TCIProbe/` (ex.: busca por
`auto_potion` em `ios/TCIProbe` = 0 ocorrências, 2026-12-12).
Presença das fontes `common/` na árvore ≠ feature ligada.

## Matriz

| Feature | PC — fonte | iOS — fonte | Status |
|---|---|---|---|
| Jogo base 1.0.6 (campanha, 3 classes) | ELF ARM32 + `game/`, hosts `host/`, `host_zoom/` | Mesmo ELF via Unicorn TCI, 213/213 relocações, RGB565 400×240 (`ios/PORTING_0174.md`) | ✅ |
| Menu sistema expandido (10 abas) | 0.9.1–0.9.6, correções 06–07/11 | Menu original de 9 abas do 1.0.6; sem `codex*` no runtime | ❌ |
| Saves do jogo base | Redirecionados, `%LOCALAPPDATA%\Destinia\save` | Redirecionados à área privada do app (`ios/PORTING_0174.md`) | 🟡 |
| Safe-save (journal, backup, rollback, sidecars) | `common/safe_save.h` + sidecars por sistema; round-trip coberto no CI (DES-11, PR #45) | `ios/TCIProbe/DestiniaSafeSave.cpp` existe; equivalência de contrato com o PC **não verificada** | 🟡/❓ |
| Auto-poção inteligente | H/R3; regressão do bug #7/#8 coberta (DES-10, PR #44) | 0 ocorrências de `auto_potion` em `ios/TCIProbe` | ❌ |
| Zoom out 800×480 | Host `host_zoom` dedicado (0.17.3) | Sem equivalente; precisa desenho próprio p/ iPhone (`ios/PORTING_0174.md`) | ❌/⚪ |
| Catálogo de armamentos (48×5, Complecionista) | 0.11, sidecar `weapons-catalog-v1.txt` | Ausente do runtime iOS | ❌ |
| Códex de monstros/chefes | 0.7–0.9.8 | Ausente (`common/codex*.h` não ligado) | ❌ |
| Tradução PT-BR | Padrão nos hosts | `ios/TCIProbe/portuguese_text.h` próprio; cobertura real **não verificada** (docs divergem) | 🟡/❓ |
| Gamepad físico | Integral + atalhos das features | `DestiniaControllerBridge.h` (GameController), sem atalhos das features PC inexistentes no iOS | 🟡 |
| Áudio | SDL2_mixer | `DestiniaSound.mm` na `main`; validação em aparelho **não verificada** nesta matriz | 🟡/❓ |
| Telas/multi-toque | Mouse/teclado/gamepad | `DestiniaScreens.mm` na `main` | 🟡 |
| Dificuldades + Modo Abissal | 0.10.3/0.12, sidecar próprio | Ausente | ❌ |
| Títulos, baú compartilhado, bounties | 0.10–0.11, sidecars próprios | Ausentes | ❌ |
| Mago dos Bosses (arena, torre, mascotes, refino) | 0.10–0.17.4 | Ausente do runtime | ❌ |
| Progressão NV 999, sets, economia de Cash | `common/progression.h` | Ausente | ❌ |
| FC/comparador, QoL de inventário, quest tracker | 0.9–0.16 | Ausentes | ❌ |
| NG+1 a NG+5 | 0.11 | Ausente | ❌ |
| Diagnóstico/telemetria | F12/painel (0.14/0.15) | Equivalente próprio: HUD, `DestiniaCloudTelemetry`, watchdog, crash log | 🟡 |
| Multiplayer/PvP | Laboratório local; Multi Mode não habilitado | Multi Mode desligado — paridade por ausência | ✅ |
| Performance 16 fps sustentados | Hosts nativos Windows (fps PC **não verificado**) | **Não atingido** na última medição registrada: build 35, FPS típico 11,68, `arm_peak` 2.324 ms (DES-2, issue #25). Builds 48–50 sem medição registrada nas fontes lidas | ❌/❓ |
| Distribuição | Release ZIP v0.17.4-beta | IPA via Actions/LiveContainer/SideStore | 🟡 |

Contagem: 2 ✅ (uma por ausência mútua), 7 🟡 (3 com ❓), 12 ❌
(1 também ⚪) — toda a expansão de conteúdo do PC está do lado ❌.

## O que mudou desde 2026-12-11

- A fonte nativa iOS entrou na `main` (build 47, PR #37) após a
  `main` ficar verde (PR #36) — a lacuna "fonte canônica indefinida"
  caiu para a `main`; builds 48–50 foram publicadas, mas a fonte
  delas além da `main` não foi verificada aqui.
- Som, telas, safe-save e combate nativo já são arquivos da `main`
  (`ios/TCIProbe/DestiniaSound.mm`, `DestiniaScreens.mm`,
  `DestiniaSafeSave.cpp`, `destinia_combat_u3.cpp`), não só de
  branches experimentais.
- `ios/CHANGELOG.md` e `ios/PERFORMANCE_TESTS.md` da `main` estão
  atrás das builds atuais (auditorias de 05–06/11/2026) — não usar
  como estado atual sem conferir a data.

## Lacunas ordenadas (direção: 16 fps primeiro, depois conteúdo)

1. **16 fps sustentados** (issue #25): medir a build mais recente em
   aparelho e registrar; sem isso, portar conteúdo é prematuro.
2. **Contrato de saves/sidecars**: comparar `DestiniaSafeSave` ao
   `common/safe_save.h` antes de qualquer sistema persistente.
3. **Menu/Códex/catálogo**: novidades mais visíveis do PC.
4. **Auto-poção**: portar só a versão corrigida e testada da `main`.
5. **Progressão/endgame e QoL**: dificuldades, títulos, baú,
   bounties, Mago dos Bosses, inventário/HUD.
6. **Zoom iPhone**: decisão de produto (letterbox × zoom adaptado).

## Não verificado

- Fonte e medição em aparelho das builds 48–50.
- Cobertura real do PT-BR e equivalência do safe-save iOS.
- FPS do PC como baseline comparável.

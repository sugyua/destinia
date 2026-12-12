# MAPA — Mapeamento do sistema de mapa do Destinia (U5)

Data: 07/12/2026. Base: desmontagem estática de `libdestinia_jni.so` (284.144 bytes),
só local, em `~/workspace/destinia-diagnostico/u5-work/`. Nada subido ao GitHub.

## 0. Verificação de endereços (correção aplicada)

Os valores do `readelf` já trazem o bit Thumb ligado: a entrada real de cada
função é `valor & ~1` (endereço **PAR**), não `valor+1`. A primeira passada
deste trabalho usou os valores ímpares e gerou lixo (ex.: `Map_loadData`
começava com `ldrsh r5, [r6, r6]`); **todas as 7 anotações foram refeitas
com os endereços pares** e conferidas: cada arquivo em `ann/map_*.ann.txt`
começa com o prólogo correto (`push {..., lr}`).

| Função | Entrada (par) | Fim | Tamanho |
|---|---|---|---|
| `Map_loadData` | 0x1d364 | 0x1db84 | 2080 |
| `Map_loadTile` | 0x1b20c | 0x1b6a4 | 1176 |
| `Map_freeTile` | 0x1b6d4 | 0x1b7d0 | 252 |
| `Map_freeData` | 0x1dc1c | 0x1dd90 | 372 |
| `Map_setMapView` | 0x11b44 | 0x11be8 | 164 |
| `Map_drawBuff` | 0x19308 | 0x1959c | 660 |
| `GameCanvas_mapCheck` | 0x15008 | 0x15084 | 124 |

Anotações em `ann/map_<funcao>.ann.txt`, no mesmo estilo da Fase 6
(`heroHitProc.ann.txt`): GOT resolvido, offsets e literais anotados.

## 1. Tabela das funções

| Função | Assinatura (certo) | Comportamento |
|---|---|---|
| `Map_loadData` | `void Map_loadData(int mapNo /*r0*/, int subIdx /*r1*/, int fullLoad /*r2*/)` | Carrega `m<mapNo>_<subIdx>.mpd` via `IO_loadRes`, preenche a struct `Map` (`curMapData`); se `fullLoad != 0`, lê também as seções de NPCs/monstros/warps; gera minimapa (`GameUI_makeMiniMap`) e carrega o nome do mapa (`GameUI_loadTDT`, `mapname%d.tdt` ou `mapname%d_en.tdt` se `isKorean`); aplica efeito de névoa (`setMapEff`) conforme `MAP1_FOG_DATA`/`MAP2_FOG_DATA`. Se `mapNo > 9`, só grava `Game+0x4870/0x4872`, zera `Game+0x783c..0x7858` e retorna. |
| `Map_loadTile` | `void Map_loadTile(void)` (sem argumentos; lê globais) | Carrega os tilesets do mapa atual: `m<mapNo>_<idx>_t.wmb` (chão) e `m<mapNo>_<idx>_d.wmb` (camada superior) via `WImg_loadWMB`, e `m<mapNo>_obj.wmb` via `WImg_loadWMBs`; preenche as tabelas por tile (chip, srcX, srcY); aplica a mudança de paleta do mapa (`MAPPAL_DATA`/`MAP_PAL_CHANGE` + `Grp_changeRGBValChange`). Se `mapNo > 9`, só carrega `dlgillu<sub>.wmb` (4 WMBs em `Map+0x8ec`). |
| `Map_freeTile` | `void Map_freeTile(void)` | Libera os WMBs dos tilesets (`WImg_freeWMB` por entrada, `Mem_staticFree` dos arrays, `WImg_freeWMBs` do array de objetos); atualiza `MMain+0x3918` com `MC_knlGetFreeMemory` (= 0xFA000, constante). Se `mapNo > 9`, só libera os 4 WMBs de `Map+0x8ec`. |
| `Map_freeData` | `void Map_freeData(void)` | Libera as 6 camadas (`Mem_free`), os 2 arrays de WMB (`Mem_staticFree`), o TDT (`GameUI_freeTDT`), zera `Game+0x3e76..0x3e8a`, libera monstros (`Monster_freeMonster` ×21) e chefes (`Monster_freeBoss`), libera as imagens de cabeça de NPC (70 entradas, `WImg_freeNewWMBs` + `freeAGD`), zera os campos `+4` das entradas de 132 bytes e `[Map+0x29f0]`; atualiza `MMain+0x3918`. Se `mapNo > 9`, retorna imediatamente sem liberar nada. |
| `Map_setMapView` | `void Map_setMapView(int x /*r0*/, int y /*r1*/)` (pixels) | Centraliza a câmera no ponto (x, y): `Game+0x4878 = clamp(x - largTela/2, 0, largMapa*16 - largTela)`; idem `Game+0x487a` para y. Largura/altura da tela lidas de `Grp+0x5c/0x5e`; dimensões do mapa de `curMapData+0x0/0x2` (×16). |
| `Map_drawBuff` | `void Map_drawBuff(Grp *grp /*r0*/, int flag /*r1*/)` | Desenha os tiles visíveis (16×16) das 3 camadas: camada A (`Map+0x30`) com `Grp_drawSimpleClipWImageP`; camadas B (`Map+0x40`) e C (`Map+0x50`) com `Grp_drawClipWImageP`. Byte `0xFF` = tile vazio; bytes `>= [Map+0xa]` (camada A) ou `>= [Map+0xc]` (B/C) são ignorados. Faixa visível calculada a partir da câmera (`Game+0x4878/0x487a`) e do tamanho do framebuffer (`MC_GRP_GET_FRAME_BUFFER_WIDTH/HEIGHT`). |
| `GameCanvas_mapCheck` | `int GameCanvas_mapCheck(int x /*r0*/, int y /*r1*/)` (pixels) | Retorna **1 se andável, 0 se bloqueado**. Testa os 4 tiles do bloco 2×2 em (x, y) na camada de colisão (`Map+0x60` via `MC_GETDPTR`): todos os 4 bytes têm que ser 0. Fora dos limites retorna 0. |

## 2. Formato dos dados de mapa — arquivo `.mpd` (CERTO)

Arquivo `m<mapNo>_<subIdx>.mpd`, carregado por `IO_loadRes` (0xd958: resolve o
recurso, aloca com `Mem_alloc`, lê com `MC_knlGetResource`). Leitura
sequencial, byte a byte, com cursor em `+0xc` da struct leitora:

| Ordem | Bytes | Destino | Significado (certo) |
|---|---|---|---|
| 1 | 1 | `Map+0x0` (i16) | largura do mapa em tiles |
| 2 | 1 | `Map+0x2` (i16) | altura do mapa em tiles |
| 3 | 1 | `Map+0x6` (i16) | countA = nº de arquivos de tileset de chão |
| 4 | 1 | `Map+0x8` (i16) | countB = nº de arquivos de tileset superior |
| — | — | `Map+0x4` (i16) | calculado: `largura × altura` |
| 5 | countA | slot `Map+0x10` | lista A: índices dos tilesets de chão |
| 6 | countB | slot `Map+0x20` | lista B: índices dos tilesets superiores |
| 7 | w×h | slot `Map+0x30` | camada 0 (chão) — 1 byte por tile |
| 8 | w×h | slot `Map+0x40` | camada 1 |
| 9 | w×h | slot `Map+0x50` | camada 2 |
| 10 | w×h | slot `Map+0x60` | camada 3 = colisão/atributos (usada por `mapCheck`) |
| 11 | 1 + N×3 | `Map+0x2c8` (i16) = N; `Map+0x70` | N entradas de 3 bytes (ver §5, inferência: warps) |
| 12 | 1 | `Map+0x2ca` (u8) | byte solto |
| 13 | 1 | `Map+0x2cb` (u8) | byte solto |

Se `fullLoad (r2) != 0`, continua:

| Ordem | Bytes | Destino | Significado |
|---|---|---|---|
| 14 | 1 | `Map+0x2cc` (i16) = countD | nº de entradas de 8 bytes |
| 15 | countD × 7 | `[Map+0x2d0]` (array, 8 bytes/entrada) | entrada: `{u8, u8, u8, u8(reservado/0), u16 LE, u8, u8}` — 7 bytes do arquivo por entrada |
| 16 | 1 | `Map+0x2ce` (i16) = countE | nº de entradas de 5 bytes |
| 17 | countE × 5 | `[Map+0x2d4]` (array, 5 bytes/entrada) | entrada: 5 bytes crus |
| 18 | 1 | `Map+0x29f0` (u32) = countF | nº de entradas de 132 bytes |
| 19 | countF × 6 | `Map+0x1fa8`, passo 132 | entradas de 132 bytes (ver §5) — a contagem é **decrementada** no ato para entradas inválidas (ver §5) |
| 20 | 4×3 | `Map+0x2d8/0x2dc/0x2e0` (4 bytes cada, transposto) | 4 entradas de 3 bytes em layout SoA |
| 21 | 1 | `Map+0x1f9c` (u32) | contador/flag; se != 0, lê o bloco 22 |
| 22 | count × 136 | `Map+0x14fc`, passo 136 | entradas de 136 bytes (ver §5, inferência: spawns de monstros) |

Depois: `Mem_free` do leitor, `GameCanvas_createNPC`, carregamento de
monstros/chefes (`Monster_loadMonster` / `Monster_loadBoss` a partir dos
bytes do bloco 20), `Mon_createBoss` / `setHeroPos` (se `[Map+0xc8/0xca]`
preenchidos), `Mon_createMonster`.

**Camadas (slots de 16 bytes em `Map`):** cada slot é
`{u32 handle; u32 size; u32 ptr; u32 pos}` (o mesmo layout do `Mem_alloc`:
`handle` = índice na tabela `WIPIMEM`, resolvido por `MC_GETDPTR(handle)`;
`size`, `ptr`, `pos` — `pos` é o cursor de leitura reutilizado). Os dados
são copiados para `slot->ptr` com `memcpy`.

## 3. Estruturas em memória

### 3.1 `Map` (apontada por `curMapData`, global em 0x80b18) — CERTO

| Offset | Tipo | Conteúdo |
|---|---|---|
| +0x0 | i16 | largura em tiles |
| +0x2 | i16 | altura em tiles |
| +0x4 | i16 | largura × altura |
| +0x6 | i16 | countA (tilesets de chão) |
| +0x8 | i16 | countB (tilesets superiores) |
| +0xa | i16 | total de tiles de chão carregados (acumula em `loadTile`) |
| +0xc | i16 | total de tiles superiores carregados |
| +0x10 | slot 16 B | lista A (handles/ptr dos índices de tileset) |
| +0x20 | slot 16 B | lista B |
| +0x30 | slot 16 B | camada 0 (chão) |
| +0x40 | slot 16 B | camada 1 |
| +0x50 | slot 16 B | camada 2 |
| +0x60 | slot 16 B | camada 3 (colisão) |
| +0x70 | bytes | N×3 bytes do bloco 11 |
| +0x2c8 | i16 | N (bloco 11) |
| +0x2ca | u8 | byte solto |
| +0x2cb | u8 | byte solto |
| +0x2cc | i16 | countD |
| +0x2ce | i16 | countE |
| +0x2d0 | ptr | array de entradas de 8 bytes (countD) |
| +0x2d4 | ptr | array de entradas de 5 bytes (countE) |
| +0x2d8 | 4 B | SoA: 1º byte das 4 entradas do bloco 20 |
| +0x2dc | 4 B | SoA: 2º byte das 4 entradas |
| +0x2e0 | 4 B | SoA: 3º byte das 4 entradas |
| +0x2e4 | 256 B | tabela por tile-id: chip/tileset da camada A |
| +0x3e4 | 256 B | tabela por tile-id: srcY (linha) da camada A |
| +0x4e4 | 256 B | tabela por tile-id: srcX (coluna) da camada A |
| +0x5e4 | 256 B | tabela por tile-id: chip da camada B/C |
| +0x6e4 | 256 B | tabela por tile-id: srcY da camada B/C |
| +0x7e4 | 256 B | tabela por tile-id: srcX da camada B/C |
| +0x8e4 | ptr | array de WMBs da camada A (`countA × 20` bytes) |
| +0x8e8 | ptr | array de WMBs da camada B/C (`countB × 20` bytes) |
| +0x8ec | ptr | array de 4 WMBs `dlgillu` (só `mapNo > 9`) |
| +0x93c | ptr | array de WMBs de objetos (`m<mapNo>_obj.wmb`) |
| +0xf90 | i16 | nº de objetos (81 se mapa 0, 19 se mapa 1, 22 nos demais) |
| +0x145e | i16 | limite lido no laço das entradas de 132 bytes (origem NÃO DETERMINADA) |
| +0x14fc | array | entradas de 136 bytes (bloco 22) |
| +0x1f9c | u32 | contador do bloco 21/22 |
| +0x1fa8 | array | entradas de 132 bytes, passo 132 (bloco 19) |
| +0x2010 | — | mesma array de 132 bytes, base +0x68 (campos +0x6a/+0x6c) |
| +0x29f0 | u32 | countF (nº de entradas de 132 bytes) |

Tamanho total da struct **NÃO DETERMINADO** (depende de countF/countD/countE
e do tamanho do buffer estático que `curMapData` aponta).

### 3.2 Entradas de 132 bytes (bloco 19) — CERTO o layout, INFERÊNCIA o sentido

Arquivo: 6 bytes por entrada. Memória, base `Map+0x1fa8 + i*132`:

| Campo | Conteúdo (certo) |
|---|---|
| +0 | u16 = byte[3] do arquivo |
| +2 (via base 0x2010) | u8 = byte[4] do arquivo |
| +4 | u16 = byte[1]×16+8 |
| +6 | u16 = byte[2]×16+8 |
| +0x6c (via base 0x2010+4) | u32, zerado em `Map_freeData` |

Validação (certo): a entrada só é mantida se `(byte[4]-10) <= 9` **e**
`byte[5] < [Map+0x145e] <= byte[6]`; senão `[Map+0x29f0]` é decrementado.
Os campos `+4/+6 = byte×16+8` são coordenadas em pixels (centro do tile).
**Inferência (certeza BAIXA-MÉDIA):** são spawns de NPCs (vizinhança imediata
de `GameCanvas_createNPC` 0x1d2bd e do uso de `byte×16+8` como posição) —
confirmar com o trabalho de NPCs/missões.

### 3.3 Entradas de 136 bytes (bloco 22) — CERTO o layout, INFERÊNCIA o sentido

`memset` de 136 bytes por entrada; campos observados (base `Map+0x14fc`):
`+0x10` e `+0x18` recebem `byte×16+8` (coordenadas em pixels);
`+0x8` recebe `Map[0x2d8 + byte]`; `+0xa` recebe `(byte-1)/3`;
outro campo recebe `Map[0x2dc + byte] + [Game+0x4884]×49` com ajuste
aleatório (`getRandom`: ≤19 incrementa, 20–80 mantém, >80 decrementa).
**Inferência (certeza BAIXA):** spawns de monstros (o bloco é seguido por
`Mon_createMonster` e pelo laço de `Monster_loadMonster`/`Monster_loadBoss`) —
o sentido exato de cada campo NÃO foi determinado.

### 3.4 Tabelas de paleta — CERTO

- `MAPPAL_DATA` (198 bytes declarados): índice `mapNo×66 + Game+0x4872`
  → byte `b`; se 0, nada acontece.
- `MAP_PAL_CHANGE` (180 bytes declarados): entrada de 10 bytes em
  `mapNo×60 + (b-1)×10`. Se `p[0] == 0`: `Game+0x7cf8/0x7cfa/0x7cfc =
  p[1]/p[2]/p[3]` (i16). Senão: 9 shorts em `Game+0x7d02..0x7d16`
  (matriz 3×3, passo de 8 bytes por linha) recebem `p[0..8]`.
- Em ambos os casos, `Grp_changeRGBValChange(arrayWMB, count, p[0])` é
  chamado para os 3 conjuntos de imagens (chão, superior, objetos).
- **Atenção:** os tamanhos declarados (198 = 3×66, 180 = 3×60) cobrem só
  3 mapas, mas o índice usa `mapNo` até 9 — **NÃO DETERMINADO** se o tamanho
  real das tabelas é maior que o declarado no símbolo.

### 3.5 Campos de `Game` usados pelo mapa — CERTO

`+0x4870` mapNo (i16); `+0x4872` subIdx (i16); `+0x4874` variante/próximo
mapa (i16, escrito por `loadData` quando mapa 0 e subIdx > 60);
`+0x4878` câmera X (i16, pixels); `+0x487a` câmera Y;
`+0x4884` (i16, usado como fator ×49 — sentido NÃO DETERMINADO);
`+0x7cf8/0x7cfa/0x7cfc` e `+0x7d02..0x7d16` (paleta, §3.4);
`+0x783c..0x7858` zerado em `loadData`; `+0x7854` flag;
`+0x1214 = 0x15` após o load; `+0x3e76..0x3e8a` zerado em `freeData`;
`+0x1f9c` zerado em `freeData`.

## 4. Arquivos de dados envolvidos (CERTO — nomes literais no binário)

| Arquivo | Quem usa | Conteúdo |
|---|---|---|
| `m%d_%d.mpd` | `Map_loadData` | dados do mapa (§2) |
| `m%d_%d_t.wmb` | `Map_loadTile` | tileset de chão (1 por índice da lista A) |
| `m%d_%d_d.wmb` | `Map_loadTile` | tileset superior (1 por índice da lista B) |
| `m%d_obj.wmb` | `Map_loadTile` | objetos do mapa (81/19/22 WMBs) |
| `dlgillu%d.wmb` | `Map_loadTile` (só `mapNo > 9`) | 4 ilustrações de diálogo |
| `mapname%d.tdt` / `mapname%d_en.tdt` | `Map_loadData` (via `GameUI_loadTDT`) | nome do mapa (KR / EN) |
| `npc.gdt`, `script.sdt`, `script_en.sdt`, `quest.gdt`, `quest_en.gdt`, `quest_hard.gdt`, `quest_hard_en.gdt`, `mon_data.gdt` | **não** usados por estas 7 funções (só aparecem como literais vizinhas) | NPCs, scripts, missões, monstros — fora do escopo |

O caminho base (ex.: `game/assets`) **NÃO** aparece nestas funções: o
`IO_loadRes` resolve o nome via `MC_knlGetResourceID`/`MC_knlGetResource`
(sistema de recursos do jogo). **NÃO DETERMINADO** onde o prefixo é aplicado.

WMB (20 bytes por entrada): `[+8]` e `[+a]` são largura/altura em pixels
(divididos por 16 em `loadTile` para obter colunas/linhas do tileset).
Tiles têm **16×16 pixels** (`drawBuff` desenha sempre 16×16; `mapCheck`
divide as coordenadas por 16).

## 5. Chamadores (CERTO — `blscan.py` + `callers.py`)

| Função | Chamadores |
|---|---|
| `Map_loadData` | `GameCanvas_init` (4×: r2=1 em 0x1f18a; r2=0 em 0x1f2cc, 0x1f49c, 0x1f4a6), `GameCanvas_mRun` (2×, r2=1: 0x1f726, 0x1fd66), `checkWarpData` (0x1de28, r2=1), `procScript` (0x1ea38, r2=0) |
| `Map_loadTile` | os mesmos 7 locais, sempre logo após `Map_loadData` (sem argumentos) |
| `Map_freeData` | `GameCanvas_mRun` (0x1f714, 0x1fd52), `GameCanvas_destroy` (0x211d8), `checkWarpData` (0x1de18), `procScript` (0x1ea2a) |
| `Map_freeTile` | `GameCanvas_mRun` (0x1f718, 0x1fd4e), `GameCanvas_destroy` (0x211d4), `checkWarpData` (0x1de1c), `procScript` (0x1ea2e) |
| `Map_setMapView` | `GameCanvas_init` (0x1f438), `GameCanvas_mRun` (0x1fd7e), `procScript` (0x1e33a, 0x1e9fe) |
| `Map_drawBuff` | `GameCanvas_mPaint` (0x1abba) — único chamador |
| `GameCanvas_mapCheck` | `procMonster` (0x18df8), `Monster_procSkill` (0x3f338), `Monster_bossBara...` (0x3ebbc), `Monster_bossSire...` (0x3edbc), `Monster_netGunne...` (0x3efd8) |

Ordem canônica de troca de mapa (certo, vista em `mRun`/`checkWarpData`/
`procScript`): `Map_freeData` → `Map_freeTile` → `Map_loadData` →
`Map_loadTile` (e `Map_setMapView` depois, para recentralizar a câmera).

Argumentos de `Map_loadData` observados nos chamadores: `r0` = nº do mapa
(em `mRun`, lido de `Game+0x4874`), `r1` = sub-índice, `r2 = 1` (carga
completa, com NPCs/monstros) em `mRun`/`checkWarpData`/1º `init`,
`r2 = 0` (só geometria) nos demais `init` e em `procScript`.

## 6. Dependências com outros sistemas (só anotado, nada implementado)

- **Gráficos (`Grp_*`)**: `Map_drawBuff` depende de `Grp_drawSimpleClipWImageP`
  / `Grp_drawClipWImageP` e de `MC_GRP_GET_FRAME_BUFFER_WIDTH/HEIGHT`;
  `loadTile` depende de `Grp_changeRGBValChange` (paleta).
- **Imagens (`.wmb`)**: `loadTile`/`freeTile` dependem de `WImg_loadWMB`,
  `WImg_loadWMBs`, `WImg_freeWMB`, `WImg_freeWMBs`, `WImg_freeNewWMBs`,
  `freeAGD` — o formato `.wmb` continua NÃO determinado (fora do escopo).
- **Memória**: `Mem_alloc` (slots `WIPIMEM` + `MC_GETDPTR`), `Mem_staticAlloc`
  / `Mem_staticFree` (arena estática `SBUFFER`, 90.000 bytes), `Mem_free`.
- **Recursos/IO**: `IO_loadRes` → `MC_knlGetResourceID` / `MC_knlGetResource`.
- **Monstros/chefes**: `loadData` (r2=1) chama `Monster_loadMonster`,
  `Monster_loadBoss`, `Mon_createMonster`, `Mon_createBoss`, `setHeroPos`;
  `freeData` chama `Monster_freeMonster` (×21) e `Monster_freeBoss`.
  Sentido inverso: `procMonster`, `Monster_procSkill` e 3 funções de chefe
  chamam `GameCanvas_mapCheck` para colisão ao se mover (dependência
  combate → mapa).
- **NPCs**: `loadData` chama `GameCanvas_createNPC` (0x1d2bc) e libera
  imagens de cabeça de NPC em `freeData` (70 entradas, `NPC_HEAD_IMG_NUM`).
- **Interface**: `GameUI_makeMiniMap`, `GameUI_loadTDT` (nome do mapa),
  `GameUI_freeTDT`.
- **Combate/efeitos**: `setMapEff` (névoa por sub-mapa, via `MAP1_FOG_DATA`/
  `MAP2_FOG_DATA`); `getRandom` (ajuste aleatório nas entradas de 136 bytes).
- **Inventário/progressão**: nenhuma dependência direta encontrada nestas
  7 funções.

## 7. O que ficou NÃO DETERMINADO

1. **Fórmula do ponteiro da imagem em `Map_drawBuff`**: o código calcula
   `[Map+0x8e4] + (chip×4 + 0x8e4)×4` = base + chip×16 + 0x2390, mas os WMBs
   são provadamente de 20 bytes (`loadTile` aloca `count×20`, `freeTile`
   libera com passo 20). A fórmula observada é fato; a interpretação da
   estrutura apontada (16 bytes? outro array? offset interno?) NÃO foi
   determinada — precisa confirmar o layout do struct WMB.
2. **Sentido dos blocos 19 (132 B) e 22 (136 B)** do `.mpd`: layout certo,
   semântica inferida como spawns de NPCs/monstros (certeza BAIXA-MÉDIA /
   BAIXA) — depende do trabalho de NPCs/missões e de monstros.
3. **Sentido de `Game+0x4884`** (fator ×49) e de `[Map+0x145e]` (limite).
4. **Tamanho real de `MAPPAL_DATA`/`MAP_PAL_CHANGE`** vs. o declarado
   (198/180 bytes, só 3 mapas) — o índice alcança `mapNo` até 9.
5. **Prefixo de caminho dos arquivos** (`game/assets` etc.): resolvido
   dentro de `IO_loadRes`/`MC_knlGetResource`, fora destas 7 funções.
6. **Significado do 2º argumento de `Map_drawBuff`** (`r1`, repassado como
   último argumento aos draws) e do byte `0xFF` além de "tile vazio"
   (o valor exato de "vazio" é certo; o resto da semântica da camada de
   colisão — que valores significam o quê — NÃO foi determinado).
7. **Tamanho total da struct `Map`** e o endereço do buffer que
   `curMapData` aponta (só conhecido em tempo de execução).

## 8. Regras duras respeitadas

- 16 FPS, nunca 30/60: nenhuma função aqui toca em temporização; o desenho
  é por quadro sob o loop existente.
- O jogo não muda: tudo acima é leitura da desmontagem; nada foi alterado,
  nada foi implementado, nada foi subido ao GitHub.
- Inferências estão marcadas como tal, com o nível de certeza.

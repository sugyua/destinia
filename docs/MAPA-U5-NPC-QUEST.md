# MAPA U5 — NPCs e Missões do Destinia

Data: 07/12/2026. Base: desmontagem estática de `libdestinia_jni.so` (284.144 bytes, ARM32 Thumb-2).
Trabalho só local em `u5-work/`; nada subido ao GitHub; nenhum outro diretório tocado.
Anotações: `ann/npcquest_<funcao>.ann.txt` (7 arquivos, mesmo formato da Fase 6).

**Correção importante sobre os endereços:** os valores de `readelf` já trazem o bit
Thumb ligado (ex.: `loadQuestData = 0x1b93d`). A entrada real do código é
`valor & ~1` (ex.: `0x1b93c`), **não** `valor+1`. A primeira passada usou o valor
ímpar e gerou lixo; todas as anotações foram refeitas com o endereço par e
conferidas (prólogo `push` + `pop {pc}` no fim). Confirmação extra:
`0x1b9e9` é o **fim** de `loadQuestData` e o **início** de `GameCanvas_LoadGame`,
como dizia a tarefa.

**Regras seguidas:** 16 FPS (62,5 ms/quadro), nada muda no jogo; nada inventado —
o que é inferência está marcado com o nível de certeza.

## 1. Tabela das 7 funções

| Função | Entrada | Tamanho | Assinatura (r0–r3 / retorno) | Comportamento |
|---|---|---|---|---|
| `loadQuestData` | 0x1b93c | 172 B | `(QuestRecord* dest, u16 questId) -> void` | Carrega 1 registro de missão (172 B) do arquivo `.gdt` para `dest`; zera o contador de progresso em `dest+172` |
| `GameCanvas_createNPC` | 0x1d2bc | 168 B | `(void) -> void` | Para cada NPC do mapa: `loadNPCData` + `createOneNPC`; marca flag em `def+0x78` |
| `GameCanvas_createOneNPC` | 0x1d1ac | 272 B | `(NpcDef* def, u16 npcId) -> void` | Liga o NPC aos slots de runtime (AGD/estado/visuais); carrega `npc%d_head.wmb` e `npc%d.agd` (só 1ª vez por id) |
| `GameCanvas_checkQuestComplete` | 0x14004 | 224 B | `(u16 questSlot) -> int (0/1)` | Decide se a missão do slot está completa, por tipo (tabela de salto em 0x40558) |
| `checkQuestMonster` | 0x178a0 | 252 B | `(Monster* mon) -> void` | Ao matar monstro: avança o progresso das missões de abate (tipo 2) e mostra a mensagem |
| `checkQuestItem` | 0x1799c | 252 B | `(u16 itemId) -> void` | Ao usar/consumir item: atualiza o progresso das missões de coleta (tipo 3) |
| `endupQuest` | 0x17d48 | 360 B | `(u16 questSlot) -> int (sempre 1 nos caminhos vistos)` | Finaliza a missão: recompensas (item/ouro/XP), flag de conclusão, arquivo, títulos |

## 2. Formato dos dados de missão

### 2.1 Arquivo: `quest*.gdt` — CERTO

- `loadQuestData` escolhe o arquivo por 2 flags, via `IO_loadRes` (0xd958):
  - `Game+0x4884 != 0` (modo difícil, salvo no save — certeza MÉDIA) + coreano → `quest_hard.gdt`
  - `Game+0x4884 != 0` + não-coreano → `quest_hard_en.gdt`
  - `Game+0x4884 == 0` + coreano → `quest.gdt`
  - `Game+0x4884 == 0` + não-coreano → `quest_en.gdt`
  - `isKorean` é um global (`GOT+0x130`); o `_en` é a versão em inglês.
- O arquivo é um recurso **ZCP** (o `IO_loadRes` procura a marca `"ZCP"` nos 4
  primeiros bytes e descomprime via rotinas internas 0xc64c/0xd904/0x81dc).
  O valor exato do cabeçalho (quantos bytes pular antes do 1º registro) NÃO
  FOI DETERMINADO — vem de `IO_loadRes` (`out[3]`), não dá para ler estático.
- Depois do cabeçalho: **N registros de 172 bytes** (`0xac`), acessados como
  `base + questId*172 + headerOff`. O nº total de missões no arquivo NÃO FOI
  DETERMINADO (só o nº de missões ativas é conhecido: `Game+0x7494`).
- `loadQuestData` copia 172 bytes com `memcpy` e zera 4 bytes em `dest+172`
  (o contador de progresso), depois `Mem_free` no buffer do recurso.

### 2.2 Registro da missão em memória — CERTO (offsets) / INFERÊNCIA (nomes)

Base do array: **`Game+0x4b54`**, passo **176 bytes (`0xb0`)** por missão.
Prova da base: `GameCanvas_init` e `GameCanvas_LoadGame` passam
`Game+0x4b54 + slot*0xb0` como `dest` (o `LoadGame` lê o id da missão do save
e recarrega cada missão ativa). O código das 7 funções usa base `0x4b50`
(4 bytes antes) — os campos abaixo já estão convertidos para a base `0x4b54`.

| Offset | Tipo | Campo (nome dado pelo uso) | Certeza |
|---|---|---|---|
| +0x00 | u32 | `uid` — id da missão; usado como índice da flag de conclusão | ALTA |
| +0x04 | u16 | `kind` — tipo: 0, 1, 2, 3, 4, 5 (>5 = completa) | ALTA |
| +0x06 | u16 | `required` — quantidade exigida (abates / itens) | ALTA |
| +0x08 | u16 | `targetId` — id do monstro (tipo 2) ou do item (tipo 3) | ALTA |
| +0x0a | u16 | ? — nunca lido pelas 7 funções | NÃO DET. |
| +0x0c | u32 | `expReward` — XP da recompensa (`gainExpProc`) | ALTA |
| +0x10 | u16 | `goldBonus` — ouro somado a `getMyGold()` antes de `setMyGold` | ALTA |
| +0x12 | u16 | `rewardItemIdx` — 0 = sem item; != 0 = há recompensa em item | ALTA |
| +0x14 | char[] | `name` — nome da missão (texto inline; usado no `sprintf` da msg. de conclusão) | ALTA (é texto); tamanho MÁX. não det. |
| +0x38 | char[] | `desc` — texto desenhado na janela de descrição (`_drawQuestDesc`, via `Font_drawString`-like 0xcfec) | ALTA (é texto); tamanho MÁX. não det. |
| +0x88 | char[] | `task` — texto da tarefa, formato `"%s %d/%d"` (texto, progresso, exigido) | ALTA |
| +0xac | u32 | `progress` — **runtime, fora do arquivo**: zerado no load; é o contador | ALTA |

Limites prováveis dos textos (INFERÊNCIA, média-baixa, só pelos offsets
vizinhos): `name` 36 B (0x14–0x37), `desc` 80 B (0x38–0x87), `task` 36 B
(0x88–0xab). Nenhum tamanho foi provado.

### 2.3 Tipos de missão (`kind`, em `checkQuestComplete`)

Tabela de salto em `0x40558` (alvo = `0x40558 + entrada`):

| kind | `checkQuestComplete` retorna 1 quando… | Quem avança o progresso |
|---|---|---|
| 0 | nunca (retorna 0) | ninguém (só por diálogo/script — inferência) |
| 1 | sempre (retorna 1) | — (completa ao aceitar — inferência) |
| 2 | `progress >= required` (abates) | `checkQuestMonster` (+1 por abate) |
| 3 | `searchBag(2, targetId) >= required` (e grava `min(qtd, required)` no progresso) | `checkQuestItem` (grava a qtd da bolsa) |
| 4 | `0 <= Game+0x7574 < Game+0x7572` (pet ativo válido — ver §6) | ninguém nas 7 funções |
| 5 | `progress >= required` (igual ao 2) | **ninguém nas 7 funções** — NÃO DET. |
| >5 | sempre (retorna 1) | — |

## 3. Struct do NPC

### 3.1 Definição do NPC no mapa (`NpcDef`) — CERTO (offsets)

Base: **`Game+0x1fa0`**, passo **132 bytes (`0x84`)**, quantidade em
**`Game+0x29f0`** (u32, nº de NPCs do mapa). Preenchido por `Map_loadData`
(a partir do `.mpd`) + `loadNPCData` (a partir do `npc.gdt`).

| Offset | Tipo | Campo | Certeza |
|---|---|---|---|
| +0x00 | ptr | slot AGD do NPC (`Game+0xe0 + id*8`) | ALTA |
| +0x04 | ptr | slot de estado runtime (`Game+0x3a0 + id*12`) | ALTA |
| +0x08 | u16 | índice no arquivo `npc.gdt` | ALTA |
| +0x0a | u16 | `npcId` (lido do `npc.gdt`, passado a `createOneNPC`) | ALTA |
| +0x0c–0x15 | ? | posição/sprite/etc. — preenchido por `Map_loadData` | NÃO DET. |
| +0x16 | u16 | direção inicial = `getRandom(4)` (0–3) | MÉDIA |
| +0x18, +0x1c, +0x1e | u16 | zerados em `createOneNPC` | ALTA |
| +0x20 | u16 | nº de entradas de diálogo/script (do `npc.gdt`) | ALTA |
| +0x22… | 10 B × n | entradas de diálogo (n = `+0x20`; máx. 8 prováveis) | MÉDIA |
| +0x72 | u8 | byte de tipo — lido por `createNPC` (`% 10 == 1` marca `+0x78`) | NÃO DET. (semântica) |
| +0x74 | u32 | = 1 (em `createOneNPC`) | ALTA |
| +0x78 | u32 | = 1 se `(def+0x72 % 10) == 1`, senão 0; lido em `mPaint`/`mKeyPressed` | ALTA (valor); MÉDIA-BAIXA: possível "NPC com interação" (exclamação?) |

### 3.2 Arquivo `npc.gdt` — CERTO

- Via `IO_loadRes`, registros de **84 bytes (`0x54`)**, índice = `def+0x08`.
- Registro: bytes 0–1 (little-endian) → `def+0x0a` (npcId); bytes 2–3 → `def+0x20`
  (nº de entradas); depois n entradas de **10 bytes** copiadas para `def+0x22`.
- O conteúdo dos 10 bytes de cada entrada de diálogo NÃO FOI DETERMINADO
  (em `_checkNPCCon`: `entrada+8 == 1` = ramo de missão; `entrada+2` e
  `entrada+6` são valores s16 usados nas flags — resto desconhecido).

### 3.3 Runtime do NPC — 3 arrays paralelos indexados por `npcId`

| Array | Base | Passo | Conteúdo |
|---|---|---|---|
| slots AGD | `Game+0xe0` | 8 B | animação (`loadAGD(slot, "npc%d.agd")`) |
| estado | `Game+0x3a0` | 12 B | estado runtime (apontado por `def+0x04`; conteúdo preenchido por `procNPC`/`setNPCAction` — NÃO DET. aqui) |
| visuais | `Game+0x740` | 12 B | +0 = imagem da cabeça (WMB); +4 = `[Game+0x334]`; +8 = retorno de `getEffectTotalImages` |

- `createOneNPC` só carrega os visuais na 1ª vez por id (se `[Game+0x740+12*id] != 0`,
  pula o carregamento e só religa os ponteiros).
- Cabeça: `WImg_loadNewWMBs("npc%d_head.wmb", NPC_HEAD_IMG_NUM[id])`;
  `NPC_HEAD_IMG_NUM` (u8[]) está em `0x4497c` (ex.: id 0 → 11, id 6 → 27).
- Animação: `getEffectTotalImages("npc%d.agd", Game, &visuais+4)` e
  `loadAGD(slotAGD, "npc%d.agd")`. O sentido de `[Game+0x334]` e do retorno
  de `getEffectTotalImages` NÃO FOI DETERMINADO.

## 4. Fluxo de completar uma missão, passo a passo

1. **Aceitar / carregar:** `GameCanvas_init` (novo jogo: `Game+0x7494 = 1`,
   `Game+0x4884 = 0`, `loadQuestData(Game+0x4b54, 1)`) ou `GameCanvas_LoadGame`
   (lê os ids do save e recarrega cada um em `Game+0x4b54 + slot*0xb0`).
   `Game+0x7494` = nº de missões ativas.
2. **Falar com o NPC:** `_checkNPCCon` lê as entradas de diálogo do NPC,
   consulta a tabela de flags de conclusão (`Game+0x29f4 + 4*uid`, ver §5) e
   chama `checkQuestComplete(slot)` para decidir qual ramo de diálogo mostrar.
3. **Progredir (abate):** ao morrer um monstro, `procMonster` / `Monster_procSkill`
   fazem `dropItem` → `getGainExp` + `gainExpProc` → `checkQuestMonster(monstro)`.
   Para cada missão ativa de tipo 2 com `targetId == monstro+8` e
   `progress < required`: `progress++`; `GameUI_setQuestTaskStr(buf, slot)`
   (formato `"%s %d/%d"`) + `addInfoMsg(buf)`. Ao atingir o exigido, mais uma
   mensagem com o formato em `*MMain+0x264` + nome da missão.
4. **Progredir (coleta):** ao usar/consumir um item, `GameCanvas_mKeyPressed`
   chama `checkQuestItem(itemId)`. Para cada missão ativa de tipo 3 com
   `targetId == itemId`: `progress = GameUI_searchBag(2, itemId)`; se
   `progress == required`, mensagem com o formato em `*MMain+0x260` + nome.
   (O conteúdo dos formatos `MMain+0x260/0x264` é carregado em runtime —
   NÃO DETERMINADO.)
5. **Verificar:** `_drawQuestMenu` chama `checkQuestComplete(slot)` por linha
   para desenhar o estado; `_checkNPCCon` usa o mesmo para o diálogo.
6. **Entregar/finalizar — `endupQuest(slot)`** (chamado por `GameCanvas_mRun`
   com slot 0 e por `GameCanvas_mKeyPressed` após achar a missão pelo `uid`):
   1. Se `rewardItemIdx != 0`: `GameUI_addItemReal(0, rewardItemIdx, 1, 0)`.
      Se retornar negativo (bolsa cheia?) → **aborta aqui e retorna 1, sem
      concluir a missão** (o resto não roda).
   2. Se `kind == 3`: `GameUI_removeNQItem(2, targetId, required)` — consome
      os itens coletados da bolsa.
   3. Marca concluída: `[Game + 4*(uid + 0xa7c) + 4] = 1` (isto é,
      `Game+0x29f4 + 4*uid`); copia o registro (176 B) para o arquivo de
      "última missão concluída" em `Game+0x4aa4`.
   4. Se `rewardItemIdx != 0`: `GameUI_addItemReal(0, GameUI_getNewEquipByIdx(rewardItemIdx), 1, 1)`
      — um segundo item (equipamento gerado a partir do índice).
   5. Ouro: `setMyGold(getMyGold() + goldBonus)`; XP: `GameCanvas_gainExpProc(expReward, 1)`.
   6. Se `slot != 0`: `GameUI_removeQuest(slot)` (tira da lista de ativas) e
      títulos: `Game+0x7820++` (total de missões concluídas); para k = 0..6,
      se `NICK_CON_ACQUIRE[8+k] <= Game+0x7820` e o título ainda não foi dado
      (`[Game+0x7778 + 4k] == 0`): marca e `addGetNickMsg(8+k)`.
      Limites dos títulos 8–14: **5, 10, 20, 30, 40, 50, 60** missões.
      Se `slot == 0`: pula o passo 6 inteiro (não remove, não dá título).
   7. Retorna 1 em todos os caminhos observados (o teste de retorno no
      chamador `mKeyPressed` parece vestigial — NÃO DET. o sentido).

## 5. Estado global do jogo envolvido

| Endereço | Uso |
|---|---|
| `Game+0x4884` (u16) | modo difícil (0 = normal) — escolhe o `.gdt` e é salvo no save |
| `Game+0x7494` (u16) | nº de missões ativas |
| `Game+0x7496` / `+0x7498` (u16) | ids de missão usados para recarregar o arquivo `0x4aa4` (semântica exata NÃO DET.) |
| `Game+0x4b54` | array de missões ativas (176 B cada) |
| `Game+0x4aa4` | arquivo da última missão concluída (176 B; também recarregado por `loadQuestData` com id 0 ou com `0x7496/0x7498`) |
| `Game+0x29f0` (u32) | nº de NPCs do mapa |
| `Game+0x29f4 + 4*uid` (u32) | flag de missão concluída (1 = feita) — escrita por `endupQuest`, lida por `_checkNPCCon` |
| `Game+0x1fa0` | array de `NpcDef` (132 B cada) |
| `Game+0x7820` (u32) | total de missões concluídas (só `endupQuest` mexe; salvo no save) |
| `Game+0x7778` (7×u32) | flags de títulos 8–14 já entregues (só `endupQuest`) |
| `Game+0x4790/0x4794/0x4850` | ring de mensagens de info: 3 slots de 64 B + timestamp + índice atual (`addInfoMsg`) |
| `GameUI+0x2038` | buffer de mensagem (usado por `setQuestTaskStr`/`addInfoMsg`) |
| `MMain+0x260` / `+0x264` | ponteiros p/ formatos da mensagem de conclusão (coleta / abate) — conteúdo runtime, NÃO DET. |
| `NICK_CON_ACQUIRE` (0x44e30) | tabela de limites p/ títulos; índices 8–14 = 5, 10, 20, 30, 40, 50, 60 |

## 6. Chamadores (por `blscan.py`, só BL imediato)

| Função | Quem chama (endereço do BL) |
|---|---|
| `loadQuestData` | `GameCanvas_LoadGame` (0x1bd40), `GameCanvas_init` (0x1ef70), `GameCanvas_mRun` (0x20040), `GameCanvas_mKeyPressed` (0x203b6, 0x205da, 0x20dc8) |
| `GameCanvas_createNPC` | `Map_loadData` (0x1da20) |
| `GameCanvas_createOneNPC` | `GameCanvas_createNPC` (0x1d31e), `procScript` (0x1e98e — NPC criado por script) |
| `GameCanvas_checkQuestComplete` | `_checkNPCCon` (0x142dc), `_drawQuestMenu` (0x2cec8) |
| `checkQuestMonster` | `procMonster` (0x18b70 — morte do monstro), `Monster_procSkill` (0x3f570 — morte por skill) |
| `checkQuestItem` | `GameCanvas_mKeyPressed` (0x20c4a — após usar/consumir item) |
| `endupQuest` | `GameCanvas_mRun` (0x1f570 — slot 0), `GameCanvas_mKeyPressed` (0x2033c — acha a missão pelo `uid`) |

## 7. Dependências com outros sistemas (só anotado, não implementado)

- **Combate:** `procMonster` / `Monster_procSkill` chamam `checkQuestMonster`
  depois de `dropItem` + `gainExpProc`; a morte do monstro é o gatilho do
  progresso de abate. (Fase 6 já mapeou o combate.)
- **Inventário:** `GameUI_searchBag(2, itemId)` (contagem p/ coleta),
  `GameUI_addItemReal(0, itemId, 1, popup?)` (recompensa),
  `GameUI_removeNQItem(2, itemId, qtd)` (consome os itens na entrega).
  O sentido do 1º argumento `2` (aba da bolsa?) e do `r0=0` do `addItemReal`
  NÃO FOI DETERMINADO.
- **Progressão:** `GameCanvas_gainExpProc(exp, 1)` (recompensa de XP),
  `getMyGold`/`setMyGold` (ouro), títulos via `NICK_CON_ACQUIRE` +
  `addGetNickMsg` (o contador `Game+0x7820` alimenta os títulos 8–14).
- **Mapa:** `Map_loadData` preenche os `NpcDef` e chama `createNPC`;
  `procScript` cria NPCs em runtime via `createOneNPC`.
- **UI/diálogo:** `GameUI_setQuestTaskStr` (`"%s %d/%d"`), `addInfoMsg`
  (ring de 3 mensagens), `_drawQuestMenu` / `_drawQuestDesc` (leem os campos
  do registro), `_checkNPCCon` (diálogo do NPC decide pela flag + `checkQuestComplete`).
- **Dados/recursos:** `IO_loadRes` (recursos ZCP: `quest*.gdt`, `npc.gdt`),
  `WImg_loadNewWMBs` (`npc%d_head.wmb`), `loadAGD` + `getEffectTotalImages`
  (`npc%d.agd`), `Mem_free`.
- **Pet (ligado ao tipo 4):** `checkQuestComplete` tipo 4 testa
  `0 <= Game+0x7574 < Game+0x7572`. Em `gainExpProc` o mesmo teste desvia o XP
  para o pet (slot em `Game+0x75a8 + idx*24`, com nível em +6 e XP em +8).
  Interpretação (MÉDIA): `Game+0x7574` = índice do pet ativo (-1 = nenhum),
  `Game+0x7572` = nº de pets. O tipo 4 seria então uma missão "ter pet ativo".

## 8. O que ficou NÃO DETERMINADO

1. Tamanho do cabeçalho ZCP dos `.gdt` (quantos bytes antes do 1º registro) e
   o nº total de missões no arquivo.
2. Campos do registro: `+0x0a` (u16, nunca lido aqui); tamanhos máximos exatos
   de `name`/`desc`/`task` (só os inícios são certos).
3. Conteúdo dos formatos de mensagem de conclusão (`*MMain+0x260` e `*MMain+0x264`,
   carregados em runtime, provavelmente de arquivos de diálogo).
4. Conteúdo dos 10 bytes de cada entrada de diálogo do NPC (só se sabe:
   `+8 == 1` = ramo de missão; `+2`/`+6` usados nas flags).
5. Semântica de `def+0x72` (e do flag `def+0x78` além do valor), de
   `[Game+0x334]` e do retorno de `getEffectTotalImages` (visuais do NPC).
6. Quem avança o progresso das missões de tipo 5 (e 0/1/4) — nenhum chamador
   nas 7 funções.
7. Semântica exata de `Game+0x7496`/`+0x7498` e do `loadQuestData(arquivo, 0)`
   em `mRun`.
8. Sentido dos argumentos `2` (aba?) de `searchBag`/`removeNQItem` e `r0=0` de
   `addItemReal`; e o sentido do teste de retorno de `endupQuest` em
   `mKeyPressed` (todos os caminhos retornam 1).
9. Campos do `NpcDef` em `+0x0c–0x15` (posição etc., preenchidos por
   `Map_loadData`, fora do escopo) e do slot de estado `Game+0x3a0` (12 B).
10. Por que `endupQuest(0)` (via `mRun`) pula `removeQuest` e os títulos,
    enquanto `endupQuest(n>0)` (via `mKeyPressed`) não — é o observado, o
    motivo de design não foi determinado.

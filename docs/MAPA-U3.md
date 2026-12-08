# MAPA-U3 — resto do combate nativo (update 3 do Destinia iOS)

Data: 2026-12-07 (reescrito após o teste de comparação passar).
Mapeamento estático (desmontagem Thumb) de `libdestinia_jni.so`, sem
executar o jogo e sem Unicorn. Implementado em C++17 puro
(`destinia_combat_u3.h/.cpp`) e conferido contra um modelo Python
independente (`ref_model_u3.py`): **231 casos, 108.665 verificações,
0 falhas** (`destinia_combat_u3_test`, `g++ -O2 -Wall -Wextra -Werror`).
O teste da Fase 6 continua passando (201 casos, 32.062 verificações,
0 falhas). C++ == modelo Python é prova contra a leitura da
desmontagem, NÃO contra o original vivo.

Endereços citados são **virtuais** (no arquivo, offset == endereço
virtual para `.text`/`.got`/`.rodata`). Símbolos em `symbols.txt`.

## Como ler

- **ALTA** = lido direto da desmontagem, sem salto interpretativo.
- **MÉDIA** = estrutura/fluxo certos, mas o *significado* do campo/constante
  é inferência a partir do uso.
- **BAIXA** = palpite educado; precisa de confirmação em runtime.
- `Game` = objeto global (Fase 6: `*0x77ee0`). `Grp` = `*0x4f790`.
- Monstro: `Game+0x14fc + i*0x88`, `i < Game->s32[0x1f9c]` (contagem).
- Regra de ouro continua valendo: 16 FPS / 62,5 ms por quadro. Nada aqui
  muda timing; o mapa só descreve o comportamento existente.
- Nomes de campos e funções C++ seguem `destinia_combat_u3.h` (que estende
  os structs da Fase 6 sem copiá-los). Offsets entre parênteses são do
  original; os nomes C++ estão no header.

## 1. Estruturas e offsets

### 1.1 Monstro (0x88 bytes) — só os campos usados neste update

| Off | Tipo | Uso |
|-----|------|-----|
| +0x00 | u32 ptr | ponteiro p/ struct do tipo; `[ptr+4]` = ponteiro de tabela (usado nas leituras de `rectVal`/`typeTableVal`/`actionTableEntry`) — MÉDIA |
| +0x08 | s16 | tipo/kind (índice em `monInfoData`) — `kind08` |
| +0x0a | u16 | campo de ataque (`atkField`, Fase 6). Faixas: `[100,199]` = 2º drop na morte; `[200,299]` = ataque sem cooldown |
| +0x0e | s16 | `==1` → `checkMonsterBeaten` ignora; `==1` no caminho de morte com modo −1 → `Game+0x7574 = 0xFFFF` — `field0e` |
| +0x10 | s16 | nível (`level`) |
| +0x12 | u16 | **estado**: 0 vivo, 1 morrendo, 2 morto aguardando, 3 renascendo (6 aparece no caminho de ação — ver §7) — `state` |
| +0x14 | u16 | temporizador do estado (morrendo: sobe 1→15; renascendo: desce 15→0) — `timer14` |
| +0x16/+0x18 | s16 | posição "tile" (`posTileX16`/`posTileY18`) — MÉDIA |
| +0x1a/+0x1c | s16 | posição "pixel" (`field1a`/`field1c`) — efeitos, drop, retângulo |
| +0x1e | u16 | contador que cicla 0..5 (`(x+1) % 6`) — `timer1e` |
| +0x20 | u32 | **HP** (`hp`) |
| +0x24 | u32 | HP máx (`maxHp24`, restaurado pelo `Mon_initMonster`) |
| +0x28 | u16 | ataque; +0x2a defesa; +0x2c s16; +0x2e s16 taxa de crítico; +0x30 s16 esquiva (Fase 6) |
| +0x34 | s16 | ação atual (`field34`). Vistos: `0x4ba` (1210), `0x5e3` (1507), `0x710` (1808), `0x771` (1905); Fase 6 viu `0x4b9`/`0x773` em `monsterHitProc` |
| +0x3c | u16 | índice na tabela de ação (`field3c`) |
| +0x3e | u16 | contador de ação (`actionCount3e`, sobe 1/quadro; zera ao trocar de ação) |
| +0x42/+0x44 | s16 | posição-alvo (`targetX42`/`targetY44`, definida por `Monster_setTarget`) |
| +0x48 | u32 | flag passada a `setAttackRect` (flip) — `field48` |
| +0x4c | u32 | `!=0` → `dropItem` vai para o caminho raro — `field4c` |
| +0x50..+0x5e | **8×** u16 | valores de DoT (dano restante por slot) |
| +0x60..+0x6e | **8×** u16 | temporizadores de DoT. **+0x60 > 0 impede o monstro de atacar** (§7.4). Slot 0 nunca causa dano (§7.4) |
| +0x70 | u32 | quadro do último ataque ao herói (`lastHitFrame70`, cooldown, §7.5) |
| +0x74 | u32 | contador do ramo 0x187ea (`field74`) — BAIXA |
| +0x84 | u32 | quadro da morte (`deathFrame84` = `Game+0x7cd4` no momento da morte) |

**Correção ao MAPA anterior:** são **8** slots de DoT, não 7. Valores em
+0x50,+0x52,+0x54,+0x56,+0x58,+0x5a,+0x5c,+0x5e; timers em
+0x60,+0x62,+0x64,+0x66,+0x68,+0x6a,+0x6c,+0x6e. Os slots +0x52/+0x56/+0x58
(valores) e +0x60/+0x62/+0x66/+0x68 (timers) já existem como campos de
`CombatMonster` (Fase 6); os demais vivem em `CombatMonsterU3`
(`dotV50/dotV54/dotV5a/dotV5c/dotV5e`, `dotT64/dotT6a/dotT6c/dotT6e`).
Os acessores `u3DotValue/u3DotTimer` roteiam p/ o armazenamento certo.

### 1.2 Game — campos usados neste update (além dos da Fase 6)

| Off | Tipo | Uso |
|-----|------|-----|
| +0x2c84 | 4× 0x18 B | retângulos de ataque (`CombatAtkRect`, loop 1 do `procMonster`, §7.1). Entrada: +0x00 timer, +0x02 tipo, +0x04 índice, +0x06 contador, +0x08/+0x0a passo, +0x0c contador de passos, +0x0e/+0x10 posição, +0x14 dono (índice do monstro, −1 = nenhum) |
| +0x2c6c | u16 | `rectPre`: escrito pelo ramo 0x18b34 (timer anterior do retângulo) |
| +0x2cf2/+0x2cf4 | u16 | `rectSpill`: lido pelo deslocamento tipo 2 no slot 3 |
| +0x3e76 | 20× u8 | `Game+0x3e76+i` = 1 → slot de drop `i` ocupado |
| +0x3e8c | 20× u32 | carimbo de criação do drop (`Game+0x7cd4`) |
| +0x3e90 | 20× 60 B | nome do drop (texto) |
| +0x3eb8 | 20× 60 B | registro do drop: +0x00 x, +0x02 y, +0x04 tipo, +0x06 0, +0x08 flag, +0x0a itemId |
| +0x4790 | 3× 64 B | anel de 3 mensagens (`CombatInfoMsg`: +0x00 quadro, +0x04 texto 60 B) |
| +0x4850 | u16 | `infoMsgIdx4850`: próximo slot do anel |
| +0x4854 | s16 | **estado global** (`mode4854`). Morte com recompensa só no modo 0; ataque ao herói sem gate no modo < 0; `procMonster` roda nos modos −2/−1 e 0–4 (ver §7) |
| +0x4862 | u16 | flash de crítico: `=4` quando `heroHitProc` retorna 2 |
| +0x4878/+0x487a | s16 | posição do herói "tile" (`heroTileX4878`/`heroTileY487a`) — MÉDIA |
| +0x4890/+0x4892 | s16 | posição do herói "pixel" (`field4890`/`field4892`, Fase 6) |
| +0x4898 | u16 | direção do herói (`heroDir4898`, 0/1) — MÉDIA |
| +0x48ee | u16 | +1 a cada nível **par** no level-up (`attr48ee`, provável ponto de atributo — BAIXA) |
| +0x48f2/+0x48f6 | u16 | **MP atual / MP máx** (`mp48f2`/`mpMax48f6`) |
| +0x48f4/+0x48f8 | u16 | **HP atual / HP máx** (Fase 6: `total48f4`/`totalCap48f8`) |
| +0x48fa | s16 | nível do herói (`field48fa`); +0x48fc u32 = XP acumulado (`heroExp48fc`) |
| +0x48ba..+0x48c2 | 5× u16 | 5 atributos +1 por nível (`stats48ba`, identidade BAIXA) |
| +0x4900 | u16 | `skillCount4900` = `getHeroSkillNum(nível)` após level-up (gravação **incondicional**, §4) |
| +0x4998/+0x499c | s32 / u16 | alvo travado (`lockedTarget4998`, índice do monstro, −1 = nenhum) + temporizador (`lockTimer499c`, 30 quadros) |
| +0x4b50 | N× 0xb0 B | definições de quest (`CombatQuestDef`: +0x04 matchId, +0x08 tipo, +0x0a alvo, +0x0c monKind, +0x18 nome, +0x8c título) |
| +0x4c00 | N× 0xb0 B | progresso das quests (`questProgress`, u32 por quest — o campo lido é +0x00 do registro de progresso) |
| +0x7494 | u16 | nº de quests (`questCount7494`) |
| +0x7572/+0x7574 | u16 / s16 | nº de pets / índice do pet ativo (`petCount7572`/`petIdx7574`). `0 <= petIdx < petCount` = pet ativo |
| +0x75a8 | N× 24 B | pets (`CombatPet`: +0x00 tipo, +0x06 nível, +0x08 XP) |
| +0x775c | 7× u32 | flags "título de skill já concedido" (`skillLearned`, NICK[1..7]) |
| +0x7794 | 7× u32 | flags "título de abate já concedido" (`killTitleFlags`, NICK[15..21]) |
| +0x7824 | u32 | **total de abates** (`killCount7824`) |
| +0x7cd4 | u32 | contador de quadros (`frame7cd4`) — unidade NÃO DETERMINADA (certeza média: quadro; limiar 450 ≈ 28 s) |
| +0x7d30 | u32 | `!=0` é condição p/ `setHeroAction(5, dir)` após o monstro acertar (`heroExists7d30` — BAIXA, talvez "herói existe/vivo") |

**Não existe array "monRec".** `Game+0x1530+i*0x88` cai DENTRO do
monstro `i` (`mon+0x34...`): +8 = `mon+0x3c`, +0x0a = `mon+0x3e`,
+0x3c = `mon+0x70` (último ataque ao herói). O stride é 0x88, não 0x90.

Tabelas globais (valores lidos de `libdestinia_jni.so`):
`NICK_CON_ACQUIRE` em 0x44e30 (40 u32s):
`[0,5,10,20,40,60,80,99,5,10,20,30,40,50,60,50,100,200,500,1000,2000,50000,100,200,500,1000,2000,5000,10000,5,10,20,50,100,200,500,5,10,20,50]`;
`EQUIP_DROP_GRADE_RATIO` em 0x44a0c = `[800,150,40,9,1]` (5× u16);
`EQUIP_DROP_TYPE_RATIO` em 0x44a04 = `[20,20,20,8,8,8,8,8]` (8× u8);
`monInfoData` (registros de 32 B; só o campo +6 é usado aqui:
`questMatchId`, <0 = sem drop de quest);
`itemInfoData` (158 registros de 0xa6 bytes; `getNItemIdx` usa +0x00 e +0x02).

### 1.3 Filas de efeitos — confirmação da Fase 6 (ALTA)

Conferido instrução por instrução: o modelo da Fase 6
(`destinia_combat.h`) está **certo**, sem correção.

- `addEffNum(a0,a1,a2,a3,a4,a5)` 0x11e6c: 10 slots de 20 B em
  `Game+0x2d40`, livre quando `[slot+0x0c]==0`. Escreve `[+0x04]=a5`,
  `[+0x08]=a0`, `[+0x0a]=a1`, `[+0x0c]=10`, `[+0x10]=a2`, `[+0x14]=a3`,
  `[+0x16]=a4`. Se os 10 estiverem ocupados, **descarta silenciosamente**.
  Chamadas neste update: DoT (`addEffNum(0, i, dano, 0, -40, 0)`).
- `addEffData(a0,a1,a2)` 0x11f34: 10 slots de 16 B em `Game+0x2be0`,
  livre quando `[slot+0x04]==0`. Escreve `[+0x04]=1`, `[+0x08]=a0`,
  `[+0x0a]=0`, `[+0x0c]=a1`, `[+0x0e]=a2` (ou `a2−5` se `a0==11`).
  Se os 10 estiverem ocupados, descarta silenciosamente.
  Tipos vistos neste update: `7` = dano aleatório pós-acerto,
  `8` = especial (monstros 100/101), `10` = retângulo tipo 0,
  `11` = morte (timer 7), `12` = renascimento (timer 10),
  `13` = level-up.

## 2. Funções puras (folhas — instaláveis no hook)

Todas sem RNG, sem chamadas, sem acesso a memória global (salvo
indicação). Números transcritos da desmontagem; o teste de comparação
confere C++ == modelo Python em todos os casos.

### 2.1 `GameUI_getLvUpExp` — 0x24428 (ALTA)

`int32_t u3GetLvUpExp(int32_t level)` — XP para subir do `level` p/
o próximo: `(level+2 + level²/10)² + 20`, com divisão inteira com
sinal (`idiv`). Valores conferidos: level 0→24, 1→29, 5→101, 10→504,
20→3864, 50→91224, 98→1123620, 99→1168581, 100→1214424.
RNG: nenhum. Hook: folha instalável.

### 2.2 `getHeroSkillNum` — 0x11b14 (ALTA)

`int32_t u3GetHeroSkillNum(int32_t level)`: ≤4→1, ≤9→2, ≤14→4, ≤19→6,
≤24→8, ≤29→10, ≤39→11, senão 13. RNG: nenhum. Hook: folha instalável.

### 2.3 `GameCanvas_getGainExp` — 0x123f0 (ALTA)

`int32_t u3GetGainExp(uint16_t monLevel, int16_t heroLevel)`:
`d = monLevel − heroLevel + 20` (s16); se `d < 0` → 0;
`t = min(5*d, 100)`; retorno `(t * (level*(level+10)+20)) / 1000`
(`idiv`). Lê o nível do herói em `Game+0x48fa` (via GOT 0x44278).
Ex.: mesmo nível (`d=20`, `t=100`): `XP = (lvl² + 10·lvl + 20)/10`.
RNG: nenhum. Hook: folha instalável (lê `Game+0x48fa`).

### 2.4 `isInterRect` — 0x11e40 (ALTA)

`int32_t u3IsInterRect(const CombatRect &a, const CombatRect &b)`:
1 se `a.x ≤ b.x < a.x+a.w` **e** `a.y ≤ b.y < a.y+a.h`, com
**comparações com sinal em 32 bits**; `a.x+a.w` pode dar wrap de
32 bits (o original soma em 32 bits sem checar overflow).
**Correção ao MAPA anterior:** a comparação é com sinal, não sem sinal.
RNG: nenhum. Hook: folha instalável.

### 2.5 `setAttackRect` — 0x119dc (ALTA)

`void u3SetAttackRect(CombatRect &out, const uint8_t in[7],
int32_t argX, int32_t argY, int32_t flip, int32_t widen)`:
lê `in[3]`=(s8)x, `in[4]`=(s8)y, `in[5]`=w, `in[6]`=h
(`in[0..2]` não são usados). Se `widen != 0` e `w > 99`:
`w = asr(3w,1)`, `x = asr(3x + (3x<0 ? −1 : 0), 1)` (divisão por 2
com piso, não truncamento — importa quando x é negativo); idem
`h > 99` p/ `h` e `y`. Se `flip == 0`: `x += argX`, `y += argY`;
senão: `x = argX − x − w`, `y += argY`. Ordem dos args (ARM): o 5º
é `flip`, o 6º é `widen`.
**Correção ao MAPA anterior:** o widen só age quando `w>99`/`h>99`
e usa piso (`asr` com ajuste de −1 p/ negativo), não truncamento.
RNG: nenhum. Hook: folha instalável (5º/6º args na pilha).

### 2.6 `Monster_isBeatable` — 0x3d868 (ALTA)

`int32_t u3MonsterIsBeatable(const CombatMonsterU3 &mon)` — 1 = pode
levar dano. Lê `atkField` (mon+0x0a) e `field3c` (mon+0x3c):
`atkField` 5 ou 8 → (`field3c`==9 ou 10)?0:1, com `field3c` **sem
sinal**; `atkField` 9 → ((s16)`field3c`≤8)?1:0; `atkField` 506 → 0;
senão 1. RNG: nenhum. Hook: folha instalável.

### 2.7 `GameUI_getEquipIdx` — 0x23c40 (ALTA)

`uint16_t u3GetEquipIdx(uint16_t a0, uint16_t a1, uint16_t a2,
uint16_t a3)`: `r3 = min(a1,2)` se `a2 ≤ 39`; `min(a1,3)` se
`40 ≤ a2 ≤ 79`; se `a2 > 79`, `r3` = `a3` de entrada (quirk:
o valor de entrada de `a3` é usado como está). `tier`: `r3==4` →
`(a2−0x50)/10` (`idiv`); `r3==3` → `(a2−0x28)/10`; senão `a2/5`
(`uidiv`). Retorno `((r3<<8)|(a0<<5)|tier) & 0xFFFF`. RNG: nenhum.
Hook: folha instalável.

### 2.8 `GameUI_getNItemIdx` — 0x23ee8 (ALTA)

`uint16_t u3GetNItemIdx(uint16_t a0, uint16_t a1,
const std::vector<CombatItemInfo> &itemInfo)`: 158 registros de
0xa6 bytes a partir de `itemInfoData+4`; primeiro registro com
`[rec]==a0` e `[rec+2]==a1` → índice; senão o último com `[rec]==a0`;
senão 0. RNG: nenhum. Hook: folha instalável (lê a tabela via
GOT 0x44224, com cache).

### 2.9 `GameCanvas_mapCheck` — 0x15008 (ALTA)

`int32_t u3MapCheck(const CombatGameU3 &g, int32_t x, int32_t y)`:
`tx=(x&0xFFFFF)>>4` como s16, idem `ty`; se `x<0` ou `y<0` → 0;
se `tx+1 ≥ mapW` ou `ty+1 ≥ mapH` → 0; 1 sse os 4 tiles
`(tx,ty)`, `(tx+1,ty)`, `(tx,ty+1)`, `(tx+1,ty+1)` são todos zero
(andável). RNG: nenhum. Hook: **não instalado nesta versão** — lê o
mapa vivo via GOT 0x44344 e o layout do struct do mapa (largura em
+0x60, altura e ponteiro dos tiles) ainda não foi verificado contra
o jogo rodando. O C++ já está pronto e testado.

## 3. Mensagens, quests e renascimento

### 3.1 `addInfoMsg` — 0x17844 (ALTA)

`void u3AddInfoMsg(CombatGameU3 &g, const std::string &msg)`: anel de
3 mensagens em `Game+0x4790` (64 bytes cada: +0x00 quadro, +0x04
texto 60 B). `idx = (infoMsgIdx4850 + 2) % 3`; grava `frame = frame7cd4`
e copia o texto; `infoMsgIdx4850` avança (o índice aponta p/ o próximo
slot a escrever; o slot escrito é 2 posições atrás). RNG: nenhum.
**Correção ao MAPA anterior:** é um anel de 3, não uma lista
append-only; o índice e o quadro são parte do estado.

### 3.2 `addGetNickMsg` — 0x17a98 (ALTA)

`void u3AddGetNickMsg(CombatGameU3 &g, int32_t nickIdx,
U3GuestCalls &guest)`: **sem checagem de faixa**; registra
`"formatGetNickMsg"`, chama `guest.formatGetNickMsg(nickIdx)` (o texto
vem de dados vivos do convidado — formato em `MMain+0x25c`), depois
`addInfoMsg`. RNG: nenhum.

### 3.3 `checkQuestMonster` — 0x178a0 (ALTA)

`void u3CheckQuestMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
U3GuestCalls &guest)`: retorno cedo se `questCount7494 == 0`;
percorre **todas** as quests; se `quest.type == 2` e
`quest.monKind == mon.kind08` e `progresso < alvo` (sem sinal):
`prog++`; `formatQuestProgress(questIdx)` (recebe **só** o índice da
quest — o texto é montado pelo convidado, 0x29534) + `addInfoMsg`;
se `prog == alvo` → `formatQuestComplete(questIdx)` + `addInfoMsg`.
RNG: nenhum. Fronteira: os dois formatos de string são do convidado.

### 3.4 `Mon_initMonster` — 0x1740c (ALTA)

`void u3MonInitMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
U3GuestCalls &guest)`: `mon+0x1a = mon+0x16`, `mon+0x1c = mon+0x18`
(volta p/ a posição "tile"), `hp = maxHp` (+0x24), `setAction(mon,0,3)`
(via `GuestCalls` — fronteira U4), `field48 = 0`; se `mode >= 0`:
`atkField == 0` → `field3c = 10`; `== 4` → `field3c = 11`; senão
`actionCount3e = 0` e zera os 8 slots de DoT (valores e timers).
RNG: nenhum.

## 4. `GameCanvas_gainExpProc` — 0x17adc (ALTA)

`void u3GainExpProc(CombatGameU3 &g, uint32_t exp, uint32_t flag,
U3GuestCalls &guest)`. Chamado com `flag = 0` por `procMonster` e
`Monster_procSkill`; `endupQuest` também chama (args não verificados).

```c
void gainExpProc(int exp, int flag) {
    // A cabeça chama getLvUpExp(heroLevel) e descarta o resultado.
    if (flag != 0) goto principal;
    if (0 <= petIdx < petCount) {
        // --- o PET ganha XP junto (não substitui o herói) ---
        pet.exp += exp;
        if (pet.level >= heroLevel) {
            if (pet.level == heroLevel) pet.exp = 0;
            // cai no caminho principal em todos os casos
        } else {
            for (;;) {
                int need = getLvUpExp(pet.level);
                int cost = (need <= 9) ? 1 : need / 10;  // uidiv
                if (cost > pet.exp) break;
                pet.level++;
                pet.exp -= cost;
                if (pet.level >= heroLevel) {
                    if (pet.level == heroLevel) pet.exp = 0;
                    break;
                }
            }
        }
    }
principal:
    // --- o HERÓI ganha XP (sempre, com o valor cheio) ---
    heroExp += exp;
    int subiu = 0;
    while (getLvUpExp(heroLevel) <= heroExp /* sem sinal */
           && heroLevel <= 98) {
        heroExp -= getLvUpExp(heroLevel);
        heroLevel++;
        subiu = 1;
        if (heroLevel % 2 == 0) attr48ee++;
        stats48ba[0..4]++;              // +1 nos 5 stats
        calcHeroStat();                 // fronteira (GuestCalls)
        hp = maxHp; mp = maxMp;         // +0x48f4=+0x48f8, +0x48f2=+0x48f6
    }
    if (heroLevel == 99) heroExp = 0;   // DEPOIS do loop, não dentro
    if (!subiu) return;
    // --- celebração do level-up (só se subiu) ---
    int antes = skillCount4900;
    skillCount4900 = getHeroSkillNum(heroLevel);  // gravação INCONDICIONAL
    if (skillCount4900 > antes)                   // 0x17bf4: bhs pula a msg
        addInfoMsg(formatSkillNewMsg());           // se antigo >= novo
    for (int i = 1; i <= 7; i++) {                // 7 títulos, NICK[1..7]
        if (heroLevel >= NICK[i] && skillLearned[i-1] == 0) {
            skillLearned[i-1] = 1;
            addGetNickMsg(i);
        }
    }
    addEffData(13, heroX, heroY);       // SEM −15 no Y
    Sound_setPlay(1, 0x65, 1);          // fronteira (GuestCalls)
}
```

Pontos que o MAPA anterior errava (corrigidos aqui e no código):

- **O pet NÃO substitui o herói:** o caminho do pet **cai no caminho
  principal** — o herói sempre ganha o XP cheio também. (O `return`
  após o pet, que existia no modelo antigo, estava errado.)
- **Custo do pet:** `(need <= 9) ? 1 : need/10` (`uidiv`) — quando
  `need ≤ 9` o custo é **1**, não `need`.
- **Loop do pet:** não é `while (petLevel < heroLevel)`; é um loop que
  sai quando `custo > petExp`, e a cada nível verifica
  `petLevel >= heroLevel` (se `==`, zera o XP do pet e sai).
- **Nível 99:** `heroExp = 0` é feito **depois** do loop, não dentro.
  (Diferença que afetava o caso "herói já 99 ganha XP".)
- **`skillCount4900`:** a gravação é **incondicional** (0x17bf2: `strh`
  antes da comparação; 0x17bf4/0x17bf6: `bhs` pula a mensagem se
  antigo ≥ novo). A mensagem só aparece se o novo valor for maior.
- **Títulos de skill:** loop de **7** iterações (`i=1..7`), limiares
  `NICK[1..7]` = `[5,10,20,40,60,80,99]`, flags `skillLearned[i-1]`.
  (O MAPA anterior dizia 8 iterações com `NICK[1..8]` — o 8º valor,
  `NICK[8]=5`, não é usado aqui.)
- **`addEffData(13, heroX, heroY)` sem −15** no Y (diferente dos
  efeitos de dano, que usam `y−15`).
- `getLvUpExp` é deste update (folha, §2.1) — não do "update 7".
- `GameUI_calcHeroStat` (0x24fb0) e `Sound_setPlay` (0xe464) são
  fronteira (GuestCalls, §9). RNG: nenhum (só `getRandom` não é usado
  aqui; o RNG não é consumido pelo `gainExpProc`).

## 5. `GameCanvas_dropItem` — 0x16b7c (ALTA)

`void u3DropItem(CombatGameU3 &g, int32_t x, int32_t y,
CombatMonsterU3 &mon, U3GuestCalls &guest, CombatRng &rng)`.
`x`/`y` são `mon+0x1a`/`mon+0x1c` (ou a posição sondada, §7.6).
Usa `getRandom` em vários pontos — **a ordem das chamadas importa**
para reproduzir os mesmos drops (o estado do RNG fica em
`MMain+0x3910`, Fase 6).

```c
void dropItem(int x, int y, Monster *mon) {
    int roll100 = getRandom(100);           // 0..99
    int T = 80, M = 40;
    if (0 <= petIdx < petCount) {
        if (pet.type == 2)      { T = 90; M = 50; }
        else if (pet.type == 3) { T = 84; M = 40; }
    }
    if (roll100 >= T) {
        // 0x16d7a: caminho raro
        if (mon.field4c != 0 || (100 <= mon.atkField <= 199)) {
            int roll1000 = getRandom(1000);
            int grade = (roll1000 <= 949) ? 2 : (roll1000 <= 994) ? 3 : 4;
            int gradeRoll = getRandom(8);
            int level = mon.level + getRandom(3);
            int equipIdx = getEquipIdx(gradeRoll, grade, level, 0);
            slot.flag = 0; slot.type = 1; slot.itemId = equipIdx;
            slot.name = formatEquipDropName(equipIdx, getEquipName(equipIdx));
            goto fim;
        }
        return;  // sem drop
    }
    // Caminho normal: scan de slot livre (primeiro i 0..19 com ativo==0;
    // se nenhum, slot=20 e o original escreve fora do array — o modelo
    // retorna sem dropar, só roll100 consumido; ver §10.3).
    // Scan de quest: matchId = monInfo[mon.kind] + 6; se < 0 ou
    // questCount == 0 → dinheiro/item (0x16dcc); senão, p/ cada quest
    // com [Q+0x04]==matchId e progresso < alvo: itemId = [Q+0x0c];
    // se roll100 % itemId != 0 → drop de quest (tipo=2, flag=2,
    // itemId, nome via GameUI+0xab4).
    // 0x16dcc: se M > roll100 → dinheiro (flag=5, tipo=0,
    //   amount = (level*5+20) * (getRandom(41)+80) / 1000 (idiv),
    //   nome "%d Gold").
    // Senão roll100b = getRandom(100):
    //   ≤34 → 0x16f7e (roll1000 + pick ponderado GRADE_RATIO + roll100b2
    //         + pick TYPE_RATIO + level = max(mon.level+getRandom(3),0)
    //         + getEquipIdx(tipo, grade, level, 0), flag=0, tipo=1);
    //   35..64 → 0x16f10 (flag=1, tier roll ≤71→0, ≤89→1, ≤97→2,
    //         senão 3; getNItemIdx(tier, level/20), tipo=3).
    // Senão roll100c = getRandom(100):
    //   0..49  → 0x17044 (getNItemIdx(getRandom(4)+14, level/20));
    //   50..59 → 0x17084 (getNItemIdx(23, level/20));
    //   60..69 → 0x17096 (getNItemIdx(22, level/20));
    //   70..84 → 0x170be (tipo=5, getNItemIdx(getRandom(8)+5, level/20));
    //   85..89 → 0x1714c (tipo=4, roll1000 + pick GRADE_RATIO,
    //         getNItemIdx(24, pick));
    //   90..94 → 0x16e2c (getNItemIdx(13, level/20));
    //   95..99 → 0x170e2 (flag=3, tier roll ≤93→2, 94..98→3, 99→4;
    //         gradeRoll = getRandom(7); level = max(mon.level+getRandom(3),0);
    //         getEquipIdx(gradeRoll, tier, level, a3) com a3=(roll≤98)?1:0;
    //         nome via getMakeName; tipo = tier+4 (6,7,8)).
    // Cauda (fim): slot.x = x, slot.y = y, carimbo = frame7cd4,
    //   field06 = 0, ativo = 1.
}
```

Detalhes (ALTA, salvo indicação):

- `roll100 >= T` **não** é "sem drop" direto: vai p/ o caminho raro,
  que dropa equipamento se `field4c != 0` ou `atkField` em `[100,199]`,
  e só retorna sem dropar nos demais casos. (O MAPA anterior dizia
  `if (roll >= T) return` — errado.)
- **Campos de tipo nem sempre escritos**: nos ramos 0x17044/0x17084/
  0x17096/0x16e2c, `tipo`/`flag` **não** são escritos (mantêm o valor
  anterior do slot); em 0x170be/0x1714c só o `tipo` é escrito.
  (O implementador reproduz isso como está; o consumidor lê os campos
  como o original os deixou.)
- `pick ponderado`: subtrai os pesos de `r` até achar o primeiro peso
  maior que o resto; se nenhum, retorna `n` (o tamanho da tabela).
  Tabelas: `GRADE_RATIO` `[800,150,40,9,1]`, `TYPE_RATIO`
  `[20,20,20,8,8,8,8,8]` (§1.2).
- Nomes e formatos de string (`getEquipName`, `getNItemName`,
  `getMakeName`, `getQuestItemName`, `formatEquipDropName`,
  `formatMoneyName`) vêm de dados vivos do convidado via `GuestCalls`
  — nunca são inventados aqui. Os formatos de `sprintf`
  (`MMain+0x25c/0x264/0x340`, `GameUI+0xc1c`, `GOT+0x29b6c/0x2985a/
  0x29a08`) são NÃO DETERMINADO (§10).
- Pet: só muda `T`/`M` conforme `pet.type` (2 ou 3). O que os tipos
  2/3 significam não foi mapeado (BAIXA).

## 6. `checkMonsterBeaten` — 0x17470 (ALTA)

`int32_t u3CheckMonsterBeaten(CombatGameU3 &g, const uint8_t desc[7],
int32_t a1, int32_t a2, uint32_t a3, U3GuestCalls &guest, CombatRng &rng)`.
Único chamador de `heroHitProc` (Fase 6). `a1`/`a2` = posição do herói
(no call site 0x1c6a0 são `Game+0x4890/+0x4892`); `a3` é o `applyFlag`
do `heroHitProc` (0 = só calcula, 1 = aplica). Chamadores: `procHero`
0x1c6a0 passa `a3 = 1`; 0x1cbde passa `a3 = 0`.

```c
int checkMonsterBeaten(Game *g, const uint8_t desc[7], int a1, int a2, int a3) {
    Rect rect;
    if (desc[5] != 0)
        setAttackRect(&rect, desc, a1, a2,
                      /*flip*/ g->u16[0x4898] == 1,
                      /*widen*/ g->u16[0x4886] == 1);
    else
        rect = { g->s16[0x4878] - 10, g->s16[0x487a] - 10,
                 Grp->s16[0x5c] + 20, Grp->s16[0x5e] + 20 };
    int ret = 0;
    for (int i = 0; i < g->s32[0x1f9c]; i++) {
        Monster *mon = &g->mons[i];
        if (mon->u32[0x20] <= 0) continue;              // HP 0
        if (mon->s16[0x0e] == 1) continue;
        // posição PIXEL do monstro (mon+0x1a/+0x1c), não a "tile"
        if (!isInterRect(&rect, mon->s16[0x1a], mon->s16[0x1c])) continue;
        if (!Monster_isBeatable(mon)) continue;
        if (a3 != 0 && g->u16[0x499c] <= 9) {           // trava o alvo
            g->s32[0x4998] = i; g->u16[0x499c] = 30;
        }
        int r = heroHitProc(g, mon, i, a3);             // 0x135f0
        ret = r;                        // ATENÇÃO: sobrescreve até com 0
        if (r == 0) continue;
        if (mon->s16[0x34] > 1) goto flash;   // sem setAction
        if (g->s16[0x4854] < 0) goto flash;   // modo < 0: sem setAction
        // monstro "comum" (ação <= 1) e modo >= 0: vira o monstro p/ o herói
        if (a3 == 0) {
            int dx = abs(a1 - mon->s16[0x1a]);
            int dy = abs(a1 - mon->s16[0x1c]);   // usa a1 nos dois! (§10.1)
            int dir;
            if (dx > dy) dir = (a1 > mon->s16[0x1a]) ? 1 : 0;
            else         dir = (a2 > mon->s16[0x1c]) ? 3 : 2;
            Monster_setAction(mon, 3, dir);      // 0x3d78c (fronteira U4)
        } else {
            Monster_setAction(mon, 3, (u16)(g->u16[0x4898] ^ 1));
        }
    flash:
        if (r == 2) g->u16[0x4862] = 4;           // flash de crítico
        addEffData(getRandom(7), mon->s16[0x1a], (u16)mon->s16[0x1c] - 15);
    }
    return ret;
}
```

Pontos importantes:

- **Retorno = resultado do ÚLTIMO monstro que passou em todos os filtros**
  (0 = erro/sem acerto, 1 = acerto, 2 = crítico). Se um monstro posterior
  errar (`heroHitProc` = 0), o retorno volta a 0. (ALTA)
- O flash (`Game+0x4862 = 4`) e o `addEffData` acontecem para **todo**
  acerto (não só crítico); o crítico só escreve o `=4`. (ALTA)
- `isInterRect` usa a posição **pixel** (`mon+0x1a/+0x1c`).
  (O MAPA anterior usava `mon+0x16/+0x18` — errado.)
- A direção usa `a1` duas vezes no `dy` (bug do original — reproduzir,
  §10.1). E o `else` compara `a2 > mon.y` (pixel), não `a2 > dx`.
  (O MAPA anterior dizia `(a2 > dx) ? 3 : 2` — errado.)
- `desc` é o vetor de 7 bytes de entrada do `setAttackRect` (§2.5);
  `desc[5] == 0` → caminho principal (retângulo inline), senão ramo
  `setAttackRect`. (O MAPA anterior passava `g` como 2º arg — errado.)
- `Grp+0x5c/+0x5e` (tamanho do retângulo inline): semântica
  desconhecida (BAIXA — talvez tamanho do sprite do herói ou alcance).
- RNG: `getRandom(7)` uma vez por acerto (p/ o `addEffData`); o
  `heroHitProc` consome o RNG da Fase 6.

## 7. `procMonster` — 0x18580 (ALTA)

Sem argumentos, sem retorno. Roda 1× por quadro a partir do `mRun`
(modos −2, −1 sempre; modos 0–4 condicionalmente — ver §8).
Estrutura: **loop 1** (retângulos de ataque, §7.1) + **loop 2**
(monstros, §7.2) + som no fim (`hitFlag != 0` →
`Sound_setPlay(0x19, 0x5a, 1)` — fronteira, GuestCalls; `hitFlag` é
`[sp+0x30]`, zerado no início e escrito com o retorno de cada
`monsterHitProc`).

### 7.1 Loop 1 — retângulos de ataque (`Game+0x2c84`, 4 entradas)

Cada entrada é um `CombatAtkRect` (0x18 bytes): +0x00 timer (≤0 inativo,
1 = ataca, 2 = expirou), +0x02 tipo (0 móvel, 1 perseguidor, 2 deslocar),
+0x04 índice p/ tabela de contagem, +0x06 contador (cicla 0..5),
+0x08/+0x0a passo, +0x0c contador de passos, +0x0e/+0x10 posição,
+0x14 dono (índice do monstro, −1 = nenhum). O significado dos campos
+0x08/+0x0a/+0x0c é BAIXA (posição/contadores do retângulo em movimento).

```c
for (int i = 0; i < 4; i++) {
    AtkRect *r = &Game->tab2c84[i];
    if (r->s16[0x00] <= 0) continue;
    Monster *owner = &mons[r->s32[0x14]];   // dono (ponteiro +0x14)
    int val = *(u16*)(*([owner]+4) + r->s16[0x04]*8);  // loop 1 val
    if (r->s16[0x02] == 2) {
        // deslocar (0x189c0): r[i].field0e/field10 = r[i+1].field0e/field10
        // (slot 3 lê rectSpill[0]/[1] = Game+0x2cf2/+0x2cf4)
    } else if (r->s16[0x02] == 0) {
        if (r->s16[0x00] == 1) {
            // 0x18c34: sumA = field08+field0e (u16), sumB = field0a+field10;
            // counter06 = (counter06+1)%6;
            // dx=|heroX−sumA|, dy=|heroY−sumB|; se dx,dy ≤ 29:
            //   monsterHitProc(owner,0) → hitFlag; se ret≠0 e Game+0x7d30≠0
            //   → setHeroAction(5,2); addEffData(10, heroX, heroY−15);
            //   Game+0x4998=owner, 0x499c=30; field04++; timer=2.
            // Senão: se sumB ≥ rectBound[1]*16 OU sumA == 0 OU
            //   sumB ≥ rectBound[0]*16 → timer=0 e prev=0.
            // Em todos os casos: field0e=sumA, field10=sumB.
        } else {
            // timer != 1: se counter06 < val−1 → counter06++;
            // senão → 0x18b34 (timer=0, prev=0).
        }
    } else if (r->s16[0x02] == 1) {
        // perseguidor (0x188fa): só se owner.atkField == 102
        // dx=|heroX−rect.x|, dy=|heroY−rect.y|
        // se timer == 1 → perseguição (0x191e0, nunca volta):
        //   para se |dy|≤19 E |dx|≤19 (ambos) ou se field0c>60
        //   → timer=2, field04=12, counter06=0.
        //   Senão: signDx = (dx==0)?1:dx/|dx|; signDy = (dy==0)?1:dy/|dy|;
        //   se |dy|≤15 e |dx|≤15 → rect.x += 5*signDx;
        //   senão se |dx|>15 → rect.y += 5*signDy;
        //   senão (|dy|>15 e |dx|≤15) → diagonal rect.x += 3*signDx,
        //   rect.y += 3*signDy; counter06=(counter06+1)%6; field0c++.
        // senão (timer != 1): se |dy|≤19 e |dx|≤19 e counter06==0:
        //   monsterHitProc(owner,0) → hitFlag; se ret≠0 e Game+0x7d30≠0
        //   → setHeroAction(5,2); Game+0x4998=owner, 0x499c=30.
        // Depois counter06++; se >2 → timer=0.
    }
    // Tipos ≠ 0/1/2 → pula o retângulo.
}
```

Detalhes (ALTA, salvo indicação):

- **Loop 1 tipo-0, contador esgotado (0x18b34):** grava **0** (o tipo)
  em `rect[i].timer` E no timer anterior (`rectPre` se `i==0`, senão
  `rect[i-1].timer`).
- O bloco 0x190f8 (chamado do scan de 8 entradas em 0x18876) escreve
  uma entrada nova na tabela (copia 24 bytes com `ldm/stm`). (MÉDIA)
- `monsterHitProc` é chamado aqui com `applyFlag = 0`. (ALTA)
- Identidade da tabela `[GOT+0x27c]` (2 u16s de limite do ramo 0x18c34):
  NÃO DETERMINADO — os valores passam por `rectBound0`/`rectBound1`.

### 7.2 Loop 2 — monstros (máquina de estados em `mon+0x12`)

```c
for (int i = 0; i < Game->s32[0x1f9c]; i++) {
    Monster *mon = &Game->mons[i];
    switch (mon->u16[0x12]) {
    case 1:  // morrendo — timer sobe 1..15
        if (mon->u16[0x14] > 14) mon->u16[0x14] = 15;
        else mon->u16[0x14]++;
        if (mon->u16[0x14] == 7)
            addEffData(11, mon->s16[0x1a], mon->s16[0x1c] - 15);
        if (mon->u16[0x14] == 15) goto morte;
        continue;
    case 3:  // renascendo — timer desce 15..0
        mon->u16[0x14]--;
        if (mon->u16[0x14] == 10)
            addEffData(12, mon->s16[0x1a], mon->s16[0x1c] - 15);
        if (mon->u16[0x14] == 0) mon->u16[0x12] = 0;
        continue;
    case 2:  // morto, aguardando renascer
        if (Game->s16[0x4854] >= 0 && mon->u32[0x4c] == 0
            && mon->u16[0x0a] <= 99
            && (Game->u32[0x7cd4] - mon->u32[0x84]) > 450) {
            mon->u16[0x12] = 3;
            Mon_initMonster(mon);   // 0x1740c (§3.4)
        }
        continue;
    default: // vivo — §7.3 a §7.6
        procMonster_vivo(mon, i);
        continue;
    }
morte:
    if (Game->s16[0x4854] == 0) goto morte_com_recompensa;   // §7.6
    if (Game->s16[0x4854] == -1 && mon->s16[0x0e] == 1) {
        Game->u16[0x7574] = 0xFFFF; GameUI_calcHeroStat();  // fronteira
    }
    mon->u32[0x84] = Game->u32[0x7cd4];
    mon->u16[0x12] = 2;
    continue;
}
```

Constantes: timer de morte = 15 quadros (~0,94 s a 16 FPS); efeito 11
no quadro 7; renascimento com efeito 12 no quadro 10; espera p/
renascer = **450 quadros** (~28 s); só renasce se `mon+0x4c == 0` e
tipo `<= 99`. (ALTA)
**Correção ao MAPA anterior:** no modo −1 com `field0e == 1`,
`Game+0x7574` recebe **0xFFFF**, não 1.

### 7.3 Monstro vivo — contador, HP e DoT

```c
void procMonster_vivo(Monster *mon, int i) {
    int val = *(u16*)(*([mon]+4) + mon->s16[0x3c]*8);  // loop 2 "vivo" val
    Monster_setTarget(mon);   // fronteira U4 (§9); define mon+0x42/+0x44
    int dx = abs(mon->s16[0x42] - mon->s16[0x1a]);
    int dy = abs(mon->s16[0x44] - mon->s16[0x1c]);
    int newCount = mon->u16[0x3e] + 1;
    int storeCount = newCount;
    if (mon->s32[0x20] <= 0) {                 // HP <= 0 (0x18aca)
        if ((s16)newCount >= (s16)val) {
            mon->u16[0x12] = 1; mon->u16[0x14] = 1;
            storeCount = val - 1;
        }
        // senão: DoT com storeCount = newCount
    } else if (mon->s16[0x60] > 0) {           // timer60 > 0 (0x18a80)
        if ((s16)newCount >= (s16)val) {
            storeCount = 0;
            if (mon->s16[0x34] != 0) Monster_setAction(mon, 0, -1);
        }
        // senão: storeCount = newCount (não ataca — o timer impede)
    } else {                                    // timer60 <= 0: pode agir
        if ((s16)newCount >= (s16)val) {
            Monster_procNewAction(mon, dx, dy); // fronteira U4 (§9)
            storeCount = 0;
        } else if (Game->s16[0x4854] < 0) {
            // atkField em [200,299] e ação <= 3
            if ((u16)(mon->atkField - 200) <= 99 && mon->s16[0x34] <= 3)
                Monster_procNewAction(mon, dx, dy);
        } else {
            if ((mon->u16[0x12] == 0 || mon->u16[0x12] == 6)
                && dx <= 79 && dy <= 79 && dx + dy <= 119)
                Monster_procNewAction(mon, dx, dy);
        }
    }
    mon->u16[0x3e] = storeCount;
    dotLoop(mon, i);                            // §7.4
    actionDispatch(mon, i);                     // §7.5
}
```

Regras de `actionCount3e` (resumo): = `newCount` (= old+1) normalmente;
= **0** quando `timer60 > 0` E `newCount ≥ val` (tanto com ação==0 quanto
≠0, este último após `setAction(mon,0,−1)`); = **val−1** no caso de morte
por HP≤0; = **0** após `procNewAction` pelo caminho "perto" (0x18d94),
mas = `newCount` após `procNewAction` pelos caminhos 0x18b2c e 0x18f96.
(ALTA — verificado no teste: o `storeCount` de cada caminho é conferido.)

### 7.4 DoT — bloco local 0x18738 (dano ao longo do tempo)

8 slots (valores +0x50..+0x5e, timers +0x60..+0x6e). O contador `r6`
começa em **0xFFFF** e incrementa a cada slot (mesmo nos com timer≤0),
de modo que o slot 0 é consumido pelo estado inicial e **nunca causa
dano** — o dano só acontece nos slots **1 e 2** (0-based), isto é,
+0x52/+0x62 e +0x54/+0x64.

```c
void dotLoop(Monster *mon, int monIdx) {
    uint16_t r6 = 0xFFFF;
    for (int i = 0; i < 8; i++) {
        uint16_t timer = dotTimer(mon, i);
        if ((s16)timer <= 0) { r6++; continue; }   // timer≤0 fica
        if (r6 > 1) { setDotTimer(mon, i, timer - 1); r6++; continue; }
        // r6 == 0 ou 1 (slots 1 e 2): dano só se timer % 15 == 1
        if ((s16)timer % 15 != 1) {
            setDotTimer(mon, i, timer - 1); r6++; continue;
        }
        int dmg = dotValue(mon, i) / (timer / 15 + 1);  // idiv
        setDotValue(mon, i, dotValue(mon, i) - dmg);
        addEffNum(0, monIdx, dmg, 0, -40, 0);
        mon->u32[0x20] = max(0, mon->u32[0x20] - dmg);  // HP
        setDotTimer(mon, i, timer - 1);
        r6++;
    }
}
```

Ou seja: dano só nos slots 1 e 2, só quando `timer % 15 == 1`;
`dano = valor / (timer/15 + 1)` (`idiv`); `valor −= dano`;
`addEffNum(0, monIdx, dano, 0, −40, 0)`; `hp = max(0, hp−dano)`;
`timer−−` em todos os slots com `timer > 0` (`timer ≤ 0` fica).
**Correção ao MAPA anterior:** são 8 slots, e o dano é nos slots
**1 e 2** (0-based), não 0 e 1 — o `r6` inicial 0xFFFF desloca o índice.
O dano do DoT **reduz o HP diretamente** (não passa por
`monsterHitProc`). (ALTA)

### 7.5 Dispatch de ação e ataque ao herói

`action = mon.field34` (s16). Dispatch (ALTA):
0x771 → 0x4ba → 0x5e3 → 0x710 → tabela.
- 0x771: `actionCount3e == 9` → especial (0x18aa0), senão cai na
  checagem 0x710 (falha → tabela).
- 0x4ba: `== 7` → especial, senão → checagem 0x710 → tabela.
- 0x5e3: `== 4` → especial, senão → tabela direto.
- 0x710: `== 8` → especial, senão → tabela.
O "especial" é `monsterSpecialAction` (fronteira U4, §9): se tratar o
monstro, pula a tabela; senão cai nela.

**Tabela de ação (0x187ea):** byte =
`*([tipo]+field3c*8+4] + actionCount3e*16 + 5)`; `== 0` → `field74++`,
próximo monstro; senão → `setAttackRect` + caminho do herói/scan.

**Caminho do herói (0x18eba):** o monstro monta seu retângulo com
`setAttackRect` (0x189d6, `flip = mon+0x48`, `widen = 201 − atkField`)
e testa se o herói (`Game+0x4890/+0x4892`) está dentro com
`isInterRect`. Cooldown vale para `atkField` **fora** de `[200,299]`;
`[200,299]` ataca direto. Cooldown: `(frame − lastHitFrame70) ≤ 1`
(unsigned) → pula o ataque. Direção: `dy < dx` →
`(heroX < mon.x) ? 1 : 0`; senão → `(heroY ≥ mon.y) ? 2 : 3`.
`monsterHitProc(mon, 1)`; se ret≠0 e `Game+0x7d30 ≠ 0` e `mode ≥ 0` →
`setHeroAction(5, dir)`; `lastHitFrame70 = frame`;
`Game+0x4998 = mon`, `0x499c = 30`; depois checagem de modo:
`mode == −1` → scan monstro×monstro, senão `field74++`.

**Monstro×monstro (0x18a32/0x18e12):** `Monster_isBeatable` no
**alvo**; `field34 ≤ 1` do **alvo**; direção: `|dy| < |dx|` →
`(alvo.x < atacante.x) ? 1 : 0`; senão →
`(alvo.y ≥ atacante.y) ? 2 : 3`; `setAction(alvo, 3, dir)`.
Scan pula `hp == 0` e `field0e` igual ao do atacante.
`monsterHitMonProc(atacante, j)`; se ret==0 ou `mode < 0` → próximo `j`.

### 7.6 Morte com recompensa (0x188cc/0x18b46)

```c
// mode == 0:
dropItem(mon->s16[0x1a], mon->s16[0x1c], mon);          // §5
if (100 <= mon->u16[0x0a] <= 199) {
    // 2º drop: 4 posições — x = mon.x + (k>>1)*32 − 16,
    //   y = mon.y + (k&1 ? −16 : +16); primeira andável via mapCheck,
    //   senão a última.
    dropItem(x, y, mon);        // SEGUNDA chamada
}
int exp = getGainExp(mon);      // §2.3
gainExpProc(exp, 0);            // §4
checkQuestMonster(mon);         // §3.3
Game->u32[0x7824]++;            // total de abates
for (int j = 0; j < 7; j++) {   // marcos de título, NICK[15..21]
    if (Game->u32[0x7824] >= NICK[15 + j]
        && Game->u32[0x7794 + 4*j] == 0) {
        Game->u32[0x7794 + 4*j] = 1;
        addGetNickMsg(15 + j);  // 0x17a98
    }
}
// mode == −1 e field0e == 1 → Game+0x7574 = 0xFFFF, calcHeroStat()
// (ver §7.2). Cauda (todos os modos de morte):
mon->u32[0x84] = Game->u32[0x7cd4];
mon->u16[0x12] = 2;
// Mode ≠ 0 e ≠ −1 → só a cauda.
```

Marcos de abate (ALTA, lidos da tabela): **50, 100, 200, 500, 1000,
2000, 50000** (`NICK[15..21]`).

## 8. Chamadores (ALTA — varredura completa de `bl` no `.text`)

| Função | Endereço | Chamadores |
|---|---|---|
| `checkMonsterBeaten` | 0x17470 | `procHero` 0x1c6a0 (`a3 = 1`) e 0x1cbde (`a3 = 0`) — **só esses dois** |
| `procMonster` | 0x18580 | `GameCanvas_mRun` 0x1f5b4 (modos −2/−1) e 0x1f764 (modos 0–4, condicional) — **só o `mRun`** |
| `GameCanvas_dropItem` | 0x16b7c | `procMonster` 0x18b4c e 0x18e0c; `Monster_procSkill` 0x3f57a |
| `GameCanvas_gainExpProc` | 0x17adc | `procMonster` 0x18b68; `Monster_procSkill` 0x3f56a; `endupQuest` 0x17de2 |
| `GameCanvas_getGainExp` | 0x123f0 | `procMonster` 0x18b60; `Monster_procSkill` 0x3f564 |
| `heroHitProc` | 0x135f0 | **só** `checkMonsterBeaten` 0x17572 |
| `monsterHitProc` | 0x132b4 | `procMonster` 0x18974, 0x18caa (loop 1) e 0x18f2c (loop 2) |
| `monsterHitMonProc` | 0x13088 | `procMonster` 0x18e22 (loop 2, skill) |
| `addEffNum` | 0x11e6c | Fase 6 (0x131cc, 0x133c4, 0x1389c) + `procMonster` 0x187ac + `procHero` 0x1c5a0 |
| `addEffData` | 0x11f34 | Fase 6 + `checkMonsterBeaten` 0x175ca + `procMonster` 0x18bf4, 0x18cdc, 0x18d40 + `gainExpProc` 0x17c5a + `mRun` 0x1f9ce + `GameCanvas_mKeyPressed` 0x208c4 |

Detalhe importante — `Monster_procSkill` (0x3f105) tem o **mesmo trio
de morte** que o `procMonster`, mas só quando `Game+0x4854 == 0`:

```c
// Monster_procSkill, 0x3f55a..0x3f57a:
if (Game->s16[0x4854] == 0) {
    int exp = getGainExp(mon);
    gainExpProc(exp, 0);
    checkQuestMonster(mon);
    dropItem(mon->s16[0x1a], mon->s16[0x1c], mon);
}
```

Ou seja: monstro morto por **skill** também dropa e dá XP, pelo mesmo
caminho. (ALTA)

## 9. Fronteira com o Update 4 (monstros/IA)

O código nativo deste update **chama de volta o original** nessas
funções, pelo mecanismo do hook (mesmo padrão da Fase 6), via
`U3GuestCalls`. Nenhum corpo foi reimplementado aqui.

### 9.1 `Monster_setAction` — 0x3d78c (ALTA, mapeado por completo)

`void Monster_setAction(Monster *mon, int32_t action, int32_t param)`.
Puro, pequeno, sem chamadas e sem RNG. Efeito mapeado:
`mon+0x34 = action` (s16), `mon+0x48 = param` (u32). É chamado por
`checkMonsterBeaten` (`setAction(mon,3,dir)`), `procMonster`
(`setAction(mon,0,−1)` no caminho `timer60>0` e `setAction(alvo,3,dir)`
no scan monstro×monstro) e `Mon_initMonster` (`setAction(mon,0,3)`).
**Não implementado aqui por regra da tarefa** (é Update 4), mas é
"trivialmente interno e indispensável" — o comportamento acima é o que
o `GuestCalls` do teste reproduz, e o hook do Update 4 deve usar
exatamente isso. Certeza ALTA.

### 9.2 `Monster_setTarget` — 0x3d8ec (ALTA, mapeado por completo)

`void Monster_setTarget(Monster *mon)`. Puro, pequeno, sem chamadas e
sem RNG. Efeito mapeado: `mon+0x42 = Game+0x4890` (x do herói),
`mon+0x44 = Game+0x4892` (y do herói). Chamado uma vez por monstro
vivo por quadro, no início do caminho "vivo" do `procMonster` (§7.3),
antes do cálculo de `dx`/`dy`. **Não implementado aqui por regra da
tarefa** (é Update 4). Certeza ALTA.

### 9.3 `Monster_procNewAction` — 0x3f5d8 (fronteira, NÃO mapeado)

`void Monster_procNewAction(Monster *mon, int32_t dx, int32_t dy)`.
Escolhe a próxima ação do monstro (andar/atacar/skill) — é o coração
da IA. Chamado pelo `procMonster` nos três caminhos do §7.3
(`newCount ≥ val`, modo < 0 com `atkField` em `[200,299]` e ação ≤ 3,
modo ≥ 0 "perto"). Corpo NÃO mapeado; é Update 4. O teste reproduz
só o efeito observável no `procMonster` (`field34 = 0`, `field48 = 0`
no stub — o comportamento real de escolha de ação é do original).
Certeza ALTA de que existe e é chamado nesses pontos.

### 9.4 `Monster_procSkill` — 0x3f105 (fronteira, NÃO mapeado)

`void Monster_procSkill(Monster *mon)`. Skill do monstro; contém o
trio de morte (§8) quando `Game+0x4854 == 0`. Corpo NÃO mapeado;
é Update 4.

### 9.5 Bosses e ação especial (fronteira, NÃO mapeado)

`mon+0x34` em `0x4ba`/`0x5e3`/`0x710`/`0x771` tem ramos próprios no
`procMonster` (dispatch §7.5): spawn de entradas na tabela
`Game+0x2c84`, skills, comportamentos especiais. O teste reproduz
só a interface: `monsterSpecialAction(mon, monIdx, action)` devolve
`true` se a ação tratou o monstro (pula a tabela de ação), `false`
para cair na tabela. O corpo é Update 4.

### 9.6 Outras fronteiras via `GuestCalls`

- `GameUI_calcHeroStat` — 0x24fb0. Corpo NÃO mapeado (fronteira B4).
  Chamado no level-up (§4) e na morte com modo −1 (§7.2).
- `setHeroAction` — 0x182e8. `setHeroAction(5, dir)` após o monstro
  acertar o herói (loop 1, caminho do herói, monstro×monstro).
  Corpo NÃO mapeado em detalhe; `procHero` 0x1c410 é o consumidor de
  `Game+0x4998/0x499c`.
- `Sound_setPlay` — 0xe464. `Sound_setPlay(1, 0x65, 1)` no level-up,
  `Sound_setPlay(0x19, 0x5a, 1)` no fim do `procMonster` (se algum
  `monsterHitProc` retornou ≠ 0). O som no iPhone hoje é silêncio
  (a chamada é no-op na Fase 6); o número exato do som é MÉDIA.
- Funções de nome/formato de string (§5): `getEquipName` 0x299ac,
  `getNItemName` 0x26014, `getMakeName` 0x29d7c, `getQuestItemName`
  (tabela `GameUI+0xab4`), `formatEquipDropName`,
  `formatMoneyName`, `formatQuestProgress` 0x29534,
  `formatQuestComplete`, `formatSkillNewMsg`, `formatGetNickMsg`.
  Os nomes vêm de dados vivos do convidado — nunca inventados aqui.
- Leituras de tabela do convidado: `rectVal` (loop 1),
  `typeTableVal` (loop 2 "vivo"), `actionTableEntry` (ramo 0x187ea
  e `setAttackRect` 0x189d6). São leituras de ponteiros do original
  (`[dono]+4`, `[mon]+4`, `[tipo]+field3c*8+4`); o hook as resolve
  na memória do convidado.

## 10. NÃO DETERMINADO

### 10.1 `checkMonsterBeaten`: `dy` usa `a1` duas vezes (ALTA que o código faz isso; BAIXA o porquê)

No cálculo da direção (0x17622–0x1764c), o código compara
`|a1 − monX|` com `|a1 − monY|` — os dois usam `a1` (confirmado nos
bytes). O esperado seria `|a2 − monY|`. Ou é um bug do original (o
monstro vira p/ o lado errado em alguns casos), ou `a1` não é "x".
**Reproduzido como está** (o objetivo é o mesmo comportamento, não
corrigir o jogo).

### 10.2 Unidade de `Game+0x7cd4` (MÉDIA: contador de quadros)

O limiar de renascimento (450) e o cooldown de ataque (≤1) são
consistentes com quadros a 16 FPS (450 ≈ 28 s), mas a unidade não foi
provada em runtime.

### 10.3 `dropItem`: slot cheio (MÉDIA)

Se os 20 slots estiverem ocupados, o scan termina com `slot = 20` e
o original escreve fora do array (sem checagem visível). O modelo
retorna sem dropar (só `roll100` consumido) — escolha segura, com o
mesmo resultado visível na prática (20 drops no chão ao mesmo tempo é
raro). A colocação exata do scan de slot livre em relação aos rolls
de cada caminho não foi determinada (o consumo de RNG é idêntico no
caso comum).

### 10.4 Identidade da tabela `[GOT+0x27c]` (2 u16s de limite do ramo 0x18c34)

Os valores passam por `rectBound0`/`rectBound1`; a identidade da
tabela (o que ela representa no jogo) não foi determinada.

### 10.5 Formatos de string (BAIXA/MÉDIA)

Formatos de `sprintf` em `MMain+0x25c/0x264/0x340`, `GameUI+0xc1c`,
`GOT+0x29b6c/0x2985a/0x29a08`: os nomes vêm de dados vivos via
`GuestCalls`, não inventados. Detalhes do helper 0x295c4 não mapeados.

### 10.6 Campos com significado não determinado

- `mon+0x74` (BAIXA); `Game+0x7d30` (BAIXA, talvez "herói existe/vivo").
- `Game+0x48ee` (provável ponto de atributo, BAIXA).
- Identidade dos 5 stats `0x48ba..0x48c2` (BAIXA).
- `Grp+0x5c/+0x5e` (BAIXA).
- Significado dos campos +0x08/+0x0a/+0x0c das entradas do loop 1 (BAIXA).
- Valores de `Game+0x4854` além dos ramos mapeados (MÉDIA).
- Corpo de `GameUI_calcHeroStat` (fronteira, §9.6); corpo de
  `Monster_procNewAction` (Update 4, §9.3); `checkHeroBeaten`/
  `procHero` em detalhe (fora do escopo — `procHero` 0x1c410 é o
  consumidor de `Game+0x4998/0x499c`).

### 10.7 `mon+0x60` como portão de ataque (MÉDIA)

O mesmo campo é o temporizador do slot 0 de DoT **e** o portão que
impede o ataque (`> 0` → não ataca). Quem reimplementar precisa manter
os dois efeitos no mesmo campo (o slot 0 nunca causa dano, §7.4).

### 10.8 Ordem das chamadas de `getRandom` (ALTA)

`dropItem` chama `getRandom` até 5 vezes por morte. A sequência exata
depende do caminho tomado. Qualquer reimplementação precisa consumir o
RNG **na mesma ordem e com os mesmos módulos**, senão os drops
divergem do original. O estado do RNG fica em `MMain+0x3910` (Fase 6).

## 11. Arquivos e testes

- `MAPA-U3.md` — este arquivo (reescrito em 2026-12-07 após o teste
  passar; corrige o MAPA anterior: 8 slots de DoT, dano nos slots 1–2,
  `setAttackRect` com piso, `isInterRect` com sinal, posição pixel no
  `checkMonsterBeaten`, direção com `a2 > mon.y`, `Game+0x7574=0xFFFF`,
  custo do pet = 1 quando `need ≤ 9`, pet cai no caminho principal,
  nível 99 → `heroExp=0` depois do loop, `skillCount` com gravação
  incondicional, 7 títulos de skill, `addEffData(13)` sem −15, anel de
  3 mensagens, `dropItem` com caminho raro, slot de drop com o layout
  do header).
- `destinia_combat_u3.h` / `destinia_combat_u3.cpp` — C++17 puro.
- `ref_model_u3.py` — modelo Python independente.
- `test_vectors_u3.txt` — 231 casos (PURE 74, DROP 37, BEATEN 30,
  PROC 50, GAINEXP 20, MONINIT 10, QUEST 10).
- `destinia_combat_u3_test.cpp` — teste de comparação; **0 falhas**.
- `destinia_combat_hook_u3.h` / `destinia_combat_hook_u3.cpp` — hook
  (folhas instaláveis; compostos travados por
  `DESTINIA_U3_ALLOW_COMPOSITE`, nunca definida).
- `elf_probe-u3-NOTAS.md` — o que muda em `elf_probe.cpp` na integração.
- Anotações: `procMonster-rest.ann.txt`, `dropItem.ann.txt`,
  `gainExpProc.ann.txt`, `getGainExp.ann.txt`, `setAttackRect.ann.txt`,
  `isInterRect.ann.txt`, `procHero-ctx1/ctx2.ann.txt`,
  `procSkill-ctx.ann.txt`; `annotate_u3.py`, `callers_u3.py`,
  `scanraw.py`, `symbols.txt`.

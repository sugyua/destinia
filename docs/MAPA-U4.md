# MAPA-U4 — monstros e IA nativos (update 4 do Destinia iOS)

Data: 2026-12-07. Mapeamento estático (desmontagem Thumb) de
`libdestinia_jni.so`, sem executar o jogo e sem Unicorn.
Base: `f6-work/` (modelo da Fase 6) + `u3-work/MAPA-U3.md` (fronteira do
update 3) + desmontagem nova gerada em `u4-work/` (28 funções, dumps
brutos `*.txt` e anotados `*.ann.txt`).

Endereços citados são **virtuais** (base de emulação 0x10000000; no
arquivo, offset == endereço virtual para `.text`/`.got`/`.rodata`).
O bit 0 dos endereços de símbolo indica Thumb; o código começa no
endereço par (ex.: `Monster_setAction` = símbolo 0x3d78d, código 0x3d78c).

## Como ler

- **ALTA** = lido direto da desmontagem, sem salto interpretativo.
- **MÉDIA** = estrutura/fluxo certos, mas o *significado* do campo/constante
  é inferência a partir do uso.
- **BAIXA** = palpite educado; precisa de confirmação em runtime.
- `Game` = objeto global `*0x77ee0` (32056 bytes). `MMain` = `*0x73dc0`.
  `GameUI` = `*0x83cd4`. `monInfoData` = `*0x7fc18` (3840 B, registros
  de 32 B). `netData` = `*0x81bf4`.
- Monstro: `Game+0x14fc + i*0x88`, `i < Game->s32[0x1f9c]` (contagem).
- Regra de ouro continua valendo: 16 FPS / 62,5 ms por quadro. Nada aqui
  muda timing; o mapa só descreve o comportamento existente.
- **Correção ao MAPA-U3 (§3.3 e §10):** o `procMonster` **NÃO** chama
  `Monster_procSkill` diretamente. Varredura completa de `bl` no `.text`
  (ver `callers-u4.txt`): o **único** chamador de `Monster_procSkill`
  é `Monster_procNewAction` (0x3f66c). Os blocos especiais do
  `procMonster` para os tipos 0x771/0x4ba/0x5e3/0x710 (0x187c4–0x18882)
  desviam para blocos locais, não para `procSkill`.

## 1. Tabela de funções

| Função | End. | Tam. | Assinatura (inferida) | Resumo | Conf. |
|---|---|---|---|---|---|
| `Monster_setActionD` | 0x3d77c | 16 | `void (Monster *mon, int action, int dir)` | Escreve ação/quadro direto, sem remapeamento | ALTA |
| `Monster_setAction` | 0x3d78c | 220 | `void (Monster *mon, int action, int dir)` | Ação → índice de quadro, com remapeamento por faixa de tipo (0–99, 100–199, 200–299); `dir<0` mantém a direção | ALTA |
| `Monster_isBeatable` | 0x3d868 | 70 | `int (Monster *mon)` | Portão de dano: tipo 5/8 só fora dos quadros 9–10; tipo 9 só com quadro < 9; tipo 506 nunca; resto sempre | ALTA |
| `Monster_setDir` | 0x3d8b0 | 58 | `void (Monster *mon, int x, int y)` | Vira o monstro para (x,y): `[0x3a]` = 2/3 (vertical), `[0x48]` = 0/1 (horizontal) | ALTA |
| `Monster_setTarget` | 0x3d8ec | 272 | `void (Monster *mon, ...)` — args ignorados | Define `[0x42]/[0x44]` = alvo: herói, outro monstro (modo −1) ou (−10000,−10000) = sem alvo | ALTA |
| `Monster_bossDiabloAction` | 0x3d9fc | 480 | `void (Monster *mon)` | IA do Diablo (tipo 108): skill 0x70f, ataques 0x70b–0x70e | MÉDIA |
| `Monster_bossKaiserAction` | 0x3dbdc | 420 | `void (Monster *mon)` | IA do Kaiser (tipo 106): skill 0x646, ataques 0x643–0x649 | MÉDIA |
| `Monster_bossTamurAction` | 0x3dd80 | 388 | `void (Monster *mon)` | IA do Tamur (tipo 105): skill 0x5e3, ataques 0x5df–0x5e2 | MÉDIA |
| `Monster_bossDefcanAction` | 0x3df04 | 308 | `void (Monster *mon)` | IA do Defcan (tipos 101 e 103): ataques 0x44f/0x451 | MÉDIA |
| `Monster_bossCaveAction` | 0x3e038 | 416 | `void (Monster *mon)` | IA do Cave (tipo 100): ataques 0x3eb–0x3f1 | MÉDIA |
| `Monster_bossSalamenderAction` | 0x3e1d8 | 672 | `void (Monster *mon)` | IA do Salamender (tipo 102): ataques 0x4b5–0x4ba | MÉDIA |
| `Monster_bossMagmaAction` | 0x3e478 | 424 | `void (Monster *mon)` | IA do Magma (tipo 109): ataques 0x76f–0x773 | MÉDIA |
| `Monster_netSswordAction` | 0x3e620 | 544 | `void (Monster *mon)` | "Jogador" de rede espada curta (tipo 202): lê `netData`, usa `setAction` | MÉDIA |
| `Monster_netBswordAction` | 0x3e840 | 588 | `void (Monster *mon)` | "Jogador" de rede espada longa (tipo 200): lê `netData`, usa `setAction` | MÉDIA |
| `Monster_bossBaramosAction` | 0x3ea8c | 480 | `void (Monster *mon)` | IA do Baramos (tipo 107): ataques 0x6a7–0x6ab; sonda `mapCheck` | MÉDIA |
| `Monster_bossSiresAction` | 0x3ec6c | 504 | `void (Monster *mon)` | IA do Sires (tipo 104): ataques 0x57d–0x57f; sonda `mapCheck` | MÉDIA |
| `Monster_netGunnerAction` | 0x3ee64 | 672 | `void (Monster *mon)` | "Jogador" de rede atirador (tipo 201): lê `netData`, usa `setAction`, sonda `mapCheck` | MÉDIA |
| `Monster_procSkill` | 0x3f104 | 1236 | `int (Monster *mon, int dx, int dy, int dir)` | Despacha skill por tipo; retorna 1 se iniciou algo, 0 se nada; inclui morte por skill (drop/XP) e spawn do tipo 6 | ALTA |
| `Monster_procNewAction` | 0x3f5d8 | 800 | `void (Monster *mon, int dx, int dy)` | Máquina de estados 0/4/6/10: perseguição, ataque, patrulha; chama `procSkill` e define velocidade | ALTA |
| `Monster_freeBoss` | 0x3f8f8 | 68 | `void (void)` | Libera imagem do chefe (`Game+0x7e8`) e dados (`Game+0x310`) | ALTA |
| `Monster_freeMonster` | 0x3f93c | 72 | `void (int idx)` | Libera imagem do grupo `(idx−1)/3` e dados (`Game+0x38+idx*8`) | ALTA |
| `Monster_loadBoss` | 0x3f984 | 196 | `void (int subIdx)` | Carrega `boss%d_head.wmb` + `boss%d.agd`; `3 → 1` | ALTA |
| `Monster_loadMonster` | 0x3fa48 | 236 | `void (int idx)` | Carrega `mon%d_%d_head.wmb` + `mon%d.agd` do grupo `(idx−1)/3`; idempotente | ALTA |
| `Mon_initMonster` | 0x1740c | 100 | `void (Monster *mon)` | HP cheio, pos. pixel = pos. tile, `setAction(0,3)`, zera DoT | ALTA |
| `Mon_createMonster` | 0x1bfc8 | 572 | `void (void)` | Cria todos os monstros do mapa: carrega dados, calcula HP/ATK/DEF por nível, `Mon_initMonster` | MÉDIA |
| `Mon_createBoss` | 0x15084 | 96 | `void (int code, int level)` | Cria 1 chefe em (224,192): `count=1`, tipo = código, `loadBoss(code%100)` | ALTA |
| `moveMonster` | 0x14a90 | 724 | `void (void)` | Move todos os monstros 1× por quadro via tabela de animação + `mapMoveCheck2` | MÉDIA |
| `GameUI_getMonsterAbl` | 0x248e8 | 104 | `void (int idx, int lvl, u16 *o1, u16 *o2, int *o3)` | Fórmulas de HP/ATK/DEF a partir de `monInfoData[idx]` e do nível | ALTA |

Fora do escopo deste update (só arestas de chamada, ver §7):
`checkMonsterBeaten` 0x17470 (616 B) e `procMonster` 0x18580 (3464 B)
— mapeados no update 3.

## 2. Layout da struct do monstro (0x88 bytes)

Consolidado Fase 6 + update 3 + este update. Campos novos deste update
marcados com ★.

| Off | Tipo | Uso |
|-----|------|-----|
| +0x00 | u32 ptr | ponteiro p/ struct de animação; `[ptr+4]` = ponteiro da tabela de quadros (usado em `procMonster`/`moveMonster`) |
| +0x06 | u16 | ★ zerado na criação; comparado com 506 no spawn do tipo 6 (semântica exata desconhecida — BAIXA) |
| +0x08 | u16 | ★ índice em `monInfoData` (usado no drop, U3) e código do monstro (em `Mon_createBoss`, `+0x08 == +0x0a == código`) |
| +0x0a | u16 | **tipo** (`atkField`): 0–99 comum, 100–199 chefe, 200–299 jogador de rede, 506 invocação do tipo 6 |
| +0x0e | u16 | grupo/flag: `==1` → ignorado por `checkMonsterBeaten` e por `setTarget` (modo −1) |
| +0x10 | u16 | nível |
| +0x12 | u16 | **estado**: 0 patrulha/parado, 1 morrendo, 2 morto aguardando, 3 renascendo, 4 perseguindo/atacando, 6 voltando(?), 10 parado especial (ver §5.2) |
| +0x14 | u16 | temporizador do estado (morrendo 1→15; renascendo 15→0; tipo 9 usa 15) |
| +0x16/+0x18 | s16 | posição "tile" (origem; `initMonster` copia p/ pixel) |
| +0x1a/+0x1c | s16 | posição "pixel" (posição real; lida por chefes, drops, retângulos) |
| +0x1e | u16 | contador que cicla 0..5 (`(x+1) % 6`) |
| +0x20 | u32 | **HP atual** |
| +0x24 | u32 | **HP máx** (`initMonster` copia p/ `+0x20`) |
| +0x26 | u16 | ★ escrito por `Mon_createMonster` (fórmula com `monInfoData` — MÉDIA: provavelmente defesa base ou 2º atributo) |
| +0x28 | u16 | ataque; +0x2a defesa; +0x2c s16; +0x2e s16 taxa de crítico; +0x30 s16 esquiva (Fase 6) |
| +0x34 | s16 | **ID da ação/animação atual** (ver §3: valores 0–19 comuns, 1000+ chefes) |
| +0x36/+0x38 | s16 | ★ **velocidade vx / vy** (valores −8..8; 5 em linha reta, 3 na diagonal; lida por `moveMonster` quando ação == 1) |
| +0x3a | s16 | **direção**: 0 esquerda, 1 direita, 2 cima, 3 baixo |
| +0x3c | s16 | **índice do quadro de animação** (dentro da ação) |
| +0x3e | u16 | contador de ação (sobe 1/quadro; zera ao trocar de ação) |
| +0x40 | u16 | ★ escrito por `procNewAction` (64 ao entrar no estado 4 vindo do 0; 0 ao entrar no 4 vindo do 6); **nenhuma leitura encontrada** nos arquivos mapeados — BAIXA |
| +0x42/+0x44 | s16 | posição-alvo (definida por `Monster_setTarget`; −10000 = sem alvo) |
| +0x48 | u32 | ★ direção horizontal espelhada: 0 esquerda, 1 direita (escrita por `setAction`/`setDir`; usada nas fórmulas de velocidade e no `setAttackRect` do `procMonster`) |
| +0x4c | u32 | `!=0` → `dropItem` vai para o caminho dinheiro/raro; `!=0` impede renascimento |
| +0x50..+0x5e | 7× u16 | valores de DoT (dano restante por slot) |
| +0x60..+0x6e | 7× u16 | temporizadores de DoT. **+0x60 > 0 impede o monstro de atacar** (U3); **+0x6c > 0 faz `moveMonster` escalar a velocidade de caminhada por `+0x5c/100`** (hipótese de "lentidão" — BAIXA, ver §8.4) |
| +0x70 | u32 | quadro do último ataque ao herói (cooldown, U3) |
| +0x74 | u32 | ★ **relógio próprio do monstro**: incrementado 1× por `procMonster` quando o quadro atual da animação tem byte de duração 0 (0x1881c–0x18820); base de todos os cooldowns de skill (`[0x74]−[0x7c] > 75` etc.) |
| +0x78 | u32 | ★ quadro da última ação/skill (`[0x74]` no momento; chefes e `procNewAction` usam p/ cooldown de 45) |
| +0x7c | u32 | ★ quadro da última skill (`[0x74]` no momento; cooldown de 75) |
| +0x80 | u32 | ★ quadro do último spawn (tipo 6; cooldown de 45) |
| +0x84 | u32 | quadro da morte (`Game+0x7cd4` no momento da morte) |

Campos ainda não mapeados: `+0x02`, `+0x04`, `+0x0c`, `+0x22`
(2 bytes entre HP máx e `+0x26`), `+0x32`, `+0x3?` (nada entre
`+0x3e` e `+0x40`), `+0x46`, `+0x4a`, `+0x4e`, `+0x76`, `+0x7a`,
`+0x7e`, `+0x82`, `+0x86..+0x87`.

### Game — campos usados neste update (além de Fase 6 / U3)

| Off | Uso |
|-----|-----|
| +0x38 | tabela de 8 B por tipo de monstro (dados carregados; liberada por `freeMonster`) |
| +0x334 | ponteiro copiado p/ `Game+0x7ec` no `loadBoss` (semântica desconhecida — BAIXA) |
| +0x310 | destino dos dados `.agd` do chefe (`loadBoss` chama `0x1cf40(Game+0x310, nome)`) |
| +0x4854 | estado global do GameCanvas (ver U3 §9.6) |
| +0x4876 | flag: `!=0` → `setTarget` devolve sem alvo |
| +0x4886 | flag lida por `moveMonster` no caminho da ação 3 (MÉDIA: estado de skill do herói) |
| +0x4894 | s16 lido por `moveMonster` no caminho da ação 3 (`<0` muda o cálculo; MÉDIA: skill do herói) |
| +0x498c / +0x4994 | flags: `!=0` → `setTarget` devolve sem alvo |
| +0x4a38 / +0x4a3a / +0x4a70 / +0x4a74 | estado de rede, lido/escrito pelas ações `net*` e por `procNewAction` (ramo do estado 10 — ver §8.2) |
| +0x6e8 | tabela de 12 B por grupo de monstro: `[+0]` = ponteiro da imagem carregada |
| +0x7e4 | u16 índice do chefe carregado (`loadBoss` guarda o `subIdx` original) |
| +0x7e8 | ponteiro da imagem do chefe; +0x7ec ponteiro copiado de `+0x334`; +0x7f0 retorno de `0x105a0` |

Tabelas globais: `MONSTER_IMG_NUM` `0x450e0` (21 bytes:
`[12,29,20,17,17,21,30,36,35,11,21,26,11,9,35,41,27,25,27,34,32]`
— nº de imagens por grupo de monstro, índice = `(idx−1)/3`);
`BOSS_IMG_NUM` `0x450f8` (10 bytes usados:
`[28,23,18,23,27,23,36,25,23,18]` — nº de imagens por chefe,
índice = `subIdx`).

## 3. `Monster_setAction` / `Monster_setActionD` — ação → quadro

```c
void Monster_setActionD(Monster *mon, int action, int dir) {
    mon->s16[0x34] = action;
    if (dir >= 0) mon->s16[0x3a] = dir;
    mon->s16[0x3c] = action;      // quadro == ação, sem remapeamento
    mon->u16[0x3e] = 0;
}

void Monster_setAction(Monster *mon, int action, int dir) {
    if (dir < 0) dir = mon->s16[0x3a];   // mantém a direção atual
    else mon->s16[0x3a] = dir;
    int t = (s16)mon->u16[0x0a];
    if (t <= 99) {
        mon->s16[0x3c] = action * 2;
        if (dir != 2) {
            mon->s16[0x3c]++;
            if (dir == 0 || dir == 1) mon->u32[0x48] = dir;
            else if (action == 3) mon->s16[0x3c]++;
        }
    } else if (t <= 199) {
        mon->s16[0x3c] = action;
        if (action == 3) {
            if (t == 101) {
                if (dir == 2) mon->s16[0x3c] = 2;
                else if (dir == 3) mon->s16[0x3c] = 4;
                else { mon->u32[0x48] = dir; mon->s16[0x3c] = 3; }
            } else mon->s16[0x3c] = 2;
        }
    } else if (t <= 299) {
        mon->u32[0x48] = 0;
        // remapeia a ação ANTES de guardar em [0x34]:
        if (action == 1)      { mon->s16[0x3c] = 12; action = 3; }
        else if (action == 2) { mon->s16[0x3c] = 24; action = 6; }
        else if (action == 3) { mon->s16[0x3c] = 20; action = 5; }
        else if (action == 0) { mon->s16[0x3c] = 8; }
        else if (action <= 87){ mon->s16[0x3c] = action * 4; }
        else                  { mon->s16[0x3c] = action; }  // > 87: quadro = ação, sem ajuste
        if (action <= 87 && dir != 1) mon->s16[0x3c] += dir;  // ajuste pela direção
    }
    // t > 299: quadro não muda
    mon->s16[0x3a] = dir;
    mon->s16[0x34] = action;   // para 200–299, a ação REMAPEADA (3/5/6)
    mon->u16[0x3e] = 0;
}
```

Notas (ALTA):
- As duas funções **não** tocam em `[0x48]` no caminho 100–199
  (exceto tipo 101 + ação 3 + dir 0/1) e nunca tocam em `[0x36]/[0x38]`
  (velocidade) — a velocidade é definida pelo chamador
  (`procNewAction`, chefes) ou pela tabela de animação (`moveMonster`).
- `setActionD` é usada **só** pelo `procSkill` (4 call sites) e
  grava o quadro igual à ação — é o caminho "ação direta" das skills
  especiais (12, 13, 14?, 15).
- Ações comuns vistas nos call sites: 0 parado, 1 andar, 2 atacar,
  3 virar/atacar (U3), 5, 6, 9 skill, 11, 12, 13, 14, 15.
  **Ação 9 = "skill"** em quase todos os tipos (ver §4).

## 4. `Monster_procSkill` — o despachante de skills

Assinatura (ALTA): `int Monster_procSkill(Monster *mon, int dx, int dy,
int dir)`. `dx`/`dy` são as distâncias absolutas ao alvo; internamente
só usa `max(dx,dy)`. `dir` é repassado a `setAction`/`setActionD`
(`procNewAction` passa −1 = manter direção). Retorna **1** se iniciou
alguma coisa, **0** se nada aconteceu. **Único chamador:
`Monster_procNewAction`** (0x3f66c).

```c
int Monster_procSkill(Monster *mon, int dx, int dy, int dir) {
    int d = max(dx, dy);              // u16
    int t = (s16)mon->u16[0x0a];
    switch (t) {
    case 0:
        if (mon->s16[0x3c] != 10) return 0;
        mon->u32[0x48] = 0;
        if (d <= 29) { Monster_setActionD(mon, 12, dir); return 1; }
        mon->u16[0x12] = 0; return 1;
    case 1: case 2: case 3: case 7:
        if (mon->u16[0x12] == 4 && d <= 59 && getRandom(100) <= 9
            && mon->u32[0x74] - mon->u32[0x7c] > 75) {
            Monster_setAction(mon, 9, dir);
            mon->u32[0x78] = mon->u32[0x7c] = mon->u32[0x74];
            return 1;
        }
        return 0;
    case 4:
        if (mon->s16[0x3c] != 11) return 0;
        mon->u32[0x48] = 0;
        if (d <= 39) { Monster_setAction(mon, 2, dir); return 1; }
        mon->u16[0x12] = 0; return 1;
    case 5: case 8:
        if ((u16)(mon->s16[0x3c] - 9) <= 3) {   // quadros 9..12
            if (mon->s16[0x3c] <= 10) {
                // sonda 4 posições ao redor do alvo com GameCanvas_mapCheck;
                // na 1ª livre, teleporta o monstro p/ lá ([0x1a]/[0x1c]);
                Monster_setAction(mon, 11, dir); return 1;
            }
            Monster_setAction(mon, 2, dir);
            mon->u32[0x78] = mon->u32[0x74]; return 1;
        }
        if (d >= 71 && d <= 129 && getRandom(100) <= 14
            && mon->u32[0x74] - mon->u32[0x7c] > 75) {
            Monster_setAction(mon, 9, dir);
            mon->u32[0x7c] = mon->u32[0x74]; return 1;
        }
        return 0;
    case 6:
        if (mon->s16[0x3c] == 12) { Monster_setActionD(mon, 13, dir); goto spawn; }
        if (mon->s16[0x3c] != 13) return 0;
        if (d < 70 || d > 99) return 0;
        if (mon->u32[0x74] - mon->u32[0x80] <= 45) return 0;
    spawn:
        if (mon->s16[0x42] < 0 || mon->s16[0x44] < 0) return 0;
        mon->u32[0x80] = mon->u32[0x74];
        // acha um slot de monstro tipo 506 em estado 2; se não houver,
        // usa mons[count] e count++:
        Monster *novo = slot_livre_506_ou_fim();
        memcpy(novo, mon, 0x88);
        novo->u16[0x0a] = 506;
        novo->s16[0x1a] = mon->s16[0x42];
        novo->s16[0x1c] = mon->s16[0x44] + 10;
        Monster_setActionD(novo, 15, dir);
        return 1;
    case 9:
        if ((u16)(mon->s16[0x3c] - 9) <= 1) {   // quadros 9..10: MORRE
            Monster_setAction(mon, 0, dir);
            mon->u16[0x14] = 15;
            mon->u32[0x84] = Game->u32[0x7cd4];
            mon->u32[0x20] = 0;                 // HP = 0
            mon->u16[0x12] = 2;                 // morto, aguardando
            if (Game->s16[0x4854] == 0) {       // ← mesmo trio do U3
                int exp = getGainExp(mon);
                gainExpProc(exp, 0);
                checkQuestMonster(mon);
                dropItem(mon->s16[0x1a], mon->s16[0x1c], mon);
            }
            return 1;
        }
        if (mon->u32[0x20] < mon->u32[0x24] / 3 && getRandom(100) <= 19) {
            Monster_setAction(mon, 9, dir); return 1;
        }
        return 0;
    case 10: case 12: case 14:
        return 0;
    case 11: case 13: case 15: case 16: case 17: case 18: case 19:
        if (d <= 74 && getRandom(100) <= 29
            && mon->u32[0x74] - mon->u32[0x7c] > 75) {
            Monster_setAction(mon, 9, dir);
            mon->u32[0x78] = mon->u32[0x7c] = mon->u32[0x74];
            return 1;
        }
        return 0;
    case 100: Monster_bossCaveAction(mon); return 1;
    case 101: case 103: Monster_bossDefcanAction(mon); return 1;
    case 102: Monster_bossSalamenderAction(mon); return 1;
    case 104: Monster_bossSiresAction(mon); return 1;
    case 105: Monster_bossTamurAction(mon); return 1;
    case 106: Monster_bossKaiserAction(mon); return 1;
    case 107: Monster_bossBaramosAction(mon); return 1;
    case 108: Monster_bossDiabloAction(mon); return 1;
    case 109: Monster_bossMagmaAction(mon); return 1;
    case 200:
        if (mon->u16[0x12] == 4) Monster_netBswordAction(mon);
        else Monster_setAction(mon, 0, -1);
        return 1;
    case 201:
        if (mon->u16[0x12] == 4) Monster_netGunnerAction(mon);
        else Monster_setAction(mon, 0, -1);
        return 1;
    case 202:
        if (mon->u16[0x12] == 4) Monster_netSswordAction(mon);
        else Monster_setAction(mon, 0, -1);
        return 1;
    case 506:
        mon->u16[0x12] = 2; mon->u16[0x14] = 15; return 0;
    default:
        return 0;
    }
}
```

Pontos importantes:
- **Ordem do RNG**: até 1 `getRandom(100)` por chamada, e só no
  caminho tomado (tipos 1/2/3/7, 5/8 longo, 9 HP baixo, 11/13/15–19).
  Chefes têm seu próprio `getRandom(100)` dentro da ação do chefe.
- **Ação 9 é a skill genérica** para quase todos os tipos comuns,
  sempre com cooldown de 75 quadros do relógio próprio (`[0x74]−[0x7c]`).
- **Tipo 9 se mata pela skill**: quadros 9–10 da animação viram morte
  com recompensa (drop/XP/missão) — é o segundo caminho de morte do jogo
  (o outro é o `procMonster`, U3 §3.6). **Dependência com o update 3:
  o trio `getGainExp`/`gainExpProc`/`dropItem` precisa existir no
  código nativo e ser chamado daqui também, não só do `procMonster`.**
- **Tipo 6 invoca**: clona o próprio monstro (0x88 bytes) num slot
  tipo 506, na posição do alvo (+10 em y), com ação 15.
- **Tipo 506 some**: vira estado 2 com timer 15 e retorna 0 (o
  `procMonster` depois trata como morto aguardando renascer — mas
  renascimento exige tipo `<= 99`, então 506 nunca renasce; ver §8.3).

## 5. `Monster_procNewAction` — a máquina de estados

Assinatura (ALTA): `void Monster_procNewAction(Monster *mon, int dx,
int dy)`. `dx`/`dy` = `|alvo − mon|` em pixels (calculados pelo
`procMonster` a partir de `[0x42]/[0x44]` vs `[0x1a]/[0x1c]`).
Sem retorno. Chamadores: `procMonster` em 3 pontos (0x18b2e — timer de
ação estourou; 0x18da2 — perto do alvo; 0x18fa4 — caminho de ataque).
Internamente calcula `sl = |[0x16]−[0x1a]|` e `sb = |[0x18]−[0x1c]|`
(diferença tile↔pixel, usada para saber se o monstro "chegou").

```c
void Monster_procNewAction(Monster *mon, int dx, int dy) {
    int sl = abs(mon->s16[0x16] - mon->s16[0x1a]);
    int sb = abs(mon->s16[0x18] - mon->s16[0x1c]);
    int mode = Game->s16[0x4854];
    // --- 1. transições de estado (só mudam [0x12] e [0x40]) ---
    switch (mon->u16[0x12]) {
    case 4: {
        int raio = 1050 + (mon->u32[0x20] < mon->u32[0x24] ? 20 : 0);
        if (dx <= raio && dy <= raio && dx + dy <= raio * 3 / 2) goto skill;
        // alvo longe demais:
        if (Game->u16[0x4a74] != 0) { mon->u16[0x12] = 10; goto skill; }  // ver §8.2
        if (sl + sb <= 19) mon->u16[0x12] = 0;
        else mon->u16[0x12] = 6;
        goto skill;
    }
    case 6:
        if (dx < 80 && dy < 80 && dx + dy < 120) {
            mon->u16[0x40] = 0; mon->u16[0x12] = 4; goto skill;
        }
        if (sl + sb <= 19) mon->u16[0x12] = 0;
        goto skill;   // senão continua 6
    case 0:
        if (dx < 80 && dy < 80 && dx + dy < 120) {
            mon->u16[0x40] = 64; mon->u16[0x12] = 4; goto skill;
        }
        if (sl <= 30 && sb <= 30 && sl + sb <= 45) goto skill;
        mon->u16[0x12] = 6; goto skill;
    default:
        goto skill;
    }
skill:
    // --- 2. tenta a skill ---
    if (mon->s16[0x42] > 0 && mon->s16[0x44] > 0)
        Monster_setDir(mon, mon->s16[0x42], mon->s16[0x44]);
    if (mon->u16[0x12] == 10) { Monster_setAction(mon, 0, -1); return; }
    if (Monster_procSkill(mon, dx, dy, -1) != 0) return;
    // --- 3. movimento, por estado ---
    switch (mon->u16[0x12]) {
    case 0: {   // patrulha: passo aleatório
        int rx = (getRandom(7) - 3) / 3;   // -1..1
        int ry = (getRandom(7) - 3) / 3;   // -1..1
        if (rx == 0 && ry == 0) { Monster_setAction(mon, 0, -1); return; }
        Monster_setDir(mon, mon->s16[0x16], mon->s16[0x18]);
        Monster_setAction(mon, 1, -1);
        set_velocidade_eixo(rx, ry);       // 5 em linha reta, 3 na diagonal
        return;
    }
    case 4: {   // perseguindo/atacando
        int d = max(dx, dy);
        if (d > 30) {
            int chance = (d * 100 - 3000) / 70;   // cresce com a distância
            if (mode < 0) chance *= 2;
            if (getRandom(100) < chance) {
                Monster_setAction(mon, 1, -1);   // andar até o alvo
                set_velocidade_perseguicao(dx, dy);
                return;
            }
            // se o sorteio falhar, cai no bloco de ataque abaixo
        }
        // perto (ou sorteio falhou): atacar ou ficar parado
        getRandom(100);   // ⚠ resultado DESCARTADO — consome o RNG à toa
        if (mode < 0) { Monster_setAction(mon, 2, -1); mon->u32[0x78] = mon->u32[0x74]; return; }
        if (d > 49) { Monster_setAction(mon, 0, -1); return; }
        if (mon->u32[0x74] < mon->u32[0x78]) { Monster_setAction(mon, 2, -1); mon->u32[0x78] = mon->u32[0x74]; return; }
        if (mon->u32[0x74] - mon->u32[0x78] <= 45) { Monster_setAction(mon, 0, -1); return; }
        Monster_setAction(mon, 2, -1); mon->u32[0x78] = mon->u32[0x74]; return;
    }
    case 6: {   // voltando: andar até o alvo com velocidade por eixo
        Monster_setDir(mon, mon->s16[0x16], mon->s16[0x18]);
        Monster_setAction(mon, 1, -1);
        if (sb <= 10)      { mon->s16[0x38] = 0;                         mon->s16[0x36] = (mon->u32[0x48]*2-1)*5; }
        else if (sl <= 10) { mon->s16[0x36] = 0;                         mon->s16[0x38] = (mon->s16[0x3a]*2-5)*5; }
        else               { mon->s16[0x36] = (mon->u32[0x48]*2-1)*3;   mon->s16[0x38] = (mon->s16[0x3a]*2-5)*3; }
        return;
    }
    default:
        return;   // estados 1, 2, 3, 5...: nada (o procMonster cuida deles)
    }
}
```

Detalhes (ALTA, salvo indicação):
- **Raio de perseguição 1050** (+20 com HP abaixo do máximo). É muito
  maior que o raio de detecção 80/120 do estado 0 — ou seja: o monstro
  **percebe** o herói a ~80 px, mas depois de engajado **persegue** até
  1050 px.
- **Velocidade**: `[0x36] = vx`, `[0x38] = vy`; `([0x48]*2−1)` dá −1
  (esquerda) ou +1 (direita); `([0x3a]*2−5)` dá −1 (cima, dir 2) ou +1
  (baixo, dir 3). Magnitude **5** em linha reta, **3** na diagonal.
- **Cooldown de ataque 45 quadros** (`[0x74]−[0x78]`) só no modo ≥ 0;
  no modo −1 o monstro ataca todo quadro em que `procNewAction` roda.
- **O `getRandom(100)` descartado** no caminho de ataque (0x3f7c2)
  consome o RNG sem usar o resultado — qualquer reimplementação precisa
  consumir o sorteio na mesma ordem, senão os drops/skills seguintes
  divergem (mesma regra do U3 §9.8).
- O ramo do estado 10 via `Game+0x4a74` parece inalcançável (ver §8.2);
  o estado 10 em si só aparece na checagem que manda ficar parado.

## 6. Chefes — o molde comum e as diferenças

Todas as 9 ações de chefe (`boss*Action`, tipo 100–109) seguem o mesmo
molde; as 3 ações `net*` (tipos 200–202) seguem outro (ver §6.2).

### 6.1 Molde do chefe (Diablo/Kaiser/Tamur lidos instrução por instrução; demais conferidos por constantes)

```c
void bossAction(Monster *mon) {   // só recebe o monstro
    int dx = abs(Game->s16[0x4890] - mon->s16[0x1a]);  // herói − monstro, pixels
    int dy = abs(Game->s16[0x4892] - mon->s16[0x1c]);
    int rand = getRandom(100);    // 1× na entrada (Tamur/Salamender: 2×)
    // --- skill: chance cresce com o tempo desde a última skill ---
    int chance = (mon->u32[0x74] - mon->u32[0x7c] - 60) / 2;
    if (rand < chance && dx <= 59 && dy <= 49 /* Diablo: dy <= 59 */) {
        mon->u32[0x78] = mon->u32[0x7c] = mon->u32[0x74];
        mon->s16[0x34] = ID_SKILL; mon->s16[0x3c] = QUADRO_SKILL;
        return;
    }
    // --- herói acima (heroY < monY) vs. abaixo: ramos diferentes ---
    // se rand <= 100 * (fator de tempo desde a última ação) e perto:
    //   ataque (ID_ATK / quadro), senão:
    // se rand <= 19 (ou 20): parado (ação 0, quadro 0), senão:
    //   andar (ação 1, quadro 1) com [0x36]/[0x38] = 0 / ±6 / ±7 / ±8
}
```

Diferenças que importam (ALTA — constantes lidas; semântica MÉDIA):
- **Chefes escrevem `[0x34]`/`[0x3c]` DIRETO**, sem passar por
  `Monster_setAction`: não zeram `[0x3e]`, não mexem em `[0x3a]`/`[0x48]`.
  O implementador precisa reproduzir isso (não trocar por `setAction`).
- **IDs de ação por chefe** (ação = `[0x34]`, quadro = `[0x3c]`):

| Chefe | Tipo | Skill (ação/quadro) | Ataques (ação/quadro) | Veloc. andar |
|---|---|---|---|---|
| Cave | 100 | — | 0x3eb/3, 0x3ee/6, 0x3ef/7, 0x3f1/9 | 6 |
| Defcan | 101, 103 | — | 0x44f/3, 0x451/5 | 6 |
| Salamender | 102 | 0x4ba/10 | 0x4b5/5, 0x4b6/6, 0x4b7/7, 0x4b9/9 | 6 |
| Sires | 104 | — | 0x57d/5, 0x57e/6, 0x57f/7 | 6 |
| Tamur | 105 | 0x5e3/7 | 0x5df/?, 0x5e1/5, 0x5e2/6 | 6 |
| Kaiser | 106 | 0x646/6 | 0x643/3+rand%3, 0x645/5, 0x647/0, 0x649/9 | 6 |
| Baramos | 107 | — | 0x6a7/3, 0x6a9/5, 0x6aa/6, 0x6ab/7 | 6 |
| Diablo | 108 | 0x70f/7 | 0x70b/3, 0x70c/4, 0x70d/5, 0x70e/5 | 7/8 |
| Magma | 109 | — | 0x76f/5, 0x771/7, 0x772/8, 0x773/9 | 6 |

- **Limiares de distância** variam por chefe (cmp vistos: 29, 39, 49,
  59, 69, 79, 80, 89, 99); o molde é o mesmo, os números mudam.
- **Extras por chefe** (ALTA que existem; semântica MÉDIA/BAIXA):
  - Kaiser: um ataque usa `__aeabi_uidivmod` — quadro = `3 + rand%3`
    (0x3dd28); skill 0x646 grava `[0x78]=[0x7c]=[0x74]`.
  - Salamender: o maior (672 B, 2 `getRandom`, 3 `__aeabi_idiv`,
    2 `__aeabi_uidivmod`, constantes 132/228 — fórmulas de dano/alcance
    próprias não destrinchadas).
  - Tamur: 2º `getRandom(100)` no ramo "herói acima" (`<=19` → parado).
  - Sires e Baramos: sondam `GameCanvas_mapCheck` (0x15008) antes de
    andar/atacar (provável desvio de obstáculo — MÉDIA).
  - Diablo: usa `curMapData+2` (largura do mapa?) no ramo de andar
    (`(largura−15)*16` como limite de x — MÉDIA).
  - Cave: lê `Game+0x4890` de novo no ramo de andar (vira para o herói).
  - Defcan: o menor (308 B); tipos 101 e 103 compartilham a mesma
    função — e `loadBoss` mapeia `3 → 1`, ou seja, o 103 usa os
    arquivos do 101.

### 6.2 Ações `net*` — os "jogadores" de rede (tipos 200–202)

Diferentes dos chefes: **usam `Monster_setAction`** (6–7 chamadas cada),
não escrevem `[0x34]` direto; velocidades 8; leem `netData` (`*0x81bf4`)
e `Game+0x4a38/+0x4a3a/+0x4a70` (estado da sessão de rede).
Estrutura comum: calcula `dx`/`dy` até o alvo `[0x42]/[0x44]`, decide a
direção (0–3) por comparação de eixos, zera `Game+0x4a38`, e escolhe
entre andar/atacar/skill conforme a distância (limiares 29/49/59/64/
79/119/139) e 2–3 `getRandom(100)`. `netGunnerAction` ainda sonda
`mapCheck`. Semântica dos campos de rede: **BAIXA** — no modo
individual (Single) não há sessão de rede, e não está provado que
monstros 200–202 apareçam fora do Multi (ver §8.5).

## 7. Auxiliares

### 7.1 `Monster_isBeatable` (ALTA)

```c
int Monster_isBeatable(Monster *mon) {
    int t = (s16)mon->u16[0x0a];
    if (t == 5 || t == 8) return (u16)(mon->s16[0x3c] - 9) > 1;  // não nos quadros 9–10
    if (t == 9) return mon->s16[0x3c] < 9;
    if (t == 506) return 0;
    return 1;
}
```
Chamadores: `checkMonsterBeaten` (0x1754c), `getAutoTargetDir`
(0x177d6), `procMonster` (0x18e14, caminho monstro×monstro).

### 7.2 `Monster_setDir` (ALTA)

```c
void Monster_setDir(Monster *mon, int x, int y) {
    if (mon->s16[0x1c] > y) mon->s16[0x3a] = 2;        // alvo acima
    else if (mon->s16[0x1c] < y) mon->s16[0x3a] = 3;  // alvo abaixo
    if (mon->s16[0x1a] > x) mon->u32[0x48] = 0;        // alvo à esquerda
    else if (mon->s16[0x1a] < x) mon->u32[0x48] = 1;  // alvo à direita
    // igual: não muda nada
}
```
Direção: 0 esquerda, 1 direita, 2 cima, 3 baixo. `[0x3a]` guarda a
vertical (2/3) e `[0x48]` a horizontal (0/1) — as duas juntas definem
para onde o monstro olha/anda.

### 7.3 `Monster_setTarget` (ALTA — mas os args são ignorados)

```c
void Monster_setTarget(Monster *mon /*, int a1, int a2, void *tab — IGNORADOS */) {
    int mode = Game->s16[0x4854];
    if (mode == -1) {
        // procura o ÚLTIMO outro monstro com timer 0 e grupo diferente:
        int achado = -1;
        for (int i = 0; i < Game->s32[0x1f9c]; i++)
            if (Game->mons[i].u16[0x14] == 0
                && Game->mons[i].u16[0x0e] != mon->u16[0x0e]) achado = i;
        if (achado < 0) { mon->s16[0x42] = mon->s16[0x44] = -10000; return; }
        mon->s16[0x42] = Game->mons[achado].s16[0x16];
        mon->s16[0x44] = Game->mons[achado].s16[0x18];
        return;
    }
    if ((u16)(mode - 1) <= 8 || mon->u16[0x0e] == 1
        || Game->u8[0x498c] != 0 || Game->u32[0x4994] != 0
        || Game->u16[0x4876] != 0) {
        mon->s16[0x42] = mon->s16[0x44] = -10000;   // sem alvo
        return;
    }
    mon->s16[0x42] = Game->s16[0x4890];   // herói (pixel)
    mon->s16[0x44] = Game->s16[0x4892];
}
```
Único chamador: `procMonster` (0x186dc), 1× por quadro por monstro vivo,
com args `(mon, 8, mon->s16[0x3c]*8, tabela)` — **nenhum dos 3 args é
lido** (r1–r3 são sobrescritos antes do primeiro uso). O "último
monstro" do modo −1 (não o mais perto) é o que o código faz — reproduzir
como está. Sentinela de sem alvo: **−10000**.

### 7.4 `Mon_initMonster` (ALTA)

```c
void Mon_initMonster(Monster *mon) {
    mon->s16[0x1a] = mon->s16[0x16];   // pixel = tile
    mon->s16[0x1c] = mon->s16[0x18];
    mon->u32[0x20] = mon->u32[0x24];   // HP = HP máx
    Monster_setAction(mon, 0, 3);
    mon->u32[0x48] = 0;
    if (Game->s16[0x4854] >= 0) {
        if (mon->u16[0x0a] == 0) mon->s16[0x3c] = 10;
        if (mon->u16[0x0a] == 4) mon->s16[0x3c] = 11;
    }
    mon->u16[0x3e] = 0;
    memset(&mon->u16[0x50], 0, 32);    // DoT: valores + timers (0x50..0x6f)
}
```
Chamadores: `procMonster` (0x18db0, renascimento) e `Mon_createMonster`
(0x1c132). Note que `[0x3c]` é sobrescrito para 10/11 **depois** do
`setAction` — esses são os quadros "iniciais" que o `procSkill` dos
tipos 0 e 4 testa (`[0x3c]==10` → skill 12; `[0x3c]==11` → ataque 2).

### 7.5 `Mon_createMonster` (MÉDIA)

Sem args, sem retorno. Percorre o array de monstros do mapa
(`Game+0x14fc+i*0x88`):
- tipo `<= 99` → `Monster_loadMonster(tipo)` (0x1c00e);
- tipo `100–199` → `Monster_loadBoss(tipo % 100)` (0x1c17c);
- tipo `> 199` → pula (0x1c110).
- Calcula os atributos por nível com divisões inteiras
  (`__aeabi_idiv`) a partir de tabelas: `[0x24]` (HP máx),
  `[0x26]`, `[0x28]` (ataque), `[0x2a]` (defesa), `[0x2c] = 100`,
  `[0x2e] = 50` — as fórmulas exatas por campo não foram destrinchadas
  (são as mesmas de `GameUI_getMonsterAbl`, §7.8).
- Se tipo `<= 99` e modo `>= 0`: `getRandom(150) == 71` (1/150) abre um
  ramo especial (0x1c1a8) que marca um flag e multiplica um atributo
  por 3/2 — provável variante "elite/dourada" (BAIXA).
- Zera `[0x06]` e `[0x08]` e chama `Mon_initMonster(mon)`.
Chamadores: `Map_loadData` (0x1da94) e `GameCanvas_init` (0x1f380).

### 7.6 `Mon_createBoss` (ALTA)

```c
void Mon_createBoss(int code, int level) {
    Game->s32[0x1f9c] = 1;                       // só 1 monstro: o chefe
    memset(&Game->mons[0], 0, 0x88);
    Game->mons[0].s16[0x16] = 224;               // tile (224, 192)
    Game->mons[0].s16[0x18] = 192;
    Game->mons[0].u16[0x08] = code;
    Game->mons[0].u16[0x0a] = code;
    Game->mons[0].u16[0x10] = level;
    Monster_loadBoss(code % 100);
}
```
Chamador: `Map_loadData` (0x1da80).

### 7.7 `Monster_loadBoss` / `Monster_loadMonster` / `free*` (ALTA)

```c
void Monster_loadBoss(int subIdx) {   // subIdx = tipo % 100 (0..99)
    if (Game->ptr[0x7e8] != 0) Monster_freeBoss();
    if (subIdx == 3) subIdx = 1;                    // 103 usa arquivos do 101
    sprintf(buf, "boss%d_head.wmb", subIdx);
    Game->ptr[0x7e8] = loadImage(buf, BOSS_IMG_NUM[subIdx]);
    Game->ptr[0x7ec] = Game->ptr[0x334];
    Game->ptr[0x7f0] = sub_105a0();
    sprintf(buf, "boss%d.agd", subIdx);
    sub_1cf40(Game + 0x310, buf);
    Game->u16[0x7e4] = subIdx_original;
}
void Monster_loadMonster(int idx) {   // idx = tipo (1..)
    int grupo = (idx - 1) / 3, sub = (idx - 1) % 3;
    if (Game->ptr[0x6e8 + grupo*12] != 0) return;   // idempotente
    sprintf(buf, "mon%d_%d_head.wmb", grupo + 1, sub);
    Game->ptr[0x6e8 + grupo*12] = loadImage(buf, MONSTER_IMG_NUM[grupo]);
    Game->ptr[0x6ec + grupo*12] = Game->ptr[0x334];
    Game->ptr[0x6f0 + grupo*12] = sub_105a0();
    sprintf(buf, "mon%d.agd", grupo + 1);
    sub_1cf40(Game + 0x38 + idx*8, buf);
}
void Monster_freeBoss(void) {
    if (Game->ptr[0x7e8] != 0) {
        freeImage(Game->ptr[0x7e8], BOSS_IMG_NUM[Game->u16[0x7e4]]);
        Game->ptr[0x7e8] = 0;
        sub_1db84(Game + 0x310);
    }
}
void Monster_freeMonster(int idx) {
    void **slot = &Game->ptr[0x6e8 + ((idx-1)/3)*12];   // (ver nota)
    if (*slot != 0) {
        freeImage(*slot, MONSTER_IMG_NUM[idx]);
        *slot = 0;
        sub_1db84(Game + 0x38 + idx*8);
    }
}
```
Notas: `loadImage` = 0xe3c4, `freeImage` = 0xe294, `sub_1cf40` carrega
o `.agd`, `sub_1db84` libera dados, `sub_105a0` não identificado
(MÉDIA: decodifica/valida o `.wmb`). O cálculo exato do slot em
`freeMonster` usa `idx*12 + Game+0x6e8` no código (sem o `−1)/3` —
ver o `.ann.txt`; a forma acima é a leitura direta do `loadMonster`,
e o `freeMonster` pode indexar diferente (BAIXA — conferir antes de
implementar). Chamadores: `loadBoss` ← `createBoss`, `createMonster`,
`Map_loadData` (0x1daa4), `procScript` (0x1ea5a); `loadMonster` ←
`createMonster`, `Map_loadData` (0x1da42); `free*` ← `Map_freeData`
(0x1dcc0/0x1dcc8) e `GameCanvas_destroy` (0x211a4/0x211ac); `loadBoss`
também se auto-libera (`freeBoss` no início, 0x3f9ac).

### 7.8 `GameUI_getMonsterAbl` (ALTA)

```c
// monInfoData[idx] tem registros de 32 B; campos [0], [2], [4] em u16.
void GameUI_getMonsterAbl(int idx, int lvl, u16 *out_atk, u16 *out_def, int *out_hp) {
    *out_hp  = monInfoData[idx].u16[0] * (70*lvl + 200) / 100;
    *out_atk = monInfoData[idx].u16[2] * (13*lvl + 20) / 100;
    *out_def = monInfoData[idx].u16[4] * (lvl * 8) / 100;
}
```
Divisões com truncamento (`__aeabi_idiv`). Chamadores: `_drawPetDesc`
(0x2d3b0) e `_drawPetMenu` (0x2db96) — ou seja, hoje só a **tela do pet**
usa esta função (os atributos do monstro em combate vêm do
`Mon_createMonster`, não daqui). É o update de inventário/pet que vai
precisar dela de verdade.

### 7.9 `moveMonster` (MÉDIA)

Sem args, sem retorno. Chamadores: `GameCanvas_mRun` (0x1f5c0 e
0x1fc4c) — 1× por quadro. Percorre os monstros; pula quem tem
`[0x14] != 0` (timer de estado ativo). Para cada um:
- Lê a tabela de animação via `[mon+0] → [+4] → tabela + [0x3c]*8`,
  depois o ponteiro em `[tabela+4]` → sub-tabela de 16 B por tick;
  bytes `[+0]`/`[+1]` da entrada do tick = deslocamento dx/dy (s8).
- Ação 1 (andar): usa `[0x36]`/`[0x38]` (vx/vy) em vez da tabela; se
  `[0x6c] > 0`, escala por `[0x5c]/100` (ver §2, hipótese de lentidão).
- Ação 3: caminho próprio com modificadores de velocidade gated por
  `Game+0x4894`/`Game+0x4886` (MÉDIA: skill do herói; fórmulas com /2
  e /5 vistas no `.ann.txt`).
- Tipo 200–299 com ação 4: `mapMoveCheck2(10, &x, &y, 0, vx)`.
- Demais: `mapMoveCheck2(1, &x, &y, dirFlag, vel)` com `dirFlag` 0 ou 2
  conforme o eixo, e o deslocamento é invertido se `[0x48]` indicar.
- `mapMoveCheck2` (0x1439c) não foi mapeada por dentro (colisão com o
  mapa — fora do escopo; o update de mapa/NPCs vai precisar dela).

## 8. Fluxo da IA (1 quadro)

Ordem por quadro (a partir de `GameCanvas_mRun` → `procMonster` →
`moveMonster`, ver U3 §3 e §7):

1. `mRun` chama `procMonster` (modos −2/−1 sempre; 0–4 condicional)
   e `moveMonster`.
2. `procMonster`, loop 2, para cada monstro vivo:
   a. `Monster_setTarget(mon, ...)` — define o alvo do quadro.
   b. `dx = |alvo.x − mon.x|`, `dy = |alvo.y − mon.y|`.
   c. `mon->[0x3e]++`; lê o intervalo de ação da tabela
      (`[tabela + [0x3c]*8]`).
   d. Se HP == 0 e `[0x3e] >= tabela` → estado 1 (morrendo).
   e. Se `[0x60] > 0` (DoT slot 0) → não age (só DoT).
   f. Se `[0x3e] >= tabela` → **`Monster_procNewAction(mon, dx, dy)`**,
      `[0x3e] = 0`.
   g. Senão, se `dx,dy <= 79` e `dx+dy <= 119` → `procNewAction` também.
   h. Se o quadro de animação atual tem byte `[+5] != 0` → caminho de
      ataque ao herói (`monsterHitProc`, U3 §3.5); se `== 0` →
      `mon->[0x74]++` (o relógio próprio anda).
   i. `tickDoT(mon)` no fim de quase todos os caminhos.
3. `procNewAction` → `procSkill` → (chefe | skill genérica | spawn).
4. `moveMonster` aplica o deslocamento do quadro/velocidade com
   `mapMoveCheck2` (colisão).
5. Estados 1/2/3 (morrendo/morto/renascendo) são tratados pelo
   `procMonster` (U3 §3.2), não pela IA.

Em resumo: **quem decide é o `procNewAction`** (perto → perseguir;
longe → patrulhar/voltar; perto o bastante → atacar), **o que decide
a skill é o `procSkill`** (tipo + distância + sorteio + cooldown) e
**o chefe decide tudo sozinho** (a função `boss*Action` ignora a
máquina de estados — ela é chamada *dentro* do `procSkill`, que por
sua vez só roda quando o `procNewAction` deixa).

## 9. Dependências com o update 3

O que o código do update 4 vai precisar que o update 3 entregue
(ou que já existe na Fase 6):

| Preciso de | De onde | Uso no update 4 |
|---|---|---|
| `checkMonsterBeaten(mon...)` | U3 | Nada direto — mas o update 4 **não** pode mudar o que ele faz: ele chama `Monster_setAction(mon,3,dir)` e `Monster_isBeatable(mon)`; qualquer mudança na semântica de `[0x34]/[0x3c]/[0x3a]` quebra o herói acertando o monstro |
| `procMonster` | U3 | É o **chamador** de tudo: `setTarget` (1×/quadro), `procNewAction` (3 pontos), `setAction(0,−1)` no caminho DoT, `isBeatable` no monstro×monstro, `initMonster` no renascimento, e o incremento de `[0x74]`. O update 4 precisa que o `procMonster` nativo chame as funções nativas com os **mesmos args** (incluindo os args ignorados do `setTarget`) e na **mesma ordem**, senão o RNG e os cooldowns divergem |
| `dropItem(x, y, mon)` | U3 | Chamado pelo `procSkill` tipo 9 (morte por skill) — o update 3 precisa expor a mesma função para os dois chamadores (`procMonster` e `procSkill`), com a **mesma ordem de `getRandom`** |
| `getGainExp(mon)` + `gainExpProc(exp, 0)` | U3 | Chamados pelo `procSkill` tipo 9, só quando `Game+0x4854 == 0` |
| `checkQuestMonster(mon)` | fora (missões) | Chamado pelo `procSkill` tipo 9; o update 4 só precisa do ponto de chamada, não da implementação |
| `getRandom(n)` | Fase 6 | Ordem de consumo: `procSkill` (≤1×), chefes (1–2×), `procNewAction` (até 3×: 2 no patrulha + 1 na perseguição + 1 descartado no ataque), `createMonster` (1× por monstro comum). **Qualquer sorteio a mais ou a menos muda drops e skills** |
| `addEffNum` / `addEffData` | Fase 6 | Não chamados diretamente pela IA (só via `heroHitProc`/`monsterHitProc`/morte), mas os chefes dependem dos quadros de efeito indiretamente |
| `GameCanvas_mapCheck(x, y, mon)` (0x15008) | fora (mapa) | Usado por `procSkill` tipo 5/8 (teleporte) e por Sires/Baramos/`netGunner`; o update 4 precisa da assinatura, não da implementação |
| `mapMoveCheck2` (0x1439c) | fora (mapa) | Usado por `moveMonster`; mesma coisa |
| `GameUI_getLvUpExp`, `GameUI_calcHeroStat` | update 7 / inventário | Só via `gainExpProc` (U3) — nada direto aqui |
| Struct do monstro 0x88 B | Fase 6 + U3 + este mapa | Os 3 mapas precisam concordar nos offsets; divergências conhecidas: este mapa corrige `Game+0x48f4` = HP (U3 §8) e acrescenta `[0x36]/[0x38]` (velocidade), `[0x40]` (desconhecido), `[0x74]/[0x78]/[0x7c]/[0x80]` (relógios) e `[0x06]/[0x08]` |

Arestas de chamada entre os dois mapas (o que o implementador do
update 3 precisa saber do update 4):
- `procMonster` chama `procNewAction` em **3** pontos (0x18b2e, 0x18da2,
  0x18fa4) com `(mon, dx, dy)` — os 3 passam as mesmas distâncias
  absolutas ao alvo; o ponto 0x18b2e é o "timer estourou", o 0x18da2 é
  o "perto do alvo" (`dx,dy <= 79`, `dx+dy <= 119`) e o 0x18fa4 é o
  caminho de ataque.
- `procMonster` chama `setAction(mon, 0, −1)` em 0x18d4e (DoT ativo) e
  0x18ea0 (pós-ataque, com `GameUI_calcHeroStat` no meio em 0x18eb4 —
  ver U3 §3.5).
- `checkMonsterBeaten` chama `setAction(mon, 3, dir)` e `isBeatable`.
- `getAutoTargetDir` (0x176d9) também chama `isBeatable` — terceiro
  chamador, fora do combate direto.

## 10. Dúvidas em aberto

### 10.1 `[mon+0x40]` — escrito, nunca lido
`procNewAction` escreve 64 (estado 0→4) ou 0 (estado 6→4) e nenhum
arquivo mapeado (Fase 6, U3, U4) lê o campo. Pode ser lido por
`mPaint`, `drawMonsterOddEff` ou outro sistema não mapeado. **Motivo:
só há escritas; sem leitor, não dá para saber o efeito.** O
implementador deve manter a escrita exata e procurar o leitor depois.

### 10.2 Ramo do estado 10 (`Game+0x4a74`) — provável código morto
Em `procNewAction` (0x3f6e8), o teste `r1 < 0` usa `r1 = (u16)modo`
(zero-extendido por `ldrh`), que nunca é negativo — então o desvio
para 0x3f7b0 (`Game+0x4a74 != 0` → estado 10) parece inalcançável, e
o estado 10 não tem nenhum outro escritor conhecido. **Motivo: a
condição depende de um registrador cujo valor exato no ponto não foi
provado por execução.** Manter o ramo como está; confirmar em runtime
se algum monstro chega ao estado 10.

### 10.3 Tipo 506 nunca renasce?
`procSkill` tipo 506 põe estado 2/timer 15 e retorna 0; o renascimento
do `procMonster` exige tipo `<= 99`, então a invocação do tipo 6
morreria para sempre — mas o `procSkill` tipo 6 **reusa** slots 506
em estado 2 como "vagos". **Motivo: não está claro quem limpa o slot
506 depois (o `procMonster` pula estado 2 sem timer? ver U3 §3.2 —
o estado 2 só sai via renascimento, que não acontece p/ 506).**
Possível vazamento de slots: cada invocação consome um slot 506 ou
cresce `count`. Confirmar em runtime com o tipo 6.

### 10.4 `[mon+0x06]` e `[mon+0x08]`
`[0x08]` é o índice em `monInfoData` (drop) e recebe o código do
monstro em `createBoss`; `[0x06]` é zerado na criação e comparado com
506 no spawn. Não se sabe se `[0x06]` é "tipo de invocação", "dono"
ou outra coisa. **Motivo: só 1 leitura e 1 escrita de cada.**

### 10.5 Velocidade escalada por `[0x5c]/[0x6c]` no `moveMonster`
Quando a ação é 1 (andar) e `[0x6c] > 0`, a velocidade vira
`v * [0x5c] / 100`. Como `[0x5c]/[0x6c]` são o slot 6 de DoT
(valor/timer), a leitura natural é "lentidão" — mas nenhum código
mapeado escreve nesses campos com esse sentido. **Motivo: a
interpretação "lentidão" é inferência; os bytes e a fórmula são ALTA.**

### 10.6 Monstros 200–202 fora do Multi
As ações `net*` leem `netData` e estado de rede; não está provado que
esses tipos apareçam no modo individual. **Motivo: nenhum spawn
mapeado cria tipo 200–202 fora de `procScript`/rede; `createMonster`
pula tipo > 199.** Se nunca aparecerem, as 3 funções podem ficar como
TODO sem afetar o Single — mas o `procSkill` precisa manter o
despacho (retorna 1 do mesmo jeito).

### 10.7 `freeMonster`: índice do slot
O `loadMonster` indexa a tabela de imagens por `(idx−1)/3`, mas o
`freeMonster` desmontado usa `idx*12 + Game+0x6e8` (sem o `/3`) —
ou o `free` usa outro índice (talvez o chamador passe o grupo), ou há
um bug latente no original. **Motivo: as duas fórmulas divergem; o
`.ann.txt` tem a leitura direta.** Conferir o chamador (`Map_freeData`)
antes de implementar.

### 10.8 Fórmulas de atributo do `createMonster`
Os campos `[0x24]/[0x26]/[0x28]/[0x2a]` são calculados com divisões
por 100 a partir de tabelas, mas as fórmulas exatas por campo não
foram destrinchadas (são ~120 linhas de aritmética com `__aeabi_idiv`
e ponteiros de tabela). **Motivo: volume — o `.ann.txt` tem os dados,
mas traduzir cada fórmula exige mais uma passada.** O
`GameUI_getMonsterAbl` (§7.8) dá o molde das fórmulas; o implementador
deve conferir campo a campo contra o `.ann.txt`.

### 10.9 Detalhes dos chefes não destrinchados
Salamender (fórmulas com 132/228), o ramo "herói acima/abaixo" de
cada chefe (limiares exatos por ramo) e o cálculo das 4 posições
sondadas pelo tipo 5/8 foram mapeados em estrutura, não em fórmula
fechada. **Motivo: cada chefe tem 150–330 linhas de desvios; o mapa
traz os IDs de ação, limiares e constantes, e os `.ann.txt` trazem o
resto.** O implementador deve traduzir cada chefe a partir do seu
`.ann.txt` + `bossvals.py` (saída em §11), não só desta tabela.

### 10.10 `Game+0x334` / `sub_105a0` / `sub_1cf40` / `sub_1db84`
Carregamento de arquivos (`.wmb`/`.agd`) — fora do escopo da IA, mas o
update 4 precisa deles para `loadBoss`/`loadMonster` funcionarem no
nativo. **Motivo: são subsistemas de arquivo/imagem, não de IA.**

## 11. Arquivos desta pasta (`u4-work/`)

- `MAPA-U4.md` — este arquivo.
- `*.ann.txt` (28) + `*.txt` (28) — desmontagem anotada e bruta de
  cada função da §1 (ex.: `Monster_procSkill.ann.txt`,
  `Monster_procNewAction.ann.txt`, `moveMonster.ann.txt`).
- `callers-u4.txt` — varredura completa de `bl` no `.text` para todos
  os alvos + `checkMonsterBeaten`/`procMonster`.
- `symbols.txt` — símbolos FUNC/OBJECT ordenados (de `readelf -sW`).
- `annotate.py`, `callers.py`, `thumb_dis.py`, `blscan.py`, `lits.py`,
  `resolve2.py`, `resolve_got.py`, `got_map.txt`, `full_dis.txt` —
  cópias das ferramentas da Fase 6 / update 3 (com `skipdata = True`).
- `summarize.py`, `bossvals.py`, `gen.sh` — scripts desta sessão
  (resumo de chamadas/escritas por função; extração dos pares
  ação/quadro dos chefes).
- `libdestinia_jni.so` — cópia de trabalho (284.144 bytes).
- Arquivos do outro agente (esqueleto, **não mexidos**):
  `destinia_monsters.h/.cpp`, `destinia_monsters_hook.h/.cpp`,
  `destinia_monsters_test.cpp`, `u4-workflow-diff.md`, `BASE.txt`,
  `base/`, `stub/`, `syntaxcheck/`.

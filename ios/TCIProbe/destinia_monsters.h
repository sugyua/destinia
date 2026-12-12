// Update 4 — monstros e IA nativos do Destinia iOS.
//
// Implementacao a partir do MAPA-U4.md (desmontagem Thumb de
// libdestinia_jni.so) e dos arquivos *.ann.txt em u4-work/. C++17 puro,
// sem Unicorn, sem UIKit, namespace destinia. As funcoes reproduzem os
// numeros do original (mesmo dano, drop, XP e missoes); nada aqui
// "melhora" o jogo.
//
// Regra de ouro: 16 FPS / 62,5 ms por quadro; nunca 30/60.
//
// Notas de fidelidade (divergencias entre o MAPA-U4.md e a desmontagem
// lida instrucao por instrucao — vale a desmontagem):
//  - setAction, faixa 0-99: acao > 3 usa quadro = acao (nao acao*2).
//  - procNewAction: o raio de perseguicao e 130 (+20 com HP abaixo do
//    maximo) no modo normal e 1050 (+20) no modo -1; o mapa citava 1050
//    sem a dependencia do modo. [0x40] recebe 0 nas duas transicoes
//    para o estado 4 (o mapa dizia 64 na vinda do estado 0; a
//    desmontagem grava r3 = estado = 0).
//  - procSkill tipo 6: retorna 1 em quase todos os caminhos (o mapa
//    dizia 0); o slot de invocacao testa [0x0a] == 506 e estado 2 (o
//    mapa dizia [0x06]); d fora de 70..99 vira setActionD(14) e
//    retorna 1.
//  - setTarget (modo -1): o alvo e a posicao PIXEL ([0x1a]/[0x1c]) do
//    monstro achado, nao a tile ([0x16]/[0x18]) como diz o mapa.
//  - moveMonster: a "lentidao" ([0x6c] > 0) calcula dy a partir do vx
//    ja escalado (dy = (vx*esc/100)*esc/100), nao a partir de vy —
//    reproduzido como esta na desmontagem; ver comentario no .cpp.
//
// Dependencias externas (nao implementadas aqui; o MonsterGame expoe
// os pontos de chamada para o update 3 / mapa):
//  - getGainExp / gainExpProc / checkQuestMonster / dropItem (U3):
//    o procSkill tipo 9 (morte por skill) precisa deles. Aqui o Game
//    carrega gainExpValue (o que getGainExp devolveria) e registra
//    expGranted / questChecked / dropCalled.
//  - GameCanvas_mapCheck (mapa): usado pelo teleporte do tipo 5/8,
//    por Sires/Baramos e pelo netGunner. Aqui e um predicado sobre a
//    lista Game.mapCheckFree (pontos livres fornecidos pelo teste).
//  - mapMoveCheck2 (mapa): usado pelo moveMonster. Aqui e um stub que
//    aplica o deslocamento no eixo indicado e registra a chamada em
//    Game.moveLog (a colisao real vem do update de mapa).
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace destinia {

// ------------------------------------------------------------------ RNG
// getRandom (0x0f1f8): o mesmo LCG estilo MSVC da Fase 6 (estado u64 em
// MMain+0x3910). estado = estado * 214013 + 2531011 (64 bits);
// getRandom(n) = ((estado_lo >> 16) % n) & 0xFFFF.
struct MonsterRng {
    uint64_t state = 0;
    uint16_t next(uint32_t n);
};

// ------------------------------------------------------- estado do jogo
// Monstro: estrutura de 0x88 bytes (Game+0x14fc + i*0x88). Os nomes
// seguem o MAPA-U4.md §2; fXX e o offset em hexadecimal.
struct MonsterState {
    uint32_t animBase = 0;   // +0x00: ponteiro da tabela de animacao
                             //   (no modelo: indice em Game.animTables)
    uint16_t f04 = 0;        // +0x04
    uint16_t f06 = 0;        // +0x06: zerado na criacao
    uint16_t f08 = 0;        // +0x08: indice em monInfoData / codigo
    uint16_t type = 0;       // +0x0a: tipo (0-99 comum, 100-199 chefe,
                             //   200-299 rede, 506 invocacao do tipo 6)
    uint16_t group = 0;      // +0x0e: ==1 -> ignorado por setTarget/-1
    int16_t level = 0;       // +0x10
    uint16_t state = 0;      // +0x12: 0 parado, 1 morrendo, 2 morto,
                             //   3 renascendo, 4 perseguindo, 6 voltando,
                             //   10 parado especial
    uint16_t timer = 0;      // +0x14: temporizador do estado
    int16_t tileX = 0;       // +0x16: posicao tile (origem)
    int16_t tileY = 0;       // +0x18
    int16_t pixX = 0;        // +0x1a: posicao pixel (real)
    int16_t pixY = 0;        // +0x1c
    uint16_t counter = 0;    // +0x1e: cicla 0..5
    uint32_t hp = 0;         // +0x20: HP atual
    uint32_t maxHp = 0;      // +0x24: HP maximo
    uint16_t f26 = 0;        // +0x26
    uint16_t atk = 0;        // +0x28
    uint16_t def = 0;        // +0x2a
    int16_t f2c = 0;         // +0x2c
    int16_t critRate = 0;    // +0x2e
    int16_t eva = 0;         // +0x30
    uint16_t f32 = 0;        // +0x32
    int16_t action = 0;      // +0x34: ID da acao/animacao atual
    int16_t vx = 0;          // +0x36: velocidade x (-8..8)
    int16_t vy = 0;          // +0x38: velocidade y
    int16_t dir = 0;         // +0x3a: 0 esq, 1 dir, 2 cima, 3 baixo
    int16_t frame = 0;       // +0x3c: indice do quadro da animacao
    uint16_t actionCounter = 0;  // +0x3e: contador de acao
    uint16_t f40 = 0;        // +0x40: escrito por procNewAction (64/0
                             //   segundo o mapa; 0 nas duas transicoes
                             //   segundo a desmontagem — ver .cpp)
    int16_t tgtX = 0;        // +0x42: alvo x (-10000 = sem alvo)
    int16_t tgtY = 0;        // +0x44: alvo y
    uint16_t f46 = 0;        // +0x46
    uint32_t dirH = 0;       // +0x48: 0 esquerda, 1 direita
    uint16_t f4a = 0;        // +0x4a
    uint32_t f4c = 0;        // +0x4c: !=0 -> drop dinheiro/raro, sem renascer
    uint16_t dotVal[7] = {};   // +0x50..0x5e: valores de DoT
    uint16_t dotTimer[7] = {}; // +0x60..0x6e: timers de DoT
    uint32_t lastAtk = 0;    // +0x70: quadro do ultimo ataque ao heroi
    uint32_t clock = 0;      // +0x74: relogio proprio do monstro
    uint32_t lastAction = 0; // +0x78: quadro da ultima acao/skill
    uint32_t lastSkill = 0;  // +0x7c: quadro da ultima skill
    uint32_t lastSpawn = 0;  // +0x80: quadro do ultimo spawn (tipo 6)
    uint32_t deathFrame = 0; // +0x84: quadro da morte
};

// Campos de Game usados pela IA. Os offsets sao os do MAPA-U4.md §2.
struct MonsterGame {
    int16_t mode = 0;        // Game+0x4854: -1 monstro x monstro, 0 Single
    int16_t heroX = 0;       // Game+0x4890 (pixel)
    int16_t heroY = 0;       // Game+0x4892
    uint16_t f4876 = 0;      // Game+0x4876: !=0 -> setTarget sem alvo
    uint8_t f498c = 0;       // Game+0x498c: !=0 -> setTarget sem alvo
    uint32_t f4994 = 0;      // Game+0x4994: !=0 -> setTarget sem alvo
    uint16_t f4a74 = 0;      // Game+0x4a74: !=0 -> procNewAction estado 10
    int16_t f4a38 = 0;       // Game+0x4a38: skill de rede em uso (-1 = nenhuma)
    uint16_t f4a3a = 0;      // Game+0x4a3a: nº de skills de rede
    uint32_t frame = 0;      // Game+0x7cd4: quadro global (morte, timers)
    uint16_t f4886 = 0;      // Game+0x4886: skill do heroi (moveMonster acao 3)
    int16_t f4894 = 0;       // Game+0x4894: skill do heroi (moveMonster acao 3)
    int16_t mapWidth = 0;    // curMapData+2: largura do mapa (Diablo)
    int32_t count = 0;       // Game+0x1f9c: nº de monstros (Game+0x14fc)
    std::vector<MonsterState> mons;  // array de monstros

    // Stub do trio do update 3 (procSkill tipo 9): gainExpValue e o
    // valor que getGainExp devolveria; as saidas registram o que o
    // original chamaria (gainExpProc / checkQuestMonster / dropItem).
    uint16_t gainExpValue = 0;
    uint32_t expGranted = 0;
    bool questChecked = false;
    bool dropCalled = false;
    int16_t dropX = 0;
    int16_t dropY = 0;

    // Stub de GameCanvas_mapCheck: pontos (x, y) considerados livres.
    // mapCheck devolve != 0 (livre) quando o ponto esta na lista.
    std::vector<std::pair<int16_t, int16_t>> mapCheckFree;
    // Optional live collision provider; borrowed context valid for this call.
    bool (*mapCheckProvider)(void *, int, int) = nullptr;
    void *mapCheckContext = nullptr;
    bool mapCheck(int x, int y) const;

    // Tabela de skills do monstro (Game+0x4a70, 91 bytes = 13 x 7) e
    // timers por skill (Game+0x4a3c + i*4), usados pelas acoes net*.
    uint8_t skillTable[91] = {};
    uint32_t skillTimers[13] = {};
    // netData+0x248 (u16): valor comparado com getRandom(100) no scan
    // de skill das acoes net*.
    uint16_t netSkillVal = 0;
    // Efeito extra do netBsword: Game+0x253c + byte2 = byte6 * 15
    // quando o byte 1 da skill e 1. Semantica BAIXA (ver .cpp).
    uint16_t skillFx[256] = {};

    // Slots do Salamender (Game+0x2c84, 4 x 24 bytes, [slot] em s16).
    int16_t salamanderSlots[4] = {};

    // moveMonster: tabelas de animacao por conjunto (indice =
    // [mon+0] do original). animTables[t][frame][counter] = (dx, dy)
    // em s8 — a celula que o moveMonster usa como deslocamento.
    // O stub de mapMoveCheck2 aplica o deslocamento no eixo indicado
    // (dirFlag 0 -> x, 2 -> y) e registra a chamada em Game.moveLog
    // (a colisao real vem do update de mapa).
    std::vector<std::vector<std::vector<std::pair<int8_t, int8_t>>>>
        animTables;
    struct MoveCall {
        int idx = 0;
        int mode = 0;
        int dirFlag = 0;
        int vel = 0;
    };
    std::vector<MoveCall> moveLog;
    void mapMoveCheck(int idx, int mode, int dirFlag, int vel);
};

// ------------------------------------------------------------- chefes
// O criterio real e o tipo do monstro ([0x0a]). monsterBossKindForType
// devolve 0 (nenhum), 1 Cave, 2 Defcan, 3 Salamender, 4 Sires,
// 5 Tamur, 6 Kaiser, 7 Baramos, 8 Diablo, 9 Magma, 10 netBsword,
// 11 netGunner, 12 netSsword. Ver monsterBossAction.
int monsterBossKindForType(int type);

// ------------------------------------------------------- acoes do monstro
// Monster_setActionD (0x3d77c, 16 B): escreve acao/quadro direto.
// Monster_setAction (0x3d78c, 220 B): acao -> quadro com remapeamento
// por faixa de tipo; dir < 0 mantem a direcao. Devolvem 0 (o original
// e void; o int existe para o hook ter contrato uniforme).
void monsterSetActionD(MonsterState &mon, int action, int dir);
int monsterSetAction(MonsterGame &g, MonsterState &mon, int action,
                     int dir);

// Monster_procSkill (0x3f104, 1236 B): despacha a skill por tipo.
// dx/dy sao as distancias absolutas ao alvo; dir e repassado a
// setAction/setActionD (-1 = manter). Retorna 1 se iniciou algo,
// 0 se nada. Unico chamador: monsterProcNewAction.
int monsterProcSkill(MonsterGame &g, MonsterState &mon, MonsterRng &rng,
                     int dx, int dy, int dir);

// Monster_procNewAction (0x3f5d8, 800 B): maquina de estados 0/4/6/10.
// dx/dy sao |alvo - mon| em pixels. Devolve 0 (o original e void).
int monsterProcNewAction(MonsterGame &g, MonsterState &mon,
                         MonsterRng &rng, int dx, int dy);

// ------------------------------------------------------------- chefes
// Uma funcao por chefe (o original e void; aqui devolvem 0).
// O despachante monsterBossAction escolhe pelo tipo do monstro.
int monsterBossDiabloAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng);     // 0x3d9fc, tipo 108
int monsterBossKaiserAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng);     // 0x3dbdc, tipo 106
int monsterBossTamurAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3dd80, tipo 105
int monsterBossDefcanAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng);     // 0x3df04, tipos 101/103
int monsterBossCaveAction(MonsterGame &g, MonsterState &mon,
                          MonsterRng &rng);       // 0x3e038, tipo 100
int monsterBossSalamenderAction(MonsterGame &g, MonsterState &mon,
                                MonsterRng &rng);  // 0x3e1d8, tipo 102
int monsterBossMagmaAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3e478, tipo 109
int monsterNetSswordAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3e620, tipo 202
int monsterNetBswordAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3e840, tipo 200
int monsterBossBaramosAction(MonsterGame &g, MonsterState &mon,
                             MonsterRng &rng);    // 0x3ea8c, tipo 107
int monsterBossSiresAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3ec6c, tipo 104
int monsterNetGunnerAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng);      // 0x3ee64, tipo 201

int monsterBossAction(MonsterGame &g, MonsterState &mon,
                      MonsterRng &rng);

// ---------------------------------------------------------- auxiliares
// Monster_setDir (0x3d8b0, 58 B): vira o monstro para (x, y).
void monsterSetDir(MonsterState &mon, int x, int y);

// Monster_isBeatable (0x3d868, 70 B): portao de dano.
bool monsterIsBeatable(const MonsterState &mon);

// Monster_setTarget (0x3d8ec, 272 B): define [0x42]/[0x44]. Os args
// do original sao ignorados; selfIndex e a posicao de mon em g.mons
// (-1 quando mon nao esta no array — o modo -1 procura nele).
void monsterSetTarget(MonsterGame &g, MonsterState &mon, int selfIndex);

// moveMonster (0x14a90, 724 B): move todos os monstros 1x por quadro.
// O deslocamento vem da celula de animacao ([frame][counter]), exceto
// acao 1 e acao 3 (rede), que usam vx/vy; mapMoveCheck2 e o stub em
// MonsterGame. Devolve 0 (o original e void).
int moveMonsterNative(MonsterGame &g, MonsterRng &rng);

}  // namespace destinia

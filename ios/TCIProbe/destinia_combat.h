// Fase 6 — combate nativo do Destinia iOS (primeiro sistema da logica).
//
// Reimplementacao em C++ puro (sem Unicorn, sem UIKit) do calculo de
// combate que hoje roda traduzido dentro de libdestinia_jni.so:
//
//   getRandom          0x0f1f8   (LCG estilo MSVC)
//   getHitRate         0x11ee4
//   getMonsterAtkRanNum 0x13030
//   heroHitProc        0x135f0   (heroi acerta o monstro; inclui o critico)
//   monsterHitProc     0x132b4   (monstro acerta o heroi; devolve 1/0)
//   monsterHitMonProc  0x13088   (monstro acerta monstro; devolve 1/0)
//   addEffNum          0x11e6c   (numero de dano flutuante, 10 slots)
//   addEffData         0x11f34   (efeito de dano, 10 slots)
//
// As funcoes operam sobre copias simples dos campos usados (CombatGame /
// CombatMonster); quem fala com a memoria do convidado e o hook em
// destinia_combat_hook.cpp, que le/escreve esses campos via Unicorn.
// Nenhum numero do jogo foi mudado: cada formula foi transcrita da
// desmontagem Thumb e conferida contra um modelo Python independente
// (f6-work/ref_model.py) com vetores aleatorios.
//
// Regras: 16 FPS / 62,5 ms por quadro; mesmo dano, mesmo drop, mesmo XP.
// O caminho antigo continua intacto na .so e volta com a chave
// DESTINIA_NATIVE_COMBAT=0 (ver destinia_combat_hook.cpp).
#pragma once

#include <array>
#include <cstdint>

namespace destinia {

// ------------------------------------------------------------------ RNG
// getRandom (0x0f1f8): o estado u64 vive em MMain+0x3910.
//   estado = estado * 214013 + 2531011 (64 bits)
//   getRandom(n) = ((estado_lo >> 16) % n) & 0xFFFF
struct CombatRng {
    uint64_t state = 0;
    uint16_t next(uint32_t n);
};

// getHitRate (0x11ee4): taxa de acerto 0..1000.
//   diff = d - b; base = max(0, 100 - (diff*|diff|)/2 [trunc])
//   r = a*(1000-c)/1000 * base/100, limitado a [0,1000].
int32_t combatHitRate(int32_t a, int32_t b, int32_t c, int32_t d);

// getMonsterAtkRanNum (0x13030): numero aleatorio de ataque do monstro.
//   base: getRandom(40)+80; se campo 0x0a em [200,299]: %200==0 -> +160
//   (getRandom(80)); %200==1 -> +60 (getRandom(20)).
uint16_t combatMonsterAtkRanNum(uint16_t atkField, CombatRng &rng);

// ------------------------------------------------------- estado do jogo
// Campos do monstro (estrutura de 0x88 bytes em Game+0x14fc + idx*0x88).
struct CombatMonster {
    uint16_t atkField = 0;   // +0x0a: usado nos testes de faixa [200,299]
    int16_t level = 0;       // +0x10
    uint16_t state = 0;      // +0x12: 0/6 -> 4 ao levar dano
    int16_t field1a = 0;     // +0x1a: arg de addEffData (monstro x monstro)
    uint16_t field1c = 0;    // +0x1c: arg de addEffData - 15
    uint32_t hp = 0;         // +0x20
    uint16_t atk = 0;        // +0x28
    uint16_t def = 0;        // +0x2a
    int16_t field2c = 0;     // +0x2c: arg de getHitRate (monstro x heroi)
    int16_t critRate = 0;    // +0x2e
    int16_t eva = 0;         // +0x30
    int16_t field34 = 0;     // +0x34: 0x4b9 / 0x773 (casos especiais)
    uint16_t dmgShown = 0;   // +0x52: dano exibido
    uint16_t field56 = 0;    // +0x56: bonus de profissao (job 1)
    uint16_t defDebuffPct = 0;  // +0x58: % de reducao de defesa
    uint16_t timer60 = 0;    // +0x60: temporizador de efeito (30 = critico)
    uint16_t field62 = 0;    // +0x62: 75 quando skill[2]==1
    uint16_t field66 = 0;    // +0x66: 150 (job 1)
    int16_t debuffTimer = 0; // +0x68: >0 aplica defDebuffPct
};

// Efeito de numero flutuante: 10 slots de 20 bytes em Game+0x2d40.
// Livre quando [+0x0c]==0; ocupado vira 10.
struct CombatEffNum {
    uint32_t field04 = 0;  // +0x04: 6o argumento (0/1 = critico)
    uint16_t field08 = 0;  // +0x08: arg0
    uint16_t field0a = 0;  // +0x0a: arg1
    uint32_t field0c = 0;  // +0x0c: 10 = ocupado
    uint32_t field10 = 0;  // +0x10: arg2 (dano)
    uint32_t field14 = 0;  // +0x14: arg3
    uint16_t field16 = 0;  // +0x16: arg4
};

// Efeito de dano: 10 slots de 16 bytes em Game+0x2be0.
// Livre quando [+0x04]==0; ocupado vira 1.
struct CombatEffData {
    uint32_t field04 = 0;  // +0x04: 1 = ocupado
    uint16_t field08 = 0;  // +0x08: arg0 (tipo)
    uint16_t field0a = 0;  // +0x0a: 0
    uint16_t field0c = 0;  // +0x0c: arg1
    uint16_t field0e = 0;  // +0x0e: arg2 (ou arg2-5 se tipo==11)
};

// Campos de Game (struct de 32056 bytes em 0x77ee0) usados pelo combate.
struct CombatGame {
    int16_t mode4854 = 0;       // +0x4854: bit 15 liga multiplicador de rede
    uint16_t atkKind4886 = 0;   // +0x4886: 0/1/outro = variancia do dano
    int16_t field4890 = 0;      // +0x4890: arg de addEffData
    uint16_t field4892 = 0;     // +0x4892: arg de addEffData - 15
    int16_t skillIdx4894 = -1;  // +0x4894: skill atual (-1 = ataque normal)
    int16_t field4896 = 0;      // +0x4896: ==8 dobra dano sem skill
    uint8_t equip489e[28] = {}; // +0x489e..0x48b9: valores p/ loop de bonus
    int16_t heroAtk48c8 = 0;    // +0x48c8: ataque do heroi (lido s16)
    int16_t field48ca = 0;      // +0x48ca: monstro: ajuste de ataque
    int16_t field48cc = 0;      // +0x48cc: heroi: arg de getHitRate
    int16_t critBase48d0 = 0;   // +0x48d0: base de critico
    int16_t field48d2 = 0;      // +0x48d2: /10 soma no multiplicador final
    int16_t total48f4 = 0;      // +0x48f4: acumulado (heroi soma, monstro tira)
    uint16_t totalCap48f8 = 0;  // +0x48f8: teto do acumulado
    int16_t field48fa = 0;      // +0x48fa: heroi: arg de getHitRate
    int16_t field48ce = 0;      // +0x48ce: monstro: arg de getHitRate
    uint16_t field4974 = 0;     // +0x4974: !=0 aplica reducao de 70%
    uint16_t field4982 = 0;     // +0x4982: !=0 habilita bonus de profissao
    uint8_t field498c = 0;      // +0x498c: !=0 cancela monsterHitProc
    uint32_t doubleFlag4990 = 0;  // +0x4990: !=0 dobra dano (heroi)
    int16_t field4a38 = -1;     // +0x4a38: indice na tabela de skill monstro
    uint16_t field4a7c = 0;     // +0x4a7c: !=0 habilita reducao de 70%
    uint16_t field4a82 = 0;     // +0x4a82: !=0 da +30% no ataque monstro
    uint16_t field4a88 = 0;     // +0x4a88: !=0 da +30% no limiar de critico
    uint16_t job75a0 = 0;       // +0x75a0: profissao p/ bonus (0..3)
    uint16_t level75a2 = 0;     // +0x75a2: nivel p/ bonus de profissao
    uint16_t netMult244 = 100;  // netData+0x244: % no critico (modo<0)
    uint16_t netMult246 = 100;  // netData+0x246: % no dano (modo<0)
    uint16_t field4960 = 0;     // +0x4960: escrita por monsterHitProc (=30)
    uint16_t field4962 = 0;     // +0x4962: escrita por monsterHitProc (=75)
    uint16_t field4952 = 0;     // +0x4952: escrita por monsterHitProc (=dano)
    std::array<CombatEffNum, 10> effNum{};
    std::array<CombatEffData, 10> effData{};
    // Tabelas de dados originais (copias lidas da memoria do convidado):
    // SKILL_DATA: 91 bytes = 13 registros de 7 bytes.
    std::array<uint8_t, 91> skillData{};
    // ATTR_UP_DATA_T: 252 bytes = 3 registros de 84 bytes (28 x 3 bytes).
    std::array<uint8_t, 252> attrUp{};
    // Tabela apontada por Game+0x4a70 (registros de 7 bytes, como SKILL_DATA).
    std::array<uint8_t, 91> monsterSkillTable{};
};

// ------------------------------------------------------------- efeitos
// addEffNum (0x11e6c): primeiro slot livre em effNum.
void combatAddEffNum(CombatGame &g, uint16_t a0, uint16_t a1, uint32_t a2,
                     uint32_t a3, uint16_t a4, uint32_t a5);
// addEffData (0x11f34): primeiro slot livre em effData.
void combatAddEffData(CombatGame &g, uint16_t a0, uint16_t a1, uint16_t a2);

// ------------------------------------------------------------- combate
// heroHitProc (0x135f0): heroi acerta o monstro de indice monsterIndex.
// Retorna 0 (erro/sem dano), 1 (acerto) ou 2 (critico). O flash do critico
// e disparado pelo chamador (checkMonsterBeaten) quando o retorno e 2.
int heroHitProc(CombatGame &g, CombatMonster &mon, uint32_t monsterIndex,
                uint32_t applyFlag, CombatRng &rng);

// monsterHitProc (0x132b4): monstro acerta o heroi.
// Retorna 1 se causou dano > 0, 0 caso contrario. O numero do dano vai
// para addEffNum e e subtraido de total48f4; o HP do heroi e aplicado pelo
// chamador (procMonster), nao aqui.
int monsterHitProc(CombatGame &g, CombatMonster &mon, uint32_t applyFlag,
                   CombatRng &rng);

// monsterHitMonProc (0x13088): monstro atacante acerta o monstro alvo.
// Retorna 1 se causou dano != 0, 0 caso contrario. O HP do alvo e reduzido
// aqui.
int monsterHitMonProc(CombatGame &g, CombatMonster &attacker,
                      CombatMonster &target, uint32_t targetIndex,
                      CombatRng &rng);

}  // namespace destinia

// Fase 6 — hook do combate nativo (heroHitProc, monsterHitProc,
// monsterHitMonProc).
//
// DESLIGADO por padrao: so liga com DESTINIA_FAST_COMBAT no teste, ou com
// -DDESTINIA_NATIVE_COMBAT=1 (o workflow do iPhone ainda NAO define).
// O caminho antigo fica intacto na .so: a entrada de cada funcao original
// e verificada por assinatura Thumb antes de ser remendada com `bx lr`, e
// o hook devolve o controle ao chamador com o mesmo contrato de retorno
// (heroHitProc: 0 erro / 1 acerto / 2 critico; monsterHitProc e
// monsterHitMonProc: 1 se houve dano, 0 se nao). O flash do critico nao
// e reimplementado aqui: ele ja e nativo desde a Fase 0 e dispara em
// checkMonsterBeaten quando heroHitProc devolve 2 — o que este hook
// preserva, devolvendo o mesmo 2.
//
// Ponteiros resolvidos em runtime via GOT (imageBase + offset):
//   Game          *(imageBase+0x44278)  (0x77ee0)
//   MMain         *(imageBase+0x44240)  (0x73dc0; RNG u64 em +0x3910)
//   SKILL_DATA    *(imageBase+0x44264)  (91 bytes)
//   ATTR_UP_DATA_T *(imageBase+0x441ac) (252 bytes)
//   netData       *(imageBase+0x44168)  (mult. em +0x244/+0x246)
// Tabela de skill do monstro: ponteiro em Game+0x4a70 (91 bytes).
// Array de monstros: Game+0x14fc + indice*0x88 (indice limitado a 64).
// Filas de efeitos: Game+0x2d40 (10x20) e Game+0x2be0 (10x16).
#pragma once

#include <cstdint>
#include <string>
#include <unicorn/unicorn.h>

#include "destinia_combat.h"

namespace destinia {

class NativeCombat {
public:
    explicit NativeCombat(uc_engine *uc) : uc_(uc) {}

    // Instala os tres hooks. Devolve false (e nao remenda nada que nao
    // tenha passado na assinatura) se a .so nao for a esperada.
    bool install(uint32_t imageBase, std::string &error);

    uint64_t heroCalls() const { return heroCalls_; }
    uint64_t monsterCalls() const { return monsterCalls_; }
    uint64_t monsterMonCalls() const { return monsterMonCalls_; }

private:
    static constexpr uint32_t kMaxMonsterIndex = 64;
    static constexpr uint32_t kMonsterArrayOff = 0x14fcu;
    static constexpr uint32_t kMonsterStride = 0x88u;
    static constexpr uint32_t kRngStateOff = 0x3910u;
    static constexpr uint32_t kMonsterSkillTablePtrOff = 0x4a70u;
    static constexpr uint32_t kEffNumOff = 0x2d40u;
    static constexpr uint32_t kEffDataOff = 0x2be0u;

    bool readBytes(uint32_t addr, void *data, size_t bytes);
    bool writeBytes(uint32_t addr, const void *data, size_t bytes);
    bool readReg(int reg, uint32_t &value);
    bool writeReg(int reg, uint32_t value);
    void fail(const char *what);

    // Resolve os ponteiros da GOT na primeira chamada (a GOT ja esta
    // preenchida quando install() roda, mas a leitura preguicosa nao
    // custa nada e nao depende da ordem do carregador).
    bool resolvePointers();
    bool loadGame(CombatGame &g);
    bool loadMonster(uint32_t addr, CombatMonster &m);
    bool storeMonster(uint32_t addr, const CombatMonster &m);
    bool storeGameScalars(const CombatGame &g, bool withSkillFields);
    bool storeEffQueues(const CombatGame &g);
    bool storeRng(const CombatRng &rng);

    static void onHeroHitProc(uc_engine *uc, uint64_t address,
                              uint32_t size, void *opaque);
    static void onMonsterHitProc(uc_engine *uc, uint64_t address,
                                 uint32_t size, void *opaque);
    static void onMonsterHitMonProc(uc_engine *uc, uint64_t address,
                                    uint32_t size, void *opaque);

    uc_engine *uc_ = nullptr;
    uint32_t imageBase_ = 0;
    uint32_t gamePtr_ = 0;
    uint32_t mmainPtr_ = 0;
    uint32_t skillDataPtr_ = 0;
    uint32_t attrUpPtr_ = 0;
    uint32_t netDataPtr_ = 0;
    bool pointersResolved_ = false;
    uc_hook heroHook_ = 0;
    uc_hook monsterHook_ = 0;
    uc_hook monsterMonHook_ = 0;
    uint64_t heroCalls_ = 0;
    uint64_t monsterCalls_ = 0;
    uint64_t monsterMonCalls_ = 0;
};

}  // namespace destinia

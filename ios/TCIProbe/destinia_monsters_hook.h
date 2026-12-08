// Update 4 — hook dos monstros e IA nativos (Monster_setAction,
// Monster_procSkill, Monster_procNewAction).
//
// DESLIGADO por padrao: so liga com DESTINIA_FAST_MONSTERS no teste, ou
// com -DDESTINIA_NATIVE_MONSTERS=1 (o workflow do iPhone ainda NAO
// define). O caminho antigo fica intacto na .so: a entrada de cada
// funcao original e verificada por assinatura Thumb (op0/op1 + literal)
// antes de ser remendada com `bx lr`, e o hook devolve o controle ao
// chamador com o mesmo contrato de retorno.
//
// Argumentos (confirmados na desmontagem, *.ann.txt):
//   R0 = ponteiro do monstro (Game+0x14fc + i*0x88) nas tres funcoes.
//   setAction:     R1 = acao, R2 = direcao.
//   procSkill:     R1 = dx, R2 = dy, R3 = direcao.
//   procNewAction: R1 = dx, R2 = dy.
// O retorno vai em R0 (0 = nada; procSkill devolve 1 se iniciou algo).
// setAction/procNewAction sao void no original — o chamador ignora R0.
//
// Chefes: as 12 acoes de chefe (0x3d9fc-0x3f104) NAO tem hook proprio
// porque NAO tem chamador direto — varredura de `bl` em callers-u4.txt:
// todos os `bl` para elas partem de dentro do procSkill. O despachante
// nativo (monsterBossAction) as chama a partir do procSkill.
//
// LIMITACOES do hook (o codigo nativo nao chama funcoes do convidado —
// nao ha emulacao aninhada):
//   - GameCanvas_mapCheck: o hook nao pode chama-la. O teleporte do
//     tipo 5/8, o teleporte de Baramos/Sires e a sonda do netGunner
//     veem mapCheckFree VAZIO (nenhum ponto livre): o tipo 5/8 ainda
//     usa a acao 11; Baramos/Sires teleportam para a ultima sonda
//     (i = 9); o netGunner mantem a direcao. Comportamento diferente
//     do convidado nesses ramos enquanto o hook estiver ligado.
//   - Trio do update 3 (getGainExp/gainExpProc/checkQuestMonster/
//     dropItem): a morte por skill (tipo 9) registra expGranted/
//     questChecked/dropCalled no Game nativo, mas o hook NAO aplica
//     XP, missao ou drop no convidado — isso depende das funcoes
//     nativas do update 3. Ate la, a recompensa via hook e 0.
//   - moveMonster (0x14a90) NAO tem hook neste update: continua no
//     convidado. A tabela de animacao (animTables) nao e carregada.
//
// Ponteiros resolvidos em runtime via GOT (imageBase + offset):
//   Game       *(imageBase+0x44278)  (0x77ee0)
//   MMain      *(imageBase+0x44240)  (0x73dc0; RNG u64 em +0x3910)
//   netData    *(imageBase+0x44168)  (0x81bf4; netSkillVal em +0x248)
//   curMapData *(imageBase+0x44344)  (0x80b18; mapWidth em +0x2)
// Array de monstros: Game+0x14fc + indice*0x88 (indice limitado a 64).
// O registro de 0x88 bytes do monstro e lido/devolvido INTEIRO (ver
// destinia_monsters.h); o resto do Game lido e so o que a IA usa.
#pragma once

#include <cstdint>
#include <string>
#include <unicorn/unicorn.h>

#include "destinia_monsters.h"

namespace destinia {

class NativeMonsters {
public:
    explicit NativeMonsters(uc_engine *uc) : uc_(uc) {}

    // Instala os tres hooks. Devolve false (e nao remenda nada que nao
    // tenha passado na assinatura) se a .so nao for a esperada.
    bool install(uint32_t imageBase, std::string &error);

    uint64_t setActionCalls() const { return setActionCalls_; }
    uint64_t procSkillCalls() const { return procSkillCalls_; }
    uint64_t procNewActionCalls() const { return procNewActionCalls_; }

private:
    static constexpr uint32_t kMaxMonsterIndex = 64;
    static constexpr uint32_t kMonsterArrayOff = 0x14fcu;
    static constexpr uint32_t kMonsterStride = 0x88u;
    static constexpr uint32_t kRngStateOff = 0x3910u;

    bool readBytes(uint32_t addr, void *data, size_t bytes);
    bool writeBytes(uint32_t addr, const void *data, size_t bytes);
    bool readReg(int reg, uint32_t &value);
    bool writeReg(int reg, uint32_t value);
    void fail(const char *what);

    // Resolve os ponteiros da GOT na primeira chamada. Game e MMain sao
    // obrigatorios; netData e curMapData sao opcionais (sem eles, as
    // acoes net veem netSkillVal = 0 e o Diablo ve mapWidth = 0).
    bool resolvePointers();
    bool loadGame(MonsterGame &g);
    bool readMapCollision(int x, int y);
    static bool mapCollisionProvider(void *context, int x, int y);
    bool mapReadFailed_ = false;
    bool storeGame(const MonsterGame &g);
    bool loadMonster(uint32_t addr, MonsterState &m);
    bool storeMonster(uint32_t addr, const MonsterState &m);
    bool storeRng(const MonsterRng &rng);

    // Carrega tudo (Game + monstro + RNG) e devolve tudo (Game +
    // monstro + RNG + R0 = retorno). O monstro e escrito POR ULTIMO,
    // porque ele pode ser um dos slots do array (a copia do array
    // estaria desatualizada depois da chamada nativa).
    bool loadAll(uint32_t monsterPtr, MonsterGame &g, MonsterState &mon,
                 MonsterRng &rng);
    bool storeAll(uint32_t monsterPtr, const MonsterGame &g,
                  const MonsterState &mon, const MonsterRng &rng, int ret);

    bool runSetAction();
    bool runProcSkill();
    bool runProcNewAction();

    static void onMonsterSetAction(uc_engine *uc, uint64_t address,
                                   uint32_t size, void *opaque);
    static void onMonsterProcSkill(uc_engine *uc, uint64_t address,
                                   uint32_t size, void *opaque);
    static void onMonsterProcNewAction(uc_engine *uc, uint64_t address,
                                       uint32_t size, void *opaque);

    uc_engine *uc_ = nullptr;
    uint32_t imageBase_ = 0;
    uint32_t gamePtr_ = 0;
    uint32_t mmainPtr_ = 0;
    uint32_t netDataPtr_ = 0;
    uint32_t curMapDataPtr_ = 0;
    bool pointersResolved_ = false;
    int loadedCount_ = 0;  // nº de slots do array lidos por loadGame
    uc_hook setActionHook_ = 0;
    uc_hook procSkillHook_ = 0;
    uc_hook procNewActionHook_ = 0;
    uint64_t setActionCalls_ = 0;
    uint64_t procSkillCalls_ = 0;
    uint64_t procNewActionCalls_ = 0;
};

}  // namespace destinia

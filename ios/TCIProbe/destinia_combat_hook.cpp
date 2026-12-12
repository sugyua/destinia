// Fase 6 — hook do combate nativo. Ver destinia_combat_hook.h.
//
// O hook NAO chama funcoes do convidado de dentro do callback (nao ha
// emulacao aninhada): addEffNum/addEffData tambem sao nativos e operam
// sobre as copias lidas da memoria do convidado, devolvidas depois.
#include "destinia_combat_hook.h"

#include <cstdio>

namespace destinia {

namespace {

// Enderecos Thumb na .so (offsets a partir de imageBase).
constexpr uint32_t kHeroEntry = 0x135f0u;
constexpr uint32_t kHeroLiteralAddr = 0x1392cu;
constexpr uint32_t kHeroLiteral = 0x30ac2u;
constexpr uint32_t kMonsterEntry = 0x132b4u;
constexpr uint32_t kMonsterLiteralAddr = 0x13598u;
constexpr uint32_t kMonsterLiteral = 0x30dfeu;
constexpr uint32_t kMonsterMonEntry = 0x13088u;
constexpr uint32_t kMonsterMonLiteralAddr = 0x1328cu;
constexpr uint32_t kMonsterMonLiteral = 0x31028u;

// GOT (imageBase + offset) -> ponteiro do global.
constexpr uint32_t kGotGame = 0x44278u;
constexpr uint32_t kGotMMain = 0x44240u;
constexpr uint32_t kGotSkillData = 0x44264u;
constexpr uint32_t kGotAttrUp = 0x441acu;
constexpr uint32_t kGotNetData = 0x44168u;

template <typename T>
T readScalar(const uint8_t *p) {
    T v = 0;
    for (size_t i = 0; i < sizeof(T); ++i) {
        v |= static_cast<T>(p[i]) << (8 * i);
    }
    return v;
}

template <typename T>
void writeScalar(uint8_t *p, T v) {
    for (size_t i = 0; i < sizeof(T); ++i) {
        p[i] = static_cast<uint8_t>((v >> (8 * i)) & 0xFFu);
    }
}

}  // namespace

bool NativeCombat::readBytes(uint32_t addr, void *data, size_t bytes) {
    return uc_mem_read(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeCombat::writeBytes(uint32_t addr, const void *data,
                              size_t bytes) {
    return uc_mem_write(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeCombat::readReg(int reg, uint32_t &value) {
    return uc_reg_read(uc_, reg, &value) == UC_ERR_OK;
}

bool NativeCombat::writeReg(int reg, uint32_t value) {
    return uc_reg_write(uc_, reg, &value) == UC_ERR_OK;
}

void NativeCombat::fail(const char *what) {
    ++failCount_;
    if (what) {
        std::snprintf(lastFail_, sizeof(lastFail_), "%s", what);
    }
    std::fprintf(stderr, "NativeCombat: %s\n", what);
}

// Falha segura (b41, crash do build 40 no primeiro hit): registra a
// falha e devolve R0=0 ao convidado, em vez de voltar sem escrever R0
// (o que deixava R0 = argumento original e fabricava acerto/critico).
void NativeCombat::failReturnZero(const char *what) {
    fail(what);
    writeReg(UC_ARM_REG_R0, 0);
}

bool NativeCombat::resolvePointers() {
    if (pointersResolved_) return true;
    uint32_t v = 0;
    if (!readBytes(imageBase_ + kGotGame, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu Game na GOT");
        return false;
    }
    gamePtr_ = v;
    if (!readBytes(imageBase_ + kGotMMain, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu MMain na GOT");
        return false;
    }
    mmainPtr_ = v;
    if (!readBytes(imageBase_ + kGotSkillData, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu SKILL_DATA na GOT");
        return false;
    }
    skillDataPtr_ = v;
    if (!readBytes(imageBase_ + kGotAttrUp, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu ATTR_UP_DATA_T na GOT");
        return false;
    }
    attrUpPtr_ = v;
    // netData pode ser nulo antes do jogo ligar a rede; nesse caso os
    // multiplicadores ficam em 100 (neutros) ate a primeira leitura.
    if (!readBytes(imageBase_ + kGotNetData, &v, sizeof(v))) {
        fail("nao leu netData na GOT");
        return false;
    }
    netDataPtr_ = v;
    pointersResolved_ = true;
    return true;
}

bool NativeCombat::loadGame(CombatGame &g) {
    uint8_t buf[0x4a80];
    if (!readBytes(gamePtr_, buf, sizeof(buf))) return false;
    g.mode4854 = readScalar<int16_t>(buf + 0x4854);
    g.atkKind4886 = readScalar<uint16_t>(buf + 0x4886);
    g.field4890 = readScalar<int16_t>(buf + 0x4890);
    g.field4892 = readScalar<uint16_t>(buf + 0x4892);
    g.skillIdx4894 = readScalar<int16_t>(buf + 0x4894);
    g.field4896 = readScalar<int16_t>(buf + 0x4896);
    for (int i = 0; i < 28; ++i) g.equip489e[i] = buf[0x489e + i];
    g.heroAtk48c8 = readScalar<int16_t>(buf + 0x48c8);
    g.field48ca = readScalar<int16_t>(buf + 0x48ca);
    g.field48cc = readScalar<int16_t>(buf + 0x48cc);
    g.critBase48d0 = readScalar<int16_t>(buf + 0x48d0);
    g.field48d2 = readScalar<int16_t>(buf + 0x48d2);
    g.total48f4 = readScalar<int16_t>(buf + 0x48f4);
    g.totalCap48f8 = readScalar<uint16_t>(buf + 0x48f8);
    g.field48fa = readScalar<int16_t>(buf + 0x48fa);
    g.field48ce = readScalar<int16_t>(buf + 0x48ce);
    g.field4974 = readScalar<uint16_t>(buf + 0x4974);
    g.field4982 = readScalar<uint16_t>(buf + 0x4982);
    g.field498c = buf[0x498c];
    g.doubleFlag4990 = readScalar<uint32_t>(buf + 0x4990);
    g.field4a38 = readScalar<int16_t>(buf + 0x4a38);
    g.field4a7c = readScalar<uint16_t>(buf + 0x4a7c);
    g.field4a82 = readScalar<uint16_t>(buf + 0x4a82);
    g.field4a88 = readScalar<uint16_t>(buf + 0x4a88);
    // job75a0/level75a2 vivem alem do bloco lido acima (0x75a0).
    uint16_t job = 0;
    if (!readBytes(gamePtr_ + 0x75a0, &job, sizeof(job))) return false;
    g.job75a0 = job;
    if (!readBytes(gamePtr_ + 0x75a2, &job, sizeof(job))) return false;
    g.level75a2 = job;
    g.field4960 = readScalar<uint16_t>(buf + 0x4960);
    g.field4962 = readScalar<uint16_t>(buf + 0x4962);
    g.field4952 = readScalar<uint16_t>(buf + 0x4952);
    // Tabelas e multiplicadores de rede: lidos vivos a cada chamada,
    // nunca fixados aqui.
    if (!readBytes(skillDataPtr_, g.skillData.data(), g.skillData.size()))
        return false;
    if (!readBytes(attrUpPtr_, g.attrUp.data(), g.attrUp.size()))
        return false;
    // Tabela de skill do monstro (Game+0x4a70, 91 bytes). So
    // monsterHitProc e monsterHitMonProc usam (monsterCritCheck e o ramo
    // de monstro x monstro); heroHitProc nunca le. Por isso, se o
    // ponteiro nao puder ser lido ou apontar para fora do mapeamento,
    // trata como tabela vazia (o mesmo que ponteiro nulo) em vez de
    // abortar o golpe: abortar aqui no primeiro hit deixava R0 com o
    // indice do monstro e o chamador fabricava acerto/critico (b40).
    uint32_t tablePtr = 0;
    if (!readBytes(gamePtr_ + kMonsterSkillTablePtrOff, &tablePtr,
                   sizeof(tablePtr)))
        tablePtr = 0;
    g.monsterSkillTable.fill(0);
    if (tablePtr != 0 &&
        !readBytes(tablePtr, g.monsterSkillTable.data(),
                   g.monsterSkillTable.size()))
        g.monsterSkillTable.fill(0);
    g.netMult244 = 100;
    g.netMult246 = 100;
    if (netDataPtr_ != 0) {
        uint16_t m = 0;
        if (readBytes(netDataPtr_ + 0x244, &m, sizeof(m)))
            g.netMult244 = m;
        if (readBytes(netDataPtr_ + 0x246, &m, sizeof(m)))
            g.netMult246 = m;
    }
    // Filas de efeitos.
    uint8_t eff[10 * 20];
    if (!readBytes(gamePtr_ + kEffNumOff, eff, sizeof(eff))) return false;
    for (int i = 0; i < 10; ++i) {
        const uint8_t *s = eff + i * 20;
        g.effNum[i].field04 = readScalar<uint32_t>(s + 0x04);
        g.effNum[i].field08 = readScalar<uint16_t>(s + 0x08);
        g.effNum[i].field0a = readScalar<uint16_t>(s + 0x0a);
        g.effNum[i].field0c = readScalar<uint32_t>(s + 0x0c);
        g.effNum[i].field10 = readScalar<uint32_t>(s + 0x10);
        g.effNum[i].field14 = readScalar<uint32_t>(s + 0x14);
        g.effNum[i].field16 = readScalar<uint16_t>(s + 0x16);
    }
    uint8_t effd[10 * 16];
    if (!readBytes(gamePtr_ + kEffDataOff, effd, sizeof(effd)))
        return false;
    for (int i = 0; i < 10; ++i) {
        const uint8_t *s = effd + i * 16;
        g.effData[i].field04 = readScalar<uint32_t>(s + 0x04);
        g.effData[i].field08 = readScalar<uint16_t>(s + 0x08);
        g.effData[i].field0a = readScalar<uint16_t>(s + 0x0a);
        g.effData[i].field0c = readScalar<uint16_t>(s + 0x0c);
        g.effData[i].field0e = readScalar<uint16_t>(s + 0x0e);
    }
    return true;
}

bool NativeCombat::loadMonster(uint32_t addr, CombatMonster &m) {
    uint8_t buf[kMonsterStride];
    if (addr == 0 || !readBytes(addr, buf, sizeof(buf))) return false;
    m.atkField = readScalar<uint16_t>(buf + 0x0a);
    m.level = readScalar<int16_t>(buf + 0x10);
    m.state = readScalar<uint16_t>(buf + 0x12);
    m.field1a = readScalar<int16_t>(buf + 0x1a);
    m.field1c = readScalar<uint16_t>(buf + 0x1c);
    m.hp = readScalar<uint32_t>(buf + 0x20);
    m.atk = readScalar<uint16_t>(buf + 0x28);
    m.def = readScalar<uint16_t>(buf + 0x2a);
    m.field2c = readScalar<int16_t>(buf + 0x2c);
    m.critRate = readScalar<int16_t>(buf + 0x2e);
    m.eva = readScalar<int16_t>(buf + 0x30);
    m.field34 = readScalar<int16_t>(buf + 0x34);
    m.dmgShown = readScalar<uint16_t>(buf + 0x52);
    m.field56 = readScalar<uint16_t>(buf + 0x56);
    m.defDebuffPct = readScalar<uint16_t>(buf + 0x58);
    m.timer60 = readScalar<uint16_t>(buf + 0x60);
    m.field62 = readScalar<uint16_t>(buf + 0x62);
    m.field66 = readScalar<uint16_t>(buf + 0x66);
    m.debuffTimer = readScalar<int16_t>(buf + 0x68);
    return true;
}

bool NativeCombat::storeMonster(uint32_t addr, const CombatMonster &m) {
    uint8_t buf[kMonsterStride];
    if (!readBytes(addr, buf, sizeof(buf))) return false;
    writeScalar<uint16_t>(buf + 0x0a, m.atkField);
    writeScalar<int16_t>(buf + 0x10, m.level);
    writeScalar<uint16_t>(buf + 0x12, m.state);
    writeScalar<int16_t>(buf + 0x1a, m.field1a);
    writeScalar<uint16_t>(buf + 0x1c, m.field1c);
    writeScalar<uint32_t>(buf + 0x20, m.hp);
    writeScalar<uint16_t>(buf + 0x28, m.atk);
    writeScalar<uint16_t>(buf + 0x2a, m.def);
    writeScalar<int16_t>(buf + 0x2c, m.field2c);
    writeScalar<int16_t>(buf + 0x2e, m.critRate);
    writeScalar<int16_t>(buf + 0x30, m.eva);
    writeScalar<int16_t>(buf + 0x34, m.field34);
    writeScalar<uint16_t>(buf + 0x52, m.dmgShown);
    writeScalar<uint16_t>(buf + 0x56, m.field56);
    writeScalar<uint16_t>(buf + 0x58, m.defDebuffPct);
    writeScalar<uint16_t>(buf + 0x60, m.timer60);
    writeScalar<uint16_t>(buf + 0x62, m.field62);
    writeScalar<uint16_t>(buf + 0x66, m.field66);
    writeScalar<int16_t>(buf + 0x68, m.debuffTimer);
    return writeBytes(addr, buf, sizeof(buf));
}

bool NativeCombat::storeGameScalars(const CombatGame &g,
                                    bool withSkillFields) {
    uint16_t v16 = 0;
    if (!writeBytes(gamePtr_ + 0x48f4, &g.total48f4, sizeof(g.total48f4)))
        return false;
    if (!withSkillFields) return true;
    v16 = g.field4960;
    if (!writeBytes(gamePtr_ + 0x4960, &v16, sizeof(v16))) return false;
    v16 = g.field4962;
    if (!writeBytes(gamePtr_ + 0x4962, &v16, sizeof(v16))) return false;
    v16 = g.field4952;
    if (!writeBytes(gamePtr_ + 0x4952, &v16, sizeof(v16))) return false;
    return true;
}

bool NativeCombat::storeEffQueues(const CombatGame &g) {
    uint8_t eff[10 * 20] = {};
    uint8_t effd[10 * 16] = {};
    // Preserva os bytes que o original nao escreve (+0x00 em cada slot).
    if (!readBytes(gamePtr_ + kEffNumOff, eff, sizeof(eff))) return false;
    if (!readBytes(gamePtr_ + kEffDataOff, effd, sizeof(effd)))
        return false;
    for (int i = 0; i < 10; ++i) {
        uint8_t *s = eff + i * 20;
        writeScalar<uint32_t>(s + 0x04, g.effNum[i].field04);
        writeScalar<uint16_t>(s + 0x08, g.effNum[i].field08);
        writeScalar<uint16_t>(s + 0x0a, g.effNum[i].field0a);
        writeScalar<uint32_t>(s + 0x0c, g.effNum[i].field0c);
        writeScalar<uint32_t>(s + 0x10, g.effNum[i].field10);
        writeScalar<uint32_t>(s + 0x14, g.effNum[i].field14);
        writeScalar<uint16_t>(s + 0x16, g.effNum[i].field16);
    }
    for (int i = 0; i < 10; ++i) {
        uint8_t *s = effd + i * 16;
        writeScalar<uint32_t>(s + 0x04, g.effData[i].field04);
        writeScalar<uint16_t>(s + 0x08, g.effData[i].field08);
        writeScalar<uint16_t>(s + 0x0a, g.effData[i].field0a);
        writeScalar<uint16_t>(s + 0x0c, g.effData[i].field0c);
        writeScalar<uint16_t>(s + 0x0e, g.effData[i].field0e);
    }
    if (!writeBytes(gamePtr_ + kEffNumOff, eff, sizeof(eff))) return false;
    if (!writeBytes(gamePtr_ + kEffDataOff, effd, sizeof(effd)))
        return false;
    return true;
}

bool NativeCombat::storeRng(const CombatRng &rng) {
    return writeBytes(mmainPtr_ + kRngStateOff, &rng.state,
                      sizeof(rng.state));
}

void NativeCombat::onHeroHitProc(uc_engine *, uint64_t, uint32_t,
                                 void *opaque) {
    auto *self = static_cast<NativeCombat *>(opaque);
    uint32_t monsterIndex = 0, applyFlag = 0;
    if (!self->readReg(UC_ARM_REG_R0, monsterIndex) ||
        !self->readReg(UC_ARM_REG_R1, applyFlag)) {
        self->failReturnZero("heroHitProc: argumentos invalidos");
        return;
    }
    if (monsterIndex >= kMaxMonsterIndex) {
        self->failReturnZero("heroHitProc: indice de monstro fora da faixa");
        return;
    }
    if (!self->resolvePointers()) {
        self->failReturnZero("heroHitProc: nao resolveu ponteiros");
        return;
    }
    CombatGame g;
    CombatMonster mon;
    CombatRng rng;
    const uint32_t monAddr = self->gamePtr_ + kMonsterArrayOff +
                             monsterIndex * kMonsterStride;
    if (!self->loadGame(g) || !self->loadMonster(monAddr, mon) ||
        !self->readBytes(self->mmainPtr_ + kRngStateOff, &rng.state,
                         sizeof(rng.state))) {
        self->failReturnZero("heroHitProc: nao leu o estado do jogo");
        return;
    }
    const int ret = heroHitProc(g, mon, monsterIndex, applyFlag, rng);
    if (!self->storeMonster(monAddr, mon) ||
        !self->storeGameScalars(g, false) ||
        !self->storeEffQueues(g) || !self->storeRng(rng)) {
        self->failReturnZero("heroHitProc: nao devolveu o estado do jogo");
        return;
    }
    ++self->heroCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombat::onMonsterHitProc(uc_engine *, uint64_t, uint32_t,
                                    void *opaque) {
    auto *self = static_cast<NativeCombat *>(opaque);
    uint32_t monsterPtr = 0, applyFlag = 0;
    if (!self->readReg(UC_ARM_REG_R0, monsterPtr) ||
        !self->readReg(UC_ARM_REG_R1, applyFlag)) {
        self->failReturnZero("monsterHitProc: argumentos invalidos");
        return;
    }
    if (!self->resolvePointers()) {
        self->failReturnZero("monsterHitProc: nao resolveu ponteiros");
        return;
    }
    CombatGame g;
    CombatMonster mon;
    CombatRng rng;
    if (!self->loadGame(g) || !self->loadMonster(monsterPtr, mon) ||
        !self->readBytes(self->mmainPtr_ + kRngStateOff, &rng.state,
                         sizeof(rng.state))) {
        self->failReturnZero("monsterHitProc: nao leu o estado do jogo");
        return;
    }
    const int ret = monsterHitProc(g, mon, applyFlag, rng);
    if (!self->storeMonster(monsterPtr, mon) ||
        !self->storeGameScalars(g, true) || !self->storeEffQueues(g) ||
        !self->storeRng(rng)) {
        self->failReturnZero("monsterHitProc: nao devolveu o estado do jogo");
        return;
    }
    ++self->monsterCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombat::onMonsterHitMonProc(uc_engine *, uint64_t, uint32_t,
                                       void *opaque) {
    auto *self = static_cast<NativeCombat *>(opaque);
    uint32_t attackerPtr = 0, targetIndex = 0;
    if (!self->readReg(UC_ARM_REG_R0, attackerPtr) ||
        !self->readReg(UC_ARM_REG_R1, targetIndex)) {
        self->failReturnZero("monsterHitMonProc: argumentos invalidos");
        return;
    }
    if (targetIndex >= kMaxMonsterIndex) {
        self->failReturnZero("monsterHitMonProc: indice do alvo fora da faixa");
        return;
    }
    if (!self->resolvePointers()) {
        self->failReturnZero("monsterHitMonProc: nao resolveu ponteiros");
        return;
    }
    CombatGame g;
    CombatMonster attacker, target;
    CombatRng rng;
    const uint32_t targetAddr = self->gamePtr_ + kMonsterArrayOff +
                                targetIndex * kMonsterStride;
    if (!self->loadGame(g) || !self->loadMonster(attackerPtr, attacker) ||
        !self->loadMonster(targetAddr, target) ||
        !self->readBytes(self->mmainPtr_ + kRngStateOff, &rng.state,
                         sizeof(rng.state))) {
        self->failReturnZero("monsterHitMonProc: nao leu o estado do jogo");
        return;
    }
    const int ret =
        monsterHitMonProc(g, attacker, target, targetIndex, rng);
    if (!self->storeMonster(attackerPtr, attacker) ||
        !self->storeMonster(targetAddr, target) ||
        !self->storeGameScalars(g, false) || !self->storeEffQueues(g) ||
        !self->storeRng(rng)) {
        self->failReturnZero("monsterHitMonProc: nao devolveu o estado do jogo");
        return;
    }
    ++self->monsterMonCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

bool NativeCombat::install(uint32_t imageBase, std::string &error) {
    imageBase_ = imageBase;
    // b41 (crash do build 40 no primeiro hit): resolve os ponteiros da
    // GOT AGORA, antes de remendar qualquer codigo. Se a GOT nao estiver
    // legivel, o jogo nem abre (falha visivel na abertura) em vez de
    // falhar no meio da luta e devolver R0 errado. A GOT ja esta
    // preenchida aqui: a .so foi carregada e relocada antes de install().
    if (!resolvePointers()) {
        error = "combate nativo: nao resolveu ponteiros da GOT";
        return false;
    }
    struct HookSpec {
        uint32_t entry;
        uint32_t literalAddr;
        uint32_t literal;
        void *callback;
        uc_hook *slot;
        const char *name;
    };
    const HookSpec specs[3] = {
        {kHeroEntry, kHeroLiteralAddr, kHeroLiteral,
         reinterpret_cast<void *>(onHeroHitProc), &heroHook_,
         "heroHitProc"},
        {kMonsterEntry, kMonsterLiteralAddr, kMonsterLiteral,
         reinterpret_cast<void *>(onMonsterHitProc), &monsterHook_,
         "monsterHitProc"},
        {kMonsterMonEntry, kMonsterMonLiteralAddr, kMonsterMonLiteral,
         reinterpret_cast<void *>(onMonsterHitMonProc), &monsterMonHook_,
         "monsterHitMonProc"},
    };
    for (const HookSpec &spec : specs) {
        const uint32_t entry = imageBase_ + spec.entry;
        uint16_t op0 = 0, op1 = 0;
        uint32_t literal = 0;
        if (!readBytes(entry, &op0, sizeof(op0)) ||
            !readBytes(entry + 2, &op1, sizeof(op1)) ||
            !readBytes(imageBase_ + spec.literalAddr, &literal,
                       sizeof(literal)) ||
            op0 != 0xb5f0u || op1 != 0x465fu ||
            literal != spec.literal) {
            error = std::string(spec.name) +
                    ": assinatura Thumb original inesperada";
            return false;
        }
        const uint16_t returnToLR = 0x4770u;  // Thumb bx lr
        if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
            error = std::string(spec.name) +
                    ": nao foi possivel instalar codigo Thumb";
            return false;
        }
        const uc_err hooked = uc_hook_add(
            uc_, spec.slot, UC_HOOK_CODE, spec.callback, this, entry,
            entry);
        if (hooked != UC_ERR_OK) {
            writeBytes(entry, &op0, sizeof(op0));
            error = std::string(spec.name) +
                    ": hook: " + uc_strerror(hooked);
            return false;
        }
    }
    return true;
}

}  // namespace destinia

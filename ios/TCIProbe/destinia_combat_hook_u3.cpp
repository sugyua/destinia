// Update 3 — hook das funcoes puras do resto do combate.
// Ver destinia_combat_hook_u3.h.
//
// O hook NAO chama funcoes do convidado de dentro do callback (nao ha
// emulacao aninhada): cada folha opera sobre os argumentos lidos dos
// registradores / da memoria do convidado e devolve o retorno em r0
// (setAttackRect nao devolve nada). As unicas leituras de memoria sao:
// Game+0x48fa (nivel do heroi, p/ getGainExp), a tabela itemInfoData
// (p/ getNItemIdx, carregada uma vez), os dois retangulos (p/
// isInterRect), os campos do monstro (p/ Monster_isBeatable e
// getGainExp) e os 7 bytes de entrada + os 2 args de pilha (p/
// setAttackRect).
#include "destinia_combat_hook_u3.h"

#include <cstdio>

namespace destinia {

namespace {

// Enderecos Thumb na .so (offsets a partir de imageBase) e assinaturas
// (4 primeiros halfwords lidos de libdestinia_jni.so; literal = valor
// da entrada do pool de literais, quando a funcao tem um ldr [pc]).
//   getLvUpExp:      0x24428 b510 1c03 1c84 210a (sem literal)
//   getHeroSkillNum: 0x11b14 2301 2804 dd12 2302 (sem literal)
//   getEquipIdx:     0x23c40 b570 1c05 1c0c 2a27 (sem literal)
//   isInterRect:     0x11e40 b510 6802 680b 429a (sem literal)
//   Monster_isBeatable: 0x3d868 8943 041b 141b 2b08 (sem literal)
//   setAttackRect:   0x119dc b5f0 2403 570c 6004 (sem literal)
//   getGainExp:      0x123f0 b510 4b11 4911 8a02
//                    literal em imageBase+0x12438 = 0x31ccc
//   getNItemIdx:     0x23ee8 b530 4b0f 1c02 480f
//                    literal em imageBase+0x23f28 = 0x201d4
constexpr uint32_t kLvUpExpEntry = 0x24428u;
constexpr uint32_t kHeroSkillNumEntry = 0x11b14u;
constexpr uint32_t kEquipIdxEntry = 0x23c40u;
constexpr uint32_t kInterRectEntry = 0x11e40u;
constexpr uint32_t kBeatableEntry = 0x3d868u;
constexpr uint32_t kAttackRectEntry = 0x119dcu;
constexpr uint32_t kGainExpEntry = 0x123f0u;
constexpr uint32_t kGainExpLiteralAddr = 0x12438u;
constexpr uint32_t kGainExpLiteral = 0x31cccu;
constexpr uint32_t kNItemIdxEntry = 0x23ee8u;
constexpr uint32_t kNItemIdxLiteralAddr = 0x23f28u;
constexpr uint32_t kNItemIdxLiteral = 0x201d4u;

// Compostos (TRAVADOS — ver o topo do header). Enderecos p/ referencia:
// checkMonsterBeaten 0x17470, procMonster 0x18580, dropItem 0x16b7c,
// gainExpProc 0x17adc, checkQuestMonster 0x178a0, Mon_initMonster
// 0x1740c, addInfoMsg 0x17844, addGetNickMsg 0x17a98. A instalacao
// deles esta dentro de #ifdef DESTINIA_U3_ALLOW_COMPOSITE abaixo e
// contem um #error ate o Update 4.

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

bool NativeCombatU3::readBytes(uint32_t addr, void *data, size_t bytes) {
    return uc_mem_read(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeCombatU3::writeBytes(uint32_t addr, const void *data,
                                size_t bytes) {
    return uc_mem_write(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeCombatU3::readReg(int reg, uint32_t &value) {
    return uc_reg_read(uc_, reg, &value) == UC_ERR_OK;
}

bool NativeCombatU3::writeReg(int reg, uint32_t value) {
    return uc_reg_write(uc_, reg, &value) == UC_ERR_OK;
}

void NativeCombatU3::fail(const char *what) {
    std::fprintf(stderr, "NativeCombatU3: %s\n", what);
    ++failCount_;
    std::snprintf(lastFail_, sizeof(lastFail_), "%s", what);
}

void NativeCombatU3::failReturnZero(const char *what) {
    fail(what);
    writeReg(UC_ARM_REG_R0, 0);
}

bool NativeCombatU3::resolvePointers() {
    if (pointersResolved_) return true;
    uint32_t v = 0;
    if (!readBytes(imageBase_ + kGotGame, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu Game na GOT");
        return false;
    }
    gamePtr_ = v;
    if (!readBytes(imageBase_ + kGotItemInfo, &v, sizeof(v)) || v == 0) {
        fail("nao resolveu itemInfo na GOT");
        return false;
    }
    itemInfoPtr_ = v;
    pointersResolved_ = true;
    return true;
}

bool NativeCombatU3::loadItemInfo() {
    if (itemInfoLoaded_) return true;
    if (!resolvePointers()) return false;
    // 158 registros de 0xa6 bytes a partir de itemInfoData+4.
    const uint32_t base = itemInfoPtr_ + 4;
    std::vector<uint8_t> raw(kItemInfoRecords * kItemInfoRecordSize);
    if (!readBytes(base, raw.data(), raw.size())) {
        fail("nao leu a tabela itemInfoData");
        return false;
    }
    itemInfo_.resize(kItemInfoRecords);
    for (size_t i = 0; i < kItemInfoRecords; ++i) {
        const uint8_t *rec = raw.data() + i * kItemInfoRecordSize;
        itemInfo_[i].key0 = readScalar<uint16_t>(rec + 0x00);
        itemInfo_[i].key2 = readScalar<uint16_t>(rec + 0x02);
    }
    itemInfoLoaded_ = true;
    return true;
}

void NativeCombatU3::onGetLvUpExp(uc_engine *, uint64_t, uint32_t,
                                  void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t level = 0;
    if (!self->readReg(UC_ARM_REG_R0, level)) {
        self->failReturnZero("getLvUpExp: argumento invalido");
        return;
    }
    const int32_t ret = u3GetLvUpExp(static_cast<int32_t>(level));
    ++self->lvUpExpCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombatU3::onGetHeroSkillNum(uc_engine *, uint64_t, uint32_t,
                                       void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t level = 0;
    if (!self->readReg(UC_ARM_REG_R0, level)) {
        self->failReturnZero("getHeroSkillNum: argumento invalido");
        return;
    }
    const int32_t ret = u3GetHeroSkillNum(static_cast<int32_t>(level));
    ++self->heroSkillNumCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombatU3::onGetEquipIdx(uc_engine *, uint64_t, uint32_t,
                                   void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t a0 = 0, a1 = 0, a2 = 0, a3 = 0;
    if (!self->readReg(UC_ARM_REG_R0, a0) ||
        !self->readReg(UC_ARM_REG_R1, a1) ||
        !self->readReg(UC_ARM_REG_R2, a2) ||
        !self->readReg(UC_ARM_REG_R3, a3)) {
        self->failReturnZero("getEquipIdx: argumentos invalidos");
        return;
    }
    const uint16_t ret = u3GetEquipIdx(
        static_cast<uint16_t>(a0), static_cast<uint16_t>(a1),
        static_cast<uint16_t>(a2), static_cast<uint16_t>(a3));
    ++self->equipIdxCalls_;
    self->writeReg(UC_ARM_REG_R0, ret);
}

void NativeCombatU3::onIsInterRect(uc_engine *, uint64_t, uint32_t,
                                   void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t aAddr = 0, bAddr = 0;
    if (!self->readReg(UC_ARM_REG_R0, aAddr) ||
        !self->readReg(UC_ARM_REG_R1, bAddr)) {
        self->failReturnZero("isInterRect: argumentos invalidos");
        return;
    }
    uint8_t abuf[16] = {};
    uint8_t bbuf[16] = {};
    if (!self->readBytes(aAddr, abuf, sizeof(abuf)) ||
        !self->readBytes(bAddr, bbuf, sizeof(bbuf))) {
        self->failReturnZero("isInterRect: nao leu os retangulos");
        return;
    }
    CombatRect a, b;
    a.x = readScalar<int32_t>(abuf + 0);
    a.y = readScalar<int32_t>(abuf + 4);
    a.w = readScalar<int32_t>(abuf + 8);
    a.h = readScalar<int32_t>(abuf + 12);
    b.x = readScalar<int32_t>(bbuf + 0);
    b.y = readScalar<int32_t>(bbuf + 4);
    b.w = readScalar<int32_t>(bbuf + 8);
    b.h = readScalar<int32_t>(bbuf + 12);
    const int32_t ret = u3IsInterRect(a, b);
    ++self->interRectCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombatU3::onMonsterIsBeatable(uc_engine *, uint64_t, uint32_t,
                                         void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t monAddr = 0;
    if (!self->readReg(UC_ARM_REG_R0, monAddr) || monAddr == 0) {
        self->failReturnZero("Monster_isBeatable: argumento invalido");
        return;
    }
    uint8_t buf[0x40] = {};
    if (!self->readBytes(monAddr, buf, sizeof(buf))) {
        self->failReturnZero("Monster_isBeatable: nao leu o monstro");
        return;
    }
    CombatMonsterU3 mon;
    mon.base.atkField = readScalar<uint16_t>(buf + 0x0a);
    mon.field3c = readScalar<uint16_t>(buf + 0x3c);
    const int32_t ret = u3MonsterIsBeatable(mon);
    ++self->beatableCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombatU3::onSetAttackRect(uc_engine *, uint64_t, uint32_t,
                                     void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t outAddr = 0, inAddr = 0, argX = 0, argY = 0, sp = 0;
    if (!self->readReg(UC_ARM_REG_R0, outAddr) ||
        !self->readReg(UC_ARM_REG_R1, inAddr) ||
        !self->readReg(UC_ARM_REG_R2, argX) ||
        !self->readReg(UC_ARM_REG_R3, argY) ||
        !self->readReg(UC_ARM_REG_SP, sp) || outAddr == 0 ||
        inAddr == 0) {
        self->fail("setAttackRect: argumentos invalidos");
        return;
    }
    // 5o e 6o args (flip, widen) estao na pilha do chamador: na
    // entrada da funcao, sp aponta p/ o 5o arg (o push ainda nao rodou).
    uint32_t flip = 0, widen = 0;
    if (!self->readBytes(sp, &flip, sizeof(flip)) ||
        !self->readBytes(sp + 4, &widen, sizeof(widen))) {
        self->fail("setAttackRect: nao leu flip/widen da pilha");
        return;
    }
    uint8_t in[7] = {};
    if (!self->readBytes(inAddr, in, sizeof(in))) {
        self->fail("setAttackRect: nao leu o vetor de entrada");
        return;
    }
    CombatRect out;
    u3SetAttackRect(out, in, static_cast<int32_t>(argX),
                    static_cast<int32_t>(argY), static_cast<int32_t>(flip),
                    static_cast<int32_t>(widen));
    uint8_t obuf[16] = {};
    writeScalar<int32_t>(obuf + 0, out.x);
    writeScalar<int32_t>(obuf + 4, out.y);
    writeScalar<int32_t>(obuf + 8, out.w);
    writeScalar<int32_t>(obuf + 12, out.h);
    if (!self->writeBytes(outAddr, obuf, sizeof(obuf))) {
        self->fail("setAttackRect: nao devolveu o retangulo");
        return;
    }
    ++self->attackRectCalls_;
}

void NativeCombatU3::onGetGainExp(uc_engine *, uint64_t, uint32_t,
                                  void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t monAddr = 0;
    if (!self->readReg(UC_ARM_REG_R0, monAddr) || monAddr == 0) {
        self->failReturnZero("getGainExp: argumento invalido");
        return;
    }
    if (!self->resolvePointers()) {
        self->failReturnZero("getGainExp: nao resolveu ponteiros");
        return;
    }
    uint8_t mbuf[0x14] = {};
    uint16_t heroLevel = 0;
    if (!self->readBytes(monAddr, mbuf, sizeof(mbuf)) ||
        !self->readBytes(self->gamePtr_ + 0x48fa, &heroLevel,
                         sizeof(heroLevel))) {
        self->failReturnZero("getGainExp: nao leu monstro/nivel do heroi");
        return;
    }
    const uint16_t monLevel = readScalar<uint16_t>(mbuf + 0x10);
    const int32_t ret =
        u3GetGainExp(monLevel, static_cast<int16_t>(heroLevel));
    ++self->gainExpCalls_;
    self->writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

void NativeCombatU3::onGetNItemIdx(uc_engine *, uint64_t, uint32_t,
                                   void *opaque) {
    auto *self = static_cast<NativeCombatU3 *>(opaque);
    uint32_t a0 = 0, a1 = 0;
    if (!self->readReg(UC_ARM_REG_R0, a0) ||
        !self->readReg(UC_ARM_REG_R1, a1)) {
        self->failReturnZero("getNItemIdx: argumentos invalidos");
        return;
    }
    if (!self->loadItemInfo()) {
        self->failReturnZero("getNItemIdx: nao carregou itemInfoData");
        return;
    }
    const uint16_t ret = u3GetNItemIdx(static_cast<uint16_t>(a0),
                                       static_cast<uint16_t>(a1),
                                       self->itemInfo_);
    ++self->nItemIdxCalls_;
    self->writeReg(UC_ARM_REG_R0, ret);
}

bool NativeCombatU3::install(uint32_t imageBase, std::string &error) {
    imageBase_ = imageBase;
    // Padrao fail-safe do build 41: resolver a GOT com avidez, ANTES
    // de remendar qualquer codigo. Se a GOT nao estiver legivel, o
    // jogo nem abre (falha visivel na abertura, via throw no
    // elf_probe.cpp) em vez de falhar no meio da luta, dentro de um
    // callback. A tabela itemInfoData em si continua preguiçosa (so
    // no primeiro getNItemIdx): o conteudo dela pode depender do
    // initGame, e so os ponteiros da GOT sao garantidos pelo loader.
    if (!resolvePointers()) {
        error = "combate U3: nao resolveu ponteiros da GOT";
        return false;
    }
    struct HookSpec {
        uint32_t entry;
        uint16_t op0, op1, op2, op3;
        uint32_t literalAddr;  // 0 = sem literal
        uint32_t literal;
        void *callback;
        uc_hook *slot;
        const char *name;
    };
    const HookSpec specs[8] = {
        {kLvUpExpEntry, 0xb510u, 0x1c03u, 0x1c84u, 0x210au, 0, 0,
         reinterpret_cast<void *>(onGetLvUpExp), &lvUpExpHook_,
         "getLvUpExp"},
        {kHeroSkillNumEntry, 0x2301u, 0x2804u, 0xdd12u, 0x2302u, 0, 0,
         reinterpret_cast<void *>(onGetHeroSkillNum), &heroSkillNumHook_,
         "getHeroSkillNum"},
        {kEquipIdxEntry, 0xb570u, 0x1c05u, 0x1c0cu, 0x2a27u, 0, 0,
         reinterpret_cast<void *>(onGetEquipIdx), &equipIdxHook_,
         "getEquipIdx"},
        {kInterRectEntry, 0xb510u, 0x6802u, 0x680bu, 0x429au, 0, 0,
         reinterpret_cast<void *>(onIsInterRect), &interRectHook_,
         "isInterRect"},
        {kBeatableEntry, 0x8943u, 0x041bu, 0x141bu, 0x2b08u, 0, 0,
         reinterpret_cast<void *>(onMonsterIsBeatable), &beatableHook_,
         "Monster_isBeatable"},
        {kAttackRectEntry, 0xb5f0u, 0x2403u, 0x570cu, 0x6004u, 0, 0,
         reinterpret_cast<void *>(onSetAttackRect), &attackRectHook_,
         "setAttackRect"},
        {kGainExpEntry, 0xb510u, 0x4b11u, 0x4911u, 0x8a02u,
         kGainExpLiteralAddr, kGainExpLiteral,
         reinterpret_cast<void *>(onGetGainExp), &gainExpHook_,
         "getGainExp"},
        {kNItemIdxEntry, 0xb530u, 0x4b0fu, 0x1c02u, 0x480fu,
         kNItemIdxLiteralAddr, kNItemIdxLiteral,
         reinterpret_cast<void *>(onGetNItemIdx), &nItemIdxHook_,
         "getNItemIdx"},
    };
    for (const HookSpec &spec : specs) {
        const uint32_t entry = imageBase_ + spec.entry;
        uint16_t ops[4] = {};
        uint32_t literal = 0;
        if (!readBytes(entry, ops, sizeof(ops))) {
            error = std::string(spec.name) + ": nao leu a entrada";
            return false;
        }
        if (spec.literalAddr != 0 &&
            (!readBytes(imageBase_ + spec.literalAddr, &literal,
                        sizeof(literal)) ||
             literal != spec.literal)) {
            error = std::string(spec.name) +
                    ": literal original inesperado";
            return false;
        }
        if (ops[0] != spec.op0 || ops[1] != spec.op1 ||
            ops[2] != spec.op2 || ops[3] != spec.op3) {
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
            writeBytes(entry, ops, 4);  // restaura os 2 halfwords
            error = std::string(spec.name) +
                    ": hook: " + uc_strerror(hooked);
            return false;
        }
    }
#ifdef DESTINIA_U3_ALLOW_COMPOSITE
    // Compostos: checkMonsterBeaten (0x17470), procMonster (0x18580),
    // dropItem (0x16b7c), gainExpProc (0x17adc), checkQuestMonster
    // (0x178a0), Mon_initMonster (0x1740c), addInfoMsg (0x17844),
    // addGetNickMsg (0x17a98). NAO instalar: eles chamam as funcoes de
    // fronteira do Update 4 (Monster_setAction, Monster_setTarget,
    // Monster_procNewAction, Monster_procSkill) e funcoes de string do
    // convidado, que ainda nao tem equivalente nativo. Ligar um composto
    // antes do Update 4 mudaria o jogo. Este #error existe para ninguem
    // definir a macro por engano sem implementar os callbacks.
#error "Compostos do Update 3 travados: exigem as funcoes de fronteira do Update 4 (ver elf_probe-u3-NOTAS.md)"
#endif
    return true;
}

}  // namespace destinia

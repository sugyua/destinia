// Update 4 — hook dos monstros e IA nativos. Ver destinia_monsters_hook.h.
//
// O hook NAO chama funcoes do convidado de dentro do callback (nao ha
// emulacao aninhada): as funcoes nativas operam sobre as copias lidas da
// memoria do convidado, devolvidas depois. Ver as limitacoes no .h
// (mapCheck vazio, trio do update 3 pendente, moveMonster sem hook).
#include "destinia_monsters_hook.h"

#include <cstdio>

namespace destinia {

namespace {

// Enderecos Thumb na .so (offsets a partir de imageBase). Os prologos e
// os literais abaixo foram conferidos nos bytes da .so
// (u4-work/libdestinia_jni.so):
//   Monster_setAction     0x3d78d: push {r4,lr} (0xb510); cmp r0,#0
//     (0x2a00); literal em 0x3d864 = 0x12b (299)
//   Monster_procSkill     0x3f105: push {r4-r7,lr} (0xb5f8); mov r7,r6
//     (0x465f); literal em 0x3f404 = 0x4fae (offset GOT)
//   Monster_procNewAction 0x3f5d9: push {r4-r7,lr} (0xb5f8); mov r7,r6
//     (0x465f); literal em 0x3f8f4 = 0x4a74
constexpr uint32_t kSetActionEntry = 0x3d78cu;
constexpr uint16_t kSetActionOp0 = 0xb510u;
constexpr uint16_t kSetActionOp1 = 0x2a00u;
constexpr uint32_t kSetActionLiteralAddr = 0x3d864u;
constexpr uint32_t kSetActionLiteral = 0x12bu;
constexpr uint32_t kProcSkillEntry = 0x3f104u;
constexpr uint16_t kProcSkillOp0 = 0xb5f8u;
constexpr uint16_t kProcSkillOp1 = 0x465fu;
constexpr uint32_t kProcSkillLiteralAddr = 0x3f404u;
constexpr uint32_t kProcSkillLiteral = 0x4faeu;
constexpr uint32_t kProcNewActionEntry = 0x3f5d8u;
constexpr uint16_t kProcNewActionOp0 = 0xb5f8u;
constexpr uint16_t kProcNewActionOp1 = 0x465fu;
constexpr uint32_t kProcNewActionLiteralAddr = 0x3f8f4u;
constexpr uint32_t kProcNewActionLiteral = 0x4a74u;

// GOT (imageBase + offset) -> ponteiro do global. GOT base = 0x440c8:
// Game GOT+0x1b0, MMain GOT+0x178 (mesmos da Fase 6), netData GOT+0xa0,
// curMapData GOT+0x27c.
constexpr uint32_t kGotGame = 0x44278u;
constexpr uint32_t kGotMMain = 0x44240u;
constexpr uint32_t kGotNetData = 0x44168u;
constexpr uint32_t kGotCurMapData = 0x44344u;

// Offsets em Game usados pela IA (MAPA-U4.md §2).
constexpr uint32_t kGameModeOff = 0x4854u;
constexpr uint32_t kGameF4876Off = 0x4876u;
constexpr uint32_t kGameF4886Off = 0x4886u;
constexpr uint32_t kGameHeroXOff = 0x4890u;
constexpr uint32_t kGameHeroYOff = 0x4892u;
constexpr uint32_t kGameF4894Off = 0x4894u;
constexpr uint32_t kGameF498cOff = 0x498cu;
constexpr uint32_t kGameF4994Off = 0x4994u;
constexpr uint32_t kGameF4a38Off = 0x4a38u;
constexpr uint32_t kGameF4a3aOff = 0x4a3au;
constexpr uint32_t kGameSkillTimersOff = 0x4a3cu;
constexpr uint32_t kGameSkillTableOff = 0x4a70u;
constexpr uint32_t kGameF4a74Off = 0x4a74u;
constexpr uint32_t kGameSalamanderOff = 0x2c84u;
constexpr uint32_t kGameSkillFxOff = 0x253cu;
constexpr uint32_t kGameFrameOff = 0x7cd4u;
constexpr uint32_t kGameCountOff = 0x1f9cu;
constexpr uint32_t kNetSkillValOff = 0x248u;
constexpr uint32_t kMapWidthOff = 0x2u; // legacy U4 field; separately audit Diablo width
constexpr uint32_t kGotWipimem = 0x44194u;
constexpr uint32_t kCollisionSlot = 0x60u;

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

bool NativeMonsters::readBytes(uint32_t addr, void *data, size_t bytes) {
    return uc_mem_read(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeMonsters::writeBytes(uint32_t addr, const void *data,
                                size_t bytes) {
    return uc_mem_write(uc_, addr, data, bytes) == UC_ERR_OK;
}

bool NativeMonsters::readReg(int reg, uint32_t &value) {
    return uc_reg_read(uc_, reg, &value) == UC_ERR_OK;
}

bool NativeMonsters::writeReg(int reg, uint32_t value) {
    return uc_reg_write(uc_, reg, &value) == UC_ERR_OK;
}

void NativeMonsters::fail(const char *what) {
    std::fprintf(stderr, "NativeMonsters: %s\n", what);
}

bool NativeMonsters::resolvePointers() {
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
    // Opcionais: sem netData, netSkillVal fica 0; sem curMapData,
    // mapWidth fica 0 (so o Diablo usa).
    if (readBytes(imageBase_ + kGotNetData, &v, sizeof(v))) {
        netDataPtr_ = v;
    }
    if (readBytes(imageBase_ + kGotCurMapData, &v, sizeof(v))) {
        curMapDataPtr_ = v;
    }
    pointersResolved_ = true;
    return true;
}

bool NativeMonsters::mapCollisionProvider(void *context, int x, int y) {
    return static_cast<NativeMonsters *>(context)->readMapCollision(x, y);
}

bool NativeMonsters::readMapCollision(int x, int y) {
    if (x < 0 || y < 0) return false;
    uint32_t map = 0, handles = 0, handle = 0, layer = 0;
    int16_t w = 0, h = 0;
    if (!readBytes(imageBase_ + kGotCurMapData, &map, 4) || !map ||
        !readBytes(imageBase_ + kGotWipimem, &handles, 4) || !handles ||
        !readBytes(map, &w, 2) || !readBytes(map + 2, &h, 2) ||
        w <= 0 || h <= 0 ||
        !readBytes(map + kCollisionSlot, &handle, 4) ||
        handle == 0 || handle > 5000 ||
        !readBytes(handles + (handle - 1) * 4, &layer, 4) || !layer) {
        mapReadFailed_ = true;
        return false;
    }
    const uint32_t tx = (static_cast<uint32_t>(x) << 12) >> 16;
    const uint32_t ty = (static_cast<uint32_t>(y) << 12) >> 16;
    if (tx + 1 >= static_cast<uint32_t>(w) ||
        ty + 1 >= static_cast<uint32_t>(h)) return false;
    const uint32_t offset = ty * static_cast<uint32_t>(w) + tx;
    if (static_cast<uint64_t>(layer) + offset + w + 1 > UINT32_MAX) {
        mapReadFailed_ = true;
        return false;
    }
    uint8_t top[2] = {}, bottom[2] = {};
    if (!readBytes(layer + offset, top, 2) ||
        !readBytes(layer + offset + static_cast<uint32_t>(w), bottom, 2)) {
        mapReadFailed_ = true;
        return false;
    }
    return !(top[0] || top[1] || bottom[0] || bottom[1]);
}

bool NativeMonsters::loadGame(MonsterGame &g) {
    mapReadFailed_ = false;
    g.mapCheckProvider = &NativeMonsters::mapCollisionProvider;
    g.mapCheckContext = this;
    // Campos escalares de Game (MAPA-U4.md §2).
    if (!readBytes(gamePtr_ + kGameModeOff, &g.mode, sizeof(g.mode)) ||
        !readBytes(gamePtr_ + kGameHeroXOff, &g.heroX, sizeof(g.heroX)) ||
        !readBytes(gamePtr_ + kGameHeroYOff, &g.heroY, sizeof(g.heroY)) ||
        !readBytes(gamePtr_ + kGameF4876Off, &g.f4876,
                   sizeof(g.f4876)) ||
        !readBytes(gamePtr_ + kGameF498cOff, &g.f498c, sizeof(g.f498c)) ||
        !readBytes(gamePtr_ + kGameF4994Off, &g.f4994,
                   sizeof(g.f4994)) ||
        !readBytes(gamePtr_ + kGameF4a74Off, &g.f4a74, sizeof(g.f4a74)) ||
        !readBytes(gamePtr_ + kGameF4a38Off, &g.f4a38, sizeof(g.f4a38)) ||
        !readBytes(gamePtr_ + kGameF4a3aOff, &g.f4a3a, sizeof(g.f4a3a)) ||
        !readBytes(gamePtr_ + kGameFrameOff, &g.frame, sizeof(g.frame)) ||
        !readBytes(gamePtr_ + kGameF4886Off, &g.f4886,
                   sizeof(g.f4886)) ||
        !readBytes(gamePtr_ + kGameF4894Off, &g.f4894,
                   sizeof(g.f4894)) ||
        !readBytes(gamePtr_ + kGameCountOff, &g.count, sizeof(g.count))) {
        return false;
    }
    // Tabelas de Game.
    if (!readBytes(gamePtr_ + kGameSkillTableOff, g.skillTable,
                   sizeof(g.skillTable)) ||
        !readBytes(gamePtr_ + kGameSkillTimersOff, g.skillTimers,
                   sizeof(g.skillTimers)) ||
        !readBytes(gamePtr_ + kGameSkillFxOff, g.skillFx,
                   sizeof(g.skillFx))) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (!readBytes(gamePtr_ + kGameSalamanderOff + 24u * i,
                       &g.salamanderSlots[i],
                       sizeof(g.salamanderSlots[i]))) {
            return false;
        }
    }
    // netSkillVal (netData+0x248) e mapWidth (curMapData+2): opcionais.
    g.netSkillVal = 0;
    if (netDataPtr_ != 0) {
        uint16_t v = 0;
        if (readBytes(netDataPtr_ + kNetSkillValOff, &v, sizeof(v))) {
            g.netSkillVal = v;
        }
    }
    g.mapWidth = 0;
    curMapDataPtr_ = 0;
    readBytes(imageBase_ + kGotCurMapData, &curMapDataPtr_, 4);
    if (curMapDataPtr_ != 0) {
        int16_t v = 0;
        if (readBytes(curMapDataPtr_ + kMapWidthOff, &v, sizeof(v))) {
            g.mapWidth = v;
        }
    }
    // Array de monstros (ate 64). gainExpValue fica 0: o trio do
    // update 3 ainda nao existe no nativo (ver .h).
    g.mons.clear();
    loadedCount_ = 0;
    const int n = g.count < 0 ? 0
                  : g.count > static_cast<int32_t>(kMaxMonsterIndex)
                      ? static_cast<int>(kMaxMonsterIndex)
                      : static_cast<int>(g.count);
    for (int i = 0; i < n; ++i) {
        MonsterState mon;
        if (!loadMonster(gamePtr_ + kMonsterArrayOff +
                             static_cast<uint32_t>(i) * kMonsterStride,
                         mon)) {
            return false;
        }
        g.mons.push_back(mon);
        ++loadedCount_;
    }
    return true;
}

bool NativeMonsters::storeGame(const MonsterGame &g) {
    if (!writeBytes(gamePtr_ + kGameF4a38Off, &g.f4a38,
                    sizeof(g.f4a38)) ||
        !writeBytes(gamePtr_ + kGameSkillTimersOff, g.skillTimers,
                    sizeof(g.skillTimers)) ||
        !writeBytes(gamePtr_ + kGameSkillFxOff, g.skillFx,
                    sizeof(g.skillFx)) ||
        !writeBytes(gamePtr_ + kGameCountOff, &g.count,
                    sizeof(g.count))) {
        return false;
    }
    // Slots do array (inclui um clone criado pelo tipo 6, se houver).
    const int n = static_cast<int>(g.mons.size());
    for (int i = 0; i < n; ++i) {
        if (!storeMonster(gamePtr_ + kMonsterArrayOff +
                              static_cast<uint32_t>(i) * kMonsterStride,
                          g.mons[static_cast<size_t>(i)])) {
            return false;
        }
    }
    return true;
}

bool NativeMonsters::loadMonster(uint32_t addr, MonsterState &m) {
    uint8_t buf[kMonsterStride];
    if (addr == 0 || !readBytes(addr, buf, sizeof(buf))) return false;
    m.animBase = readScalar<uint32_t>(buf + 0x00);
    m.f04 = readScalar<uint16_t>(buf + 0x04);
    m.f06 = readScalar<uint16_t>(buf + 0x06);
    m.f08 = readScalar<uint16_t>(buf + 0x08);
    m.type = readScalar<uint16_t>(buf + 0x0a);
    m.group = readScalar<uint16_t>(buf + 0x0e);
    m.level = readScalar<int16_t>(buf + 0x10);
    m.state = readScalar<uint16_t>(buf + 0x12);
    m.timer = readScalar<uint16_t>(buf + 0x14);
    m.tileX = readScalar<int16_t>(buf + 0x16);
    m.tileY = readScalar<int16_t>(buf + 0x18);
    m.pixX = readScalar<int16_t>(buf + 0x1a);
    m.pixY = readScalar<int16_t>(buf + 0x1c);
    m.counter = readScalar<uint16_t>(buf + 0x1e);
    m.hp = readScalar<uint32_t>(buf + 0x20);
    m.maxHp = readScalar<uint32_t>(buf + 0x24);
    m.f26 = readScalar<uint16_t>(buf + 0x26);
    m.atk = readScalar<uint16_t>(buf + 0x28);
    m.def = readScalar<uint16_t>(buf + 0x2a);
    m.f2c = readScalar<int16_t>(buf + 0x2c);
    m.critRate = readScalar<int16_t>(buf + 0x2e);
    m.eva = readScalar<int16_t>(buf + 0x30);
    m.f32 = readScalar<uint16_t>(buf + 0x32);
    m.action = readScalar<int16_t>(buf + 0x34);
    m.vx = readScalar<int16_t>(buf + 0x36);
    m.vy = readScalar<int16_t>(buf + 0x38);
    m.dir = readScalar<int16_t>(buf + 0x3a);
    m.frame = readScalar<int16_t>(buf + 0x3c);
    m.actionCounter = readScalar<uint16_t>(buf + 0x3e);
    m.f40 = readScalar<uint16_t>(buf + 0x40);
    m.tgtX = readScalar<int16_t>(buf + 0x42);
    m.tgtY = readScalar<int16_t>(buf + 0x44);
    m.f46 = readScalar<uint16_t>(buf + 0x46);
    m.dirH = readScalar<uint32_t>(buf + 0x48);
    m.f4a = readScalar<uint16_t>(buf + 0x4a);
    m.f4c = readScalar<uint32_t>(buf + 0x4c);
    for (int i = 0; i < 7; ++i) {
        m.dotVal[i] = readScalar<uint16_t>(buf + 0x50 + 2 * i);
        m.dotTimer[i] = readScalar<uint16_t>(buf + 0x60 + 2 * i);
    }
    m.lastAtk = readScalar<uint32_t>(buf + 0x70);
    m.clock = readScalar<uint32_t>(buf + 0x74);
    m.lastAction = readScalar<uint32_t>(buf + 0x78);
    m.lastSkill = readScalar<uint32_t>(buf + 0x7c);
    m.lastSpawn = readScalar<uint32_t>(buf + 0x80);
    m.deathFrame = readScalar<uint32_t>(buf + 0x84);
    return true;
}

bool NativeMonsters::storeMonster(uint32_t addr, const MonsterState &m) {
    uint8_t buf[kMonsterStride];
    if (addr == 0 || !readBytes(addr, buf, sizeof(buf))) return false;
    writeScalar<uint32_t>(buf + 0x00, m.animBase);
    writeScalar<uint16_t>(buf + 0x04, m.f04);
    writeScalar<uint16_t>(buf + 0x06, m.f06);
    writeScalar<uint16_t>(buf + 0x08, m.f08);
    writeScalar<uint16_t>(buf + 0x0a, m.type);
    writeScalar<uint16_t>(buf + 0x0e, m.group);
    writeScalar<int16_t>(buf + 0x10, m.level);
    writeScalar<uint16_t>(buf + 0x12, m.state);
    writeScalar<uint16_t>(buf + 0x14, m.timer);
    writeScalar<int16_t>(buf + 0x16, m.tileX);
    writeScalar<int16_t>(buf + 0x18, m.tileY);
    writeScalar<int16_t>(buf + 0x1a, m.pixX);
    writeScalar<int16_t>(buf + 0x1c, m.pixY);
    writeScalar<uint16_t>(buf + 0x1e, m.counter);
    writeScalar<uint32_t>(buf + 0x20, m.hp);
    writeScalar<uint32_t>(buf + 0x24, m.maxHp);
    writeScalar<uint16_t>(buf + 0x26, m.f26);
    writeScalar<uint16_t>(buf + 0x28, m.atk);
    writeScalar<uint16_t>(buf + 0x2a, m.def);
    writeScalar<int16_t>(buf + 0x2c, m.f2c);
    writeScalar<int16_t>(buf + 0x2e, m.critRate);
    writeScalar<int16_t>(buf + 0x30, m.eva);
    writeScalar<uint16_t>(buf + 0x32, m.f32);
    writeScalar<int16_t>(buf + 0x34, m.action);
    writeScalar<int16_t>(buf + 0x36, m.vx);
    writeScalar<int16_t>(buf + 0x38, m.vy);
    writeScalar<int16_t>(buf + 0x3a, m.dir);
    writeScalar<int16_t>(buf + 0x3c, m.frame);
    writeScalar<uint16_t>(buf + 0x3e, m.actionCounter);
    writeScalar<uint16_t>(buf + 0x40, m.f40);
    writeScalar<int16_t>(buf + 0x42, m.tgtX);
    writeScalar<int16_t>(buf + 0x44, m.tgtY);
    writeScalar<uint16_t>(buf + 0x46, m.f46);
    writeScalar<uint32_t>(buf + 0x48, m.dirH);
    writeScalar<uint16_t>(buf + 0x4a, m.f4a);
    writeScalar<uint32_t>(buf + 0x4c, m.f4c);
    for (int i = 0; i < 7; ++i) {
        writeScalar<uint16_t>(buf + 0x50 + 2 * i, m.dotVal[i]);
        writeScalar<uint16_t>(buf + 0x60 + 2 * i, m.dotTimer[i]);
    }
    writeScalar<uint32_t>(buf + 0x70, m.lastAtk);
    writeScalar<uint32_t>(buf + 0x74, m.clock);
    writeScalar<uint32_t>(buf + 0x78, m.lastAction);
    writeScalar<uint32_t>(buf + 0x7c, m.lastSkill);
    writeScalar<uint32_t>(buf + 0x80, m.lastSpawn);
    writeScalar<uint32_t>(buf + 0x84, m.deathFrame);
    return writeBytes(addr, buf, sizeof(buf));
}

bool NativeMonsters::storeRng(const MonsterRng &rng) {
    return writeBytes(mmainPtr_ + kRngStateOff, &rng.state,
                      sizeof(rng.state));
}

bool NativeMonsters::loadAll(uint32_t monsterPtr, MonsterGame &g,
                             MonsterState &mon, MonsterRng &rng) {
    if (!resolvePointers()) return false;
    if (!loadGame(g) || !loadMonster(monsterPtr, mon) ||
        !readBytes(mmainPtr_ + kRngStateOff, &rng.state,
                   sizeof(rng.state))) {
        fail("monstro: nao leu o estado do jogo");
        return false;
    }
    return true;
}

bool NativeMonsters::storeAll(uint32_t monsterPtr, const MonsterGame &g,
                              const MonsterState &mon,
                              const MonsterRng &rng, int ret) {
    // Abort before any guest writes on unresolved collision or rewards.
    if (mapReadFailed_ || g.questChecked || g.dropCalled || g.expGranted) {
        fail("colisao ilegivel ou recompensas U3 ainda nao integradas");
        return false;
    }
    // Array primeiro (inclui clone do tipo 6), monstro por ultimo.
    if (!storeGame(g) || !storeMonster(monsterPtr, mon) ||
        !storeRng(rng)) {
        fail("monstro: nao devolveu o estado do jogo");
        return false;
    }
    return writeReg(UC_ARM_REG_R0, static_cast<uint32_t>(ret));
}

bool NativeMonsters::runSetAction() {
    uint32_t monsterPtr = 0, action = 0, dir = 0;
    if (!readReg(UC_ARM_REG_R0, monsterPtr) ||
        !readReg(UC_ARM_REG_R1, action) ||
        !readReg(UC_ARM_REG_R2, dir)) return false;
    // This leaf changes only the monster. Do not read/write the whole Game,
    // map, monster array or RNG for an animation change.
    MonsterState mon;
    if (!loadMonster(monsterPtr, mon)) return false;
    MonsterGame unused;
    monsterSetAction(unused, mon, static_cast<int>(action),
                     static_cast<int>(dir));
    // Original function is void; preserve R0 instead of inventing a return.
    // The original animation leaf only touches action, direction, frame,
    // counter and the 32-bit horizontal direction. Writing the generic
    // snapshot would restore the overlapping f4a halfword over dirH.
    uint8_t fields[8] = {};
    if (!readBytes(monsterPtr + 0x34, fields, sizeof(fields))) return false;
    writeScalar<int16_t>(fields, mon.action);
    writeScalar<int16_t>(fields + 6, mon.dir);
    uint8_t tail[4] = {};
    writeScalar<int16_t>(tail, mon.frame);
    writeScalar<uint16_t>(tail + 2, mon.actionCounter);
    uint8_t horizontal[4] = {};
    writeScalar<uint32_t>(horizontal, mon.dirH);
    if (!writeBytes(monsterPtr + 0x34, fields, sizeof(fields)) ||
        !writeBytes(monsterPtr + 0x3c, tail, sizeof(tail)) ||
        !writeBytes(monsterPtr + 0x48, horizontal, sizeof(horizontal))) return false;
    ++setActionCalls_;
    return true;
}

bool NativeMonsters::runProcSkill() {
    uint32_t monsterPtr = 0;
    uint32_t dx = 0;
    uint32_t dy = 0;
    uint32_t dir = 0;
    if (!readReg(UC_ARM_REG_R0, monsterPtr) ||
        !readReg(UC_ARM_REG_R1, dx) || !readReg(UC_ARM_REG_R2, dy) ||
        !readReg(UC_ARM_REG_R3, dir)) {
        fail("procSkill: argumentos invalidos");
        return false;
    }
    MonsterGame g;
    MonsterState mon;
    MonsterRng rng;
    if (!loadAll(monsterPtr, g, mon, rng)) return false;
    const int ret = monsterProcSkill(g, mon, rng, static_cast<int>(dx),
                                     static_cast<int>(dy),
                                     static_cast<int>(dir));
    if (!storeAll(monsterPtr, g, mon, rng, ret)) return false;
    ++procSkillCalls_;
    return true;
}

bool NativeMonsters::runProcNewAction() {
    uint32_t monsterPtr = 0;
    uint32_t dx = 0;
    uint32_t dy = 0;
    if (!readReg(UC_ARM_REG_R0, monsterPtr) ||
        !readReg(UC_ARM_REG_R1, dx) || !readReg(UC_ARM_REG_R2, dy)) {
        fail("procNewAction: argumentos invalidos");
        return false;
    }
    MonsterGame g;
    MonsterState mon;
    MonsterRng rng;
    if (!loadAll(monsterPtr, g, mon, rng)) return false;
    const int ret = monsterProcNewAction(g, mon, rng,
                                         static_cast<int>(dx),
                                         static_cast<int>(dy));
    if (!storeAll(monsterPtr, g, mon, rng, ret)) return false;
    ++procNewActionCalls_;
    return true;
}

void NativeMonsters::onMonsterSetAction(uc_engine *, uint64_t, uint32_t,
                                        void *opaque) {
    auto *self = static_cast<NativeMonsters *>(opaque);
    if (!self->runSetAction()) {
        self->fail("callback falhou; interrompendo runtime para evitar continuar com estado parcial");
        uc_emu_stop(self->uc_);
    }
}

void NativeMonsters::onMonsterProcSkill(uc_engine *, uint64_t, uint32_t,
                                        void *opaque) {
    auto *self = static_cast<NativeMonsters *>(opaque);
    if (!self->runProcSkill()) {
        self->fail("callback falhou; interrompendo runtime para evitar continuar com estado parcial");
        uc_emu_stop(self->uc_);
    }
}

void NativeMonsters::onMonsterProcNewAction(uc_engine *, uint64_t,
                                            uint32_t, void *opaque) {
    auto *self = static_cast<NativeMonsters *>(opaque);
    if (!self->runProcNewAction()) {
        self->fail("callback falhou; interrompendo runtime para evitar continuar com estado parcial");
        uc_emu_stop(self->uc_);
    }
}

bool NativeMonsters::install(uint32_t imageBase, std::string &error) {
    error.clear();
    if (setActionHook_ || procSkillHook_ || procNewActionHook_) {
        error = "hooks ja instalados";
        return false;
    }
    imageBase_ = imageBase;
    struct HookSpec {
        uint32_t entry;
        uint16_t op0;
        uint16_t op1;
        uint32_t literalAddr;  // 0 = sem literal a conferir
        uint32_t literal;
        void *callback;
        uc_hook *slot;
        const char *name;
    };
    const HookSpec specs[3] = {
        {kSetActionEntry, kSetActionOp0, kSetActionOp1,
         kSetActionLiteralAddr, kSetActionLiteral,
         reinterpret_cast<void *>(onMonsterSetAction), &setActionHook_,
         "Monster_setAction"},
        {kProcSkillEntry, kProcSkillOp0, kProcSkillOp1,
         kProcSkillLiteralAddr, kProcSkillLiteral,
         reinterpret_cast<void *>(onMonsterProcSkill), &procSkillHook_,
         "Monster_procSkill"},
        {kProcNewActionEntry, kProcNewActionOp0, kProcNewActionOp1,
         kProcNewActionLiteralAddr, kProcNewActionLiteral,
         reinterpret_cast<void *>(onMonsterProcNewAction),
         &procNewActionHook_, "Monster_procNewAction"},
    };
    // Only the independent animation leaf is eligible for experimental tests.
    // Composite AI remains interpreted until rewards and state parity are proven.
    const size_t enabledCount = 1;
    for (size_t index = 0; index < enabledCount; ++index) {
        const HookSpec &spec = specs[index];
        const uint32_t entry = imageBase_ + spec.entry;
        uint16_t op0 = 0, op1 = 0;
        if (!readBytes(entry, &op0, sizeof(op0)) ||
            !readBytes(entry + 2, &op1, sizeof(op1)) ||
            op0 != spec.op0 || op1 != spec.op1) {
            error = std::string(spec.name) +
                    ": assinatura Thumb original inesperada";
            return false;
        }
        if (spec.literalAddr != 0) {
            uint32_t literal = 0;
            if (!readBytes(imageBase_ + spec.literalAddr, &literal,
                           sizeof(literal)) ||
                literal != spec.literal) {
                error = std::string(spec.name) +
                        ": literal original inesperado";
                return false;
            }
        }
    }
    // All signatures must match before any guest code is modified.
    // Install callbacks first; only then patch the original entries.
    size_t registered = 0;
    size_t patched = 0;
    const uint16_t returnToLR = 0x4770u;
    for (size_t index = 0; index < enabledCount; ++index) {
        const HookSpec &spec = specs[index];
        const uint32_t entry = imageBase_ + spec.entry;
        const uc_err hooked = uc_hook_add(
            uc_, spec.slot, UC_HOOK_CODE, spec.callback, this, entry, entry);
        if (hooked != UC_ERR_OK) {
            *spec.slot = 0;
            error = std::string(spec.name) + ": hook: " + uc_strerror(hooked);
            break;
        }
        ++registered;
    }
    if (registered == enabledCount) {
        for (size_t index = 0; index < enabledCount; ++index) {
        const HookSpec &spec = specs[index];
            // Include a failed write in the rollback attempt.
            ++patched;
            if (!writeBytes(imageBase_ + spec.entry, &returnToLR,
                            sizeof(returnToLR))) {
                error = std::string(spec.name) + ": falha ao remendar entrada";
                break;
            }
        }
        if (patched == enabledCount && error.empty()) return true;
    }
    bool rollbackOk = true;
    for (size_t i = 0; i < patched; ++i) {
        const HookSpec &spec = specs[i];
        if (!writeBytes(imageBase_ + spec.entry, &spec.op0,
                        sizeof(spec.op0))) rollbackOk = false;
    }
    for (size_t i = 0; i < registered; ++i) {
        if (uc_hook_del(uc_, *specs[i].slot) != UC_ERR_OK) {
            rollbackOk = false;
        } else {
            *specs[i].slot = 0;
        }
    }
    if (!rollbackOk) error += "; rollback incompleto: descartar runtime";
    return false;
}

}  // namespace destinia

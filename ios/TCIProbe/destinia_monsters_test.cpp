// Teste dos monstros e IA nativos (Update 4).
// No padrao do teste da Fase 6: sem argumento roda os vetores embutidos
// (RNG); com um arquivo como argumento, le os vetores do arquivo
// (test_vectors_u4.txt, gerado por ref_model_u4.py) e compara o C++
// contra o modelo Python em retorno, snapshot do monstro, snapshot do
// Game, array de monstros, log de move e estado final do RNG.
// Uso: ./destinia_monsters_test [test_vectors_u4.txt]
// Sai 0 se tudo passar; imprime os casos divergentes e sai 1.
//
// Formato dos vetores (tokens separados por espaco; arrays "[...]"):
//   RNG seed v0..v7 estado_final
//   SETACTION seed M acao dir ret M' rng'
//   SETDIR seed M x y M' rng'
//   ISBEATABLE seed M ret
//   SETTARGET seed G MONS M selfIdx M' rng'
//   PROCSKILL seed G MONS M dx dy dir ret M' MONS' G' rng'
//   PROCNEWACTION seed G MONS M dx dy ret M' MONS' G' rng'
//   BOSS nome seed G M SK TM MC ret M' G' TM' FX rng'
//   MOVE seed G MONS AN ret MONS' ML rng'
// M = 56 ints (ordem dos campos de MonsterState, ver monFromVec).
// G = 25 ints (ordem dos campos de MonsterGame, ver gameFromVec).
// MONS = [n, M0, M1, ...]. SK = 91 bytes. TM = 13 ints.
// MC = [x,y,...] (pontos livres). AN = [nF,nC, dx,dy, ...].
// ML = [idx,modo,dirFlag,vel, ...]. FX = [idx,valor, ...] (entradas
// nao-nulas de skillFx).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "destinia_monsters.h"

// Vetores fixos embutidos do RNG (copiados do teste da Fase 6, que ja
// conferiu o LCG contra o modelo Python).
static const uint64_t kRngSeeds[4] = {UINT64_C(0), UINT64_C(1),
                                      UINT64_C(1311768467463790320),
                                      UINT64_C(18446744073709551615)};
static const uint16_t kRngExpect[4][8] = {
    {38, 719, 9, 7, 1, 2, 65, 285},
    {41, 235, 20, 57, 4, 2, 78, 358},
    {479, 676, 24, 21, 4, 1, 53, 441},
    {35, 739, 21, 44, 18, 2, 53, 213},
};
static const uint64_t kRngFinal[4] = {UINT64_C(14632792711587806920),
                                      UINT64_C(10256939451656599657),
                                      UINT64_C(834865326997988280),
                                      UINT64_C(561901897809462567)};

using namespace destinia;

static int failures = 0;
static int checks = 0;
static int cases = 0;

static void expectEq(long long got, long long want, const std::string &what,
                     int lineNo) {
    ++checks;
    if (got != want) {
        ++failures;
        std::cerr << "linha " << lineNo << ": " << what << ": C++=" << got
                  << " esperado=" << want << "\n";
    }
}

static void expectEqU64(uint64_t got, uint64_t want, const std::string &what,
                        int lineNo) {
    ++checks;
    if (got != want) {
        ++failures;
        std::cerr << "linha " << lineNo << ": " << what << ": C++=" << got
                  << " esperado=" << want << "\n";
    }
}

// Le um array "[1,2,3]" da posicao pos (avanca pos).
static std::vector<long long> parseArray(const std::string &s, size_t &pos) {
    std::vector<long long> out;
    while (pos < s.size() && s[pos] != '[') ++pos;
    if (pos >= s.size()) return out;
    ++pos;  // '['
    std::string num;
    for (; pos < s.size(); ++pos) {
        const char c = s[pos];
        if (c == ']') {
            if (!num.empty()) out.push_back(std::stoll(num));
            ++pos;
            break;
        }
        if (c == ',') {
            if (!num.empty()) out.push_back(std::stoll(num));
            num.clear();
        } else if (c != ' ') {
            num += c;
        }
    }
    return out;
}

// Proximo token separado por espaco (pula arrays "[...]" inteiros).
static std::string nextToken(const std::string &s, size_t &pos) {
    while (pos < s.size() && s[pos] == ' ') ++pos;
    if (pos >= s.size()) return "";
    if (s[pos] == '[') {
        const size_t start = pos;
        int depth = 0;
        for (; pos < s.size(); ++pos) {
            if (s[pos] == '[') ++depth;
            if (s[pos] == ']') {
                --depth;
                if (depth == 0) {
                    ++pos;
                    break;
                }
            }
        }
        return s.substr(start, pos - start);
    }
    const size_t start = pos;
    while (pos < s.size() && s[pos] != ' ') ++pos;
    return s.substr(start, pos - start);
}

// Ordem do snapshot M (56 valores): animBase, f04, f06, f08, type,
// group, level, state, timer, tileX, tileY, pixX, pixY, counter, hp,
// maxHp, f26, atk, def, f2c, critRate, eva, f32, action, vx, vy, dir,
// frame, actionCounter, f40, tgtX, tgtY, f46, dirH, f4a, f4c,
// dotVal[7], dotTimer[7], lastAtk, clock, lastAction, lastSkill,
// lastSpawn, deathFrame.
static MonsterState monFromVec(const std::vector<long long> &v) {
    MonsterState m;
    if (v.size() < 56) return m;
    m.animBase = static_cast<uint32_t>(v[0]);
    m.f04 = static_cast<uint16_t>(v[1]);
    m.f06 = static_cast<uint16_t>(v[2]);
    m.f08 = static_cast<uint16_t>(v[3]);
    m.type = static_cast<uint16_t>(v[4]);
    m.group = static_cast<uint16_t>(v[5]);
    m.level = static_cast<int16_t>(v[6]);
    m.state = static_cast<uint16_t>(v[7]);
    m.timer = static_cast<uint16_t>(v[8]);
    m.tileX = static_cast<int16_t>(v[9]);
    m.tileY = static_cast<int16_t>(v[10]);
    m.pixX = static_cast<int16_t>(v[11]);
    m.pixY = static_cast<int16_t>(v[12]);
    m.counter = static_cast<uint16_t>(v[13]);
    m.hp = static_cast<uint32_t>(v[14]);
    m.maxHp = static_cast<uint32_t>(v[15]);
    m.f26 = static_cast<uint16_t>(v[16]);
    m.atk = static_cast<uint16_t>(v[17]);
    m.def = static_cast<uint16_t>(v[18]);
    m.f2c = static_cast<int16_t>(v[19]);
    m.critRate = static_cast<int16_t>(v[20]);
    m.eva = static_cast<int16_t>(v[21]);
    m.f32 = static_cast<uint16_t>(v[22]);
    m.action = static_cast<int16_t>(v[23]);
    m.vx = static_cast<int16_t>(v[24]);
    m.vy = static_cast<int16_t>(v[25]);
    m.dir = static_cast<int16_t>(v[26]);
    m.frame = static_cast<int16_t>(v[27]);
    m.actionCounter = static_cast<uint16_t>(v[28]);
    m.f40 = static_cast<uint16_t>(v[29]);
    m.tgtX = static_cast<int16_t>(v[30]);
    m.tgtY = static_cast<int16_t>(v[31]);
    m.f46 = static_cast<uint16_t>(v[32]);
    m.dirH = static_cast<uint32_t>(v[33]);
    m.f4a = static_cast<uint16_t>(v[34]);
    m.f4c = static_cast<uint32_t>(v[35]);
    for (int i = 0; i < 7; ++i) {
        m.dotVal[i] = static_cast<uint16_t>(v[36 + i]);
        m.dotTimer[i] = static_cast<uint16_t>(v[43 + i]);
    }
    m.lastAtk = static_cast<uint32_t>(v[50]);
    m.clock = static_cast<uint32_t>(v[51]);
    m.lastAction = static_cast<uint32_t>(v[52]);
    m.lastSkill = static_cast<uint32_t>(v[53]);
    m.lastSpawn = static_cast<uint32_t>(v[54]);
    m.deathFrame = static_cast<uint32_t>(v[55]);
    return m;
}

static std::vector<long long> monToVec(const MonsterState &m) {
    std::vector<long long> v = {
        m.animBase, m.f04, m.f06, m.f08, m.type, m.group, m.level, m.state,
        m.timer, m.tileX, m.tileY, m.pixX, m.pixY, m.counter, m.hp, m.maxHp,
        m.f26, m.atk, m.def, m.f2c, m.critRate, m.eva, m.f32, m.action,
        m.vx, m.vy, m.dir, m.frame, m.actionCounter, m.f40, m.tgtX, m.tgtY,
        m.f46, m.dirH, m.f4a, m.f4c,
    };
    for (int i = 0; i < 7; ++i) v.push_back(m.dotVal[i]);
    for (int i = 0; i < 7; ++i) v.push_back(m.dotTimer[i]);
    v.push_back(m.lastAtk);
    v.push_back(m.clock);
    v.push_back(m.lastAction);
    v.push_back(m.lastSkill);
    v.push_back(m.lastSpawn);
    v.push_back(m.deathFrame);
    return v;
}

// Ordem do snapshot G (25 valores): mode, heroX, heroY, f4876, f498c,
// f4994, f4a74, f4a38, f4a3a, frame, f4886, f4894, mapWidth, count,
// gainExpValue, netSkillVal, sl0..sl3, expGranted, questChecked,
// dropCalled, dropX, dropY.
static MonsterGame gameFromVec(const std::vector<long long> &v) {
    MonsterGame g;
    if (v.size() < 25) return g;
    g.mode = static_cast<int16_t>(v[0]);
    g.heroX = static_cast<int16_t>(v[1]);
    g.heroY = static_cast<int16_t>(v[2]);
    g.f4876 = static_cast<uint16_t>(v[3]);
    g.f498c = static_cast<uint8_t>(v[4]);
    g.f4994 = static_cast<uint32_t>(v[5]);
    g.f4a74 = static_cast<uint16_t>(v[6]);
    g.f4a38 = static_cast<int16_t>(v[7]);
    g.f4a3a = static_cast<uint16_t>(v[8]);
    g.frame = static_cast<uint32_t>(v[9]);
    g.f4886 = static_cast<uint16_t>(v[10]);
    g.f4894 = static_cast<int16_t>(v[11]);
    g.mapWidth = static_cast<int16_t>(v[12]);
    g.count = static_cast<int32_t>(v[13]);
    g.gainExpValue = static_cast<uint16_t>(v[14]);
    g.netSkillVal = static_cast<uint16_t>(v[15]);
    for (int i = 0; i < 4; ++i) g.salamanderSlots[i] = static_cast<int16_t>(v[16 + i]);
    g.expGranted = static_cast<uint32_t>(v[20]);
    g.questChecked = v[21] != 0;
    g.dropCalled = v[22] != 0;
    g.dropX = static_cast<int16_t>(v[23]);
    g.dropY = static_cast<int16_t>(v[24]);
    return g;
}

static std::vector<long long> gameToVec(const MonsterGame &g) {
    std::vector<long long> v = {
        g.mode, g.heroX, g.heroY, g.f4876, g.f498c, g.f4994, g.f4a74,
        g.f4a38, g.f4a3a, g.frame, g.f4886, g.f4894, g.mapWidth, g.count,
        g.gainExpValue, g.netSkillVal,
    };
    for (int i = 0; i < 4; ++i) v.push_back(g.salamanderSlots[i]);
    v.push_back(g.expGranted);
    v.push_back(g.questChecked ? 1 : 0);
    v.push_back(g.dropCalled ? 1 : 0);
    v.push_back(g.dropX);
    v.push_back(g.dropY);
    return v;
}

static std::vector<MonsterState> monsFromVec(
    const std::vector<long long> &v) {
    std::vector<MonsterState> out;
    if (v.empty()) return out;
    const long long n = v[0];
    for (long long i = 0; i < n; ++i) {
        const size_t off = 1 + static_cast<size_t>(i) * 56;
        if (off + 56 > v.size()) break;
        out.push_back(monFromVec(std::vector<long long>(
            v.begin() + static_cast<long long>(off),
            v.begin() + static_cast<long long>(off) + 56)));
    }
    return out;
}

static std::vector<long long> monsToVec(
    const std::vector<MonsterState> &mons) {
    std::vector<long long> v;
    v.push_back(static_cast<long long>(mons.size()));
    for (const auto &m : mons) {
        const auto mv = monToVec(m);
        v.insert(v.end(), mv.begin(), mv.end());
    }
    return v;
}

static void compareVec(const std::vector<long long> &got,
                       const std::vector<long long> &want,
                       const std::string &what, int lineNo) {
    if (got.size() != want.size()) {
        ++failures;
        std::cerr << "linha " << lineNo << ": " << what << ": tamanhos "
                  << got.size() << " != " << want.size() << "\n";
        return;
    }
    for (size_t i = 0; i < got.size(); ++i) {
        expectEq(got[i], want[i], what + "[" + std::to_string(i) + "]",
                 lineNo);
    }
}

static std::vector<long long> fxToVec(const MonsterGame &g) {
    std::vector<long long> v;
    for (int i = 0; i < 256; ++i) {
        if (g.skillFx[i] != 0) {
            v.push_back(i);
            v.push_back(g.skillFx[i]);
        }
    }
    return v;
}

static void loadSkillData(MonsterGame &g,
                          const std::vector<long long> &sk,
                          const std::vector<long long> &tm,
                          const std::vector<long long> &mc) {
    for (size_t i = 0; i < 91 && i < sk.size(); ++i) {
        g.skillTable[i] = static_cast<uint8_t>(sk[i]);
    }
    for (size_t i = 0; i < 13 && i < tm.size(); ++i) {
        g.skillTimers[i] = static_cast<uint32_t>(tm[i]);
    }
    for (size_t i = 0; i + 1 < mc.size(); i += 2) {
        g.mapCheckFree.push_back({static_cast<int16_t>(mc[i]),
                                  static_cast<int16_t>(mc[i + 1])});
    }
}

static void loadAnimTables(MonsterGame &g,
                           const std::vector<long long> &an) {
    if (an.size() < 2) return;
    const long long nF = an[0];
    const long long nC = an[1];
    std::vector<std::vector<std::pair<int8_t, int8_t>>> table;
    size_t p = 2;
    for (long long f = 0; f < nF; ++f) {
        std::vector<std::pair<int8_t, int8_t>> row;
        for (long long c = 0; c < nC; ++c) {
            int8_t dx = 0;
            int8_t dy = 0;
            if (p + 1 < an.size()) {
                dx = static_cast<int8_t>(an[p]);
                dy = static_cast<int8_t>(an[p + 1]);
            }
            p += 2;
            row.push_back({dx, dy});
        }
        table.push_back(row);
    }
    g.animTables.push_back(table);
}

// Independent, small regression cases derived from documented original behavior.
static void runEmbeddedBehaviorTests() {
    MonsterGame g;
    MonsterState m;
    m.type = 1;
    m.actionCounter = 99;
    monsterSetAction(g, m, 3, 3);
    expectEq(m.frame, 8, "normal action 3 down", 0);
    expectEq(m.actionCounter, 0, "reset action counter", 0);
    monsterSetAction(g, m, 4, 2);
    expectEq(m.frame, 4, "normal action >3 not doubled", 0);
    monsterSetAction(g, m, 1, -1);
    expectEq(m.dir, 2, "preserve direction", 0);
    expectEq(m.frame, 2, "preserved direction frame", 0);
    m.type = 101;
    monsterSetAction(g, m, 3, 3);
    expectEq(m.frame, 4, "boss 101 down", 0);
    monsterSetAction(g, m, 3, 2);
    expectEq(m.frame, 2, "boss 101 up", 0);
    m.type = 200;
    monsterSetAction(g, m, 2, 1);
    expectEq(m.action, 6, "network action remap", 0);
    expectEq(m.frame, 24, "network action frame", 0);
    m.type = 5;
    for (int frame = 8; frame <= 11; ++frame) {
        m.frame = static_cast<int16_t>(frame);
        expectEq(monsterIsBeatable(m), frame != 9 && frame != 10,
                 "type 5 vulnerable frame", 0);
    }
    m.type = 9;
    m.frame = 9;
    expectEq(monsterIsBeatable(m), false, "type 9 invulnerable", 0);
    m.frame = 8;
    expectEq(monsterIsBeatable(m), true, "type 9 vulnerable", 0);
    m.type = 506;
    expectEq(monsterIsBeatable(m), false, "summon invulnerable", 0);
    m.pixX = 50; m.pixY = 50;
    monsterSetDir(m, 40, 60);
    expectEq(m.dir, 3, "direction down", 0);
    expectEq(m.dirH, 0, "direction left", 0);
    monsterSetDir(m, 60, 40);
    expectEq(m.dir, 2, "direction up", 0);
    expectEq(m.dirH, 1, "direction right", 0);
    expectEq(g.mapCheck(16, 16), false, "empty map fixture", 0);
    g.mapCheckFree.push_back({16, 16});
    expectEq(g.mapCheck(16, 16), true, "free fixture coordinate", 0);
    expectEq(g.mapCheck(17, 16), false, "unlisted coordinate", 0);
    struct CollisionFixture { int calls = 0; int freeX = 32; };
    CollisionFixture fixture;
    g.mapCheckContext = &fixture;
    g.mapCheckProvider = [](void *context, int x, int y) {
        auto &f = *static_cast<CollisionFixture *>(context);
        ++f.calls;
        return x == f.freeX && y == 16;
    };
    expectEq(g.mapCheck(32, 16), true, "provider free tile", 0);
    expectEq(g.mapCheck(16, 16), false, "provider overrides fixture", 0);
    fixture.freeX = 48;
    expectEq(g.mapCheck(32, 16), false, "provider updated map", 0);
    expectEq(g.mapCheck(48, 16), true, "provider new free tile", 0);
    expectEq(fixture.calls, 4, "provider call count", 0);
    g.mapCheckProvider = nullptr;
    g.mapCheckContext = nullptr;
    expectEq(g.mapCheck(16, 16), true, "fixture restored", 0);
}

int main(int argc, char **argv) {
    runEmbeddedBehaviorTests();
    static const uint32_t kRngN[8] = {1000, 1000, 41, 81, 21, 7, 100, 1000};
    for (size_t s = 0; s < 4; ++s) {
        MonsterRng rng;
        rng.state = kRngSeeds[s];
        for (int i = 0; i < 8; ++i) {
            expectEq(rng.next(kRngN[i]), kRngExpect[s][i],
                     "RNG embutido", 0);
        }
        expectEqU64(rng.state, kRngFinal[s], "RNG estado embutido", 0);
    }
    if (argc < 2) {
        std::cout << "embutidos: verificacoes=" << checks
                  << " falhas=" << failures << "\n";
        return failures == 0 ? 0 : 1;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << "nao abriu " << argv[1] << "\n";
        return 2;
    }
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty()) continue;
        size_t pos = 0;
        const std::string tag = nextToken(line, pos);
        if (tag == "RNG") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            MonsterRng rng;
            rng.state = seed;
            for (int i = 0; i < 8; ++i) {
                expectEq(rng.next(kRngN[i]),
                         std::stoll(nextToken(line, pos)),
                         "RNG[" + std::to_string(i) + "]", lineNo);
            }
            expectEqU64(rng.state, std::stoull(nextToken(line, pos)),
                        "RNG estado", lineNo);
            ++cases;
        } else if (tag == "SETACTION") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto snap = parseArray(line, pos);
            const long long action = std::stoll(nextToken(line, pos));
            const long long dir = std::stoll(nextToken(line, pos));
            const long long retWant = std::stoll(nextToken(line, pos));
            const auto monWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterGame g;
            MonsterState mon = monFromVec(snap);
            MonsterRng rng;
            rng.state = seed;
            const int ret = monsterSetAction(
                g, mon, static_cast<int>(action), static_cast<int>(dir));
            expectEq(ret, retWant, "SETACTION ret", lineNo);
            compareVec(monToVec(mon), monWant, "SETACTION mon", lineNo);
            expectEqU64(rng.state, rngWant, "SETACTION rng", lineNo);
            ++cases;
        } else if (tag == "SETDIR") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto snap = parseArray(line, pos);
            const long long x = std::stoll(nextToken(line, pos));
            const long long y = std::stoll(nextToken(line, pos));
            const auto monWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterState mon = monFromVec(snap);
            MonsterRng rng;
            rng.state = seed;
            monsterSetDir(mon, static_cast<int>(x), static_cast<int>(y));
            compareVec(monToVec(mon), monWant, "SETDIR mon", lineNo);
            expectEqU64(rng.state, rngWant, "SETDIR rng", lineNo);
            ++cases;
        } else if (tag == "ISBEATABLE") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            (void)seed;
            const auto snap = parseArray(line, pos);
            const long long retWant = std::stoll(nextToken(line, pos));
            const MonsterState mon = monFromVec(snap);
            expectEq(monsterIsBeatable(mon) ? 1 : 0, retWant,
                     "ISBEATABLE ret", lineNo);
            ++cases;
        } else if (tag == "SETTARGET") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto gv = parseArray(line, pos);
            const auto monsv = parseArray(line, pos);
            const auto snap = parseArray(line, pos);
            const long long selfIdx = std::stoll(nextToken(line, pos));
            const auto monWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterGame g = gameFromVec(gv);
            g.mons = monsFromVec(monsv);
            MonsterState mon = monFromVec(snap);
            MonsterRng rng;
            rng.state = seed;
            monsterSetTarget(g, mon, static_cast<int>(selfIdx));
            compareVec(monToVec(mon), monWant, "SETTARGET mon", lineNo);
            expectEqU64(rng.state, rngWant, "SETTARGET rng", lineNo);
            ++cases;
        } else if (tag == "PROCSKILL" || tag == "PROCNEWACTION") {
            const bool isNew = tag == "PROCNEWACTION";
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto gv = parseArray(line, pos);
            const auto monsv = parseArray(line, pos);
            const auto snap = parseArray(line, pos);
            const long long dx = std::stoll(nextToken(line, pos));
            const long long dy = std::stoll(nextToken(line, pos));
            long long dir = -1;
            if (!isNew) dir = std::stoll(nextToken(line, pos));
            const long long retWant = std::stoll(nextToken(line, pos));
            const auto monWant = parseArray(line, pos);
            const auto monsWant = parseArray(line, pos);
            const auto gWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterGame g = gameFromVec(gv);
            g.mons = monsFromVec(monsv);
            MonsterState mon = monFromVec(snap);
            MonsterRng rng;
            rng.state = seed;
            const int ret =
                isNew ? monsterProcNewAction(g, mon, rng,
                                             static_cast<int>(dx),
                                             static_cast<int>(dy))
                      : monsterProcSkill(g, mon, rng, static_cast<int>(dx),
                                         static_cast<int>(dy),
                                         static_cast<int>(dir));
            expectEq(ret, retWant, tag + " ret", lineNo);
            compareVec(monToVec(mon), monWant, tag + " mon", lineNo);
            compareVec(monsToVec(g.mons), monsWant, tag + " mons", lineNo);
            compareVec(gameToVec(g), gWant, tag + " game", lineNo);
            expectEqU64(rng.state, rngWant, tag + " rng", lineNo);
            ++cases;
        } else if (tag == "BOSS") {
            const std::string name = nextToken(line, pos);
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto gv = parseArray(line, pos);
            const auto snap = parseArray(line, pos);
            const auto sk = parseArray(line, pos);
            const auto tm = parseArray(line, pos);
            const auto mc = parseArray(line, pos);
            const long long retWant = std::stoll(nextToken(line, pos));
            const auto monWant = parseArray(line, pos);
            const auto gWant = parseArray(line, pos);
            const auto tmWant = parseArray(line, pos);
            const auto fxWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterGame g = gameFromVec(gv);
            loadSkillData(g, sk, tm, mc);
            MonsterState mon = monFromVec(snap);
            MonsterRng rng;
            rng.state = seed;
            const int ret = monsterBossAction(g, mon, rng);
            (void)name;
            expectEq(ret, retWant, "BOSS ret", lineNo);
            compareVec(monToVec(mon), monWant, "BOSS mon", lineNo);
            compareVec(gameToVec(g), gWant, "BOSS game", lineNo);
            std::vector<long long> tmGot;
            for (int i = 0; i < 13; ++i) {
                tmGot.push_back(static_cast<long long>(g.skillTimers[i]));
            }
            compareVec(tmGot, tmWant, "BOSS timers", lineNo);
            compareVec(fxToVec(g), fxWant, "BOSS fx", lineNo);
            expectEqU64(rng.state, rngWant, "BOSS rng", lineNo);
            ++cases;
        } else if (tag == "MOVE") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            const auto gv = parseArray(line, pos);
            const auto monsv = parseArray(line, pos);
            const auto an = parseArray(line, pos);
            const long long retWant = std::stoll(nextToken(line, pos));
            const auto monsWant = parseArray(line, pos);
            const auto mlWant = parseArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            MonsterGame g = gameFromVec(gv);
            g.mons = monsFromVec(monsv);
            loadAnimTables(g, an);
            MonsterRng rng;
            rng.state = seed;
            const int ret = moveMonsterNative(g, rng);
            expectEq(ret, retWant, "MOVE ret", lineNo);
            compareVec(monsToVec(g.mons), monsWant, "MOVE mons", lineNo);
            std::vector<long long> mlGot;
            for (const auto &c : g.moveLog) {
                mlGot.push_back(c.idx);
                mlGot.push_back(c.mode);
                mlGot.push_back(c.dirFlag);
                mlGot.push_back(c.vel);
            }
            compareVec(mlGot, mlWant, "MOVE log", lineNo);
            expectEqU64(rng.state, rngWant, "MOVE rng", lineNo);
            ++cases;
        } else {
            ++failures;
            std::cerr << "linha " << lineNo << ": vetor desconhecido: " << tag << "\n";
        }
        if (failures > 20) {
            std::cerr << "muitas falhas, parando\n";
            return 1;
        }
    }
    if (cases == 0) {
        std::cerr << "arquivo sem casos validos\n";
        return 2;
    }
    std::cout << "casos=" << cases << " verificacoes=" << checks
              << " falhas=" << failures << "\n";
    return failures == 0 ? 0 : 1;
}

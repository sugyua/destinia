// Teste do combate nativo (Fase 6).
// Le test_vectors.txt (gerado por f6-work/ref_model.py, o modelo Python
// transliterado da desmontagem) e confere que o C++ da os mesmos
// resultados que o modelo: RNG, getHitRate, getMonsterAtkRanNum e os tres
// HitProc (retorno, HP, campos do monstro, acumulado, filas de efeitos e
// estado final do RNG).
// Uso: ./destinia_combat_test [test_vectors.txt]
// Sem argumento roda os vetores embutidos (RNG/HITRATE/ATKRAN). Com o
// arquivo, roda tambem o diferencial completo (201 casos). Sai 0 se
// tudo passar; imprime os casos divergentes e sai 1.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "destinia_combat.h"

// Vetores fixos embutidos (primeiras linhas de test_vectors.txt,
// geradas por ref_model.py): o teste roda sozinho sem o arquivo;
// com o arquivo como argumento, roda tambem os 201 casos.
static const uint64_t kRngSeeds[4] = {UINT64_C(0), UINT64_C(1), UINT64_C(1311768467463790320), UINT64_C(18446744073709551615)};
static const uint16_t kRngExpect[4][8] = {
    {38, 719, 9, 7, 1, 2, 65, 285},
    {41, 235, 20, 57, 4, 2, 78, 358},
    {479, 676, 24, 21, 4, 1, 53, 441},
    {35, 739, 21, 44, 18, 2, 53, 213},
};
static const uint64_t kRngFinal[4] = {UINT64_C(14632792711587806920), UINT64_C(10256939451656599657), UINT64_C(834865326997988280), UINT64_C(561901897809462567)};
static const int32_t kHitRateCases[8][5] = {
    {100, 10, 0, 10, 100},
    {500, 20, 50, 30, 237},
    {0, 0, 0, 0, 0},
    {1000, 1, 999, 99, 0},
    {300, 50, 200, 10, 1000},
    {100, 30, 0, 10, 300},
    {100, 10, 0, 30, 0},
    {700, 5, 100, 5, 630},
};
static const uint16_t kAtkRanField[9] = {0, 100, 199, 200, 201, 202, 299, 300, 500};
static const uint16_t kAtkRanExpect[9][3] = {
    {83, 110, 108},
    {83, 110, 108},
    {83, 110, 108},
    {190, 236, 224},
    {70, 76, 64},
    {83, 110, 108},
    {83, 110, 108},
    {83, 110, 108},
    {83, 110, 108},
};

using namespace destinia;

static int failures = 0;
static int checks = 0;

static void expectEq(long long got, long long want, const std::string &what,
                     int lineNo) {
    ++checks;
    if (got != want) {
        ++failures;
        std::cerr << "linha " << lineNo << ": " << what << ": C++=" << got
                  << " modelo=" << want << "\n";
    }
}

// Le um array JSON compacto "[1,2,3]" da posicao pos (avanca pos).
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

// Proximo token separado por espaco (pula JSON arrays inteiros).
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

static CombatMonster monFromSnap(const std::vector<long long> &v) {
    // Ordem do modelo: f0a,f10,f12,f1a,f1c,f20,f28,f2a,f2c,f2e,f30,f34,
    // f52,f56,f58,f60,f62,f66,f68.
    CombatMonster m;
    m.atkField = static_cast<uint16_t>(v[0]);
    m.level = static_cast<int16_t>(v[1]);
    m.state = static_cast<uint16_t>(v[2]);
    m.field1a = static_cast<int16_t>(v[3]);
    m.field1c = static_cast<uint16_t>(v[4]);
    m.hp = static_cast<uint32_t>(v[5]);
    m.atk = static_cast<uint16_t>(v[6]);
    m.def = static_cast<uint16_t>(v[7]);
    m.field2c = static_cast<int16_t>(v[8]);
    m.critRate = static_cast<int16_t>(v[9]);
    m.eva = static_cast<int16_t>(v[10]);
    m.field34 = static_cast<int16_t>(v[11]);
    m.dmgShown = static_cast<uint16_t>(v[12]);
    m.field56 = static_cast<uint16_t>(v[13]);
    m.defDebuffPct = static_cast<uint16_t>(v[14]);
    m.timer60 = static_cast<uint16_t>(v[15]);
    m.field62 = static_cast<uint16_t>(v[16]);
    m.field66 = static_cast<uint16_t>(v[17]);
    m.debuffTimer = static_cast<int16_t>(v[18]);
    return m;
}

static std::vector<long long> monSnap(const CombatMonster &m) {
    return {m.atkField, m.level, m.state, m.field1a, m.field1c,
            static_cast<long long>(m.hp), m.atk, m.def, m.field2c,
            m.critRate, m.eva, m.field34, m.dmgShown, m.field56,
            m.defDebuffPct, m.timer60, m.field62, m.field66,
            m.debuffTimer};
}

static CombatGame gameFromSnap(const std::vector<long long> &v,
                               const std::vector<long long> &equip,
                               const std::vector<long long> &skilltbl,
                               const std::vector<long long> &skillData,
                               const std::vector<long long> &attrUp) {
    CombatGame g;
    g.mode4854 = static_cast<int16_t>(v[0]);
    g.heroAtk48c8 = static_cast<int16_t>(v[1]);
    g.field48ca = static_cast<int16_t>(v[2]);
    g.field48cc = static_cast<int16_t>(v[3]);
    g.critBase48d0 = static_cast<int16_t>(v[4]);
    g.field48d2 = static_cast<int16_t>(v[5]);
    g.total48f4 = static_cast<int16_t>(v[6]);
    g.totalCap48f8 = static_cast<uint16_t>(v[7]);
    g.field48fa = static_cast<int16_t>(v[8]);
    g.field4890 = static_cast<int16_t>(v[9]);
    g.field4892 = static_cast<uint16_t>(v[10]);
    g.skillIdx4894 = static_cast<int16_t>(v[11]);
    g.field4896 = static_cast<int16_t>(v[12]);
    g.field4974 = static_cast<uint16_t>(v[13]);
    g.field4982 = static_cast<uint16_t>(v[14]);
    g.field498c = static_cast<uint8_t>(v[15]);
    g.doubleFlag4990 = static_cast<uint32_t>(v[16]);
    g.field4a38 = static_cast<int16_t>(v[17]);
    g.field4a7c = static_cast<uint16_t>(v[18]);
    g.field4a82 = static_cast<uint16_t>(v[19]);
    g.field4a88 = static_cast<uint16_t>(v[20]);
    g.job75a0 = static_cast<uint16_t>(v[21]);
    g.level75a2 = static_cast<uint16_t>(v[22]);
    g.netMult244 = static_cast<uint16_t>(v[23]);
    g.netMult246 = static_cast<uint16_t>(v[24]);
    g.field4960 = static_cast<uint16_t>(v[25]);
    g.field4962 = static_cast<uint16_t>(v[26]);
    g.field4952 = static_cast<uint16_t>(v[27]);
    g.field48ce = static_cast<int16_t>(v[28]);
    g.atkKind4886 = static_cast<uint16_t>(v[29]);
    for (size_t i = 0; i < 28 && i < equip.size(); ++i)
        g.equip489e[i] = static_cast<uint8_t>(equip[i]);
    for (size_t i = 0; i < 91 && i < skilltbl.size(); ++i)
        g.monsterSkillTable[i] = static_cast<uint8_t>(skilltbl[i]);
    for (size_t i = 0; i < 91 && i < skillData.size(); ++i)
        g.skillData[i] = static_cast<uint8_t>(skillData[i]);
    for (size_t i = 0; i < 252 && i < attrUp.size(); ++i)
        g.attrUp[i] = static_cast<uint8_t>(attrUp[i]);
    return g;
}

static std::vector<long long> gameSnap(const CombatGame &g) {
    return {g.mode4854, g.heroAtk48c8, g.field48ca, g.field48cc,
            g.critBase48d0, g.field48d2, g.total48f4, g.totalCap48f8,
            g.field48fa, g.field4890, g.field4892, g.skillIdx4894,
            g.field4896, g.field4974, g.field4982, g.field498c,
            static_cast<long long>(g.doubleFlag4990), g.field4a38,
            g.field4a7c, g.field4a82, g.field4a88, g.job75a0, g.level75a2,
            g.netMult244, g.netMult246, g.field4960, g.field4962,
            g.field4952, g.field48ce, g.atkKind4886};
}

static std::vector<long long> effSnap(const CombatGame &g) {
    std::vector<long long> out;
    for (const auto &s : g.effNum) {
        out.push_back(s.field04);
        out.push_back(s.field08);
        out.push_back(s.field0a);
        out.push_back(s.field0c);
        out.push_back(s.field10);
        out.push_back(s.field14);
        out.push_back(s.field16);
    }
    for (const auto &s : g.effData) {
        out.push_back(s.field04);
        out.push_back(s.field08);
        out.push_back(s.field0a);
        out.push_back(s.field0c);
        out.push_back(s.field0e);
    }
    return out;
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

int main(int argc, char **argv) {
    // Vetores embutidos (RNG, getHitRate, getMonsterAtkRanNum): rodam
    // sempre, sem arquivo. Com um arquivo test_vectors.txt como
    // argumento, roda tambem o diferencial completo (201 casos).
    static const uint32_t kRngN[8] = {1000, 1000, 41, 81, 21, 7, 100, 1000};
    for (size_t s = 0; s < 4; ++s) {
        CombatRng rng;
        rng.state = kRngSeeds[s];
        for (int i = 0; i < 8; ++i) {
            expectEq(rng.next(kRngN[i]), kRngExpect[s][i],
                     "RNG embutido", 0);
        }
        expectEq(static_cast<long long>(rng.state),
                 static_cast<long long>(kRngFinal[s]),
                 "RNG estado embutido", 0);
    }
    for (size_t i = 0; i < 8; ++i) {
        const auto &c = kHitRateCases[i];
        expectEq(combatHitRate(c[0], c[1], c[2], c[3]), c[4],
                 "HITRATE embutido", 0);
    }
    for (size_t i = 0; i < 9; ++i) {
        CombatRng rng;
        rng.state = 0xABCDEF;
        for (int j = 0; j < 3; ++j) {
            expectEq(combatMonsterAtkRanNum(kAtkRanField[i], rng),
                     kAtkRanExpect[i][j], "ATKRAN embutido", 0);
        }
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
    int cases = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty()) continue;
        size_t pos = 0;
        const std::string tag = nextToken(line, pos);
        if (tag == "RNG") {
            const uint64_t seed =
                std::stoull(nextToken(line, pos));
            CombatRng rng;
            rng.state = seed;
            for (int i = 0; i < 8; ++i) {
                static const uint32_t ns[8] = {1000, 1000, 41, 81,
                                               21, 7, 100, 1000};
                expectEq(rng.next(ns[i]),
                         std::stoll(nextToken(line, pos)),
                         "RNG[" + std::to_string(i) + "]", lineNo);
            }
            expectEq(static_cast<long long>(rng.state),
                     static_cast<long long>(std::stoull(nextToken(line, pos))),
                     "RNG estado", lineNo);
            ++cases;
        } else if (tag == "HITRATE") {
            const long long a = std::stoll(nextToken(line, pos));
            const long long b = std::stoll(nextToken(line, pos));
            const long long c = std::stoll(nextToken(line, pos));
            const long long d = std::stoll(nextToken(line, pos));
            expectEq(combatHitRate(static_cast<int32_t>(a),
                                   static_cast<int32_t>(b),
                                   static_cast<int32_t>(c),
                                   static_cast<int32_t>(d)),
                     std::stoll(nextToken(line, pos)), "HITRATE", lineNo);
            ++cases;
        } else if (tag == "ATKRAN") {
            const long long monA = std::stoll(nextToken(line, pos));
            CombatRng rng;
            rng.state = 0xABCDEF;
            for (int i = 0; i < 3; ++i) {
                expectEq(combatMonsterAtkRanNum(
                             static_cast<uint16_t>(monA), rng),
                         std::stoll(nextToken(line, pos)),
                         "ATKRAN[" + std::to_string(i) + "]", lineNo);
            }
            ++cases;
        } else if (tag == "HERO" || tag == "MON" || tag == "MONMON") {
            uint64_t seed = 0;
            uint32_t midx = 0;
            uint32_t applyFlag = 0;
            std::vector<long long> gSnap, mSnap, skillData, attrUp, equip,
                skilltbl;
            std::vector<long long> tgtSnap;
            if (tag == "HERO") {
                seed = std::stoull(nextToken(line, pos));
                midx = static_cast<uint32_t>(std::stoul(nextToken(line, pos)));
                applyFlag = static_cast<uint32_t>(
                    std::stoul(nextToken(line, pos)));
                size_t p = pos;
                gSnap = parseArray(line, p);
                mSnap = parseArray(line, p);
                skillData = parseArray(line, p);
                attrUp = parseArray(line, p);
                equip = parseArray(line, p);
                skilltbl = parseArray(line, p);
                const long long retWant = std::stoll(nextToken(line, p));
                const std::vector<long long> monWant = parseArray(line, p);
                const std::vector<long long> gameWant = parseArray(line, p);
                const std::vector<long long> effWant = parseArray(line, p);
                const uint64_t rngWant = std::stoull(nextToken(line, p));
                CombatGame g = gameFromSnap(gSnap, equip, skilltbl, skillData,
                                            attrUp);
                CombatMonster mon = monFromSnap(mSnap);
                CombatRng rng;
                rng.state = seed;
                const int ret = heroHitProc(g, mon, midx, applyFlag, rng);
                expectEq(ret, retWant, "HERO ret", lineNo);
                compareVec(monSnap(mon), monWant, "HERO mon", lineNo);
                compareVec(gameSnap(g), gameWant, "HERO game", lineNo);
                compareVec(effSnap(g), effWant, "HERO eff", lineNo);
                expectEq(static_cast<long long>(rng.state),
                         static_cast<long long>(rngWant), "HERO rng",
                         lineNo);
            } else if (tag == "MON") {
                seed = std::stoull(nextToken(line, pos));
                applyFlag = static_cast<uint32_t>(
                    std::stoul(nextToken(line, pos)));
                size_t p = pos;
                gSnap = parseArray(line, p);
                mSnap = parseArray(line, p);
                equip = parseArray(line, p);
                skilltbl = parseArray(line, p);
                const long long retWant = std::stoll(nextToken(line, p));
                const std::vector<long long> monWant = parseArray(line, p);
                const std::vector<long long> gameWant = parseArray(line, p);
                const std::vector<long long> effWant = parseArray(line, p);
                const uint64_t rngWant = std::stoull(nextToken(line, p));
                CombatGame g = gameFromSnap(gSnap, equip, skilltbl, {}, {});
                CombatMonster mon = monFromSnap(mSnap);
                CombatRng rng;
                rng.state = seed;
                const int ret = monsterHitProc(g, mon, applyFlag, rng);
                expectEq(ret, retWant, "MON ret", lineNo);
                compareVec(monSnap(mon), monWant, "MON mon", lineNo);
                compareVec(gameSnap(g), gameWant, "MON game", lineNo);
                compareVec(effSnap(g), effWant, "MON eff", lineNo);
                expectEq(static_cast<long long>(rng.state),
                         static_cast<long long>(rngWant), "MON rng",
                         lineNo);
            } else {  // MONMON
                seed = std::stoull(nextToken(line, pos));
                size_t p = pos;
                gSnap = parseArray(line, p);
                mSnap = parseArray(line, p);
                tgtSnap = parseArray(line, p);
                equip = parseArray(line, p);
                skilltbl = parseArray(line, p);
                const long long retWant = std::stoll(nextToken(line, p));
                const std::vector<long long> atkWant = parseArray(line, p);
                const std::vector<long long> tgtWant = parseArray(line, p);
                const std::vector<long long> gameWant = parseArray(line, p);
                const std::vector<long long> effWant = parseArray(line, p);
                const uint64_t rngWant = std::stoull(nextToken(line, p));
                CombatGame g = gameFromSnap(gSnap, equip, skilltbl, {}, {});
                CombatMonster atk = monFromSnap(mSnap);
                CombatMonster tgt = monFromSnap(tgtSnap);
                CombatRng rng;
                rng.state = seed;
                const int ret =
                    monsterHitMonProc(g, atk, tgt, 3, rng);
                expectEq(ret, retWant, "MONMON ret", lineNo);
                compareVec(monSnap(atk), atkWant, "MONMON atk", lineNo);
                compareVec(monSnap(tgt), tgtWant, "MONMON tgt", lineNo);
                compareVec(gameSnap(g), gameWant, "MONMON game", lineNo);
                compareVec(effSnap(g), effWant, "MONMON eff", lineNo);
                expectEq(static_cast<long long>(rng.state),
                         static_cast<long long>(rngWant), "MONMON rng",
                         lineNo);
            }
            ++cases;
        }
        if (failures > 20) {
            std::cerr << "muitas falhas, parando\n";
            return 1;
        }
    }
    std::cout << "casos=" << cases << " verificacoes=" << checks
              << " falhas=" << failures << "\n";
    return failures == 0 ? 0 : 1;
}

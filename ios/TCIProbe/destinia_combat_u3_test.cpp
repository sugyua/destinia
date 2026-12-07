// Teste do Update 3 do Destinia iOS (resto do combate nativo).
// Le test_vectors_u3.txt (gerado por u3-work/ref_model_u3.py, o modelo
// Python transliterado da desmontagem) e confere que o C++ da os mesmos
// resultados que o modelo: retorno, HP do heroi e dos monstros, campos
// do monstro, drop (item/quantidade/nome), XP, filas de efeitos, estado
// final do RNG, sequencia de chamadas de fronteira (log do convidado) e
// mensagens. Tem que passar com 0 falhas.
// Uso: ./destinia_combat_u3_test [test_vectors_u3.txt]
// Sem argumento roda so os vetores embutidos (funcoes puras).
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "destinia_combat_u3.h"

using namespace destinia;

// Vetores embutidos (funcoes puras): rodam sempre, sem arquivo.
static const int32_t kLvUpCases[][2] = {
    {0, 24}, {1, 29}, {5, 101}, {10, 504}, {20, 3864},
    {50, 91224}, {98, 1123620}, {99, 1168581}, {100, 1214424},
};
static const int32_t kSkillNumCases[][2] = {
    {0, 1}, {4, 1}, {5, 2}, {9, 2}, {10, 4}, {14, 4}, {15, 6}, {19, 6},
    {20, 8}, {24, 8}, {25, 10}, {29, 10}, {30, 11}, {39, 11}, {40, 13},
    {99, 13},
};

static int failures = 0;
static int checks = 0;
static int cases = 0;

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

// Le um array JSON de strings '["a","b"]' da posicao pos (avanca pos).
static std::vector<std::string> parseStringArray(const std::string &s,
                                                 size_t &pos) {
    std::vector<std::string> out;
    while (pos < s.size() && s[pos] != '[') ++pos;
    if (pos >= s.size()) return out;
    ++pos;  // '['
    std::string cur;
    bool inStr = false;
    for (; pos < s.size(); ++pos) {
        const char c = s[pos];
        if (inStr) {
            if (c == '\\' && pos + 1 < s.size()) {
                cur += s[++pos];
            } else if (c == '"') {
                inStr = false;
                out.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        } else if (c == '"') {
            inStr = true;
        } else if (c == ']') {
            ++pos;
            break;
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
        bool inStr = false;
        for (; pos < s.size(); ++pos) {
            const char c = s[pos];
            if (inStr) {
                if (c == '\\') ++pos;
                else if (c == '"') inStr = false;
            } else if (c == '"') {
                inStr = true;
            } else if (c == '[') {
                ++depth;
            } else if (c == ']') {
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

static std::vector<long long> nextArray(const std::string &s, size_t &pos) {
    const std::string tok = nextToken(s, pos);
    size_t p = 0;
    return parseArray(tok, p);
}

static std::vector<std::string> nextStringArray(const std::string &s,
                                                size_t &pos) {
    const std::string tok = nextToken(s, pos);
    size_t p = 0;
    return parseStringArray(tok, p);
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

static void compareStrVec(const std::vector<std::string> &got,
                          const std::vector<std::string> &want,
                          const std::string &what, int lineNo) {
    if (got.size() != want.size()) {
        ++failures;
        std::cerr << "linha " << lineNo << ": " << what << ": tamanhos "
                  << got.size() << " != " << want.size() << "\n";
        return;
    }
    for (size_t i = 0; i < got.size(); ++i) {
        ++checks;
        if (got[i] != want[i]) {
            ++failures;
            std::cerr << "linha " << lineNo << ": " << what << "["
                      << i << "]: C++=\"" << got[i] << "\" modelo=\""
                      << want[i] << "\"\n";
        }
    }
}

// ------------------------------------------------------- convidado de teste
// Duplos deterministicos das funcoes de fronteira do Update 4, identicos
// aos da classe Guest em ref_model_u3.py. O log (vector<string> com o
// nome da funcao) e registrado pelas funcoes U3 antes de chamar o
// convidado, igual ao C++; os lambdas aqui so calculam o retorno.
struct TestGuest {
    CombatGameU3 *g = nullptr;
    U3GuestCalls calls;

    void bind(CombatGameU3 &game) {
        g = &game;
        calls.monsterSetAction = [this](CombatMonsterU3 &mon, int32_t action,
                                        int32_t param) {
            mon.base.field34 = static_cast<int16_t>(action);
            mon.field48 = static_cast<uint32_t>(param);
        };
        calls.monsterSetTarget = [this](CombatMonsterU3 &mon) {
            mon.targetX42 = g->base.field4890;
            mon.targetY44 = static_cast<int16_t>(g->base.field4892);
        };
        calls.monsterProcNewAction = [this](CombatMonsterU3 &mon, int32_t dx,
                                            int32_t dy) {
            (void)dx;
            (void)dy;
            mon.base.field34 = 0;
            mon.field48 = 0;
        };
        calls.monsterProcSkill = [this](CombatMonsterU3 &mon) { (void)mon; };
        calls.calcHeroStat = []() {};
        calls.setHeroAction = [](int32_t action, int32_t dir) {
            (void)action;
            (void)dir;
        };
        calls.soundSetPlay = [](int32_t a0, int32_t a1, int32_t a2) {
            (void)a0;
            (void)a1;
            (void)a2;
        };
        calls.monsterSpecialAction = [this](CombatMonsterU3 &mon,
                                            int32_t monIdx, int32_t action) {
            (void)mon;
            (void)monIdx;
            (void)action;
            return g->specialHandled != 0;
        };
        calls.getEquipName = [](int32_t equipIdx) {
            return std::string("EQP") + std::to_string(equipIdx);
        };
        calls.getNItemName = [](int32_t idx) {
            return std::string("NIT") + std::to_string(idx);
        };
        calls.getMakeName = [](int32_t equipIdx) {
            return std::string("MKE") + std::to_string(equipIdx);
        };
        calls.getQuestItemName = [](int32_t itemId) {
            return std::string("QIT") + std::to_string(itemId);
        };
        calls.formatEquipDropName = [](int32_t equipIdx,
                                       const std::string &equipName) {
            (void)equipIdx;
            return equipName + "+";
        };
        calls.formatMoneyName = [](int32_t amount) {
            return std::to_string(amount) + " Gold";
        };
        calls.formatQuestProgress = [this](int32_t questIdx) {
            const CombatQuestDef &q = g->quests[static_cast<size_t>(questIdx)];
            const uint32_t prog = g->questProgress[static_cast<size_t>(questIdx)];
            return std::string("Quest") + std::to_string(questIdx) + " " +
                   std::to_string(prog) + "/" + std::to_string(q.target);
        };
        calls.formatQuestComplete = [](int32_t questIdx) {
            return std::string("Quest") + std::to_string(questIdx) + "!";
        };
        calls.formatSkillNewMsg = []() { return std::string("Nova skill!"); };
        calls.formatGetNickMsg = [](int32_t nickIdx) {
            return std::string("Titulo ") + std::to_string(nickIdx);
        };
        calls.rectVal = [this](int32_t ownerIdx, int16_t field04) {
            (void)ownerIdx;
            return g->rectTable[static_cast<size_t>(field04) % 8];
        };
        calls.typeTableVal = [this](int32_t monIdx, int16_t field3c) {
            (void)monIdx;
            return g->typeTable[static_cast<size_t>(field3c) % 16];
        };
        calls.actionTableEntry = [this](int32_t monIdx, int16_t field3c,
                                        int16_t tableIdx) {
            (void)monIdx;
            const size_t base =
                (static_cast<size_t>(field3c) % 4 * 4 +
                 static_cast<size_t>(tableIdx) % 4) *
                7;
            std::array<uint8_t, 7> e{};
            for (size_t i = 0; i < 7; ++i) e[i] = g->actionTable[base + i];
            return e;
        };
    }
};

// ------------------------------------------------------- estado (snapshots)
// Ordem do modelo (ref_model_u3.py:snap_game): 612 ints.
//   0 mode, 1 atkKind, 2 heroX, 3 heroY, 4 skillIdx, 5 skillSub, 6 heroDir,
//   7 atk, 8 defPen, 9 critBase, 10 critRate, 11 lifesteal,
//   12 hp, 13 hpMax, 14 level,
//   15 shield, 16 jobSkill, 17 noHit, 18 doubleDmg, 19 monSkillIdx,
//   20 f4a70 (ignorado), 21 f4a7c, 22 f4a82, 23 f4a88,
//   24 job, 25 jobLevel, 26 net244, 27 net246,
//   28 f4960, 29 f4962, 30 f4952, 31 heroEva,
//   32 lockedTarget, 33 lockTimer,
//   34 heroTileX, 35 heroTileY, 36 flash, 37 grpW, 38 grpH,
//   39 frame, 40 heroExists,
//   41 questCount, 42 petCount, 43 petIdx, 44 killCount,
//   45 heroExp, 46 heroMp, 47 heroMpMax, 48 attr, 49 skillCount,
//   50..54 stats, 55 rectBound0, 56 rectBound1, 57 rectPre,
//   58 rectSpill0, 59 rectSpill1,
//   60..99 nickTable, 100..106 killTitleFlags,
//   107..111 gradeWeights, 112..119 typeWeights, 120..147 equip489e,
//   148..187 atkRects (4x10), 188..347 drops (20x8),
//   348..379 quests (8x4), 380..387 questProgress,
//   388..399 pets (4x3), 400..415 monInfo, 416..479 itemInfo (32x2),
//   480 infoMsgIdx, 481..483 frames do anel, 484..553 effNum (10x7),
//   554..603 effData (10x5), 604 specialHandled, 605..611 skillLearned
static CombatGameU3 gameFromSnap(const std::vector<long long> &v,
                                 const std::vector<long long> &tables,
                                 const std::vector<long long> &skillData,
                                 const std::vector<long long> &attrUp,
                                 const std::vector<long long> &skilltbl,
                                 const std::vector<long long> &map) {
    CombatGameU3 g;
    if (v.size() < 612) return g;
    g.quests.resize(8);
    g.questProgress.resize(8);
    g.pets.resize(4);
    g.monInfo.resize(16);
    g.itemInfo.resize(32);
    g.base.mode4854 = static_cast<int16_t>(v[0]);
    g.base.atkKind4886 = static_cast<uint16_t>(v[1]);
    g.base.field4890 = static_cast<int16_t>(v[2]);
    g.base.field4892 = static_cast<uint16_t>(v[3]);
    g.base.skillIdx4894 = static_cast<int16_t>(v[4]);
    g.base.field4896 = static_cast<int16_t>(v[5]);
    g.heroDir4898 = static_cast<uint16_t>(v[6]);
    g.base.heroAtk48c8 = static_cast<int16_t>(v[7]);
    g.base.field48ca = static_cast<int16_t>(v[8]);
    g.base.field48cc = static_cast<int16_t>(v[9]);
    g.base.critBase48d0 = static_cast<int16_t>(v[10]);
    g.base.field48d2 = static_cast<int16_t>(v[11]);
    g.base.total48f4 = static_cast<int16_t>(v[12]);
    g.base.totalCap48f8 = static_cast<uint16_t>(v[13]);
    g.base.field48fa = static_cast<int16_t>(v[14]);
    g.base.field4974 = static_cast<uint16_t>(v[15]);
    g.base.field4982 = static_cast<uint16_t>(v[16]);
    g.base.field498c = static_cast<uint8_t>(v[17]);
    g.base.doubleFlag4990 = static_cast<uint32_t>(v[18]);
    g.base.field4a38 = static_cast<int16_t>(v[19]);
    g.base.field4a7c = static_cast<uint16_t>(v[21]);
    g.base.field4a82 = static_cast<uint16_t>(v[22]);
    g.base.field4a88 = static_cast<uint16_t>(v[23]);
    g.base.job75a0 = static_cast<uint16_t>(v[24]);
    g.base.level75a2 = static_cast<uint16_t>(v[25]);
    g.base.netMult244 = static_cast<uint16_t>(v[26]);
    g.base.netMult246 = static_cast<uint16_t>(v[27]);
    g.base.field4960 = static_cast<uint16_t>(v[28]);
    g.base.field4962 = static_cast<uint16_t>(v[29]);
    g.base.field4952 = static_cast<uint16_t>(v[30]);
    g.base.field48ce = static_cast<int16_t>(v[31]);
    g.lockedTarget4998 = static_cast<int32_t>(v[32]);
    g.lockTimer499c = static_cast<uint16_t>(v[33]);
    g.heroTileX4878 = static_cast<uint16_t>(v[34]);
    g.heroTileY487a = static_cast<uint16_t>(v[35]);
    g.flash4862 = static_cast<uint16_t>(v[36]);
    g.grpW5c = static_cast<uint16_t>(v[37]);
    g.grpH5e = static_cast<uint16_t>(v[38]);
    g.frame7cd4 = static_cast<uint32_t>(v[39]);
    g.heroExists7d30 = static_cast<uint16_t>(v[40]);
    g.questCount7494 = static_cast<uint16_t>(v[41]);
    g.petCount7572 = static_cast<uint16_t>(v[42]);
    g.petIdx7574 = static_cast<int16_t>(v[43]);
    g.killCount7824 = static_cast<uint32_t>(v[44]);
    g.heroExp48fc = static_cast<uint32_t>(v[45]);
    g.mp48f2 = static_cast<uint16_t>(v[46]);
    g.mpMax48f6 = static_cast<uint16_t>(v[47]);
    g.attr48ee = static_cast<int16_t>(v[48]);
    g.skillCount4900 = static_cast<uint16_t>(v[49]);
    for (size_t i = 0; i < 5; ++i)
        g.stats48ba[i] = static_cast<int16_t>(v[50 + i]);
    g.rectBound0 = static_cast<uint16_t>(v[55]);
    g.rectBound1 = static_cast<uint16_t>(v[56]);
    g.rectPre = static_cast<uint16_t>(v[57]);
    g.rectSpill[0] = static_cast<uint16_t>(v[58]);
    g.rectSpill[1] = static_cast<uint16_t>(v[59]);
    for (size_t i = 0; i < 40; ++i)
        g.nickTable[i] = static_cast<uint32_t>(v[60 + i]);
    for (size_t i = 0; i < 7; ++i)
        g.killTitleFlags[i] = static_cast<uint32_t>(v[100 + i]);
    for (size_t i = 0; i < 5; ++i)
        g.gradeWeights[i] = static_cast<uint32_t>(v[107 + i]);
    for (size_t i = 0; i < 8; ++i)
        g.typeWeights[i] = static_cast<uint32_t>(v[112 + i]);
    for (size_t i = 0; i < 28; ++i)
        g.base.equip489e[i] = static_cast<uint8_t>(v[120 + i]);
    for (size_t r = 0; r < 4; ++r) {
        CombatAtkRect &ar = g.atkRects[r];
        const size_t b = 148 + r * 10;
        ar.timer00 = static_cast<uint16_t>(v[b + 0]);
        ar.type02 = static_cast<uint16_t>(v[b + 1]);
        ar.field04 = static_cast<int16_t>(v[b + 2]);
        ar.counter06 = static_cast<uint16_t>(v[b + 3]);
        ar.field08 = static_cast<uint16_t>(v[b + 4]);
        ar.field0a = static_cast<uint16_t>(v[b + 5]);
        ar.field0c = static_cast<uint16_t>(v[b + 6]);
        ar.field0e = static_cast<uint16_t>(v[b + 7]);
        ar.field10 = static_cast<uint16_t>(v[b + 8]);
        ar.ownerIdx = static_cast<int32_t>(v[b + 9]);
    }
    for (size_t d = 0; d < 20; ++d) {
        CombatDropSlot &ds = g.drops[d];
        const size_t b = 188 + d * 8;
        ds.x = static_cast<uint16_t>(v[b + 0]);
        ds.y = static_cast<uint16_t>(v[b + 1]);
        ds.frame = static_cast<uint32_t>(v[b + 2]);
        ds.field06 = static_cast<uint16_t>(v[b + 3]);
        ds.active = static_cast<uint8_t>(v[b + 4]);
        ds.itemId = static_cast<uint16_t>(v[b + 5]);
        ds.flag = static_cast<uint16_t>(v[b + 6]);
        ds.type = static_cast<uint16_t>(v[b + 7]);
    }
    for (size_t q = 0; q < 8; ++q) {
        CombatQuestDef &qd = g.quests[q];
        const size_t b = 348 + q * 4;
        qd.type = static_cast<uint16_t>(v[b + 0]);
        qd.matchId = static_cast<uint16_t>(v[b + 1]);
        qd.target = static_cast<uint16_t>(v[b + 2]);
        qd.monKind = static_cast<uint16_t>(v[b + 3]);
    }
    for (size_t i = 0; i < 8; ++i)
        g.questProgress[i] = static_cast<uint32_t>(v[380 + i]);
    for (size_t p = 0; p < 4; ++p) {
        CombatPet &pt = g.pets[p];
        const size_t b = 388 + p * 3;
        pt.type = static_cast<uint16_t>(v[b + 0]);
        pt.level = static_cast<int16_t>(v[b + 1]);
        pt.exp = static_cast<uint32_t>(v[b + 2]);
    }
    for (size_t i = 0; i < 16; ++i)
        g.monInfo[i].questMatchId = static_cast<int16_t>(v[400 + i]);
    for (size_t i = 0; i < 32; ++i) {
        g.itemInfo[i].key0 = static_cast<uint16_t>(v[416 + i * 2]);
        g.itemInfo[i].key2 = static_cast<uint16_t>(v[417 + i * 2]);
    }
    // v[480] = infoMsgIdx4850; v[481..483] = frames dos 3 slots do anel
    g.infoMsgIdx4850 = static_cast<uint16_t>(v[480]);
    for (size_t i = 0; i < 3; ++i)
        g.infoMsgs[i].frame = static_cast<uint32_t>(v[481 + i]);
    for (size_t i = 0; i < 10; ++i) {
        CombatEffNum &en = g.base.effNum[i];
        const size_t b = 484 + i * 7;
        en.field04 = static_cast<uint32_t>(v[b + 0]);
        en.field08 = static_cast<uint16_t>(v[b + 1]);
        en.field0a = static_cast<uint16_t>(v[b + 2]);
        en.field0c = static_cast<uint32_t>(v[b + 3]);
        en.field10 = static_cast<uint32_t>(v[b + 4]);
        en.field14 = static_cast<uint32_t>(v[b + 5]);
        en.field16 = static_cast<uint16_t>(v[b + 6]);
    }
    for (size_t i = 0; i < 10; ++i) {
        CombatEffData &ed = g.base.effData[i];
        const size_t b = 554 + i * 5;
        ed.field04 = static_cast<uint32_t>(v[b + 0]);
        ed.field08 = static_cast<uint16_t>(v[b + 1]);
        ed.field0a = static_cast<uint16_t>(v[b + 2]);
        ed.field0c = static_cast<uint16_t>(v[b + 3]);
        ed.field0e = static_cast<uint16_t>(v[b + 4]);
    }
    for (size_t i = 0; i < 8 && i < tables.size(); ++i)
        g.rectTable[i] = static_cast<uint16_t>(tables[i]);
    for (size_t i = 0; i < 16 && i + 8 < tables.size(); ++i)
        g.typeTable[i] = static_cast<uint16_t>(tables[8 + i]);
    for (size_t i = 0; i < 112 && i + 24 < tables.size(); ++i)
        g.actionTable[i] = static_cast<uint8_t>(tables[24 + i]);
    for (size_t i = 0; i < 91 && i < skillData.size(); ++i)
        g.base.skillData[i] = static_cast<uint8_t>(skillData[i]);
    for (size_t i = 0; i < 252 && i < attrUp.size(); ++i)
        g.base.attrUp[i] = static_cast<uint8_t>(attrUp[i]);
    for (size_t i = 0; i < 91 && i < skilltbl.size(); ++i)
        g.base.monsterSkillTable[i] = static_cast<uint8_t>(skilltbl[i]);
    if (map.size() >= 2) {
        g.mapW = static_cast<int32_t>(map[0]);
        g.mapH = static_cast<int32_t>(map[1]);
        g.mapTiles.assign(map.size() - 2, 0);
        for (size_t i = 2; i < map.size(); ++i)
            g.mapTiles[i - 2] = static_cast<uint8_t>(map[i]);
    }
    g.specialHandled = static_cast<int32_t>(v[604]);
    for (size_t i = 0; i < 7; ++i)
        g.skillLearned[i] = static_cast<uint32_t>(v[605 + i]);
    return g;
}

static std::vector<long long> gameSnap(const CombatGameU3 &g) {
    std::vector<long long> out;
    out.push_back(g.base.mode4854);
    out.push_back(g.base.atkKind4886);
    out.push_back(g.base.field4890);
    out.push_back(g.base.field4892);
    out.push_back(g.base.skillIdx4894);
    out.push_back(g.base.field4896);
    out.push_back(g.heroDir4898);
    out.push_back(g.base.heroAtk48c8);
    out.push_back(g.base.field48ca);
    out.push_back(g.base.field48cc);
    out.push_back(g.base.critBase48d0);
    out.push_back(g.base.field48d2);
    out.push_back(g.base.total48f4);
    out.push_back(g.base.totalCap48f8);
    out.push_back(g.base.field48fa);
    out.push_back(g.base.field4974);
    out.push_back(g.base.field4982);
    out.push_back(g.base.field498c);
    out.push_back(static_cast<long long>(g.base.doubleFlag4990));
    out.push_back(g.base.field4a38);
    out.push_back(0);  // f4a70 (nao modelado)
    out.push_back(g.base.field4a7c);
    out.push_back(g.base.field4a82);
    out.push_back(g.base.field4a88);
    out.push_back(g.base.job75a0);
    out.push_back(g.base.level75a2);
    out.push_back(g.base.netMult244);
    out.push_back(g.base.netMult246);
    out.push_back(g.base.field4960);
    out.push_back(g.base.field4962);
    out.push_back(g.base.field4952);
    out.push_back(g.base.field48ce);
    out.push_back(g.lockedTarget4998);
    out.push_back(g.lockTimer499c);
    out.push_back(g.heroTileX4878);
    out.push_back(g.heroTileY487a);
    out.push_back(g.flash4862);
    out.push_back(g.grpW5c);
    out.push_back(g.grpH5e);
    out.push_back(static_cast<long long>(g.frame7cd4));
    out.push_back(g.heroExists7d30);
    out.push_back(g.questCount7494);
    out.push_back(g.petCount7572);
    out.push_back(g.petIdx7574);
    out.push_back(static_cast<long long>(g.killCount7824));
    out.push_back(static_cast<long long>(g.heroExp48fc));
    out.push_back(g.mp48f2);
    out.push_back(g.mpMax48f6);
    out.push_back(g.attr48ee);
    out.push_back(g.skillCount4900);
    for (size_t i = 0; i < 5; ++i) out.push_back(g.stats48ba[i]);
    out.push_back(g.rectBound0);
    out.push_back(g.rectBound1);
    out.push_back(g.rectPre);
    out.push_back(g.rectSpill[0]);
    out.push_back(g.rectSpill[1]);
    for (size_t i = 0; i < 40; ++i) out.push_back(g.nickTable[i]);
    for (size_t i = 0; i < 7; ++i) out.push_back(g.killTitleFlags[i]);
    for (size_t i = 0; i < 5; ++i) out.push_back(g.gradeWeights[i]);
    for (size_t i = 0; i < 8; ++i) out.push_back(g.typeWeights[i]);
    for (size_t i = 0; i < 28; ++i) out.push_back(g.base.equip489e[i]);
    for (size_t r = 0; r < 4; ++r) {
        const CombatAtkRect &ar = g.atkRects[r];
        out.push_back(ar.timer00);
        out.push_back(ar.type02);
        out.push_back(ar.field04);
        out.push_back(ar.counter06);
        out.push_back(ar.field08);
        out.push_back(ar.field0a);
        out.push_back(ar.field0c);
        out.push_back(ar.field0e);
        out.push_back(ar.field10);
        out.push_back(ar.ownerIdx);
    }
    for (size_t d = 0; d < 20; ++d) {
        const CombatDropSlot &ds = g.drops[d];
        out.push_back(ds.x);
        out.push_back(ds.y);
        out.push_back(static_cast<long long>(ds.frame));
        out.push_back(ds.field06);
        out.push_back(ds.active);
        out.push_back(ds.itemId);
        out.push_back(ds.flag);
        out.push_back(ds.type);
    }
    for (size_t q = 0; q < 8; ++q) {
        const CombatQuestDef &qd = g.quests[q];
        out.push_back(qd.type);
        out.push_back(qd.matchId);
        out.push_back(qd.target);
        out.push_back(qd.monKind);
    }
    for (size_t i = 0; i < 8; ++i)
        out.push_back(static_cast<long long>(g.questProgress[i]));
    for (size_t p = 0; p < 4; ++p) {
        const CombatPet &pt = g.pets[p];
        out.push_back(pt.type);
        out.push_back(pt.level);
        out.push_back(static_cast<long long>(pt.exp));
    }
    for (size_t i = 0; i < 16; ++i) out.push_back(g.monInfo[i].questMatchId);
    for (size_t i = 0; i < 32; ++i) {
        out.push_back(g.itemInfo[i].key0);
        out.push_back(g.itemInfo[i].key2);
    }
    out.push_back(g.infoMsgIdx4850);
    for (size_t i = 0; i < 3; ++i)
        out.push_back(static_cast<long long>(g.infoMsgs[i].frame));
    for (size_t i = 0; i < 10; ++i) {
        const CombatEffNum &en = g.base.effNum[i];
        out.push_back(static_cast<long long>(en.field04));
        out.push_back(en.field08);
        out.push_back(en.field0a);
        out.push_back(static_cast<long long>(en.field0c));
        out.push_back(static_cast<long long>(en.field10));
        out.push_back(static_cast<long long>(en.field14));
        out.push_back(en.field16);
    }
    for (size_t i = 0; i < 10; ++i) {
        const CombatEffData &ed = g.base.effData[i];
        out.push_back(static_cast<long long>(ed.field04));
        out.push_back(ed.field08);
        out.push_back(ed.field0a);
        out.push_back(ed.field0c);
        out.push_back(ed.field0e);
    }
    out.push_back(g.specialHandled);
    for (size_t i = 0; i < 7; ++i) out.push_back(g.skillLearned[i]);
    return out;
}

// Ordem do modelo (ref_model_u3.py:snap_mon): 44 ints (43 + f0e no fim).
static CombatMonsterU3 monFromSnap(const std::vector<long long> &v) {
    CombatMonsterU3 m;
    if (v.size() < 44) return m;
    m.kind08 = static_cast<int16_t>(v[0]);
    m.base.atkField = static_cast<uint16_t>(v[1]);
    m.base.level = static_cast<int16_t>(v[2]);
    m.base.state = static_cast<uint16_t>(v[3]);
    m.timer14 = static_cast<uint16_t>(v[4]);
    m.posTileX16 = static_cast<int16_t>(v[5]);
    m.posTileY18 = static_cast<int16_t>(v[6]);
    m.base.field1a = static_cast<int16_t>(v[7]);
    m.base.field1c = static_cast<uint16_t>(v[8]);
    m.timer1e = static_cast<uint16_t>(v[9]);
    m.base.hp = static_cast<uint32_t>(v[10]);
    m.maxHp24 = static_cast<uint32_t>(v[11]);
    m.base.atk = static_cast<uint16_t>(v[12]);
    m.base.def = static_cast<uint16_t>(v[13]);
    m.base.field2c = static_cast<int16_t>(v[14]);
    m.base.critRate = static_cast<int16_t>(v[15]);
    m.base.eva = static_cast<int16_t>(v[16]);
    m.base.field34 = static_cast<int16_t>(v[17]);
    m.field3c = static_cast<uint16_t>(v[18]);
    m.actionCount3e = static_cast<uint16_t>(v[19]);
    m.targetX42 = static_cast<int16_t>(v[20]);
    m.targetY44 = static_cast<int16_t>(v[21]);
    m.field48 = static_cast<uint32_t>(v[22]);
    m.field4c = static_cast<uint32_t>(v[23]);
    m.dotV50 = static_cast<uint16_t>(v[24]);
    m.base.dmgShown = static_cast<uint16_t>(v[25]);
    m.dotV54 = static_cast<uint16_t>(v[26]);
    m.base.field56 = static_cast<uint16_t>(v[27]);
    m.base.defDebuffPct = static_cast<uint16_t>(v[28]);
    m.dotV5a = static_cast<uint16_t>(v[29]);
    m.dotV5c = static_cast<uint16_t>(v[30]);
    m.dotV5e = static_cast<uint16_t>(v[31]);
    m.base.timer60 = static_cast<uint16_t>(v[32]);
    m.base.field62 = static_cast<uint16_t>(v[33]);
    m.dotT64 = static_cast<uint16_t>(v[34]);
    m.base.field66 = static_cast<uint16_t>(v[35]);
    m.base.debuffTimer = static_cast<int16_t>(v[36]);
    m.dotT6a = static_cast<uint16_t>(v[37]);
    m.dotT6c = static_cast<uint16_t>(v[38]);
    m.dotT6e = static_cast<uint16_t>(v[39]);
    m.lastHitFrame70 = static_cast<uint32_t>(v[40]);
    m.field74 = static_cast<uint32_t>(v[41]);
    m.deathFrame84 = static_cast<uint32_t>(v[42]);
    m.field0e = static_cast<int16_t>(v[43]);
    return m;
}

static std::vector<long long> monSnap(const CombatMonsterU3 &m) {
    return {m.kind08, m.base.atkField, m.base.level, m.base.state,
            m.timer14, m.posTileX16, m.posTileY18, m.base.field1a,
            m.base.field1c, m.timer1e, static_cast<long long>(m.base.hp),
            static_cast<long long>(m.maxHp24), m.base.atk, m.base.def,
            m.base.field2c, m.base.critRate, m.base.eva, m.base.field34,
            m.field3c, m.actionCount3e, m.targetX42, m.targetY44,
            static_cast<long long>(m.field48),
            static_cast<long long>(m.field4c), m.dotV50, m.base.dmgShown,
            m.dotV54, m.base.field56, m.base.defDebuffPct, m.dotV5a, m.dotV5c,
            m.dotV5e, m.base.timer60, m.base.field62, m.dotT64, m.base.field66,
            m.base.debuffTimer, m.dotT6a, m.dotT6c, m.dotT6e,
            static_cast<long long>(m.lastHitFrame70),
            static_cast<long long>(m.field74),
            static_cast<long long>(m.deathFrame84), m.field0e};
}

static std::vector<CombatMonsterU3> monsFromSnap(
    const std::vector<long long> &v) {
    std::vector<CombatMonsterU3> out;
    if (v.empty()) return out;
    const size_t n = static_cast<size_t>(v[0]);
    for (size_t i = 0; i < n; ++i) {
        std::vector<long long> one(v.begin() + 1 + i * 44,
                                   v.begin() + 1 + (i + 1) * 44);
        out.push_back(monFromSnap(one));
    }
    return out;
}

static std::vector<long long> monsSnap(const std::vector<CombatMonsterU3> &ms) {
    std::vector<long long> out;
    out.push_back(static_cast<long long>(ms.size()));
    for (const auto &m : ms) {
        const auto s = monSnap(m);
        out.insert(out.end(), s.begin(), s.end());
    }
    return out;
}

static std::vector<std::string> namesSnap(const CombatGameU3 &g) {
    std::vector<std::string> out;
    for (const auto &d : g.drops) out.push_back(std::string(d.name.data()));
    for (const auto &m : g.infoMsgs)
        out.push_back(std::string(m.text.data()));
    return out;
}

// ------------------------------------------------------------------ main
static CombatGameU3 buildGame(const std::string &line, size_t &pos) {
    const auto gv = nextArray(line, pos);
    const auto tv = nextArray(line, pos);
    const auto sd = nextArray(line, pos);
    const auto au = nextArray(line, pos);
    const auto st = nextArray(line, pos);
    const auto mp = nextArray(line, pos);
    return gameFromSnap(gv, tv, sd, au, st, mp);
}

int main(int argc, char **argv) {
    // Vetores embutidos (funcoes puras): rodam sempre, sem arquivo.
    for (const auto &c : kLvUpCases)
        expectEq(u3GetLvUpExp(c[0]), c[1], "LVUP embutido", 0);
    for (const auto &c : kSkillNumCases)
        expectEq(u3GetHeroSkillNum(c[0]), c[1], "SKILLNUM embutido", 0);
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
        ++cases;
        if (tag == "PURE") {
            const std::string sub = nextToken(line, pos);
            if (sub == "LVUP") {
                const int32_t level = std::stoi(nextToken(line, pos));
                const int32_t want = std::stoi(nextToken(line, pos));
                expectEq(u3GetLvUpExp(level), want, "LVUP", lineNo);
            } else if (sub == "SKILLNUM") {
                const int32_t level = std::stoi(nextToken(line, pos));
                const int32_t want = std::stoi(nextToken(line, pos));
                expectEq(u3GetHeroSkillNum(level), want, "SKILLNUM", lineNo);
            } else if (sub == "INTER") {
                CombatRect a, b;
                a.x = std::stoi(nextToken(line, pos));
                a.y = std::stoi(nextToken(line, pos));
                a.w = std::stoi(nextToken(line, pos));
                a.h = std::stoi(nextToken(line, pos));
                b.x = std::stoi(nextToken(line, pos));
                b.y = std::stoi(nextToken(line, pos));
                const int32_t want = std::stoi(nextToken(line, pos));
                expectEq(u3IsInterRect(a, b), want, "INTER", lineNo);
            } else if (sub == "ATKRECT") {
                uint8_t inp[7];
                for (int i = 0; i < 7; ++i)
                    inp[i] = static_cast<uint8_t>(
                        std::stoi(nextToken(line, pos)));
                const int32_t argX = std::stoi(nextToken(line, pos));
                const int32_t argY = std::stoi(nextToken(line, pos));
                const int32_t flip = std::stoi(nextToken(line, pos));
                const int32_t widen = std::stoi(nextToken(line, pos));
                const int32_t ox = std::stoi(nextToken(line, pos));
                const int32_t oy = std::stoi(nextToken(line, pos));
                const int32_t ow = std::stoi(nextToken(line, pos));
                const int32_t oh = std::stoi(nextToken(line, pos));
                CombatRect out;
                u3SetAttackRect(out, inp, argX, argY, flip, widen);
                expectEq(out.x, ox, "ATKRECT x", lineNo);
                expectEq(out.y, oy, "ATKRECT y", lineNo);
                expectEq(out.w, ow, "ATKRECT w", lineNo);
                expectEq(out.h, oh, "ATKRECT h", lineNo);
            } else if (sub == "BEATABLE") {
                const int32_t atk = std::stoi(nextToken(line, pos));
                const int32_t f3c = std::stoi(nextToken(line, pos));
                const int32_t want = std::stoi(nextToken(line, pos));
                CombatMonsterU3 mon;
                mon.base.atkField = static_cast<uint16_t>(atk);
                mon.field3c = static_cast<uint16_t>(f3c);
                expectEq(u3MonsterIsBeatable(mon), want, "BEATABLE", lineNo);
            } else if (sub == "EQUIP") {
                const uint16_t a0 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const uint16_t a1 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const uint16_t a2 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const uint16_t a3 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const int32_t want = std::stoi(nextToken(line, pos));
                expectEq(u3GetEquipIdx(a0, a1, a2, a3), want, "EQUIP", lineNo);
            } else if (sub == "NITEM") {
                const uint16_t a0 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const uint16_t a1 = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const auto flat = nextArray(line, pos);
                const int32_t want = std::stoi(nextToken(line, pos));
                std::vector<CombatItemInfo> info;
                for (size_t i = 0; i + 1 < flat.size(); i += 2) {
                    CombatItemInfo rec;
                    rec.key0 = static_cast<uint16_t>(flat[i]);
                    rec.key2 = static_cast<uint16_t>(flat[i + 1]);
                    info.push_back(rec);
                }
                expectEq(u3GetNItemIdx(a0, a1, info), want, "NITEM", lineNo);
            } else if (sub == "GAINEXP") {
                const uint16_t ml = static_cast<uint16_t>(
                    std::stoi(nextToken(line, pos)));
                const int16_t hl = static_cast<int16_t>(
                    std::stoi(nextToken(line, pos)));
                const int32_t want = std::stoi(nextToken(line, pos));
                expectEq(u3GetGainExp(ml, hl), want, "GAINEXP", lineNo);
            } else if (sub == "MAPCHK") {
                const int32_t x = std::stoi(nextToken(line, pos));
                const int32_t y = std::stoi(nextToken(line, pos));
                const auto map = nextArray(line, pos);
                const int32_t want = std::stoi(nextToken(line, pos));
                CombatGameU3 g;
                if (map.size() >= 2) {
                    g.mapW = static_cast<int32_t>(map[0]);
                    g.mapH = static_cast<int32_t>(map[1]);
                    g.mapTiles.assign(map.size() - 2, 0);
                    for (size_t i = 2; i < map.size(); ++i)
                        g.mapTiles[i - 2] = static_cast<uint8_t>(map[i]);
                }
                expectEq(u3MapCheck(g, x, y), want, "MAPCHK", lineNo);
            } else {
                std::cerr << "linha " << lineNo << ": PURE desconhecido "
                          << sub << "\n";
                ++failures;
            }
        } else if (tag == "DROP") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            CombatGameU3 g = buildGame(line, pos);
            const auto mv = nextArray(line, pos);
            const int32_t x = std::stoi(nextToken(line, pos));
            const int32_t y = std::stoi(nextToken(line, pos));
            const auto g2v = nextArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            const auto lv = nextStringArray(line, pos);
            const auto nv = nextStringArray(line, pos);
            CombatMonsterU3 mon = monFromSnap(mv);
            TestGuest tg;
            tg.bind(g);
            CombatRng rng;
            rng.state = seed;
            u3DropItem(g, x, y, mon, tg.calls, rng);
            compareVec(gameSnap(g), g2v, "DROP G", lineNo);
            expectEq(static_cast<long long>(rng.state),
                     static_cast<long long>(rngWant), "DROP rng", lineNo);
            compareStrVec(tg.calls.log, lv, "DROP log", lineNo);
            compareStrVec(namesSnap(g), nv, "DROP nomes", lineNo);
        } else if (tag == "BEATEN") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            CombatGameU3 g = buildGame(line, pos);
            const auto msv = nextArray(line, pos);
            const auto descv = nextArray(line, pos);
            const int32_t a1 = std::stoi(nextToken(line, pos));
            const int32_t a2 = std::stoi(nextToken(line, pos));
            const uint32_t a3 = static_cast<uint32_t>(
                std::stoi(nextToken(line, pos)));
            const int32_t retWant = std::stoi(nextToken(line, pos));
            const auto g2v = nextArray(line, pos);
            const auto ms2v = nextArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            const auto lv = nextStringArray(line, pos);
            const auto nv = nextStringArray(line, pos);
            g.monsters = monsFromSnap(msv);
            uint8_t desc[7] = {};
            for (size_t i = 0; i < 7 && i < descv.size(); ++i)
                desc[i] = static_cast<uint8_t>(descv[i]);
            TestGuest tg;
            tg.bind(g);
            CombatRng rng;
            rng.state = seed;
            const int32_t ret =
                u3CheckMonsterBeaten(g, desc, a1, a2, a3, tg.calls, rng);
            expectEq(ret, retWant, "BEATEN ret", lineNo);
            compareVec(gameSnap(g), g2v, "BEATEN G", lineNo);
            compareVec(monsSnap(g.monsters), ms2v, "BEATEN Ms", lineNo);
            expectEq(static_cast<long long>(rng.state),
                     static_cast<long long>(rngWant), "BEATEN rng", lineNo);
            compareStrVec(tg.calls.log, lv, "BEATEN log", lineNo);
            compareStrVec(namesSnap(g), nv, "BEATEN nomes", lineNo);
        } else if (tag == "PROC") {
            const uint64_t seed = std::stoull(nextToken(line, pos));
            CombatGameU3 g = buildGame(line, pos);
            const auto msv = nextArray(line, pos);
            const auto g2v = nextArray(line, pos);
            const auto ms2v = nextArray(line, pos);
            const uint64_t rngWant = std::stoull(nextToken(line, pos));
            const auto lv = nextStringArray(line, pos);
            const auto nv = nextStringArray(line, pos);
            g.monsters = monsFromSnap(msv);
            TestGuest tg;
            tg.bind(g);
            CombatRng rng;
            rng.state = seed;
            u3ProcMonster(g, tg.calls, rng);
            compareVec(gameSnap(g), g2v, "PROC G", lineNo);
            compareVec(monsSnap(g.monsters), ms2v, "PROC Ms", lineNo);
            expectEq(static_cast<long long>(rng.state),
                     static_cast<long long>(rngWant), "PROC rng", lineNo);
            compareStrVec(tg.calls.log, lv, "PROC log", lineNo);
            compareStrVec(namesSnap(g), nv, "PROC nomes", lineNo);
        } else if (tag == "GAINEXP") {
            CombatGameU3 g = buildGame(line, pos);
            const uint32_t exp = static_cast<uint32_t>(
                std::stoi(nextToken(line, pos)));
            const uint32_t arg2 = static_cast<uint32_t>(
                std::stoi(nextToken(line, pos)));
            const auto g2v = nextArray(line, pos);
            const auto lv = nextStringArray(line, pos);
            const auto nv = nextStringArray(line, pos);
            TestGuest tg;
            tg.bind(g);
            u3GainExpProc(g, exp, arg2, tg.calls);
            compareVec(gameSnap(g), g2v, "GAINEXP G", lineNo);
            compareStrVec(tg.calls.log, lv, "GAINEXP log", lineNo);
            compareStrVec(namesSnap(g), nv, "GAINEXP nomes", lineNo);
        } else if (tag == "MONINIT") {
            CombatGameU3 g = buildGame(line, pos);
            const auto mv = nextArray(line, pos);
            const auto g2v = nextArray(line, pos);
            const auto m2v = nextArray(line, pos);
            const auto lv = nextStringArray(line, pos);
            CombatMonsterU3 mon = monFromSnap(mv);
            TestGuest tg;
            tg.bind(g);
            u3MonInitMonster(g, mon, tg.calls);
            compareVec(gameSnap(g), g2v, "MONINIT G", lineNo);
            compareVec(monSnap(mon), m2v, "MONINIT M", lineNo);
            compareStrVec(tg.calls.log, lv, "MONINIT log", lineNo);
        } else if (tag == "QUEST") {
            CombatGameU3 g = buildGame(line, pos);
            const auto mv = nextArray(line, pos);
            const auto g2v = nextArray(line, pos);
            const auto lv = nextStringArray(line, pos);
            const auto nv = nextStringArray(line, pos);
            CombatMonsterU3 mon = monFromSnap(mv);
            TestGuest tg;
            tg.bind(g);
            u3CheckQuestMonster(g, mon, tg.calls);
            compareVec(gameSnap(g), g2v, "QUEST G", lineNo);
            compareStrVec(tg.calls.log, lv, "QUEST log", lineNo);
            compareStrVec(namesSnap(g), nv, "QUEST nomes", lineNo);
        } else {
            std::cerr << "linha " << lineNo << ": tag desconhecida " << tag
                      << "\n";
            ++failures;
        }
    }
    std::cout << "casos=" << cases << " verificacoes=" << checks
              << " falhas=" << failures << "\n";
    return failures == 0 ? 0 : 1;
}

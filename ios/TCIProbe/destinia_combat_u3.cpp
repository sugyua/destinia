// Update 3 — resto do combate nativo do Destinia iOS.
//
// Ver destinia_combat_u3.h e MAPA-U3.md. Cada formula foi transcrita da
// desmontagem Thumb de libdestinia_jni.so e conferida contra o modelo
// Python independente (ref_model_u3.py). 16 FPS / 62,5 ms por quadro;
// mesmo dano, mesmo drop, mesmo XP. Nada aqui muda o jogo.
#include "destinia_combat_u3.h"

#include <algorithm>
#include <cstring>

namespace destinia {
namespace {

// Divisao com sinal com truncamento (== __aeabi_idiv; o / do C++ ja
// trunca p/ zero, mas deixo explicito p/ nao depender de sinal).
int32_t armIdiv(int32_t a, int32_t b) { return a / b; }
// Divisao sem sinal (== __aeabi_uidiv).
uint32_t armUidiv(uint32_t a, uint32_t b) { return a / b; }
// Deslocamento aritmetico p/ a direita (asr): arredonda p/ -infinito.
int32_t armAsr(int32_t v, int32_t n) {
    int32_t d = 1 << n;
    int32_t q = v / d;  // trunc p/ zero
    if ((v % d != 0) && (v < 0)) --q;  // ajusta p/ piso
    return q;
}
// |x| como o ARM faz (x + (x>>31)) ^ (x>>31), em 32 bits.
int32_t armAbs32(int32_t x) {
    int32_t s = x >> 31;
    return (x + s) ^ s;
}
// |x| como u16 (o ARM zera-estende o resultado de 16 bits).
uint16_t armAbsU16(int32_t x) {
    return static_cast<uint16_t>(armAbs32(x) & 0xFFFF);
}
// Copia estilo strcpy p/ o buffer de nome do drop (60 bytes, com \0).
void copyName(std::array<char, 60> &dst, const std::string &src) {
    size_t n = src.size();
    if (n > 59) n = 59;
    for (size_t i = 0; i < n; ++i) dst[i] = src[i];
    dst[n] = '\0';
    for (size_t i = n + 1; i < 60; ++i) dst[i] = '\0';
}
// Sorteio ponderado: primeiro j com roll < soma acumulada dos pesos.
// (O original soma os pesos e para no primeiro acumulado > roll.)
int32_t pickWeightedU16(uint32_t roll, const uint16_t *w, int32_t count) {
    uint32_t acc = 0;
    for (int32_t j = 0; j < count; ++j) {
        acc += w[j];
        if (roll < acc) return j;
    }
    return count - 1;
}
int32_t pickWeightedU8(uint32_t roll, const uint8_t *w, int32_t count) {
    uint32_t acc = 0;
    for (int32_t j = 0; j < count; ++j) {
        acc += w[j];
        if (roll < acc) return j;
    }
    return count - 1;
}
}  // namespace

// ------------------------------------------------------- slots de DoT
uint16_t u3DotValue(const CombatMonsterU3 &mon, int32_t i) {
    switch (i) {
        case 0: return mon.dotV50;
        case 1: return mon.base.dmgShown;      // +0x52 (Fase 6)
        case 2: return mon.dotV54;
        case 3: return mon.base.field56;       // +0x56 (Fase 6)
        case 4: return mon.base.defDebuffPct;  // +0x58 (Fase 6)
        case 5: return mon.dotV5a;
        case 6: return mon.dotV5c;
        case 7: return mon.dotV5e;
        default: return 0;
    }
}
void u3SetDotValue(CombatMonsterU3 &mon, int32_t i, uint16_t v) {
    switch (i) {
        case 0: mon.dotV50 = v; break;
        case 1: mon.base.dmgShown = v; break;
        case 2: mon.dotV54 = v; break;
        case 3: mon.base.field56 = v; break;
        case 4: mon.base.defDebuffPct = v; break;
        case 5: mon.dotV5a = v; break;
        case 6: mon.dotV5c = v; break;
        case 7: mon.dotV5e = v; break;
        default: break;
    }
}
uint16_t u3DotTimer(const CombatMonsterU3 &mon, int32_t i) {
    switch (i) {
        case 0: return mon.base.timer60;       // +0x60 (Fase 6)
        case 1: return mon.base.field62;       // +0x62 (Fase 6)
        case 2: return mon.dotT64;
        case 3: return mon.base.field66;       // +0x66 (Fase 6)
        case 4: return static_cast<uint16_t>(mon.base.debuffTimer);  // +0x68
        case 5: return mon.dotT6a;
        case 6: return mon.dotT6c;
        case 7: return mon.dotT6e;
        default: return 0;
    }
}
void u3SetDotTimer(CombatMonsterU3 &mon, int32_t i, uint16_t v) {
    switch (i) {
        case 0: mon.base.timer60 = v; break;
        case 1: mon.base.field62 = v; break;
        case 2: mon.dotT64 = v; break;
        case 3: mon.base.field66 = v; break;
        case 4: mon.base.debuffTimer = static_cast<int16_t>(v); break;
        case 5: mon.dotT6a = v; break;
        case 6: mon.dotT6c = v; break;
        case 7: mon.dotT6e = v; break;
        default: break;
    }
}

// ------------------------------------------------------- funcoes puras
int32_t u3GetLvUpExp(int32_t level) {
    // (nivel+2 + nivel^2/10)^2 + 20 (idiv com trunc).
    int32_t sq = level * level;  // muls: 32 bits (nivel e s16)
    int32_t v = level + 2 + armIdiv(sq, 10);
    return v * v + 20;
}

int32_t u3GetHeroSkillNum(int32_t level) {
    if (level <= 4) return 1;
    if (level <= 9) return 2;
    if (level <= 14) return 4;
    if (level <= 19) return 6;
    if (level <= 24) return 8;
    if (level <= 29) return 10;
    if (level <= 39) return 11;
    return 13;
}

int32_t u3IsInterRect(const CombatRect &a, const CombatRect &b) {
    // Comparacoes com sinal em 32 bits; a.x+a.w com wrap de 32 bits.
    int32_t axw = static_cast<int32_t>(static_cast<uint32_t>(a.x) +
                                        static_cast<uint32_t>(a.w));
    int32_t ayh = static_cast<int32_t>(static_cast<uint32_t>(a.y) +
                                        static_cast<uint32_t>(a.h));
    if (a.x > b.x) return 0;
    if (b.x >= axw) return 0;
    if (a.y > b.y) return 0;
    if (b.y >= ayh) return 0;
    return 1;
}

void u3SetAttackRect(CombatRect &out, const uint8_t in[7], int32_t argX,
                     int32_t argY, int32_t flip, int32_t widen) {
    int32_t x = static_cast<int8_t>(in[3]);
    int32_t y = static_cast<int8_t>(in[4]);
    int32_t w = in[5];
    int32_t h = in[6];
    if (widen != 0) {
        if (w > 99) {
            w = armAsr(3 * w, 1);
            int32_t t = 3 * x;
            x = armAsr(t + (t < 0 ? -1 : 0), 1);
        }
        if (h > 99) {
            h = armAsr(3 * h, 1);
            int32_t t = 3 * y;
            y = armAsr(t + (t < 0 ? -1 : 0), 1);
        }
    }
    if (flip == 0) {
        out.x = x + argX;
        out.y = y + argY;
    } else {
        out.x = argX - x - w;
        out.y = y + argY;
    }
    out.w = w;
    out.h = h;
}

int32_t u3MonsterIsBeatable(const CombatMonsterU3 &mon) {
    int32_t atk = static_cast<int16_t>(mon.base.atkField);
    if (atk == 8 || atk == 5) {
        uint16_t f = mon.field3c;
        return (f == 9 || f == 10) ? 0 : 1;
    }
    if (atk == 9) {
        return (static_cast<int16_t>(mon.field3c) <= 8) ? 1 : 0;
    }
    if (atk == 506) return 0;
    return 1;
}

uint16_t u3GetEquipIdx(uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3) {
    uint16_t r3;
    if (a2 <= 39) {
        r3 = (a1 > 2) ? static_cast<uint16_t>(2) : a1;
    } else if (a2 <= 79) {
        r3 = (a1 > 3) ? static_cast<uint16_t>(3) : a1;
    } else {
        r3 = a3;  // quirk: r3 de entrada, nao inicializado no original
    }
    uint16_t tier;
    if (r3 == 4) {
        tier = static_cast<uint16_t>(armIdiv(static_cast<int32_t>(a2) - 0x50, 10));
    } else if (r3 == 3) {
        tier = static_cast<uint16_t>(armIdiv(static_cast<int32_t>(a2) - 0x28, 10));
    } else {
        tier = static_cast<uint16_t>(armUidiv(a2, 5));
    }
    return static_cast<uint16_t>(((static_cast<uint32_t>(r3) << 8) |
                                  (static_cast<uint32_t>(a0) << 5) | tier) &
                                 0xFFFF);
}

uint16_t u3GetNItemIdx(uint16_t a0, uint16_t a1,
                       const std::vector<CombatItemInfo> &itemInfo) {
    uint16_t last = 0;
    for (uint16_t i = 0; i < itemInfo.size() && i < 0x9e; ++i) {
        if (itemInfo[i].key0 == a0) {
            if (itemInfo[i].key2 == a1) return i;
            last = i;
        }
    }
    return last;
}

int32_t u3GetGainExp(uint16_t monLevel, int16_t heroLevel) {
    int32_t level = static_cast<int16_t>(monLevel);
    int32_t d = level - static_cast<int32_t>(heroLevel) + 20;
    if (d < 0) return 0;
    int32_t t = 5 * d;
    if (t > 100) t = 100;
    int32_t base = level * (level + 10) + 20;
    return armIdiv(t * base, 1000);
}

int32_t u3MapCheck(const CombatGameU3 &g, int32_t x, int32_t y) {
    if (x < 0 || y < 0) return 0;
    // (x<<12)>>16 logico == (x & 0xFFFFF)>>4; depois s16.
    int32_t tx = static_cast<int32_t>(((static_cast<uint32_t>(x) << 12) >> 16));
    int32_t ty = static_cast<int32_t>(((static_cast<uint32_t>(y) << 12) >> 16));
    tx = static_cast<int16_t>(tx & 0xFFFF);
    ty = static_cast<int16_t>(ty & 0xFFFF);
    if (tx + 1 >= g.mapW) return 0;
    if (ty + 1 >= g.mapH) return 0;
    auto tile = [&](int32_t cx, int32_t cy) -> int32_t {
        int32_t idx = cy * g.mapW + cx;
        if (idx < 0 || idx >= static_cast<int32_t>(g.mapTiles.size())) return 1;
        return g.mapTiles[static_cast<size_t>(idx)];
    };
    if (tile(tx, ty) != 0) return 0;
    if (tile(tx + 1, ty) != 0) return 0;
    if (tile(tx, ty + 1) != 0) return 0;
    return (tile(tx + 1, ty + 1) == 0) ? 1 : 0;
}

// ------------------------------------------------------- com estado
void u3AddInfoMsg(CombatGameU3 &g, const std::string &msg) {
    uint16_t idx = static_cast<uint16_t>((g.infoMsgIdx4850 + 2) % 3);
    g.infoMsgIdx4850 = idx;
    g.infoMsgs[idx].frame = g.frame7cd4;
    copyName(g.infoMsgs[idx].text, msg);
}

void u3AddGetNickMsg(CombatGameU3 &g, int32_t nickIdx, U3GuestCalls &guest) {
    std::string msg;
    if (guest.formatGetNickMsg) {
        guest.log.push_back("formatGetNickMsg");
        msg = guest.formatGetNickMsg(nickIdx);
    }
    u3AddInfoMsg(g, msg);
}

void u3CheckQuestMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
                         U3GuestCalls &guest) {
    if (g.questCount7494 == 0) return;
    for (uint16_t i = 0; i < g.questCount7494 && i < g.quests.size(); ++i) {
        const CombatQuestDef &q = g.quests[i];
        if (q.type != 2) continue;
        if (q.monKind != static_cast<uint16_t>(mon.kind08)) continue;
        if (i >= g.questProgress.size()) continue;
        uint32_t prog = g.questProgress[i];
        if (static_cast<uint32_t>(q.target) <= prog) continue;  // unsigned
        prog += 1;
        g.questProgress[i] = prog;
        std::string msg;
        if (guest.formatQuestProgress) {
            guest.log.push_back("formatQuestProgress");
            msg = guest.formatQuestProgress(i);
        }
        u3AddInfoMsg(g, msg);
        if (prog == static_cast<uint32_t>(q.target)) {
            std::string done;
            if (guest.formatQuestComplete) {
                guest.log.push_back("formatQuestComplete");
                done = guest.formatQuestComplete(i);
            }
            u3AddInfoMsg(g, done);
        }
    }
}

void u3MonInitMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
                      U3GuestCalls &guest) {
    mon.base.field1a = mon.posTileX16;
    mon.base.field1c = static_cast<uint16_t>(mon.posTileY18);
    mon.base.hp = mon.maxHp24;
    if (guest.monsterSetAction) {
        guest.log.push_back("monsterSetAction");
        guest.monsterSetAction(mon, 0, 3);
    }
    mon.field48 = 0;
    if (g.base.mode4854 >= 0) {
        if (static_cast<int16_t>(mon.base.atkField) == 0) {
            mon.field3c = 10;
        } else if (static_cast<int16_t>(mon.base.atkField) == 4) {
            mon.field3c = 11;
        } else {
            mon.actionCount3e = 0;
            for (int32_t i = 0; i < 8; ++i) {
                u3SetDotValue(mon, i, 0);
                u3SetDotTimer(mon, i, 0);
            }
        }
    }
}

// GameCanvas_gainExpProc (0x17adc): XP, level-up, pet.
void u3GainExpProc(CombatGameU3 &g, uint32_t exp, uint32_t flag,
                   U3GuestCalls &guest) {
    (void)u3GetLvUpExp(static_cast<int32_t>(g.base.field48fa));  // descartado
    bool petPath = false;
    if (flag == 0) {
        int32_t petIdx = g.petIdx7574;
        if (petIdx >= 0 && petIdx < static_cast<int32_t>(g.petCount7572) &&
            petIdx < static_cast<int32_t>(g.pets.size())) {
            petPath = true;
        }
    }
    if (petPath) {
        CombatPet &pet = g.pets[static_cast<size_t>(g.petIdx7574)];
        pet.exp += exp;
        int32_t heroLevel = static_cast<int32_t>(g.base.field48fa);
        if (static_cast<int32_t>(pet.level) >= heroLevel) {
            if (static_cast<int32_t>(pet.level) == heroLevel) pet.exp = 0;
            // cai no caminho principal (heroi ganha o exp cheio tambem)
        } else {
            // loop do pet
            while (true) {
                int32_t need = u3GetLvUpExp(static_cast<int32_t>(pet.level));
                uint32_t cost =
                    (need <= 9) ? 1u
                                : armUidiv(static_cast<uint32_t>(need), 10);
                if (cost > pet.exp) break;
                pet.level = static_cast<uint16_t>(pet.level + 1);
                pet.exp -= cost;
                if (static_cast<int32_t>(pet.level) >= heroLevel) {
                    if (static_cast<int32_t>(pet.level) == heroLevel) {
                        pet.exp = 0;
                    }
                    break;
                }
            }
            // (cai no caminho principal em todos os casos)
        }
    }
    // ---- caminho principal
    g.heroExp48fc += exp;
    bool leveled = false;
    while (true) {
        int32_t level = static_cast<int32_t>(g.base.field48fa);
        int32_t need = u3GetLvUpExp(level);
        if (static_cast<uint32_t>(need) > g.heroExp48fc) break;  // unsigned
        if (level > 98) break;
        g.heroExp48fc -= static_cast<uint32_t>(need);
        int32_t newLevel = level + 1;
        g.base.field48fa = static_cast<int16_t>(newLevel);
        if ((newLevel & 1) == 0) {
            g.attr48ee = static_cast<uint16_t>(g.attr48ee + 1);
        }
        for (int32_t s = 0; s < 5; ++s) {
            g.stats48ba[static_cast<size_t>(s)] =
                static_cast<uint16_t>(g.stats48ba[static_cast<size_t>(s)] + 1);
        }
        if (guest.calcHeroStat) {
            guest.log.push_back("calcHeroStat");
            guest.calcHeroStat();
        }
        g.base.total48f4 = static_cast<int16_t>(g.base.totalCap48f8);
        g.mp48f2 = g.mpMax48f6;
        leveled = true;
    }
    if (static_cast<int32_t>(g.base.field48fa) == 99) {
        g.heroExp48fc = 0;
    }
    if (!leveled) return;
    int32_t level = static_cast<int32_t>(g.base.field48fa);
    uint16_t oldSkills = g.skillCount4900;
    uint16_t newSkills =
        static_cast<uint16_t>(u3GetHeroSkillNum(level));
    g.skillCount4900 = newSkills;
    if (newSkills > oldSkills) {
        std::string msg;
        if (guest.formatSkillNewMsg) {
            guest.log.push_back("formatSkillNewMsg");
            msg = guest.formatSkillNewMsg();
        }
        u3AddInfoMsg(g, msg);
    }
    for (int32_t i = 1; i <= 7; ++i) {
        uint32_t req = g.nickTable[static_cast<size_t>(i)];
        if (static_cast<uint32_t>(level) < req) continue;  // unsigned
        size_t fi = static_cast<size_t>(i - 1);
        if (g.skillLearned[fi] != 0) continue;
        g.skillLearned[fi] = 1;
        u3AddGetNickMsg(g, i, guest);
    }
    combatAddEffData(g.base, 13, static_cast<uint16_t>(g.base.field4890),
                     static_cast<uint16_t>(g.base.field4892));
    if (guest.soundSetPlay) {
        guest.log.push_back("soundSetPlay");
        guest.soundSetPlay(1, 0x65, 1);
    }
}

// GameCanvas_dropItem (0x16b7c): morte com drop.
void u3DropItem(CombatGameU3 &g, int32_t x, int32_t y, CombatMonsterU3 &mon,
                U3GuestCalls &guest, CombatRng &rng) {
    uint16_t roll100 = rng.next(100);
    int32_t T = 80, M = 40;
    if (g.petIdx7574 >= 0 &&
        g.petIdx7574 < static_cast<int32_t>(g.petCount7572) &&
        g.petIdx7574 < static_cast<int32_t>(g.pets.size())) {
        uint16_t ptype = g.pets[static_cast<size_t>(g.petIdx7574)].type;
        if (ptype == 2) {
            T = 90;
            M = 50;
        } else if (ptype == 3) {
            T = 84;
            M = 40;
        }
    }
    // Slot livre (primeiro com ativo==0). Sem slot livre o original
    // escreve fora do array; o modelo nao dropa (ver MAPA §9.3).
    int32_t slot = -1;
    for (int32_t i = 0; i < 20; ++i) {
        if (g.drops[static_cast<size_t>(i)].active == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return;
    CombatDropSlot &d = g.drops[static_cast<size_t>(slot)];
    auto tail = [&]() {
        d.x = static_cast<uint16_t>(x);
        d.y = static_cast<uint16_t>(y);
        d.frame = g.frame7cd4;
        d.field06 = 0;
        d.active = 1;
    };
    auto equipName = [&](uint16_t equipIdx) {
        std::string en;
        if (guest.getEquipName) {
            guest.log.push_back("getEquipName");
            en = guest.getEquipName(equipIdx);
        }
        std::string nm;
        if (guest.formatEquipDropName) {
            guest.log.push_back("formatEquipDropName");
            nm = guest.formatEquipDropName(equipIdx, en);
        }
        return nm;
    };
    auto nItemName = [&](uint16_t idx) {
        std::string nm;
        if (guest.getNItemName) {
            guest.log.push_back("getNItemName");
            nm = guest.getNItemName(idx);
        }
        return nm;
    };
    int32_t monLevel = static_cast<int16_t>(mon.base.level);
    int32_t lvlDiv = armIdiv(monLevel, 20);
    if (static_cast<int32_t>(roll100) >= T) {
        // 0x16d7a: caminho raro
        int32_t atk = static_cast<int16_t>(mon.base.atkField);
        bool in100_199 =
            static_cast<uint16_t>(atk - 100) <= static_cast<uint16_t>(99);
        if (mon.field4c != 0 || in100_199) {
            // 0x16ca8: rolagem de equipamento
            uint16_t roll1000 = rng.next(1000);
            int32_t grade =
                (roll1000 <= 949) ? 2 : (roll1000 <= 994) ? 3 : 4;
            uint16_t gradeRoll = rng.next(8);
            int32_t level = monLevel + static_cast<int32_t>(rng.next(3));
            uint16_t equipIdx = u3GetEquipIdx(
                gradeRoll, static_cast<uint16_t>(grade),
                static_cast<uint16_t>(level), 0);
            d.itemId = equipIdx;
            d.flag = 0;
            copyName(d.name, equipName(equipIdx));
            d.type = 1;
            tail();
        }
        return;  // sem drop
    }
    // Caminho normal: scan de quest (primeira com match e progresso<alvo)
    int16_t matchId = -1;
    if (mon.kind08 >= 0 &&
        static_cast<size_t>(mon.kind08) < g.monInfo.size()) {
        matchId = g.monInfo[static_cast<size_t>(mon.kind08)].questMatchId;
    }
    if (matchId >= 0 && g.questCount7494 > 0) {
        for (uint16_t qi = 0;
             qi < g.questCount7494 && qi < g.quests.size(); ++qi) {
            const CombatQuestDef &q = g.quests[qi];
            if (q.matchId != static_cast<uint16_t>(matchId)) continue;
            if (qi >= g.questProgress.size()) continue;
            if (g.questProgress[qi] >= static_cast<uint32_t>(q.target)) {
                continue;
            }
            uint16_t itemId = q.monKind;
            if (itemId != 0 &&
                (static_cast<uint32_t>(roll100) % itemId) != 0) {
                d.type = 2;
                d.flag = 2;
                d.itemId = itemId;
                std::string nm;
                if (guest.getQuestItemName) {
                    guest.log.push_back("getQuestItemName");
                    nm = guest.getQuestItemName(itemId);
                }
                copyName(d.name, nm);
                tail();
                return;
            }
            break;  // achou a quest: resto 0 -> vai p/ dinheiro/itens
        }
    }
    // 0x16dcc: dinheiro / itens
    if (M > static_cast<int32_t>(roll100)) {
        // 0x16e54: dinheiro
        uint16_t r41 = rng.next(41);
        int32_t amount =
            armIdiv((monLevel * 5 + 20) * (static_cast<int32_t>(r41) + 80),
                    1000);
        d.flag = 5;
        d.type = 0;
        d.itemId = static_cast<uint16_t>(amount);
        std::string nm;
        if (guest.formatMoneyName) {
            guest.log.push_back("formatMoneyName");
            nm = guest.formatMoneyName(amount);
        }
        copyName(d.name, nm);
        tail();
        return;
    }
    uint16_t roll100b = rng.next(100);
    if (roll100b <= 34) {
        // 0x16f7e: equipamento ponderado
        uint16_t roll1000 = rng.next(1000);
        int32_t grade =
            pickWeightedU16(roll1000, g.gradeWeights.data(), 5);
        uint16_t roll100b2 = rng.next(100);
        int32_t ktype =
            pickWeightedU8(roll100b2, g.typeWeights.data(), 8);
        int32_t level = monLevel + static_cast<int32_t>(rng.next(3));
        if (level < 0) level = 0;
        uint16_t equipIdx = u3GetEquipIdx(
            static_cast<uint16_t>(ktype), static_cast<uint16_t>(grade),
            static_cast<uint16_t>(level), 0);
        d.itemId = equipIdx;
        copyName(d.name, equipName(equipIdx));
        d.flag = 0;
        d.type = 1;
        tail();
        return;
    }
    if (roll100b <= 64) {
        // 0x16f10: item normal por tier
        d.flag = 1;
        uint16_t roll = rng.next(100);
        int32_t tier =
            (roll <= 71) ? 0 : (roll <= 89) ? 1 : (roll <= 97) ? 2 : 3;
        uint16_t idx = u3GetNItemIdx(static_cast<uint16_t>(tier),
                                     static_cast<uint16_t>(lvlDiv),
                                     g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        d.type = 3;
        tail();
        return;
    }
    uint16_t roll100c = rng.next(100);
    if (roll100c <= 49) {
        // 0x17044
        uint16_t idx = u3GetNItemIdx(
            static_cast<uint16_t>(rng.next(4) + 14),
            static_cast<uint16_t>(lvlDiv), g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    if (roll100c <= 59) {
        // 0x17084
        uint16_t idx = u3GetNItemIdx(23, static_cast<uint16_t>(lvlDiv),
                                     g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    if (roll100c <= 69) {
        // 0x17096
        uint16_t idx = u3GetNItemIdx(22, static_cast<uint16_t>(lvlDiv),
                                     g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    if (roll100c <= 84) {
        // 0x170be
        d.type = 5;
        uint16_t idx = u3GetNItemIdx(
            static_cast<uint16_t>(rng.next(8) + 5),
            static_cast<uint16_t>(lvlDiv), g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    if (roll100c <= 89) {
        // 0x1714c
        d.type = 4;
        uint16_t roll1000 = rng.next(1000);
        int32_t grade =
            pickWeightedU16(roll1000, g.gradeWeights.data(), 5);
        uint16_t idx = u3GetNItemIdx(24, static_cast<uint16_t>(grade),
                                     g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    if (roll100c <= 94) {
        // 0x16e2c
        uint16_t idx = u3GetNItemIdx(13, static_cast<uint16_t>(lvlDiv),
                                     g.itemInfo);
        d.itemId = idx;
        copyName(d.name, nItemName(idx));
        tail();
        return;
    }
    // 0x170e2 (95..99): equipamento "criado"
    d.flag = 3;
    uint16_t roll = rng.next(100);
    int32_t tier = (roll <= 93) ? 2 : (roll <= 98) ? 3 : 4;
    uint16_t gradeRoll = rng.next(7);
    int32_t level = monLevel + static_cast<int32_t>(rng.next(3));
    if (level < 0) level = 0;
    uint16_t a3 = (roll <= 98) ? static_cast<uint16_t>(1)
                               : static_cast<uint16_t>(0);
    uint16_t equipIdx = u3GetEquipIdx(gradeRoll, static_cast<uint16_t>(tier),
                                      static_cast<uint16_t>(level), a3);
    d.itemId = equipIdx;
    std::string nm;
    if (guest.getMakeName) {
        guest.log.push_back("getMakeName");
        nm = guest.getMakeName(equipIdx);
    }
    copyName(d.name, nm);
    d.type = static_cast<uint16_t>(tier + 4);
    tail();
}

// --------------------------------------------------- checkMonsterBeaten

// GameCanvas_checkMonsterBeaten (0x17470).
int32_t u3CheckMonsterBeaten(CombatGameU3 &g, const uint8_t desc[7],
                             int32_t a1, int32_t a2, uint32_t a3,
                             U3GuestCalls &guest, CombatRng &rng) {
    int32_t ret = 0;  // [sp+0x14]: ultimo retorno de heroHitProc
    CombatRect rect;
    if (desc[5] != 0) {
        // ramo 0x175e0: retangulo da desc (flip=heroDir==1, widen=atk==1)
        int32_t flip = (g.heroDir4898 == 1) ? 1 : 0;
        int32_t widen = (g.base.atkKind4886 == 1) ? 1 : 0;
        u3SetAttackRect(rect, desc, a1, a2, flip, widen);
    } else {
        rect.x = static_cast<int32_t>(g.heroTileX4878) - 10;
        rect.y = static_cast<int32_t>(g.heroTileY487a) - 10;
        rect.w = static_cast<int32_t>(g.grpW5c) + 20;
        rect.h = static_cast<int32_t>(g.grpH5e) + 20;
    }
    int32_t count = static_cast<int32_t>(g.monsters.size());
    for (int32_t i = 0; i < count; ++i) {
        CombatMonsterU3 &mon = g.monsters[static_cast<size_t>(i)];
        if (static_cast<int32_t>(mon.base.hp) <= 0) continue;
        if (mon.field0e == 1) continue;
        CombatRect b{static_cast<int32_t>(mon.base.field1a),
                     static_cast<int32_t>(static_cast<int16_t>(mon.base.field1c)),
                     0, 0};
        if (u3IsInterRect(rect, b) == 0) continue;
        if (u3MonsterIsBeatable(mon) == 0) continue;
        if (a3 != 0 && g.lockTimer499c <= 9) {
            g.lockedTarget4998 = i;
            g.lockTimer499c = 30;
        }
        int32_t r = heroHitProc(g.base, mon.base, static_cast<uint32_t>(i),
                                a3, rng);
        ret = r;
        if (r == 0) continue;
        if (static_cast<int16_t>(mon.base.field34) > 1) {
            // sem setAction: so flash + efeito
            if (r == 2) g.flash4862 = 4;
            combatAddEffData(g.base, rng.next(7),
                             static_cast<uint16_t>(mon.base.field1a),
                             static_cast<uint16_t>(
                                 static_cast<int32_t>(static_cast<int16_t>(
                                     mon.base.field1c)) -
                                 15));
        } else {
            // action <= 1: setAction se mode >= 0
            if (g.base.mode4854 >= 0) {
                int32_t dir;
                if (a3 == 0) {
                    // dy usa a1 duas vezes (bug do original, reproduzido)
                    int32_t dx = armAbsU16(
                        a1 - static_cast<int32_t>(mon.base.field1a));
                    int32_t dy = armAbsU16(
                        a1 - static_cast<int32_t>(static_cast<int16_t>(
                                 mon.base.field1c)));
                    if (dx > dy) {
                        dir = (a1 > static_cast<int32_t>(mon.base.field1a))
                                  ? 1
                                  : 0;
                    } else {
                        dir = (a2 >
                               static_cast<int32_t>(static_cast<int16_t>(
                                   mon.base.field1c)))
                                  ? 3
                                  : 2;
                    }
                } else {
                    dir = static_cast<int32_t>(g.heroDir4898) ^ 1;
                }
                if (guest.monsterSetAction) {
                    guest.log.push_back("monsterSetAction");
                    guest.monsterSetAction(mon, 3, dir);
                }
            }
            if (r == 2) g.flash4862 = 4;
            combatAddEffData(g.base, rng.next(7),
                             static_cast<uint16_t>(mon.base.field1a),
                             static_cast<uint16_t>(
                                 static_cast<int32_t>(static_cast<int16_t>(
                                     mon.base.field1c)) -
                                 15));
        }
    }
    return ret;
}

// -------------------------------------------------------- procMonster

namespace {

// Timer do retangulo anterior: i==0 usa rectPre, senao rect[i-1].
void setRectPrev(CombatGameU3 &g, int32_t i, uint16_t v) {
    if (i == 0) {
        g.rectPre = v;
    } else {
        g.atkRects[static_cast<size_t>(i - 1)].timer00 = v;
    }
}

// Parada da perseguicao (0x191e0): timer=2, field04=12, counter06=0.
void stopPursuit(CombatAtkRect &r) {
    r.timer00 = 2;
    r.field04 = 12;
    r.counter06 = 0;
}

// Perseguicao (0x191e0). adx/ady sao |dx|/|dy| (u16); sdx/sdy com sinal.
void pursuitStep(CombatAtkRect &r, int32_t adx, int32_t ady, int32_t sdx,
                 int32_t sdy) {
    if (ady <= 19 && adx <= 19) {
        stopPursuit(r);
        return;
    }
    if (static_cast<int16_t>(r.field0c) > 60) {
        stopPursuit(r);
        return;
    }
    int32_t signDx = (sdx == 0) ? 1 : sdx / adx;
    int32_t signDy = (sdy == 0) ? 1 : sdy / ady;
    if (ady <= 15 && adx <= 15) {
        r.field0e = static_cast<uint16_t>(
            static_cast<int32_t>(r.field0e) + 5 * signDx);
    } else if (adx > 15) {
        r.field10 = static_cast<uint16_t>(
            static_cast<int32_t>(r.field10) + 5 * signDy);
    } else {
        r.field0e = static_cast<uint16_t>(
            static_cast<int32_t>(r.field0e) + 3 * signDx);
        r.field10 = static_cast<uint16_t>(
            static_cast<int32_t>(r.field10) + 3 * signDy);
    }
    r.counter06 =
        static_cast<uint16_t>((static_cast<uint32_t>(r.counter06) + 1) % 6);
    r.field0c = static_cast<uint16_t>(r.field0c + 1);
}

// Morte (0x188cc/0x18b46): drop + exp + quest + titulos, ou cauda.
void deathBlock(CombatGameU3 &g, CombatMonsterU3 &mon, U3GuestCalls &guest,
                CombatRng &rng) {
    int16_t mode = g.base.mode4854;
    if (mode == 0) {
        u3DropItem(g, static_cast<int32_t>(static_cast<uint16_t>(
                          mon.base.field1a)),
                   static_cast<int32_t>(static_cast<uint16_t>(
                          mon.base.field1c)),
                   mon, guest, rng);
        int32_t atk = static_cast<int16_t>(mon.base.atkField);
        if (static_cast<uint16_t>(atk - 100) <= static_cast<uint16_t>(99)) {
            // 2o drop: 4 posicoes diagonais, primeira andavel (ou a ultima)
            int32_t px = 0, py = 0;
            for (int32_t k = 0; k < 4; ++k) {
                int32_t cx =
                    static_cast<int32_t>(mon.base.field1a) + (k >> 1) * 32 -
                    16;
                int32_t cy = static_cast<int32_t>(
                                 static_cast<int16_t>(mon.base.field1c)) +
                             ((k & 1) ? -16 : 16);
                px = cx;
                py = cy;
                if (u3MapCheck(g, cx, cy) != 0) break;
            }
            u3DropItem(g, px, py, mon, guest, rng);
        }
        int32_t exp = u3GetGainExp(static_cast<uint16_t>(mon.base.level),
                                   g.base.field48fa);
        u3GainExpProc(g, static_cast<uint32_t>(exp), 0, guest);
        u3CheckQuestMonster(g, mon, guest);
        g.killCount7824 += 1;
        for (int32_t k = 0; k < 7; ++k) {
            uint32_t thr = g.nickTable[static_cast<size_t>(15 + k)];
            if (g.killCount7824 >= thr && g.killTitleFlags[k] == 0) {
                g.killTitleFlags[k] = 1;
                u3AddGetNickMsg(g, 15 + k, guest);
            }
        }
    } else if (mode == -1) {
        if (mon.field0e == 1) {
            g.petIdx7574 = -1;  // (u16)0xFFFF
            if (guest.calcHeroStat) {
                guest.log.push_back("calcHeroStat");
                guest.calcHeroStat();
            }
        }
    }
    mon.deathFrame84 = g.frame7cd4;
    mon.base.state = 2;
}

// DoT (0x18738): 8 slots; dano so nos slots 1 e 2 (r6==0,1).
void dotLoop(CombatGameU3 &g, CombatMonsterU3 &mon, int32_t monIdx) {
    uint16_t r6 = 0xFFFF;
    for (int32_t i = 0; i < 8; ++i) {
        uint16_t timer = u3DotTimer(mon, i);
        if (static_cast<int16_t>(timer) <= 0) {
            r6 = static_cast<uint16_t>(r6 + 1);
            continue;
        }
        if (r6 > 1) {
            u3SetDotTimer(mon, i, static_cast<uint16_t>(timer - 1));
            r6 = static_cast<uint16_t>(r6 + 1);
            continue;
        }
        // r6 == 0 ou 1: dano so se timer % 15 == 1
        int32_t t = static_cast<int16_t>(timer);
        if (t % 15 != 1) {
            u3SetDotTimer(mon, i, static_cast<uint16_t>(timer - 1));
            r6 = static_cast<uint16_t>(r6 + 1);
            continue;
        }
        uint16_t value = u3DotValue(mon, i);
        int32_t dmg = armIdiv(static_cast<int32_t>(value), t / 15 + 1);
        u3SetDotValue(mon, i,
                      static_cast<uint16_t>(static_cast<int32_t>(value) -
                                            dmg));
        combatAddEffNum(g.base, 0, static_cast<uint16_t>(monIdx),
                        static_cast<uint32_t>(dmg), 0,
                        static_cast<uint16_t>(static_cast<int16_t>(-40)), 0);
        uint32_t hp = mon.base.hp;
        mon.base.hp =
            (hp >= static_cast<uint32_t>(dmg))
                ? hp - static_cast<uint32_t>(dmg)
                : 0;
        u3SetDotTimer(mon, i, static_cast<uint16_t>(timer - 1));
        r6 = static_cast<uint16_t>(r6 + 1);
    }
}

// Scan monstro x monstro (0x18a32/0x18e12).
void monVsMonScan(CombatGameU3 &g, CombatMonsterU3 &attacker,
                  const CombatRect &atkRect, U3GuestCalls &guest,
                  CombatRng &rng) {
    int32_t count = static_cast<int32_t>(g.monsters.size());
    for (int32_t j = 0; j < count; ++j) {
        CombatMonsterU3 &target = g.monsters[static_cast<size_t>(j)];
        if (target.base.hp == 0) continue;
        if (target.field0e == attacker.field0e) continue;
        CombatRect b{static_cast<int32_t>(target.base.field1a),
                     static_cast<int32_t>(static_cast<int16_t>(
                         target.base.field1c)),
                     0, 0};
        if (u3IsInterRect(atkRect, b) == 0) continue;
        if (u3MonsterIsBeatable(target) == 0) continue;
        int32_t ret = monsterHitMonProc(g.base, attacker.base, target.base,
                                        static_cast<uint32_t>(j), rng);
        if (ret == 0) continue;
        if (static_cast<int16_t>(target.base.field34) > 1) continue;
        if (g.base.mode4854 < 0) continue;
        int32_t dx = armAbsU16(
            static_cast<int32_t>(target.base.field1a) -
            static_cast<int32_t>(attacker.base.field1a));
        int32_t dy = armAbsU16(
            static_cast<int32_t>(static_cast<int16_t>(
                target.base.field1c)) -
            static_cast<int32_t>(static_cast<int16_t>(
                attacker.base.field1c)));
        int32_t dir;
        if (static_cast<int16_t>(dy) < static_cast<int16_t>(dx)) {
            dir = (static_cast<int32_t>(target.base.field1a) <
                   static_cast<int32_t>(attacker.base.field1a))
                      ? 1
                      : 0;
        } else {
            dir = (static_cast<int32_t>(static_cast<int16_t>(
                       target.base.field1c)) >=
                   static_cast<int32_t>(static_cast<int16_t>(
                       attacker.base.field1c)))
                      ? 2
                      : 3;
        }
        if (guest.monsterSetAction) {
            guest.log.push_back("monsterSetAction");
            guest.monsterSetAction(target, 3, dir);
        }
    }
}

// Dispatch de acao (0x187ea): especial ou tabela; caminho do heroi + scan.
void actionDispatch(CombatGameU3 &g, CombatMonsterU3 &mon, int32_t monIdx,
                    U3GuestCalls &guest, CombatRng &rng, int32_t &hitFlag) {
    int32_t action = static_cast<int16_t>(mon.base.field34);
    bool special = false;
    if (action == 0x771) {
        if (mon.actionCount3e == 9) special = true;
    } else if (action == 0x4ba) {
        if (mon.actionCount3e == 7) special = true;
    } else if (action == 0x5e3) {
        if (mon.actionCount3e == 4) special = true;
    } else if (action == 0x710) {
        if (mon.actionCount3e == 8) special = true;
    }
    if (special) {
        bool handled = false;
        if (guest.monsterSpecialAction) {
            guest.log.push_back("monsterSpecialAction");
            handled = guest.monsterSpecialAction(mon, monIdx, action);
        }
        if (handled) return;  // proximo monstro
    }
    // Tabela de acao (0x187ea): byte [entry+5] decide
    std::array<uint8_t, 7> entry{};
    bool haveEntry = false;
    if (guest.actionTableEntry) {
        guest.log.push_back("actionTableEntry");
        entry = guest.actionTableEntry(monIdx,
                                       static_cast<int16_t>(mon.field3c),
                                       static_cast<int16_t>(mon.actionCount3e));
        haveEntry = true;
    }
    if (!haveEntry || entry[5] == 0) {
        mon.field74 += 1;
        return;
    }
    CombatRect atkRect;
    u3SetAttackRect(atkRect, entry.data(),
                    static_cast<int32_t>(mon.base.field1a),
                    static_cast<int32_t>(static_cast<int16_t>(
                        mon.base.field1c)),
                    static_cast<int32_t>(mon.field48),
                    201 - static_cast<int32_t>(
                              static_cast<int16_t>(mon.base.atkField)));
    // Caminho do heroi (0x18eba), so se skillIdx < 0
    if (g.base.skillIdx4894 < 0) {
        CombatRect heroRect{
            static_cast<int32_t>(g.base.field4890),
            static_cast<int32_t>(static_cast<int16_t>(g.base.field4892)),
            0, 0};
        if (u3IsInterRect(atkRect, heroRect) != 0) {
            int32_t atk = static_cast<int16_t>(mon.base.atkField);
            bool in200_299 =
                static_cast<uint16_t>(atk - 200) <= static_cast<uint16_t>(99);
            bool attack = false;
            if (in200_299) {
                attack = true;
            } else {
                // cooldown: (frame - lastHitFrame70) <= 1 pula o ataque
                uint32_t dt = g.frame7cd4 - mon.lastHitFrame70;
                if (dt > 1) attack = true;
            }
            if (attack) {
                int32_t dx = armAbsU16(
                    static_cast<int32_t>(g.base.field4890) -
                    static_cast<int32_t>(mon.base.field1a));
                int32_t dy = armAbsU16(
                    static_cast<int32_t>(static_cast<int16_t>(
                        g.base.field4892)) -
                    static_cast<int32_t>(static_cast<int16_t>(
                        mon.base.field1c)));
                int32_t dir;
                if (static_cast<int16_t>(dy) < static_cast<int16_t>(dx)) {
                    dir = (static_cast<int32_t>(g.base.field4890) <
                           static_cast<int32_t>(mon.base.field1a))
                              ? 1
                              : 0;
                } else {
                    dir = (static_cast<int32_t>(static_cast<int16_t>(
                               g.base.field4892)) >=
                           static_cast<int32_t>(static_cast<int16_t>(
                               mon.base.field1c)))
                              ? 2
                              : 3;
                }
                int32_t ret = monsterHitProc(g.base, mon.base, 1, rng);
                hitFlag = ret;
                if (ret != 0 && g.heroExists7d30 != 0 &&
                    g.base.mode4854 >= 0) {
                    if (guest.setHeroAction) {
                        guest.log.push_back("setHeroAction");
                        guest.setHeroAction(5, dir);
                    }
                }
                mon.lastHitFrame70 = g.frame7cd4;
                g.lockedTarget4998 = monIdx;
                g.lockTimer499c = 30;
            }
        }
    }
    // 0x18a22: mode == -1 -> scan monstro x monstro
    if (g.base.mode4854 == -1) {
        monVsMonScan(g, mon, atkRect, guest, rng);
    }
    mon.field74 += 1;
}

}  // namespace

// GameCanvas_procMonster (0x18580).
void u3ProcMonster(CombatGameU3 &g, U3GuestCalls &guest, CombatRng &rng) {
    int32_t hitFlag = 0;  // [sp+0x30]: ultimo monsterHitProc != 0 -> som
    // ---- Loop 1: retangulos de ataque (Game+0x2c84, 4 entradas) ----
    for (int32_t ri = 0; ri < 4; ++ri) {
        CombatAtkRect &r = g.atkRects[static_cast<size_t>(ri)];
        if (static_cast<int16_t>(r.timer00) <= 0) continue;
        int32_t ownerIdx = r.ownerIdx;
        if (ownerIdx < 0 ||
            ownerIdx >= static_cast<int32_t>(g.monsters.size())) {
            continue;  // o original nao checa; o modelo pula (ver MAPA §9.3)
        }
        CombatMonsterU3 &owner = g.monsters[static_cast<size_t>(ownerIdx)];
        uint16_t val = 0;
        if (guest.rectVal) {
            guest.log.push_back("rectVal");
            val = guest.rectVal(ownerIdx, r.field04);
        }
        if (r.type02 == 2) {
            uint16_t nx = (ri + 1 < 4)
                              ? g.atkRects[static_cast<size_t>(ri + 1)]
                                    .field0e
                              : g.rectSpill[0];
            uint16_t ny = (ri + 1 < 4)
                              ? g.atkRects[static_cast<size_t>(ri + 1)]
                                    .field10
                              : g.rectSpill[1];
            r.field0e = nx;
            r.field10 = ny;
            continue;
        }
        if (r.type02 == 1) {
            // perseguidor: so se atkField == 102
            if (static_cast<int16_t>(owner.base.atkField) != 102) continue;
            int32_t sdx = static_cast<int32_t>(g.base.field4890) -
                          static_cast<int32_t>(static_cast<int16_t>(
                              r.field0e));
            int32_t sdy = static_cast<int32_t>(static_cast<int16_t>(
                              g.base.field4892)) -
                          static_cast<int32_t>(static_cast<int16_t>(
                              r.field10));
            int32_t adx = armAbsU16(sdx);
            int32_t ady = armAbsU16(sdy);
            if (static_cast<int16_t>(r.timer00) == 1) {
                pursuitStep(r, adx, ady, sdx, sdy);
                continue;
            }
            if (ady <= 19 && adx <= 19 &&
                static_cast<int16_t>(r.counter06) == 0) {
                int32_t ret = monsterHitProc(g.base, owner.base, 0, rng);
                hitFlag = ret;
                if (ret != 0 && g.heroExists7d30 != 0) {
                    if (guest.setHeroAction) {
                        guest.log.push_back("setHeroAction");
                        guest.setHeroAction(5, 2);
                    }
                }
                g.lockedTarget4998 = ownerIdx;
                g.lockTimer499c = 30;
            }
            r.counter06 = static_cast<uint16_t>(r.counter06 + 1);
            if (static_cast<int16_t>(r.counter06) > 2) r.timer00 = 0;
            continue;
        }
        if (r.type02 != 0) continue;  // tipos 3+ nao fazem nada
        // tipo 0
        if (static_cast<int16_t>(r.timer00) == 1) {
            // 0x18c34: posicao alvo + checagem de acerto/limites
            uint16_t sumA = static_cast<uint16_t>(
                static_cast<uint32_t>(r.field08) + r.field0e);
            uint16_t sumB = static_cast<uint16_t>(
                static_cast<uint32_t>(r.field0a) + r.field10);
            r.counter06 = static_cast<uint16_t>(
                (static_cast<uint32_t>(r.counter06) + 1) % 6);
            int32_t dx = armAbsU16(
                static_cast<int32_t>(g.base.field4890) -
                static_cast<int32_t>(static_cast<int16_t>(sumA)));
            int32_t dy = armAbsU16(
                static_cast<int32_t>(static_cast<int16_t>(
                    g.base.field4892)) -
                static_cast<int32_t>(static_cast<int16_t>(sumB)));
            if (dx <= 29 && dy <= 29) {
                int32_t ret = monsterHitProc(g.base, owner.base, 0, rng);
                hitFlag = ret;
                if (ret != 0 && g.heroExists7d30 != 0) {
                    if (guest.setHeroAction) {
                        guest.log.push_back("setHeroAction");
                        guest.setHeroAction(5, 2);
                    }
                }
                combatAddEffData(g.base, 10,
                                 static_cast<uint16_t>(g.base.field4890),
                                 static_cast<uint16_t>(
                                     static_cast<int32_t>(static_cast<int16_t>(
                                         g.base.field4892)) -
                                     15));
                g.lockedTarget4998 = ownerIdx;
                g.lockTimer499c = 30;
                r.field04 = static_cast<int16_t>(r.field04 + 1);
                r.timer00 = 2;
            } else {
                int32_t sb = static_cast<int16_t>(sumB);
                bool clear = false;
                if (sb >= static_cast<int32_t>(static_cast<int16_t>(
                             g.rectBound1)) *
                             16) {
                    clear = true;
                } else if (sumA == 0) {
                    clear = true;
                } else if (sb >= static_cast<int32_t>(static_cast<int16_t>(
                                    g.rectBound0)) *
                                    16) {
                    clear = true;
                }
                if (clear) {
                    r.timer00 = 0;
                    setRectPrev(g, ri, 0);
                }
            }
            r.field0e = sumA;
            r.field10 = sumB;
            continue;
        }
        // timer != 1: contador (0x185f8)
        int32_t v1 = static_cast<int32_t>(val) - 1;
        if (static_cast<int32_t>(static_cast<int16_t>(r.counter06)) < v1) {
            r.counter06 = static_cast<uint16_t>(r.counter06 + 1);
        } else {
            // 0x18b34: timer e o anterior = 0
            r.timer00 = 0;
            setRectPrev(g, ri, 0);
        }
    }
    // ---- Loop 2: monstros ----
    int32_t count = static_cast<int32_t>(g.monsters.size());
    for (int32_t i = 0; i < count; ++i) {
        CombatMonsterU3 &mon = g.monsters[static_cast<size_t>(i)];
        uint16_t state = mon.base.state;
        if (state == 1) {
            // morrendo
            uint16_t t = mon.timer14;
            if (t > 14) {
                mon.timer14 = 15;
                deathBlock(g, mon, guest, rng);
            } else {
                t = static_cast<uint16_t>(t + 1);
                mon.timer14 = t;
                if (t == 7) {
                    combatAddEffData(g.base, 11,
                                     static_cast<uint16_t>(mon.base.field1a),
                                     static_cast<uint16_t>(
                                         static_cast<int32_t>(
                                             static_cast<int16_t>(
                                                 mon.base.field1c)) -
                                         15));
                }
                if (t == 15) {
                    deathBlock(g, mon, guest, rng);
                }
            }
            continue;
        }
        if (state == 3) {
            // renascendo
            uint16_t t = mon.timer14;
            if (t == 0) {
                mon.base.state = 0;
            } else {
                t = static_cast<uint16_t>(t - 1);
                mon.timer14 = t;
                if (t == 10) {
                    combatAddEffData(g.base, 12,
                                     static_cast<uint16_t>(mon.base.field1a),
                                     static_cast<uint16_t>(
                                         static_cast<int32_t>(
                                             static_cast<int16_t>(
                                                 mon.base.field1c)) -
                                         15));
                }
                if (t == 0) mon.base.state = 0;
            }
            continue;
        }
        if (state == 2) {
            // morto: renascer apos 450 quadros
            bool revive = false;
            if (g.base.mode4854 >= 0 && mon.field4c == 0 &&
                static_cast<int16_t>(mon.base.atkField) <= 99) {
                uint32_t dt = g.frame7cd4 - mon.deathFrame84;
                if (dt > 450) revive = true;
            }
            if (revive) {
                mon.base.state = 3;
                u3MonInitMonster(g, mon, guest);
            }
            continue;
        }
        // vivo
        uint16_t val = 0;
        if (guest.typeTableVal) {
            guest.log.push_back("typeTableVal");
            val = guest.typeTableVal(i, static_cast<int16_t>(mon.field3c));
        }
        if (guest.monsterSetTarget) {
            guest.log.push_back("monsterSetTarget");
            guest.monsterSetTarget(mon);
        }
        int32_t dx = armAbsU16(
            static_cast<int32_t>(mon.targetX42) -
            static_cast<int32_t>(mon.base.field1a));
        int32_t dy = armAbsU16(
            static_cast<int32_t>(mon.targetY44) -
            static_cast<int32_t>(static_cast<int16_t>(mon.base.field1c)));
        uint16_t newCount =
            static_cast<uint16_t>(mon.actionCount3e + 1);
        uint16_t storeCount = newCount;
        if (static_cast<int32_t>(mon.base.hp) <= 0) {
            // hp <= 0 (0x18aca)
            if (static_cast<int16_t>(newCount) >= static_cast<int16_t>(val)) {
                mon.base.state = 1;
                mon.timer14 = 1;
                storeCount = static_cast<uint16_t>(val - 1);
            }
        } else if (static_cast<int16_t>(u3DotTimer(mon, 0)) > 0) {
            // timer60 > 0 (0x18a80)
            if (static_cast<int16_t>(newCount) >= static_cast<int16_t>(val)) {
                storeCount = 0;
                if (static_cast<int16_t>(mon.base.field34) != 0) {
                    if (guest.monsterSetAction) {
                        guest.log.push_back("monsterSetAction");
                        guest.monsterSetAction(mon, 0, -1);
                    }
                }
            }
        } else {
            // timer60 <= 0
            if (static_cast<int16_t>(newCount) >= static_cast<int16_t>(val)) {
                // perto: procNewAction, zera o contador
                if (guest.monsterProcNewAction) {
                    guest.log.push_back("monsterProcNewAction");
                    guest.monsterProcNewAction(mon, static_cast<int16_t>(dx),
                                               static_cast<int16_t>(dy));
                }
                storeCount = 0;
            } else if (g.base.mode4854 < 0) {
                int32_t atk = static_cast<int16_t>(mon.base.atkField);
                bool in200_299 = static_cast<uint16_t>(atk - 200) <=
                                 static_cast<uint16_t>(99);
                if (in200_299 &&
                    static_cast<int16_t>(mon.base.field34) <= 3) {
                    if (guest.monsterProcNewAction) {
                        guest.log.push_back("monsterProcNewAction");
                        guest.monsterProcNewAction(
                            mon, static_cast<int16_t>(dx),
                            static_cast<int16_t>(dy));
                    }
                }
            } else {
                // mode >= 0: perto (0x18b2c / 0x18f96)
                if ((state == 0 || state == 6) && dx <= 79 && dy <= 79 &&
                    dx + dy <= 119) {
                    if (guest.monsterProcNewAction) {
                        guest.log.push_back("monsterProcNewAction");
                        guest.monsterProcNewAction(
                            mon, static_cast<int16_t>(dx),
                            static_cast<int16_t>(dy));
                    }
                }
            }
        }
        mon.actionCount3e = storeCount;
        dotLoop(g, mon, i);
        actionDispatch(g, mon, i, guest, rng, hitFlag);
    }
    if (hitFlag != 0) {
        if (guest.soundSetPlay) {
            guest.log.push_back("soundSetPlay");
            guest.soundSetPlay(0x19, 0x5a, 1);
        }
    }
}

}  // namespace destinia

// Fase 6 — combate nativo. Ver destinia_combat.h (enderecos e regras).
// Cada formula segue a desmontagem Thumb; os comentarios citam o endereco
// da instrucao original para conferir.
#include "destinia_combat.h"

namespace destinia {
namespace {

// Divisao __aeabi_idiv: trunca para zero (como / do C++ para int32, com
// protecao contra divisor zero, que o original nunca usa aqui).
int32_t armDiv(int32_t a, int32_t b) {
    if (b == 0) return 0;
    if (a == INT32_MIN && b == -1) return INT32_MIN;
    return a / b;
}
// Multiplicacao int32 com wrap (muls).
int32_t armMul(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) *
                                static_cast<uint32_t>(b));
}
uint16_t toU16(int32_t v) { return static_cast<uint16_t>(v & 0xFFFF); }
int16_t toS16(int32_t v) {
    const uint16_t u = toU16(v);
    return static_cast<int16_t>(u);
}
// (t/2) com arredondamento para cima nos negativos (o padrao ARM em
// getHitRate: (t + (t<0)) >> 1). Em C++ a divisao ja trunca para zero,
// que e o mesmo que ceil para negativos.
int32_t halfCeil(int32_t t) { return t / 2; }

bool in200Range(uint16_t v) {
    return static_cast<uint16_t>(v - 200) <= 99;
}

// Limiar de critico do monstro com +30% (0x134dc / 0x1321c): o original
// usa __aeabi_uidiv, ou seja, (3*crit) com wrap int32 dividido por 10
// SEM sinal, e soma com wrap. Para crit >= 0 e igual a conta comum.
uint32_t critThrBoost(int16_t critRate) {
    const uint32_t prod =
        static_cast<uint32_t>(3 * static_cast<int32_t>(critRate));
    const uint32_t boost = prod / 10u;
    return static_cast<uint32_t>(static_cast<int32_t>(critRate) +
                                 static_cast<int32_t>(boost));
}

}  // namespace

uint16_t CombatRng::next(uint32_t n) {
    state = state * 0x343FDull + 0x269EC3ull;
    const uint32_t lo = static_cast<uint32_t>(state & 0xFFFFFFFFull);
    return static_cast<uint16_t>((lo >> 16) % n);
}

int32_t combatHitRate(int32_t a, int32_t b, int32_t c, int32_t d) {
    const int32_t diff = d - b;
    const int32_t ad = diff < 0 ? -diff : diff;  // |diff| (diff != INT_MIN)
    const int32_t t = armMul(diff, ad);
    int32_t base = 100 - halfCeil(t);
    if (base < 0) base = 0;
    int32_t v = armDiv(armMul(a, 1000 - c), 1000);
    v = armDiv(armMul(v, base), 100);
    if (v < 0) v = 0;
    if (v > 1000) v = 1000;
    return toU16(v);
}

uint16_t combatMonsterAtkRanNum(uint16_t atkField, CombatRng &rng) {
    uint16_t r = static_cast<uint16_t>(rng.next(40) + 80);
    if (static_cast<uint16_t>(atkField - 200) <= 99) {
        const int32_t rem = atkField % 200;  // campo positivo: % == idivmod
        if (rem == 0) {
            r = static_cast<uint16_t>(rng.next(80) + 160);
        } else if (rem == 1) {
            r = static_cast<uint16_t>(rng.next(20) + 60);
        }
    }
    return r;
}

void combatAddEffNum(CombatGame &g, uint16_t a0, uint16_t a1, uint32_t a2,
                     uint32_t a3, uint16_t a4, uint32_t a5) {
    for (auto &s : g.effNum) {
        if (s.field0c == 0) {
            s.field04 = a5;
            s.field08 = a0;
            s.field0a = a1;
            s.field0c = 10;
            s.field10 = a2;
            s.field14 = a3;
            s.field16 = a4;
            return;
        }
    }
}

void combatAddEffData(CombatGame &g, uint16_t a0, uint16_t a1, uint16_t a2) {
    for (auto &s : g.effData) {
        if (s.field04 == 0) {
            s.field04 = 1;
            s.field08 = a0;
            s.field0a = 0;
            s.field0c = a1;
            // 0x11f94: tipo 11 guarda arg2-5.
            s.field0e = (a0 == 11) ? toU16(a2 - 5) : a2;
            return;
        }
    }
}

namespace {

// Aplica o dano final do heroHitProc (0x13860 em diante): acumulador,
// numero flutuante, HP do monstro, efeito de skill e valor de retorno.
// dmg e o dano ja com (100+acc28)%, reducao de 70% e multiplicador de rede;
// fp2 e o multiplicador que so alimenta o acumulado.
int heroApply(CombatGame &g, CombatMonster &mon, int32_t dmg, int32_t fp2,
              bool crit, uint32_t monsterIndex, uint32_t applyFlag) {
    const int32_t finalDmg = armDiv(armMul(fp2, dmg), 100);
    int32_t acc = toU16(finalDmg) + g.total48f4;
    if (acc > g.totalCap48f8) acc = g.totalCap48f8;
    g.total48f4 = toS16(acc);
    combatAddEffNum(g, 0, static_cast<uint16_t>(monsterIndex),
                    static_cast<uint32_t>(dmg), 0,
                    static_cast<uint16_t>(-40), crit ? 1 : 0);
    mon.hp = dmg < 0 ? mon.hp
                     : (mon.hp > static_cast<uint32_t>(dmg)
                            ? mon.hp - static_cast<uint32_t>(dmg)
                            : 0);
    if (applyFlag != 0 && g.skillIdx4894 >= 0 &&
        g.skillIdx4894 < 13) {
        const uint8_t *sk = &g.skillData[7 * g.skillIdx4894];
        if (sk[2] != 0 && sk[2] == 1) {
            mon.field62 = 75;
            mon.dmgShown = toU16(dmg);
        }
    }
    if (dmg <= 0) return 0;
    if (mon.state == 6 || mon.state == 0) mon.state = 4;
    return crit ? 2 : 1;
}

}  // namespace

int heroHitProc(CombatGame &g, CombatMonster &mon, uint32_t monsterIndex,
                uint32_t applyFlag, CombatRng &rng) {
    // Variancia do dano (0x13626/0x13996/0x13a62).
    uint16_t fp = 0;
    if (g.atkKind4886 == 0) {
        fp = static_cast<uint16_t>(rng.next(81) + 160);
    } else if (g.atkKind4886 == 1) {
        fp = static_cast<uint16_t>(rng.next(21) + 60);
    } else {
        fp = static_cast<uint16_t>(rng.next(41) + 70);
    }
    // Defesa com debuff (0x1363a-0x13660).
    uint16_t defv = mon.def;
    if (mon.debuffTimer > 0) {
        defv = toU16(armDiv(armMul(defv, 100 - mon.defDebuffPct), 100));
    }
    // Acerto (0x13662-0x13680): skill ativa sempre acerta (1000).
    const uint16_t roll = rng.next(1000);
    int32_t hitRate = 1000;
    if (g.skillIdx4894 < 0) {
        hitRate = combatHitRate(g.field48cc, g.field48fa, mon.eva,
                                mon.level);
    }
    if (hitRate < roll) {
        // Erro (0x13848): fp2 sem bonus, dano 0.
        const int32_t fp2 = toU16(armDiv(g.field48d2, 10));
        return heroApply(g, mon, 0, fp2, false, monsterIndex, applyFlag);
    }
    // Dano base (0x13682-0x136a6): variancia% * max(0, atk - 2*def/5).
    int32_t base = g.heroAtk48c8 + armDiv(armMul(defv, 2), -5);
    if (base < 0) base = 0;
    int32_t dmg = armDiv(armMul(fp, base), 100);
    if (dmg <= 0) dmg = 1;

    uint16_t acc20 = 0, acc28 = 0, acc2c = 0, acc30 = 0, acc34 = 0;
    bool crit = false;
    if (applyFlag != 0) {
        // Efeito da skill (0x136b6-0x136ec).
        if (g.skillIdx4894 >= 0 && g.skillIdx4894 < 13) {
            const uint8_t *sk = &g.skillData[7 * g.skillIdx4894];
            if (sk[1] == 0) {
                dmg = armDiv(armMul(dmg, sk[3]), 10);
            }
        } else if (g.skillIdx4894 < 0) {
            if (g.atkKind4886 > 0 && g.field4896 == 8) {
                dmg = dmg * 2;  // 0x139d8-0x139ee
            }
        }
        // Dano dobrado por buff (0x136ec-0x13700).
        if (g.doubleFlag4990 != 0) {
            dmg = dmg * 2;
            mon.timer60 = 30;
        }
        // Loop de equipamento (0x13702-0x13778): 28 entradas de 3 bytes.
        // A tabela tem 3 registros de 84 bytes (0..2); atkKind >= 3 nunca
        // ocorre no jogo (seletor de tipo de ataque) — nesse caso o
        // original leria alem da tabela; aqui o loop e pulado.
        const uint8_t *rec = g.atkKind4886 < 3
                                 ? &g.attrUp[84 * g.atkKind4886]
                                 : nullptr;
        for (int i = 0; i < 28 && rec != nullptr; ++i) {
            const uint8_t b1 = g.equip489e[i];
            if (b1 == 0) continue;
            const uint8_t b0 = rec[3 * i];
            if (b0 == 0) continue;
            if (b0 == 1) {
                acc20 = toU16(acc20 + b1 * rec[3 * i + 2]);
                continue;
            }
            if (b0 == 10) {
                if (g.doubleFlag4990 != 0) {
                    acc28 = toU16(acc28 + b1 * rec[3 * i + 2]);
                }
                continue;
            }
            // 0x1373e: o byte da tabela tem que ser igual a skillIdx
            // (s16); com skillIdx negativo ou > 255 nunca e igual.
            if (rec[3 * i + 1] != g.skillIdx4894) continue;
            const uint32_t t = (b0 - 5) & 0xFF;
            if (t > 4) continue;
            switch (t) {
                case 0:  // tipo 5
                    acc28 = toU16(acc28 + b1 * rec[3 * i + 2]);
                    break;
                case 1:  // tipo 6: bonus de critico
                    acc30 = toU16(acc30 + b1 * rec[3 * i + 2]);
                    break;
                case 2:  // tipo 7
                    acc2c = toU16(acc2c + b1 * rec[3 * i + 2]);
                    break;
                case 3:  // tipo 8: temporizador do monstro
                    mon.timer60 = 30;
                    break;
                case 4:  // tipo 9
                    acc34 = toU16(acc34 + b1 * rec[3 * i + 2]);
                    break;
            }
        }
        // Critico (0x13778-0x137c8): roll < 10*acc30 + critBase.
        const uint16_t roll2 = rng.next(1000);
        if (roll2 < 10 * acc30 + g.critBase48d0) {
            dmg = dmg * 2;
            if (g.mode4854 < 0) {
                dmg = armDiv(armMul(dmg, g.netMult244), 100);
            }
            acc2c = toU16(acc2c + acc34);
            acc28 = toU16(acc28 + acc20);
            crit = true;
        }
        // Bonus de profissao (0x13a74): 20% quando field4982 != 0.
        if (g.field4982 != 0) {
            const uint16_t roll3 = rng.next(100);
            if (roll3 <= 19) {
                switch (g.job75a0) {
                    case 0:
                        mon.timer60 = toU16(3 * g.level75a2 + 15);
                        break;
                    case 1:
                        mon.field66 = 150;
                        mon.field56 = toU16(2 * g.level75a2 + 5);
                        break;
                    case 2:
                        mon.debuffTimer = 150;
                        mon.defDebuffPct = toU16(2 * g.level75a2 + 5);
                        break;
                    case 3:
                        mon.timer60 =
                            toU16(3 * g.level75a2 + 10 + acc2c);
                        break;
                    default:
                        break;
                }
            }
        }
    }
    // Montagem final (0x137d6-0x13860).
    const int32_t fp2 = toU16(acc2c + armDiv(g.field48d2, 10));
    dmg = armDiv(armMul(dmg, acc28 + 100), 100);
    if (dmg > 0) {
        // Reducao de 70% (0x13804-0x1381a).
        if (in200Range(mon.atkField) && g.field4a7c != 0) {
            dmg = (7 * dmg > 9) ? armDiv(armMul(7, dmg), 10) : 1;
        }
        // Multiplicador de rede (0x1381c-0x13846).
        if (dmg > 1 && ((g.mode4854 >> 15) & 1) != 0) {
            dmg = armDiv(armMul(dmg, g.netMult246), 100);
        }
    }
    return heroApply(g, mon, dmg, fp2, crit, monsterIndex, applyFlag);
}

namespace {

// Parte comum de monsterHitProc depois do acerto (0x13398 em diante).
int monsterApply(CombatGame &g, CombatMonster &mon, int32_t dmg, int sl,
                 uint32_t applyFlag, CombatRng &rng) {
    if (dmg != 0 && g.field4974 != 0) {
        dmg = (7 * dmg > 9) ? armDiv(armMul(7, dmg), 10) : 1;
    }
    if (dmg > 1 && g.mode4854 < 0) {
        dmg = armDiv(armMul(dmg, g.netMult246), 100);
    }
    combatAddEffNum(g, 1, 0, static_cast<uint32_t>(dmg), 0,
                    static_cast<uint16_t>(-40), static_cast<uint32_t>(sl));
    int32_t acc = g.total48f4 - dmg;
    if (acc < 0) acc = 0;
    g.total48f4 = toS16(acc);
    if (applyFlag != 0) {
        if (mon.atkField == 100 || mon.atkField == 101) {
            const int16_t want = (mon.atkField == 100) ? 0x773 : 0x4b9;
            if (mon.field34 == want) {
                combatAddEffData(g, 8, static_cast<uint16_t>(g.field4890),
                                 toU16(g.field4892 - 15));
            } else {
                combatAddEffData(g, rng.next(7),
                                 static_cast<uint16_t>(g.field4890),
                                 toU16(g.field4892 - 15));
            }
        } else {
            combatAddEffData(g, rng.next(7),
                             static_cast<uint16_t>(g.field4890),
                             toU16(g.field4892 - 15));
        }
    } else {
        combatAddEffData(g, rng.next(7),
                         static_cast<uint16_t>(g.field4890),
                         toU16(g.field4892 - 15));
    }
    return dmg > 0 ? 1 : 0;
}

// Critico do monstro + tabela de skill (0x134dc-0x13594).
int monsterCritCheck(CombatGame &g, CombatMonster &mon, int32_t dmg,
                     uint32_t applyFlag, CombatRng &rng) {
    uint32_t thr = static_cast<uint16_t>(mon.critRate);
    const uint16_t roll2 = rng.next(1000);
    if (in200Range(mon.atkField) && g.field4a88 != 0) {
        thr = critThrBoost(mon.critRate);
    }
    int sl = 0;
    if (thr > roll2) {
        sl = 1;
        if (g.mode4854 < 0) {
            dmg = armDiv(armMul(dmg, g.netMult244), 100);
        }
    }
    if (in200Range(mon.atkField) && g.field4a38 >= 0 &&
        g.field4a38 < 13) {
        const uint8_t b = g.monsterSkillTable[7 * g.field4a38 + 2];
        if (b == 0) {
            g.field4960 = 30;
        } else if (b == 1) {
            g.field4962 = 75;
            g.field4952 = toU16(dmg);
        }
    }
    return monsterApply(g, mon, dmg, sl, applyFlag, rng);
}

}  // namespace

int monsterHitProc(CombatGame &g, CombatMonster &mon, uint32_t applyFlag,
                   CombatRng &rng) {
    if (g.field498c != 0) return 0;  // 0x132d0-0x132e8
    const uint16_t ran = combatMonsterAtkRanNum(mon.atkField, rng);
    uint16_t atk = mon.atk;
    if (in200Range(mon.atkField) && g.field4a82 != 0) {
        atk = toU16(atk + armDiv(armMul(3, atk), 10));  // +30%
    }
    int32_t atkS = atk + armDiv(armMul(g.field48ca, 2), -5);
    if (atkS < 0) atkS = 0;
    int32_t dmg = toU16(armDiv(armMul(atkS, ran), 100));
    if (dmg == 0) dmg = 1;
    const uint16_t roll = rng.next(1000);
    // Acerto (0x13348-0x13392): faixa [200,299] + skill >= 0 = garantido.
    bool hit = true;
    if (in200Range(mon.atkField) && g.field4a38 >= 0) {
        hit = true;  // 1000 >= roll sempre
    } else {
        const int32_t hr = combatHitRate(mon.field2c, mon.level,
                                         g.field48ce, g.field48fa);
        hit = hr >= roll;
    }
    if (!hit) dmg = 0;
    if (in200Range(mon.atkField) && g.field4a38 >= 0) {
        // 0x13386-0x13392 / 0x1340a: casos por faixa de atkField.
        if (static_cast<uint16_t>(mon.atkField - 100) <= 99) {
            if (applyFlag == 0) {
                return monsterApply(g, mon, dmg, 0, applyFlag, rng);
            }
            if (mon.atkField == 100 || mon.atkField == 101) {
                const int16_t want =
                    (mon.atkField == 100) ? 0x773 : 0x4b9;
                if (mon.field34 == want) {
                    dmg = 3 * dmg;
                    return monsterApply(g, mon, dmg, 0, applyFlag, rng);
                }
            }
            return monsterApply(g, mon, dmg, 0, applyFlag, rng);
        }
        if (static_cast<int16_t>(mon.atkField) > 299) {
            return monsterApply(g, mon, dmg, 0, applyFlag, rng);
        }
        return monsterCritCheck(g, mon, dmg, applyFlag, rng);
    }
    if (static_cast<uint16_t>(mon.atkField - 100) <= 99) {
        if (applyFlag == 0) {
            return monsterApply(g, mon, dmg, 0, applyFlag, rng);
        }
        if (mon.atkField == 100 || mon.atkField == 101) {
            const int16_t want = (mon.atkField == 100) ? 0x773 : 0x4b9;
            if (mon.field34 == want) {
                dmg = 3 * dmg;
                return monsterApply(g, mon, dmg, 0, applyFlag, rng);
            }
        }
        return monsterApply(g, mon, dmg, 0, applyFlag, rng);
    }
    if (static_cast<int16_t>(mon.atkField) > 299) {
        return monsterApply(g, mon, dmg, 0, applyFlag, rng);
    }
    return monsterCritCheck(g, mon, dmg, applyFlag, rng);
}

int monsterHitMonProc(CombatGame &g, CombatMonster &attacker,
                      CombatMonster &target, uint32_t targetIndex,
                      CombatRng &rng) {
    const uint16_t ran = combatMonsterAtkRanNum(attacker.atkField, rng);
    uint16_t fp = attacker.atk;
    if (in200Range(attacker.atkField) && g.field4a82 != 0) {
        fp = toU16(fp + armDiv(armMul(3, fp), 10));  // +30%
    }
    const uint16_t roll = rng.next(1000);
    int32_t hitRate = 1000;
    if (!(in200Range(attacker.atkField) && g.field4a38 >= 0)) {
        hitRate = combatHitRate(attacker.field2c, attacker.level,
                                target.eva, target.level);
    }
    int32_t dmg = 0;
    if (hitRate >= roll) {
        dmg = fp + armDiv(armMul(target.def, 2), -5);
        if (dmg < 0) dmg = 0;
        dmg = armDiv(armMul(dmg, ran), 100);
        if (dmg <= 0) dmg = 1;
    }
    // Critico (0x13132-0x1316e): limiar = critRate (+30% se faixa+flag).
    uint32_t thr = static_cast<uint16_t>(attacker.critRate);
    if (in200Range(attacker.atkField) && g.field4a88 != 0) {
        thr = critThrBoost(attacker.critRate);
    }
    const uint16_t roll2 = rng.next(1000);
    int sl = 0;
    if (thr > roll2) {  // comparacao sem sinal
        dmg = dmg * 2;
        if (g.mode4854 < 0) {
            dmg = armDiv(armMul(dmg, g.netMult246), 100);
        }
        sl = 1;
    }
    // Tabela de skill do monstro (0x13170-0x131aa).
    if (in200Range(attacker.atkField) && g.field4a38 >= 0 &&
        g.field4a38 < 13) {
        const uint8_t b = g.monsterSkillTable[7 * g.field4a38 + 2];
        if (b == 0) {
            target.timer60 = 30;
        } else if (b == 1) {
            target.field62 = 75;
            target.dmgShown = toU16(dmg);
        }
    }
    if (dmg > 1 && g.mode4854 < 0) {
        dmg = armDiv(armMul(dmg, g.netMult246), 100);
    }
    combatAddEffNum(g, 0, static_cast<uint16_t>(targetIndex),
                    static_cast<uint32_t>(dmg), 0,
                    static_cast<uint16_t>(-40),
                    static_cast<uint32_t>(sl));
    target.hp = dmg < 0 ? target.hp
                        : (target.hp > static_cast<uint32_t>(dmg)
                               ? target.hp - static_cast<uint32_t>(dmg)
                               : 0);
    combatAddEffData(g, rng.next(7),
                     static_cast<uint16_t>(target.field1a),
                     toU16(target.field1c - 15));
    return dmg != 0 ? 1 : 0;
}

}  // namespace destinia

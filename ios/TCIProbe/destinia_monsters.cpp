// Update 4 — monstros e IA nativos. Ver destinia_monsters.h.
//
// Translacao da desmontagem Thumb (u4-work/*.ann.txt). Onde o MAPA-U4.md
// resume, o .ann.txt manda: cada bloco abaixo cita o endereco que o
// justifica. Aritmetica ARM reproduzida: u16/s16, idiv (trunca para
// zero), divisoes sem sinal, multiplicacao int32 com wrap.
#include "destinia_monsters.h"

#include <algorithm>
#include <cstdlib>

namespace destinia {

uint16_t MonsterRng::next(uint32_t n) {
    state = state * 0x343FDull + 0x269EC3ull;
    const uint32_t lo = static_cast<uint32_t>(state & 0xFFFFFFFFull);
    return static_cast<uint16_t>((lo >> 16) % n);
}

namespace {

int16_t s16(int32_t v) {
    const uint16_t u = static_cast<uint16_t>(v & 0xFFFF);
    return static_cast<int16_t>(u >= 0x8000 ? static_cast<int32_t>(u) - 0x10000
                                            : u);
}

uint16_t u16(int32_t v) { return static_cast<uint16_t>(v & 0xFFFF); }

int32_t idiv(int32_t a, int32_t b) {
    // __aeabi_idiv: trunca para zero; o divisor nunca e 0 aqui.
    const int32_t q = std::abs(a) / std::abs(b);
    return (a < 0) != (b < 0) ? -q : q;
}

// (x << 15) >> 16 em u32 (padrao do compilador para (x*3)/2 com x u16):
// ((x*3) << 15) >> 16 com wrap de 32 bits.
uint32_t shl15shr16(uint32_t v) {
    return (static_cast<uint32_t>(v << 15)) >> 16;
}

uint32_t shl17shr16(uint32_t v) {
    return (static_cast<uint32_t>(v << 17)) >> 16;
}

// (a - b) em u16, como o original faz com ldrh + subs + lsls/lsrs.
uint16_t u16diff(uint32_t a, uint32_t b) {
    return static_cast<uint16_t>((a - b) & 0xFFFFu);
}

// Fator de chance de skill dos chefes: idiv de
// (s16(clock) - 60 - s16(lastSkill), 2). Os operandos sao lidos com
// ldrsh (meia-palavra com sinal): com clock pequeno (< 60) o valor e
// NEGATIVO, e a skill nao dispara — u16 sem sinal daria um valor
// enorme e dispararia sempre (0x3da64-76 e similares).
inline int s16u(uint32_t v) { return static_cast<int16_t>(v & 0xFFFFu); }

int skillChance(uint32_t clock, uint32_t lastSkill) {
    return idiv(s16u(clock) - 60 - s16u(lastSkill), 2);
}

void setActionDirect(MonsterState &mon, int action, int dir) {
    // Monster_setActionD 0x3d77c.
    mon.action = s16(action);
    if (dir >= 0) mon.dir = s16(dir);
    mon.frame = s16(action);
    mon.actionCounter = 0;
}

}  // namespace

void monsterSetActionD(MonsterState &mon, int action, int dir) {
    setActionDirect(mon, action, dir);
}

bool MonsterGame::mapCheck(int x, int y) const {
    if (mapCheckProvider) return mapCheckProvider(mapCheckContext, x, y);
    for (const auto &p : mapCheckFree) {
        if (p.first == x && p.second == y) return true;
    }
    return false;
}

void MonsterGame::mapMoveCheck(int idx, int mode, int dirFlag, int vel) {
    // Stub de mapMoveCheck2 (0x1439c): o original move (x, y) com
    // colisao; aqui aplica o deslocamento no eixo indicado e registra
    // a chamada. dirFlag 0 -> eixo x, 2 -> eixo y.
    moveLog.push_back(MoveCall{idx, mode, dirFlag, vel});
    if (idx < 0 || idx >= static_cast<int>(mons.size())) return;
    MonsterState &mon = mons[static_cast<size_t>(idx)];
    if (dirFlag == 2) {
        mon.pixY = s16(mon.pixY + vel);
    } else {
        mon.pixX = s16(mon.pixX + vel);
    }
}

int monsterSetAction(MonsterGame &, MonsterState &mon, int action,
                     int dir) {
    // Monster_setAction 0x3d78c. Traducao direta da desmontagem:
    //  - dir < 0: mantem a direcao atual (0x3d812).
    //  - tipo <= 99: quadro = acao*2 se acao <= 3, senao quadro = acao
    //    (0x3d79e-808); se dir != 2, quadro++; se dir e 0/1, [0x48] =
    //    dir; senao, se acao == 3, quadro++ de novo.
    //  - tipo 100-199: quadro = acao; se acao == 3: tipo 101 usa
    //    2 (dir 2), 4 (dir 3) ou 3 ([0x48] = dir); demais usam 2.
    //  - tipo 200-299: [0x48] = 1 para acao <= 87 e dir 1; senao 0; remapeia a acao ANTES de guardar:
    //    1 -> quadro 12, acao 3; 2 -> 24, acao 6; 3 -> 20, acao 5;
    //    0 -> quadro 8; 4..87 -> quadro acao*4; > 87 -> quadro acao.
    //    Se acao (remapeada) <= 87 e dir != 1, quadro += dir.
    //  - tipo > 299: quadro nao muda.
    //  - fim comum: [0x3a] = dir; [0x34] = acao; [0x3e] = 0.
    if (dir < 0) dir = mon.dir;
    else mon.dir = s16(dir);
    const int t = mon.type;  // ldrh + sign-extend (tipo e u16)
    if (t <= 99) {
        int frame;
        if (action <= 3) {
            frame = action * 2;
        } else {
            frame = action;
        }
        if (dir != 2) {
            frame = u16(frame + 1);
            if (dir == 0 || dir == 1) {
                mon.dirH = static_cast<uint32_t>(dir);
            } else if (action == 3) {
                frame = u16(frame + 1);
            }
        }
        mon.frame = s16(frame);
    } else if (t <= 199) {
        mon.frame = s16(action);
        if (action == 3) {
            if (t == 101) {
                if (dir == 2) {
                    mon.frame = 2;
                } else if (dir == 3) {
                    mon.frame = 4;
                } else {
                    mon.dirH = static_cast<uint32_t>(dir);
                    mon.frame = 3;
                }
            } else {
                mon.frame = 2;
            }
        }
    } else if (t <= 299) {
        mon.dirH = (action <= 87 && dir == 1);
        int frame;
        if (action == 1) {
            frame = 12;
            action = 3;
        } else if (action == 2) {
            frame = 24;
            action = 6;
        } else if (action == 3) {
            frame = 20;
            action = 5;
        } else if (action == 0) {
            frame = 8;
        } else if (action <= 87) {
            frame = action * 4;
        } else {
            frame = action;
        }
        if (action <= 87 && dir != 1) {
            // 0x3d81c-824: quadro = quadro + dir (dir pode ser -1? nao:
            // dir ja foi normalizado acima; dir == 1 sai pelo beq).
            frame = u16(frame + dir);
        }
        mon.frame = s16(frame);
    }
    mon.dir = s16(dir);
    mon.action = s16(action);
    mon.actionCounter = 0;
    return 0;
}

void monsterSetDir(MonsterState &mon, int x, int y) {
    // Monster_setDir 0x3d8b0: [0x3a] = 2/3 (vertical), [0x48] = 0/1
    // (horizontal). Igual nao muda nada.
    if (mon.pixY > y) {
        mon.dir = 2;
    } else if (mon.pixY < y) {
        mon.dir = 3;
    }
    if (mon.pixX > x) {
        mon.dirH = 0;
    } else if (mon.pixX < x) {
        mon.dirH = 1;
    }
}

bool monsterIsBeatable(const MonsterState &mon) {
    // Monster_isBeatable 0x3d868.
    const int t = mon.type;
    if (t == 5 || t == 8) {
        return u16(mon.frame - 9) > 1;  // nao nos quadros 9-10
    }
    if (t == 9) return mon.frame < 9;
    if (t == 506) return false;
    return true;
}

void monsterSetTarget(MonsterGame &g, MonsterState &mon, int selfIndex) {
    // Monster_setTarget 0x3d8ec. Os 3 args do original sao ignorados.
    // Correcao ao mapa (§7.3): no modo -1 o alvo e a posicao PIXEL
    // ([0x1a]/[0x1c]) do monstro achado, nao a tile.
    const int mode = g.mode;
    if (mode == -1) {
        int achado = -1;
        for (int i = 0; i < g.count && i < static_cast<int>(g.mons.size());
             ++i) {
            const MonsterState &o = g.mons[static_cast<size_t>(i)];
            if (o.timer == 0 && o.group != mon.group) achado = i;
        }
        if (achado >= 0) {
            const MonsterState &o = g.mons[static_cast<size_t>(achado)];
            mon.tgtX = o.pixX;
            mon.tgtY = o.pixY;
            return;
        }
        // Sem achado: cai no mesmo caminho de "sem alvo" abaixo, com
        // a checagem de grupo (0x3d914) — a desmontagem compartilha o
        // bloco; na pratica o grupo == 1 tambem da -10000.
        (void)selfIndex;
    } else if ((u16(mode - 1) <= 8) || mon.group == 1 || g.f498c != 0 ||
               g.f4994 != 0 || g.f4876 != 0) {
        mon.tgtX = -10000;
        mon.tgtY = -10000;
        return;
    }
    if (mode == -1) {
        // Veio do modo -1 sem achado: o bloco compartilhado (0x3d914)
        // testa grupo == 1 e as flags antes de apontar para o heroi.
        if (mon.group == 1 || g.f498c != 0 || g.f4994 != 0 ||
            g.f4876 != 0) {
            mon.tgtX = -10000;
            mon.tgtY = -10000;
            return;
        }
    }
    mon.tgtX = g.heroX;
    mon.tgtY = g.heroY;
}


// ------------------------------------------------------------------
// Monster_procSkill 0x3f104. Traducao direta da desmontagem; os
// retornos "estranhos" do tipo 6 sao os da desmontagem, nao os do mapa:
//  - d fora de 70..99 -> setActionD(14), retorna 1 (0x3f5a2);
//  - cooldown de spawn (<= 45) -> retorna 1 sem spawn (0x3f46e-476);
//  - alvo negativo -> retorna 1 sem spawn (0x3f520).
// O slot de invocacao testa [0x0a] == 506 e estado 2 (0x3f4c8-4d8).
// Tipo 9 (morte por skill): o trio getGainExp/gainExpProc/
// checkQuestMonster/dropItem e o stub do MonsterGame (U3).
// ------------------------------------------------------------------
namespace {

bool procSkillGeneric(MonsterGame &g, MonsterState &mon, MonsterRng &rng,
                      int d, int dir, int maxDist, int maxRoll,
                      bool needState4, bool setLastAction) {
    if (needState4 && mon.state != 4) return false;
    if (d > maxDist) return false;
    if (rng.next(100) > static_cast<uint16_t>(maxRoll)) return false;
    // [0x74] - [0x7c] > 75, comparacao sem sinal (0x3f1a0-1a4).
    if (mon.clock - mon.lastSkill <= 75u) return false;
    monsterSetAction(g, mon, 9, dir);
    if (setLastAction) mon.lastAction = mon.clock;
    mon.lastSkill = mon.clock;
    return true;
}

}  // namespace

int monsterProcSkill(MonsterGame &g, MonsterState &mon, MonsterRng &rng,
                     int dx, int dy, int dir) {
    const int d = u16(std::max(dx, dy));  // 0x3f11a-124: max, depois u16
    const int t = mon.type;
    switch (t) {
        case 0: {
            // 0x3f356: quadro 10; [0x48] = 0; d <= 29 -> setActionD(12),
            // senao estado 0. Retorna 1 nos dois casos.
            if (mon.frame != 10) return 0;
            mon.dirH = 0;
            if (d <= 29) {
                setActionDirect(mon, 12, dir);
            } else {
                mon.state = 0;
            }
            return 1;
        }
        case 1:
        case 2:
        case 3:
        case 7: {
            // 0x3f1f0: estado 4, d <= 59, getRandom <= 9, cooldown > 75.
            if (procSkillGeneric(g, mon, rng, d, dir, 59, 9, true, true)) {
                return 1;
            }
            return 0;
        }
        case 4: {
            // 0x3f3a4: quadro 11; [0x48] = 0; d <= 39 -> ataque 2,
            // senao estado 0. Retorna 1 nos dois casos.
            if (mon.frame != 11) return 0;
            mon.dirH = 0;
            if (d <= 39) {
                monsterSetAction(g, mon, 2, dir);
            } else {
                mon.state = 0;
            }
            return 1;
        }
        case 5:
        case 8: {
            // 0x3f2c8: quadros 9..12.
            if (u16(mon.frame - 9) <= 3) {
                if (mon.frame <= 10) {
                    // Teleporte: sonda 4 posicoes ao redor do alvo
                    // (0x3f2e2-348). candX = tgtX - ((i&1)*2-1) *
                    // ([0x48]*40-20); candY = tgtY + (1-(i>>1)*2) *
                    // ([0x3a]*40-100). Na 1a livre (mapCheck != 0),
                    // teleporta para la. De qualquer forma, acao 11.
                    for (int i = 0; i < 4; ++i) {
                        const int32_t ox =
                            ((i & 1) * 2 - 1) *
                            (static_cast<int32_t>(mon.dirH) * 40 - 20);
                        const int32_t oy =
                            (1 - (i >> 1) * 2) *
                            (static_cast<int32_t>(mon.dir) * 40 - 100);
                        const int cx = s16(mon.tgtX - ox);
                        const int cy = s16(mon.tgtY + oy);
                        if (g.mapCheck(cx, cy)) {
                            mon.pixX = s16(cx);
                            mon.pixY = s16(cy);
                            break;
                        }
                    }
                    monsterSetAction(g, mon, 11, dir);
                    return 1;
                }
                monsterSetAction(g, mon, 2, dir);
                mon.lastAction = mon.clock;
                return 1;
            }
            // Longo alcance (0x3f418): 71 <= d <= 129, rand <= 14,
            // cooldown > 75; so [0x7c] e atualizado.
            if (d >= 71 && d <= 129 && rng.next(100) <= 14 &&
                mon.clock - mon.lastSkill > 75u) {
                monsterSetAction(g, mon, 9, dir);
                mon.lastSkill = mon.clock;
                return 1;
            }
            return 0;
        }
        case 6: {
            // 0x3f216: quadro 12 -> setActionD(13) e vai DIRETO ao
            // spawn (0x3f52c -> 0x3f478, sem checar distancia nem
            // cooldown); quadro 13 -> checa distancia/cooldown;
            // demais -> 0.
            const bool from12 = (mon.frame == 12);
            if (from12) {
                setActionDirect(mon, 13, dir);
            } else if (mon.frame != 13) {
                return 0;
            }
            if (!from12) {
                // d fora de 70..99 -> setActionD(14), retorna 1.
                if (d < 70 || d > 99) {
                    setActionDirect(mon, 14, dir);
                    return 1;
                }
                if (mon.clock - mon.lastSpawn <= 45u) return 1;
            }
            if (mon.tgtX < 0 || mon.tgtY < 0) return 1;
            mon.lastSpawn = mon.clock;
            // Acha um slot tipo 506 em estado 2; senao usa mons[count]
            // e count++ (0x3f488-528).
            int slot = -1;
            for (int i = 0; i < g.count &&
                            i < static_cast<int>(g.mons.size());
                 ++i) {
                const MonsterState &o = g.mons[static_cast<size_t>(i)];
                if (o.type == 506 && o.state == 2) {
                    slot = i;
                    break;
                }
            }
            bool grew = false;
            if (slot < 0) {
                slot = g.count;
                grew = true;
            }
            if (slot >= static_cast<int>(g.mons.size())) {
                g.mons.resize(static_cast<size_t>(slot) + 1);
            }
            MonsterState &novo = g.mons[static_cast<size_t>(slot)];
            novo = mon;  // memcpy 0x88
            novo.type = 506;
            novo.pixX = mon.tgtX;
            novo.pixY = s16(mon.tgtY + 10);
            setActionDirect(novo, 15, dir);
            if (grew) g.count = slot + 1;
            return 1;
        }
        case 9: {
            // 0x3f266: quadros 9-10 -> MORRE com recompensa; senao,
            // HP < maxHp/3 e rand <= 19 -> acao 9.
            if (u16(mon.frame - 9) <= 1) {
                monsterSetAction(g, mon, 0, dir);
                mon.timer = 15;
                mon.deathFrame = g.frame;
                mon.hp = 0;
                mon.state = 2;
                if (g.mode == 0) {
                    const int exp = g.gainExpValue;  // getGainExp(mon)
                    g.expGranted += static_cast<uint32_t>(exp);
                    g.questChecked = true;           // checkQuestMonster
                    g.dropCalled = true;             // dropItem(x, y, mon)
                    g.dropX = mon.pixX;
                    g.dropY = mon.pixY;
                }
                return 1;
            }
            if (mon.hp < mon.maxHp / 3 && rng.next(100) <= 19) {
                monsterSetAction(g, mon, 9, dir);
                return 1;
            }
            return 0;
        }
        case 10:
        case 12:
        case 14:
            return 0;
        case 11:
        case 13:
        case 15:
        case 16:
        case 17:
        case 18:
        case 19: {
            // 0x3f18a: d <= 74, rand <= 29, cooldown > 75.
            if (procSkillGeneric(g, mon, rng, d, dir, 74, 29, false,
                                 true)) {
                return 1;
            }
            return 0;
        }
        case 100:
            monsterBossCaveAction(g, mon, rng);
            return 1;
        case 101:
        case 103:
            monsterBossDefcanAction(g, mon, rng);
            return 1;
        case 102:
            monsterBossSalamenderAction(g, mon, rng);
            return 1;
        case 104:
            monsterBossSiresAction(g, mon, rng);
            return 1;
        case 105:
            monsterBossTamurAction(g, mon, rng);
            return 1;
        case 106:
            monsterBossKaiserAction(g, mon, rng);
            return 1;
        case 107:
            monsterBossBaramosAction(g, mon, rng);
            return 1;
        case 108:
            monsterBossDiabloAction(g, mon, rng);
            return 1;
        case 109:
            monsterBossMagmaAction(g, mon, rng);
            return 1;
        case 200:
            if (mon.state == 4) {
                monsterNetBswordAction(g, mon, rng);
            } else {
                monsterSetAction(g, mon, 0, -1);
            }
            return 1;
        case 201:
            if (mon.state == 4) {
                monsterNetGunnerAction(g, mon, rng);
            } else {
                monsterSetAction(g, mon, 0, -1);
            }
            return 1;
        case 202:
            if (mon.state == 4) {
                monsterNetSswordAction(g, mon, rng);
            } else {
                monsterSetAction(g, mon, 0, -1);
            }
            return 1;
        case 506:
            mon.state = 2;
            mon.timer = 15;
            return 0;
        default:
            return 0;
    }
}

// ------------------------------------------------------------------
// Monster_procNewAction 0x3f5d8.
// Correcoes ao mapa (§5): o raio de perseguicao depende do modo
// (130 normal, 1050 no modo -1; +20 com HP abaixo do maximo). [0x40]
// recebe 0 nas duas transicoes para o estado 4 — a desmontagem grava
// r3 (o estado, 0) em [0x40] na vinda do estado 0 (0x3f696-698), e 0
// na vinda do estado 6 (0x3f70e-712); o "64" do mapa nao aparece no
// codigo. O ramo do estado 10 E alcancavel: r1 = modo << 16, negativo
// quando o modo (s16) e negativo (0x3f6e8-6ea).
// ------------------------------------------------------------------
namespace {

int velAxis(int dirH) { return (static_cast<int>(dirH) * 2 - 1); }
int velVert(int dir) { return (dir * 2 - 5); }

}  // namespace

int monsterProcNewAction(MonsterGame &g, MonsterState &mon,
                         MonsterRng &rng, int dx, int dy) {
    const int sl = u16(std::abs(mon.tileX - mon.pixX));
    const int sb = u16(std::abs(mon.tileY - mon.pixY));
    const int mode = g.mode;
    const int base = (mode == -1) ? 1000 : 80;  // r2 (0x3f624 / 0x3f6bc)

    // --- 1. transicoes de estado ---
    switch (mon.state) {
        case 4: {
            int raio = base + 50 + (mon.hp < mon.maxHp ? 20 : 0);
            const bool near = dx <= raio && dy <= raio &&
                              dx + dy <= (raio * 3) / 2;
            if (!near) {
                if (mode < 0 && g.f4a74 != 0) {
                    mon.state = 10;
                } else if (sl + sb <= 19) {
                    mon.state = 0;
                } else {
                    mon.state = 6;
                }
            }
            break;
        }
        case 6: {
            const bool near = dx < base && dy < base &&
                              dx + dy < (base * 3) / 2;
            if (near) {
                mon.f40 = 0;
                mon.state = 4;
            } else if (sl + sb <= 19) {
                mon.state = 0;
            }
            break;
        }
        case 0: {
            const bool near = dx < base && dy < base &&
                              dx + dy < (base * 3) / 2;
            if (near) {
                mon.f40 = 0;
                mon.state = 4;
            } else if (sl <= 30 && sb <= 30 && sl + sb <= 45) {
                // fica no 0 (patrulha)
            } else {
                mon.state = 6;
            }
            break;
        }
        default:
            break;
    }

    // --- 2. tenta a skill ---
    if (mon.tgtX > 0 && mon.tgtY > 0) {
        monsterSetDir(mon, mon.tgtX, mon.tgtY);
    }
    if (mon.state == 10) {
        monsterSetAction(g, mon, 0, -1);
        return 0;
    }
    if (monsterProcSkill(g, mon, rng, dx, dy, -1) != 0) return 0;

    // --- 3. movimento, por estado ---
    switch (mon.state) {
        case 0: {
            const int rx = idiv(static_cast<int>(rng.next(7)) - 3, 3);
            const int ry = idiv(static_cast<int>(rng.next(7)) - 3, 3);
            if (rx == 0 && ry == 0) {
                monsterSetAction(g, mon, 0, -1);
                return 0;
            }
            monsterSetDir(mon, mon.tileX, mon.tileY);
            monsterSetAction(g, mon, 1, -1);
            if (rx == 0) {
                mon.vx = s16(rx);
                mon.vy = s16(velVert(mon.dir) * 5);
            } else if (ry == 0) {
                mon.vy = s16(ry);
                mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 5);
            } else {
                mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 3);
                mon.vy = s16(velVert(mon.dir) * 3);
            }
            return 0;
        }
        case 4: {
            const int d = std::max(dx, dy);
            if (d > 30) {
                int chance = idiv(d * 100 - 3000, 70);
                if (mode < 0) chance = u16(chance * 2);
                if (rng.next(100) < static_cast<uint16_t>(chance)) {
                    monsterSetAction(g, mon, 1, -1);
                    if (dy <= 30) {
                        mon.vy = 0;
                        mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 5);
                    } else if (dx <= 30) {
                        mon.vx = 0;
                        mon.vy = s16(velVert(mon.dir) * 5);
                    } else {
                        mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 3);
                        mon.vy = s16(velVert(mon.dir) * 3);
                    }
                    return 0;
                }
            }
            // Perto (ou sorteio falhou): atacar ou ficar parado.
            (void)rng.next(100);  // 0x3f7c2: sorteio DESCARTADO
            if (mode < 0) {
                monsterSetAction(g, mon, 2, -1);
                mon.lastAction = mon.clock;
                return 0;
            }
            if (d > 49) {
                monsterSetAction(g, mon, 0, -1);
                return 0;
            }
            if (mon.clock < mon.lastAction) {
                monsterSetAction(g, mon, 2, -1);
                mon.lastAction = mon.clock;
                return 0;
            }
            if (mon.clock - mon.lastAction <= 45u) {
                monsterSetAction(g, mon, 0, -1);
                return 0;
            }
            monsterSetAction(g, mon, 2, -1);
            mon.lastAction = mon.clock;
            return 0;
        }
        case 6: {
            monsterSetDir(mon, mon.tileX, mon.tileY);
            monsterSetAction(g, mon, 1, -1);
            if (sb <= 10) {
                mon.vy = 0;
                mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 5);
            } else if (sl <= 10) {
                mon.vx = 0;
                mon.vy = s16(velVert(mon.dir) * 5);
            } else {
                mon.vx = s16(velAxis(static_cast<int>(mon.dirH)) * 3);
                mon.vy = s16(velVert(mon.dir) * 3);
            }
            return 0;
        }
        default:
            return 0;
    }
}

// ------------------------------------------------------------------
// Chefes. Molde comum (MAPA-U4.md §6.1): dx/dy ate o heroi, 1
// getRandom(100) na entrada, chance de skill que cresce com o tempo
// desde a ultima skill, ramos "heroi acima/abaixo". Chefes escrevem
// [0x34]/[0x3c] DIRETO (sem setAction): nao zeram [0x3e], nao mexem
// em [0x3a]/[0x48]. Cada folha abaixo cita o endereco.
// ------------------------------------------------------------------
namespace {

void bossDistances(const MonsterGame &g, const MonsterState &mon, int &dx,
                   int &dy) {
    dx = u16(std::abs(g.heroX - mon.pixX));
    dy = u16(std::abs(g.heroY - mon.pixY));
}

void bossIdle(MonsterState &mon) {
    mon.action = 0;
    mon.frame = 0;
}

void bossWalk(MonsterState &mon, int vx, int vy) {
    mon.action = 1;
    mon.frame = 1;
    mon.vx = s16(vx);
    mon.vy = s16(vy);
}

void bossAttack(MonsterState &mon, int id, int frame, bool setClock) {
    mon.action = s16(id);
    mon.frame = s16(frame);
    if (setClock) mon.lastAction = mon.clock;
}

// Anda horizontalmente para o heroi (vx = +/-v, vy = 0).
void bossWalkTowardX(const MonsterGame &g, MonsterState &mon, int v) {
    mon.action = 1;
    mon.frame = 1;
    mon.vy = 0;
    mon.vx = s16(g.heroX < mon.pixX ? -v : v);
}

// Anda para cima (vy = -v) ou para baixo (vy = +v), vx = 0.
void bossWalkVertical(MonsterState &mon, int vy) {
    mon.action = 1;
    mon.frame = 1;
    mon.vx = 0;
    mon.vy = s16(vy);
}

}  // namespace

int monsterBossDiabloAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng) {
    // Monster_bossDiabloAction 0x3d9fc (tipo 108).
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t lastA = mon.lastAction;
    // ip = 2 * (clock - lastAction) em u16 (0x3dac2-cca) ou 100 quando
    // clock < lastAction (0x3da4e-56); [sp+4] = (dx <= 59).
    uint32_t ip;
    if (clock >= lastA) {
        ip = shl17shr16(u16diff(static_cast<uint16_t>(clock), lastA));
    } else {
        ip = 100;
    }
    const bool closeX = dx <= 59;
    const int chance = skillChance(clock, mon.lastSkill);
    if (rand < chance && closeX && dy <= 59) {
        // 0x3db38: skill 0x70f/7.
        mon.lastAction = clock;
        mon.lastSkill = clock;
        bossAttack(mon, 0x70f, 7, false);
        return 0;
    }
    auto secondRand = [&]() {
        // 0x3db1a: 2o getRandom; <= 19 parado, senao anda para cima.
        const int r2 = rng.next(100);
        if (r2 > 19) {
            bossWalkVertical(mon, -8);
        } else {
            bossIdle(mon);
        }
    };
    auto walkOrIdle = [&]() {
        // 0x3daf2-3db18: rand > 69 parado; senao anda (vy = +7 se o
        // heroi esta mais longe em y e dentro do mapa, senao vx = +/-7).
        if (rand > 69) {
            bossIdle(mon);
            return;
        }
        bossWalk(mon, 0, 0);  // acao 1/1; velocidades abaixo
        if (dx < dy) {
            if (mon.pixX < (g.mapWidth - 15) * 16) {
                mon.vx = 0;
                mon.vy = 7;
                return;
            }
        }
        mon.vy = 0;
        mon.vx = s16(g.heroX < mon.pixX ? -7 : 7);
    };
    if (g.heroY < mon.pixY) {
        // Heroi acima (0x3da9e).
        if (ip <= static_cast<uint32_t>(rand)) {
            secondRand();
            return 0;
        }
        if (!closeX) {
            secondRand();
            return 0;
        }
        if (dy <= 89) {
            if (dy <= 39) {
                mon.lastAction = clock;
                bossAttack(mon, 0x70d, 5, false);
            } else {
                mon.lastAction = clock;
                bossAttack(mon, 0x70e, 5, false);
            }
            return 0;
        }
        secondRand();
        return 0;
    }
    // Heroi abaixo (0x3dad2).
    if (dy <= 69 && closeX) {
        if (ip > static_cast<uint32_t>(rand)) {
            mon.lastAction = clock;
            bossAttack(mon, 0x70b, 3, false);
            return 0;
        }
        walkOrIdle();
        return 0;
    }
    if (dy > 79 || dx > 99) {
        if (ip <= static_cast<uint32_t>(rand) || dy <= 60) {
            walkOrIdle();
        } else {
            mon.lastAction = clock;
            bossAttack(mon, 0x710, 8, false);
        }
        return 0;
    }
    if (ip > static_cast<uint32_t>(rand)) {
        mon.lastAction = clock;
        bossAttack(mon, 0x70c, 4, false);
        return 0;
    }
    walkOrIdle();
    return 0;
}

int monsterBossKaiserAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng) {
    // Monster_bossKaiserAction 0x3dbdc (tipo 106).
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t lastA = mon.lastAction;
    // ip = ((clock-lastAction)*3)/2 em u16 (0x3dc7c-8c) ou 100.
    uint32_t ip;
    if (clock >= lastA) {
        ip = shl15shr16(
            static_cast<uint32_t>(u16diff(static_cast<uint16_t>(clock), lastA)) * 3u);
    } else {
        ip = 100;
    }
    const int chance = skillChance(clock, mon.lastSkill);
    if (rand < chance && dx <= 59 && dy <= 49) {
        // 0x3dcf6: skill 0x646/6.
        mon.lastAction = clock;
        mon.lastSkill = clock;
        bossAttack(mon, 0x646, 6, false);
        return 0;
    }
    auto walkOrIdle = [&]() {
        // 0x3dcbc-3dd58: rand > 69 parado; senao anda (vy = +6 se
        // dx < dy, senao vx = +/-6).
        if (rand > 69) {
            bossIdle(mon);
            return;
        }
        if (dx < dy) {
            bossWalkVertical(mon, 6);
        } else {
            bossWalkTowardX(g, mon, 6);
        }
    };
    if (g.heroY < mon.pixY) {
        // Heroi acima (0x3dc64).
        if (ip <= static_cast<uint32_t>(rand) || dx > 29) {
            if (dy <= 70) {
                // 0x3dd14: 2o getRandom; <= 19 ataque 0x647/0,
                // senao anda para cima.
                const int r2 = rng.next(100);
                if (r2 <= 19) {
                    bossAttack(mon, 0x647, 0, false);
                } else {
                    bossWalkVertical(mon, -6);
                }
            } else {
                bossAttack(mon, 0x648, 8, false);
            }
            return 0;
        }
        mon.lastAction = clock;
        bossAttack(mon, 0x649, 9, false);
        return 0;
    }
    // Heroi abaixo (0x3dc90).
    if (dy <= 69 && dx <= 69) {
        if (ip > static_cast<uint32_t>(rand)) {
            // 0x3dd28: quadro = 3 + rand % 3 (uidivmod).
            const int frame = 3 + (rand % 3);
            mon.lastAction = clock;
            bossAttack(mon, 0x643, frame, false);
            return 0;
        }
        walkOrIdle();
        return 0;
    }
    if (dy <= 79 && dx <= 79 && ip > static_cast<uint32_t>(rand)) {
        mon.lastAction = clock;
        bossAttack(mon, 0x645, 5, false);
        return 0;
    }
    walkOrIdle();
    return 0;
}

int monsterBossTamurAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_bossTamurAction 0x3dd80 (tipo 105).
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t lastA = mon.lastAction;
    uint32_t ip;
    if (clock >= lastA) {
        ip = shl15shr16(
            static_cast<uint32_t>(u16diff(static_cast<uint16_t>(clock), lastA)) * 3u);
    } else {
        ip = 100;
    }
    const int chance = skillChance(clock, mon.lastSkill);
    if (rand < chance && dx <= 59 && dy <= 49) {
        // 0x3de98: 0x5e1/5 (o "skill" deste ramo; o 0x5e3 e ataque).
        mon.lastAction = clock;
        mon.lastSkill = clock;
        bossAttack(mon, 0x5e1, 5, false);
        return 0;
    }
    auto secondRand = [&]() {
        // 0x3de16: 2o getRandom; <= 19 parado, senao anda para cima.
        const int r2 = rng.next(100);
        if (r2 > 19) {
            bossWalkVertical(mon, -6);
        } else {
            bossIdle(mon);
        }
    };
    auto walkOrIdle = [&]() {
        // 0x3de5a-3ded8: rand > 69 parado; senao anda (vy = +6 se
        // dx < dy, senao vx = +/-6).
        if (rand > 69) {
            bossIdle(mon);
            return;
        }
        if (dx < dy) {
            bossWalkVertical(mon, 6);
        } else {
            bossWalkTowardX(g, mon, 6);
        }
    };
    if (g.heroY < mon.pixY) {
        // Heroi acima (0x3de06).
        if (ip <= static_cast<uint32_t>(rand) || dx > 79) {
            secondRand();
            return 0;
        }
        if (dy > 30) {
            mon.lastAction = clock;
            bossAttack(mon, 0x5e2, 6, false);
            return 0;
        }
        secondRand();
        return 0;
    }
    // Heroi abaixo (0x3de4c).
    if (dy <= 49 && dx <= 79) {
        if (ip > static_cast<uint32_t>(rand)) {
            // 0x3dec4: quadro = 3 + (rand & 1).
            mon.lastAction = clock;
            bossAttack(mon, 0x5df, 3 + (rand & 1), false);
            return 0;
        }
        walkOrIdle();
        return 0;
    }
    if (ip > static_cast<uint32_t>(rand) && dx <= 29) {
        // 0x3de8c: 0x5e3/7 (so [0x78] e gravado, nao [0x7c]).
        mon.lastAction = clock;
        bossAttack(mon, 0x5e3, 7, false);
        return 0;
    }
    walkOrIdle();
    return 0;
}

int monsterBossDefcanAction(MonsterGame &g, MonsterState &mon,
                            MonsterRng &rng) {
    // Monster_bossDefcanAction 0x3df04 (tipos 101 e 103). Sem skill.
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    // sb = 100 quando clock < lastAction, senao u16(clock-lastAction).
    const uint32_t sb =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    if (dy > 10 && g.heroY < mon.pixY) {
        // Heroi acima (0x3df74).
        if (sb > static_cast<uint32_t>(rand) && dx <= 80) {
            mon.lastAction = clock;
            bossAttack(mon, 0x451, 5, false);
            return 0;
        }
        bossWalkVertical(mon, -6);
        return 0;
    }
    // Heroi abaixo (0x3df94).
    if (dx > 59) {
        if (dy > 79 || dx > 99) {
            if (rand > 79) {
                bossIdle(mon);
            } else {
                bossWalkTowardX(g, mon, 6);
            }
            return 0;
        }
        if (sb <= static_cast<uint32_t>(rand)) {
            bossIdle(mon);
            return 0;
        }
        bossAttack(mon, 0x450, 4, false);
        return 0;
    }
    if (dy > 59) {
        if (rand > 49) {
            bossIdle(mon);
        } else {
            bossWalkVertical(mon, 6);
        }
        return 0;
    }
    if (sb <= static_cast<uint32_t>(rand)) {
        bossIdle(mon);
        return 0;
    }
    mon.lastAction = clock;
    bossAttack(mon, 0x44f, 3, false);
    return 0;
}

int monsterBossCaveAction(MonsterGame &g, MonsterState &mon,
                          MonsterRng &rng) {
    // Monster_bossCaveAction 0x3e038 (tipo 100). Sem skill.
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t r2 =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    if (dy > 10 && g.heroY < mon.pixY) {
        // Heroi acima (0x3e0a8).
        if (r2 > static_cast<uint32_t>(rand) && dx <= 80) {
            mon.lastAction = clock;
            bossAttack(mon, 0x3f1, 9, false);
            return 0;
        }
        bossWalkVertical(mon, -6);
        return 0;
    }
    // Heroi abaixo (0x3e0c8).
    if (dx <= 79 && dy <= 49) {
        if (r2 <= static_cast<uint32_t>(rand)) {
            bossIdle(mon);
            return 0;
        }
        // uidivmod(rand, 3): resto 0 -> 0x3eb/3, 1 -> 0x3ec/4,
        // 2 -> 0x3ed/5.
        const int rem = rand % 3;
        mon.lastAction = clock;
        if (rem == 0) {
            bossAttack(mon, 0x3eb, 3, false);
        } else if (rem == 1) {
            bossAttack(mon, 0x3ec, 4, false);
        } else {
            bossAttack(mon, 0x3ed, 5, false);
        }
        return 0;
    }
    if (dx <= 99 && dy <= 29) {
        if (r2 <= static_cast<uint32_t>(rand)) {
            bossIdle(mon);
            return 0;
        }
        bossAttack(mon, 0x3ee, 6, false);
        return 0;
    }
    if (dx <= 39) {
        if (dy > 200) {
            // 0x3e166: anda para baixo.
            bossWalkVertical(mon, 6);
            return 0;
        }
        if (r2 <= static_cast<uint32_t>(rand)) {
            // 0x3e176: (rand & 3) == 0 anda para baixo, senao parado.
            if ((rand & 3) == 0) {
                bossWalkVertical(mon, 6);
            } else {
                bossIdle(mon);
            }
            return 0;
        }
        mon.lastAction = clock;
        if ((rand & 1) != 0) {
            bossAttack(mon, 0x3f0, 8, false);
        } else {
            bossAttack(mon, 0x3ef, 7, false);
        }
        return 0;
    }
    // Restam: (dx > 39, dy > 49) -> ramo D; senao ramo C.
    if (dy > 49) {
        // 0x3e162: r2 > rand anda para baixo, senao parado.
        if (r2 > static_cast<uint32_t>(rand)) {
            bossWalkVertical(mon, 6);
        } else {
            bossIdle(mon);
        }
        return 0;
    }
    // 0x3e13c: rand > 79 parado, senao anda na horizontal.
    if (rand > 79) {
        bossIdle(mon);
        return 0;
    }
    bossWalkTowardX(g, mon, 6);
    return 0;
}

int monsterBossMagmaAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_bossMagmaAction 0x3e478 (tipo 109).
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t sb =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    const int chance = skillChance(clock, mon.lastSkill);
    if (rand < chance && dx <= 79 && dy <= 59) {
        // 0x3e564: skill 0x773/9.
        mon.lastAction = clock;
        mon.lastSkill = clock;
        bossAttack(mon, 0x773, 9, false);
        return 0;
    }
    const bool above = g.heroY < mon.pixY;
    if (sb <= static_cast<uint32_t>(rand) && above) {
        bossWalkVertical(mon, -6);
        return 0;
    }
    // 0x3e506: perto, longe em x, ou longe em y.
    if (dx <= 39 && dy <= 29) {
        if (sb > static_cast<uint32_t>(rand)) {
            mon.lastAction = clock;
            bossAttack(mon, 0x770, 6, false);
        } else {
            bossIdle(mon);
        }
        return 0;
    }
    if (dx > 39) {
        if (rand > 79) {
            bossIdle(mon);
        } else {
            bossWalkTowardX(g, mon, 6);
        }
        return 0;
    }
    // dy > 29 (dx <= 39).
    if (dy > 69) {
        if (sb <= static_cast<uint32_t>(rand)) {
            // 0x3e5cc: (rand & 1) != 0 parado, senao anda para baixo.
            if ((rand & 1) != 0) {
                bossIdle(mon);
            } else {
                bossWalkVertical(mon, 6);
            }
            return 0;
        }
        mon.lastAction = clock;
        if (above) {
            bossAttack(mon, 0x772, 8, false);
        } else {
            bossAttack(mon, 0x771, 7, false);
        }
        return 0;
    }
    if (sb <= static_cast<uint32_t>(rand)) {
        // 0x3e5de: (rand & 3) != 0 parado, senao anda para baixo.
        if ((rand & 3) != 0) {
            bossIdle(mon);
        } else {
            bossWalkVertical(mon, 6);
        }
        return 0;
    }
    mon.lastAction = clock;
    if (above) {
        bossAttack(mon, 0x772, 8, false);
    } else {
        bossAttack(mon, 0x76f, 5, false);
    }
    return 0;
}

// Teleporte de Baramos/Sires (0x3eb82 / 0x3ed62): 10 sondas ao redor
// do heroi; candX = heroX + ((i&1)*2-1)*32, candY = heroY +
// ((i>>1)-2)*16. A primeira sonda livre (mapCheck != 0) vence; sem
// nenhuma livre, usa a ultima sonda (i = 9).
int bossTeleportProbe(MonsterGame &g, MonsterState &mon, int newAction) {
    int candX = g.heroX;
    int candY = g.heroY;
    for (int i = 0; i < 10; ++i) {
        candX = g.heroX + ((i & 1) * 2 - 1) * 32;
        candY = g.heroY + ((i >> 1) - 2) * 16;
        if (g.mapCheck(candX, candY)) break;
    }
    mon.pixX = s16(candX);
    mon.pixY = s16(candY);
    mon.action = s16(newAction);
    mon.frame = 7;
    return 0;
}

int monsterBossBaramosAction(MonsterGame &g, MonsterState &mon,
                             MonsterRng &rng) {
    // Monster_bossBaramosAction 0x3ea8c (tipo 107). Sem skill.
    if (mon.action == 0x6aa) {
        // 0x3eb82: teleporte; [0x74] = [0x78] + 100.
        bossTeleportProbe(g, mon, 0x6ab);
        mon.clock = mon.lastAction + 100;
        return 0;
    }
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t r1 =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    auto walkOrIdle = [&]() {
        // 0x3ec18: anda (vy = +6 se dx < dy, senao vx = +/-6).
        if (dx < dy) {
            bossWalkVertical(mon, 6);
        } else {
            bossWalkTowardX(g, mon, 6);
        }
    };
    if (g.heroY < mon.pixY) {
        // Heroi acima (0x3eb20).
        if (r1 <= static_cast<uint32_t>(rand)) {
            bossWalkVertical(mon, -6);
            return 0;
        }
        if (dy <= 39 && dx <= 49) {
            bossAttack(mon, 0x6a9, 5, false);
            return 0;
        }
        // 0x3eb2c: [0x34] = 0x6aa, [0x3c] = 6 (sem gravar [0x78]).
        bossAttack(mon, 0x6aa, 6, false);
        return 0;
    }
    // Heroi abaixo (0x3eb40).
    if (dy <= 49 && dx <= 49 && r1 > static_cast<uint32_t>(rand)) {
        mon.lastAction = clock;
        bossAttack(mon, 0x6a7, 3, false);
        return 0;
    }
    if (dy <= 79 && dx <= 79) {
        if (r1 > static_cast<uint32_t>(rand)) {
            // 0x3ec0a: 0x6a8/4.
            mon.lastAction = clock;
            bossAttack(mon, 0x6a8, 4, false);
            return 0;
        }
        // 0x3eb6c: uidivmod(rand, 3); resto <= 1 anda, senao parado.
        if (rand % 3 <= 1) {
            walkOrIdle();
        } else {
            bossIdle(mon);
        }
        return 0;
    }
    if (r1 > static_cast<uint32_t>(rand)) {
        bossAttack(mon, 0x6aa, 6, false);
        return 0;
    }
    if (rand % 3 <= 1) {
        walkOrIdle();
    } else {
        bossIdle(mon);
    }
    return 0;
}

int monsterBossSiresAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_bossSiresAction 0x3ec6c (tipo 104). Sem skill.
    if (mon.action == 0x57e) {
        // 0x3ed62: teleporte (sem mexer em [0x74]).
        bossTeleportProbe(g, mon, 0x57f);
        return 0;
    }
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    const int rand = rng.next(100);
    const uint32_t clock = mon.clock;
    const uint32_t ip =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    auto attack57e = [&]() {
        // 0x3ed6c: [0x34] = 0x57e, [0x3c] = 6 (sem gravar [0x78]).
        bossAttack(mon, 0x57e, 6, false);
    };
    if (dy > 30) {
        if (g.heroY < mon.pixY) {
            // Heroi acima (0x3ed3e).
            if (ip <= static_cast<uint32_t>(rand)) {
                attack57e();
                return 0;
            }
            if (dx > 80 && rand % 3 == 0) {
                attack57e();
                return 0;
            }
            bossWalkVertical(mon, -6);
            return 0;
        }
        if (dx > 79) {
            if (rand <= 9) {
                attack57e();
            } else if (rand <= 69) {
                bossWalkTowardX(g, mon, 6);
            } else {
                bossIdle(mon);
            }
            return 0;
        }
        // dx <= 79: cai no bloco "perto" (0x3eddc).
    } else if (dx > 79) {
        if (rand <= 9) {
            attack57e();
        } else if (rand <= 69) {
            bossWalkTowardX(g, mon, 6);
        } else {
            bossIdle(mon);
        }
        return 0;
    }
    // Bloco "perto" (0x3eddc).
    if (dy > 79) {
        if (rand <= 9) {
            attack57e();
        } else if (rand <= 59) {
            bossWalkVertical(mon, 6);
        } else {
            bossIdle(mon);
        }
        return 0;
    }
    if (ip <= static_cast<uint32_t>(rand) && mon.action != 0x57f) {
        bossIdle(mon);
        return 0;
    }
    if (dy <= 39 && dx <= 49) {
        // 0x3edf0: 0x57d/5.
        mon.lastAction = clock;
        bossAttack(mon, 0x57d, 5, false);
        return 0;
    }
    // 0x3ee26: salta para o meio do bloco 0x57d — quadro 5, mas a
    // acao e 0x57c + (rand & 1).
    mon.lastAction = clock;
    bossAttack(mon, 0x57c + (rand & 1), 5, false);
    return 0;
}

int monsterBossSalamenderAction(MonsterGame &g, MonsterState &mon,
                                MonsterRng &rng) {
    // Monster_bossSalamenderAction 0x3e1d8 (tipo 102).
    const int rand1 = rng.next(100);
    const uint32_t clock = mon.clock;
    // fator = (s16(clock) - 80 - s16(lastSkill)) / 3 (idiv); x2 se
    // hp < maxHp / 3 (0x3e23e). ldrsh: operandos com sinal.
    int factor = idiv(s16u(clock) - 80 - s16u(mon.lastSkill), 3);
    if (mon.hp < mon.maxHp / 3) {
        factor = static_cast<int>(static_cast<uint16_t>(factor * 2));
    }
    // 0x3e254: resto de clock / 450; > 380 varre os 4 slots.
    const uint32_t rem450 = clock % 450u;
    if (rem450 > 380) {
        bool triggered = false;
        for (int i = 0; i < 4; ++i) {
            if (g.salamanderSlots[i] == 0 || triggered) {
                mon.action = 0x4ba;
                mon.frame = 10;
                mon.lastAction = clock;
                mon.lastSpawn = clock;
                triggered = true;
            } else {
                mon.action = 0;
                mon.frame = 0;
            }
        }
        return 0;
    }
    int dx, dy;
    bossDistances(g, mon, dx, dy);
    // chance2 = (s16(clock) - 120 - s16(lastSpawn)) / 6 (idiv), teto 80.
    int chance2 = idiv(s16u(clock) - 120 - s16u(mon.lastSpawn), 6);
    if (chance2 > 80) chance2 = 80;
    // 0x3e2ec/0x3e33c: skill 0x4b9/9 quando perto, ou 0x4ba/10 quando
    // longe e chance2 cobre.
    auto closeCheck = [&]() {
        if (dx <= 79 && dy <= 59) {
            mon.lastAction = clock;
            mon.lastSkill = clock;
            bossAttack(mon, 0x4b9, 9, false);
            return true;
        }
        return false;
    };
    if (factor > 80) {
        if (rand1 < 80) {
            if (closeCheck()) return 0;
        }
    } else if (rand1 < factor) {
        if (closeCheck()) return 0;
    }
    if (rand1 < chance2 && (dy > 50 || dx > 50)) {
        // 0x3e322: 0x4ba/10 (grava [0x78] e [0x80], nao [0x7c]).
        mon.action = 0x4ba;
        mon.frame = 10;
        mon.lastAction = clock;
        mon.lastSpawn = clock;
        return 0;
    }
    // 2o getRandom (0x3e356).
    const int rand2 = rng.next(100);
    const uint32_t r6 =
        clock >= mon.lastAction
            ? u16diff(static_cast<uint16_t>(clock), mon.lastAction)
            : 100u;
    if (g.heroY < mon.pixY) {
        // Heroi acima (0x3e36e).
        if (rand2 >= static_cast<int>(r6)) {
            bossWalkVertical(mon, -6);
        } else {
            mon.lastAction = clock;
            bossAttack(mon, 0x4b6, 6, false);
        }
        return 0;
    }
    // Heroi abaixo (0x3e38c).
    if (dx <= 39) {
        if (dy <= 49) {
            if (rand2 >= static_cast<int>(r6)) {
                bossIdle(mon);
                return 0;
            }
            // 0x3e3fc/0x3e430: rand2 impar -> 0x4b5/5,
            // par -> 0x4b8/8 (via salto no meio do bloco 0x4b5).
            mon.lastAction = clock;
            if ((rand2 & 1) != 0) {
                bossAttack(mon, 0x4b5, 5, false);
            } else {
                bossAttack(mon, 0x4b8, 8, false);
            }
            return 0;
        }
        if (dy > 89) {
            if (rand2 >= static_cast<int>(r6)) {
                bossIdle(mon);
                return 0;
            }
            if (rand2 % 3 == 0) {
                mon.lastAction = clock;
                bossAttack(mon, 0x4b7, 7, false);
            } else {
                bossWalkVertical(mon, 6);
            }
            return 0;
        }
        if (rand2 >= static_cast<int>(r6)) {
            bossIdle(mon);
            return 0;
        }
        mon.lastAction = clock;
        bossAttack(mon, 0x4b7, 7, false);
        return 0;
    }
    if (rand2 > 79) {
        bossIdle(mon);
        return 0;
    }
    bossWalkTowardX(g, mon, 6);
    return 0;
}

// ------------------------------------------------------------------
// Acoes de rede (tipos 200-202). O original e uma funcao com corpo
// repetido tres vezes (0x3e640-0x3f104); aqui o trecho comum esta num
// helper e cada tipo passa so os seus limiares.
// ------------------------------------------------------------------
namespace {

// Direcao dominante (dir, [sp+0x10]) e de caminhada (sl), e as
// distancias minima/maxima, a partir do alvo (tgtX/tgtY).
void netDir(const MonsterState &mon, int &dir, int &sl, int &mn, int &mx) {
    const int dx = u16(std::abs(mon.tgtX - mon.pixX));
    const int dy = u16(std::abs(mon.tgtY - mon.pixY));
    if (dx < dy) {
        sl = (mon.tgtX >= mon.pixX) ? 1 : 0;
        dir = (mon.tgtY < mon.pixY) ? 2 : 3;
        mn = dx;
        mx = dy;
    } else {
        sl = (mon.tgtY < mon.pixY) ? 2 : 3;
        dir = (mon.pixX > mon.tgtX) ? 0 : 1;
        mn = dy;
        mx = dx;
    }
}

// Cauda de velocidade comum: quando a acao final e 3 (caminhar,
// apos o remapeamento do setAction), vx/vy = +/-8 pela direcao.
void netVelocityTail(MonsterState &mon) {
    if (mon.action != 3) return;
    switch (mon.dir) {
        case 0:
            mon.vx = -8;
            mon.vy = 0;
            break;
        case 1:
            mon.vx = 8;
            mon.vy = 0;
            break;
        case 2:
            mon.vx = 0;
            mon.vy = -8;
            break;
        default:
            mon.vx = 0;
            mon.vy = 8;
            break;
    }
}

// Varredura de skills de rede: para cada slot i, 1 getRandom(100);
// usa quando netSkillVal > rand, byte 1 da skill == 0 e
// frame - skillTimers[i] > byte5 * 15. Devolve o indice ou -1.
// O netBsword tem um extra: quando o byte 1 == 1 e i == 8, a checagem
// de tempo ainda roda (0x3e906 -> 0x3e940).
int netSkillScan(MonsterGame &g, MonsterRng &rng, bool bsword) {
    const int count = g.f4a3a;
    if (count == 0) return -1;
    int i = 0;
    while (true) {
        const int rand = rng.next(100);
        if (g.netSkillVal <= rand) {
            i++;
            if (count <= i) return -1;
            continue;
        }
        // Registro da skill: 7 bytes em skillTable[i * 7 + k].
        const uint8_t *rec = &g.skillTable[i * 7];
        if (rec[1] != 0) {
            // 0x3e906 (Bsword): com i == 8, a checagem de tempo
            // ainda roda mesmo com byte 1 != 0; senao, proximo slot.
            if (bsword && i == 8) {
                if (static_cast<uint32_t>(g.frame - g.skillTimers[i]) >
                    static_cast<uint32_t>(rec[5] * 15)) {
                    return i;
                }
            }
            i++;
            if (count <= i) return -1;
            continue;
        }
        if (static_cast<uint32_t>(g.frame - g.skillTimers[i]) >
            static_cast<uint32_t>(rec[5] * 15)) {
            return i;
        }
        i++;
        if (count <= i) return -1;
    }
}

void netUseSkill(MonsterGame &g, MonsterState &mon, int i, int dir,
                 bool bsword) {
    const uint8_t *rec = &g.skillTable[i * 7];
    g.f4a38 = i;
    g.skillTimers[i] = g.frame;
    monsterSetAction(g, mon, rec[0], dir);
    if (bsword && rec[1] == 1) {
        // 0x3e984: Game+0x253c + byte2 = byte6 * 15. Semantica BAIXA
        // (MAPA-U4.md §10.5); o slot exato de 0x253c nao esta
        // identificado — modelado no array dedicado skillFx.
        g.skillFx[rec[2]] = rec[6] * 15;
    }
    netVelocityTail(mon);
}

}  // namespace

int monsterNetSswordAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_netSswordAction 0x3e640 (tipo 202).
    int dir, sl, mn, mx;
    netDir(mon, dir, sl, mn, mx);
    g.f4a38 = -1;
    if (mn > 29) {
        // 0x3e6be: andar(1) se mn <= 79, senao andar(4).
        monsterSetAction(g, mon, mn <= 79 ? 1 : 4, sl);
        netVelocityTail(mon);
        return 0;
    }
    if (mx > 64) {
        // 0x3e6d4: rand <= 29 -> acao 4, senao andar(1).
        const int rand = rng.next(100);
        monsterSetAction(g, mon, rand <= 29 ? 4 : 1, dir);
        netVelocityTail(mon);
        return 0;
    }
    const int i = netSkillScan(g, rng, false);
    if (i < 0) {
        monsterSetAction(g, mon, 6, dir);
        netVelocityTail(mon);
        return 0;
    }
    netUseSkill(g, mon, i, dir, false);
    return 0;
}

int monsterNetBswordAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_netBswordAction 0x3e8f8 (tipo 200).
    int dir, sl, mn, mx;
    netDir(mon, dir, sl, mn, mx);
    g.f4a38 = -1;
    if (mn > 59) {
        monsterSetAction(g, mon, mn <= 79 ? 1 : 4, sl);
        netVelocityTail(mon);
        return 0;
    }
    if (mx > 79) {
        const int rand = rng.next(100);
        monsterSetAction(g, mon, rand <= 29 ? 4 : 1, dir);
        netVelocityTail(mon);
        return 0;
    }
    const int i = netSkillScan(g, rng, true);
    if (i < 0) {
        monsterSetAction(g, mon, 6, dir);
        netVelocityTail(mon);
        return 0;
    }
    netUseSkill(g, mon, i, dir, true);
    return 0;
}

int monsterNetGunnerAction(MonsterGame &g, MonsterState &mon,
                           MonsterRng &rng) {
    // Monster_netGunnerAction 0x3ef20 (tipo 201).
    int dir, sl, mn, mx;
    netDir(mon, dir, sl, mn, mx);
    g.f4a38 = -1;
    if (mn > 29) {
        monsterSetAction(g, mon, mn <= 79 ? 1 : 4, sl);
        netVelocityTail(mon);
        return 0;
    }
    if (mx > 119) {
        const int rand = rng.next(100);
        // 0x3ef5e: rand <= 49 ou mx <= 139 -> andar(1), senao acao 4.
        monsterSetAction(g, mon, (rand <= 49 || mx <= 139) ? 1 : 4, dir);
        netVelocityTail(mon);
        return 0;
    }
    const int i = netSkillScan(g, rng, false);
    if (i < 0) {
        // 0x3ef8a: sem skill — rand <= 79 e mx <= 49 sonda um passo
        // a frente; livre -> acao 4 com dir, bloqueado -> dir^1.
        const int rand = rng.next(100);
        if (rand <= 79 && mx <= 49) {
            int candX = mon.pixX;
            int candY = mon.pixY;
            switch (dir) {
                case 0: candX -= 16; break;
                case 1: candX += 16; break;
                case 2: candY -= 16; break;
                default: candY += 16; break;
            }
            // 0x3efdc: mapCheck == 0 mantem dir; != 0 vira dir^1
            // (o original nao distingue "livre" de "bloqueado" aqui
            // — reproduz o ramo literal).
            monsterSetAction(g, mon, 4, g.mapCheck(candX, candY) ? (dir ^ 1) : dir);
        } else {
            monsterSetAction(g, mon, 6, dir);
        }
        netVelocityTail(mon);
        return 0;
    }
    netUseSkill(g, mon, i, dir, false);
    return 0;
}

int monsterBossKindForType(int type) {
    switch (type) {
        case 100: return 1;
        case 101:
        case 103: return 2;
        case 102: return 3;
        case 104: return 4;
        case 105: return 5;
        case 106: return 6;
        case 107: return 7;
        case 108: return 8;
        case 109: return 9;
        case 200: return 10;
        case 201: return 11;
        case 202: return 12;
        default: return 0;
    }
}

int monsterBossAction(MonsterGame &g, MonsterState &mon, MonsterRng &rng) {
    switch (monsterBossKindForType(mon.type)) {
        case 1: return monsterBossCaveAction(g, mon, rng);
        case 2: return monsterBossDefcanAction(g, mon, rng);
        case 3: return monsterBossSalamenderAction(g, mon, rng);
        case 4: return monsterBossSiresAction(g, mon, rng);
        case 5: return monsterBossTamurAction(g, mon, rng);
        case 6: return monsterBossKaiserAction(g, mon, rng);
        case 7: return monsterBossBaramosAction(g, mon, rng);
        case 8: return monsterBossDiabloAction(g, mon, rng);
        case 9: return monsterBossMagmaAction(g, mon, rng);
        case 10: return monsterNetBswordAction(g, mon, rng);
        case 11: return monsterNetGunnerAction(g, mon, rng);
        case 12: return monsterNetSswordAction(g, mon, rng);
        default: return 0;
    }
}

// ------------------------------------------------------------------
// Monster_moveMonster 0x14a90. Traducao direta da desmontagem
// (moveMonster.ann.txt). Opera sobre o array inteiro de monstros.
//  - Pula o monstro quando [0x14] (timer) != 0.
//  - dx/dy do movimento vem da CELULA DE ANIMACAO
//    ([mon+0] -> [+4] -> +frame*8 -> [+4] -> +counter*16; bytes s8),
//    EXCETO: acao 1 e acao 3 (tipos 200-299) usam vx/vy.
//  - "Lentidao" ([0x6c] > 0, s16): dx' = vx*[0x5c]/100 (idiv) e
//    dy' = dx'*[0x5c]/100 — o original usa o vx JA ESCALADO no
//    segundo passo (0x14c06-1c / 0x14bfc-41c). [0x5c]/[0x6c] sao o
//    7o slot de DoT (dotVal[6]/dotTimer[6]); ver MAPA-U4.md §10.4.
//  - Acao 3 (tipos <= 99): Game+0x4894 < 0 divide por 2 (f4886==0),
//    por 5 (==1) ou multiplica por 2/5 (outro).
//  - Acao 3 (tipos 100..199, exceto 101): dir <= 1 troca (dx,dy) por
//    (dy,0); dir == 3 nega dy.
//  - dirH ([0x48] != 0) inverte dx — EXCETO na acao 1 e na acao 3 de
//    rede, que saltam direto para o teste de dy (0x14af6).
//  - mapMoveCheck2(mode, &pixX, &pixY, dirFlag, vel): y primeiro
//    (dirFlag 2), depois x (dirFlag 0); modo 10 quando acao == 4 e
//    (y: [0x6c] <= 99; x: tipo 200..299), senao modo 1.
// ------------------------------------------------------------------
int moveMonsterNative(MonsterGame &g, MonsterRng &rng) {
    (void)rng;
    const int n = g.count;
    for (int idx = 0; idx < n && idx < static_cast<int>(g.mons.size());
         ++idx) {
        MonsterState &mon = g.mons[idx];
        if (mon.timer != 0) continue;  // [0x14] != 0 pula o monstro
        // Celula de animacao (bytes s8 dx/dy).
        int cellDx = 0;
        int cellDy = 0;
        if (mon.animBase < g.animTables.size()) {
            const auto &table = g.animTables[mon.animBase];
            if (mon.frame >= 0 &&
                mon.frame < static_cast<int>(table.size())) {
                const auto &row = table[static_cast<size_t>(mon.frame)];
                if (mon.actionCounter <
                    static_cast<uint16_t>(row.size())) {
                    const auto &cell =
                        row[static_cast<size_t>(mon.actionCounter)];
                    cellDx = static_cast<int8_t>(cell.first);
                    cellDy = static_cast<int8_t>(cell.second);
                }
            }
        }
        const bool isNet = u16(mon.type - 200) <= 99;
        const int f6c = static_cast<int16_t>(mon.dotTimer[6]);
        const int f5c = static_cast<int16_t>(mon.dotVal[6]);
        auto slowScale = [&](int vx) {
            const int dxp = static_cast<int>(u16(idiv(vx * f5c, 100)));
            const int dyp = static_cast<int>(u16(idiv(dxp * f5c, 100)));
            return std::pair<int, int>(dxp, dyp);
        };
        int dx = 0;
        int dy = 0;
        bool flipDx = true;
        if (isNet) {
            if (mon.action == 3) {
                // 0x14be2: vx/vy, com lentidao; sem inversao de dirH.
                flipDx = false;
                if (f6c > 0) {
                    const auto p = slowScale(mon.vx);
                    dx = p.first;
                    dy = p.second;
                } else {
                    dx = mon.vx;
                    dy = mon.vy;
                }
            } else {
                dx = cellDx;
                dy = cellDy;
            }
        } else if (mon.action == 1) {
            // 0x14c20: vx/vy, com lentidao; sem inversao de dirH.
            flipDx = false;
            if (f6c > 0) {
                const auto p = slowScale(mon.vx);
                dx = p.first;
                dy = p.second;
            } else {
                dx = mon.vx;
                dy = mon.vy;
            }
        } else if (mon.action == 3) {
            // 0x14c4e: celula, com escalonamento e logica de dir.
            dx = cellDx;
            dy = cellDy;
            if (mon.type > 99) {
                if (u16(mon.type - 100) <= 99 && mon.type != 101) {
                    if (mon.dir <= 1) {
                        dx = dy;
                        dy = 0;
                    } else if (mon.dir == 3) {
                        dy = -dy;
                    }
                }
            } else if (g.f4894 < 0) {
                if (g.f4886 == 0) {
                    dx = idiv(dx, 2);
                    dy = idiv(dy, 2);
                } else if (g.f4886 == 1) {
                    dx = idiv(dx, 5);
                    dy = idiv(dy, 5);
                } else {
                    dx = idiv(dx * 2, 5);
                    dy = idiv(dy * 2, 5);
                }
            }
        } else {
            dx = cellDx;
            dy = cellDy;
        }
        if (flipDx && mon.dirH != 0) dx = static_cast<int>(u16(-dx));
        // y primeiro (0x14af6), depois x (0x14b24).
        if (dy != 0) {
            const int mode = (f6c <= 99 && mon.action == 4) ? 10 : 1;
            g.mapMoveCheck(idx, mode, 2, static_cast<int>(u16(dy)));
        }
        if (dx != 0) {
            const int mode = (isNet && mon.action == 4) ? 10 : 1;
            g.mapMoveCheck(idx, mode, 0, static_cast<int>(u16(dx)));
        }
    }
    return 0;
}

}  // namespace destinia

// Teste puro do nucleo do reset (build 70), sem framework.
#include "destinia_reset.h"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace destinia_reset;

int main() {
    State s;
    s.available = true;
    s.level = 20;
    s.gold = 12000;
    s.attrs = {{35, 28, 31, 26}};
    s.attrTarget = 30;
    s.skillPoints = 2;
    s.skillSpent = 8;
    s.skillsSane = true;
    assert(canReset(s, 0) == nullptr);
    assert(canReset(s, 1) == nullptr);
    assert(canReset(s, 2) != nullptr);

    State poor = s;
    poor.gold = kGoldCost - 1;
    assert(canReset(poor, 0) != nullptr);
    assert(canReset(poor, 1) != nullptr);
    State exact = s;
    exact.gold = kGoldCost;
    assert(canReset(exact, 0) == nullptr);

    State none = s;
    none.skillSpent = 0;
    assert(canReset(none, 0) == nullptr); // atributo sempre pode
    assert(canReset(none, 1) != nullptr); // habilidade: nada gasto
    State insane = s;
    insane.skillsSane = false;
    assert(canReset(insane, 1) != nullptr);
    State off;
    off.reason = "ABRA DURANTE O JOGO";
    assert(std::strcmp(canReset(off, 0), "ABRA DURANTE O JOGO") == 0);

    std::array<uint8_t, kSkillCount> levels{};
    levels.fill(0);
    int refund = -1;
    assert(skillRefund(levels, refund) && refund == 0);
    levels[0] = 5;
    levels[13] = 3;
    levels[27] = 2;
    assert(skillRefund(levels, refund) && refund == 10);
    levels[1] = kMaxSkillByte + 1;
    assert(!skillRefund(levels, refund));
    levels.fill(kMaxSkillByte);
    assert(!skillRefund(levels, refund)); // soma acima do teto

    assert(attrLine(s) == "FOR 35  DES 28  VIT 31  INT 26");
    std::puts("RESET_CORE_OK");
    return 0;
}

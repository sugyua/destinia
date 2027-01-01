// Teste puro do rastreador de missao (build 66): registro sintetico
// no layout mapeado (kind/required/name/task/progress), limpeza de
// texto, contagem com teto e pintura RGB565 dentro da caixa.
#include "destinia_quest_tracker.h"

#include <array>
#include <cassert>
#include <cstring>
#include <iostream>
#include <vector>

using namespace destinia_quest;

static std::array<uint8_t, 176> record(uint16_t kind, uint16_t required,
                                       const char *name, const char *task,
                                       uint32_t progress) {
    std::array<uint8_t, 176> r{};
    r[4] = kind & 0xff; r[5] = kind >> 8;
    r[6] = required & 0xff; r[7] = required >> 8;
    std::strncpy(reinterpret_cast<char *>(r.data() + 0x14), name, 0x23);
    std::strncpy(reinterpret_cast<char *>(r.data() + 0x88), task, 0x23);
    r[0xac] = progress & 0xff; r[0xad] = (progress >> 8) & 0xff;
    r[0xae] = (progress >> 16) & 0xff; r[0xaf] = progress >> 24;
    return r;
}

int main() {
    // Abates com task: titulo laranja + "task progresso/exigido".
    auto r1 = record(2, 15, "Imperial Soldiers", "Defeat soldiers", 7);
    Lines l1 = linesFromRecord(r1.data());
    assert(l1.valid && l1.title == "IMPERIAL SOLDIERS");
    assert(l1.objective == "DEFEAT SOLDIERS 7/15");
    // Progresso acima do exigido trava no teto (nunca 16/15).
    auto r2 = record(3, 5, "Herbs", "Collect herbs", 9);
    assert(linesFromRecord(r2.data()).objective == "COLLECT HERBS 5/5");
    // Sem task contavel: so a contagem. kind 0: so task/titulo.
    auto r3 = record(5, 3, "Boss", "", 1);
    assert(linesFromRecord(r3.data()).objective == "1/3");
    auto r4 = record(0, 0, "Talk to Elder", "Go to village", 0);
    Lines l4 = linesFromRecord(r4.data());
    assert(l4.valid && l4.objective == "GO TO VILLAGE");
    auto r5 = record(1, 0, "Deliver letter", "", 0);
    assert(linesFromRecord(r5.data()).objective.empty());
    // Registro vazio nao e missao; nome longo corta em 25.
    std::array<uint8_t, 176> empty{};
    assert(!linesFromRecord(empty.data()).valid);
    auto r6 = record(2, 99, "A very long quest name here ok",
                     "Defeat many many imperial soldiers now", 42);
    Lines l6 = linesFromRecord(r6.data());
    assert(l6.title.size() <= 25 && l6.objective.size() <= 25);
    assert(l6.objective.find("42/99") != std::string::npos);
    // Task cheia sem NUL (36 bytes ate +0xac): corta e mantem contador.
    auto r7 = record(2, 15, "Full", "", 3);
    std::memset(r7.data() + 0x88, 'A', 0x24);
    Lines l7 = linesFromRecord(r7.data());
    assert(l7.objective.size() <= 25);
    assert(l7.objective.find("3/15") != std::string::npos);
    // Limpeza: acento/lixo viram espaco, sem inventar texto.
    assert(sanitize("Miss\xc3\xa3o  secreta!", 25) == "MISS O SECRETA!");
    // Pintura: caixa em (3,34), nada fora dela, pergaminho presente.
    std::vector<uint8_t> fb(478 * 240 * 2, 0);
    paintTracker565(fb.data(), 478, 240, l1);
    auto px = [&](int x, int y) {
        size_t at = (size_t(y) * 478 + x) * 2;
        return uint16_t(fb[at] | (fb[at + 1] << 8));
    };
    assert(px(3, 34) == kGold565);            // canto da moldura
    assert(px(2, 34) == 0 && px(3, 33) == 0); // nada fora da caixa
    assert(px(3, 34 + 26) == 0);              // abaixo da caixa
    bool parchment = false, orange = false, white = false;
    for (int y = 34; y < 60; ++y)
        for (int x = 3; x < 200; ++x) {
            parchment |= px(x, y) == kParchment565;
            orange |= px(x, y) == kOrange565;
            white |= px(x, y) == kWhite565;
        }
    assert(parchment && orange && white);
    // Invalido nao pinta nada.
    std::vector<uint8_t> fb2(478 * 240 * 2, 0);
    paintTracker565(fb2.data(), 478, 240, Lines{});
    assert(fb2 == std::vector<uint8_t>(478 * 240 * 2, 0));
    std::cout << "quest tracker ok\n";
    return 0;
}

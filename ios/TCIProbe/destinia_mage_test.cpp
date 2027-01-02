#include "destinia_mage.h"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    using namespace destinia_mage;

    // Balanceamento: soma zero em qualquer nivel, INT manda.
    for (int level : {1, 10, 50, 100, 999}) {
        const auto mage = mageAttrs(level);
        const auto base = baseAttrs(level);
        int sumMage = 0, sumBase = 0;
        for (int i = 0; i < 4; ++i) {
            sumMage += mage[i];
            sumBase += base[i];
            assert(mage[i] >= 1);
        }
        assert(sumMage == sumBase);
        assert(mage[3] == base[3] + 7);   // INT +7
        assert(mage[0] == base[0] - 4);   // FOR -4
        assert(mage[2] == base[2] - 3);   // VIT -3
        assert(mage[1] == base[1]);       // DES igual
    }
    assert(attrLine(mageAttrs(1)) == "FOR 7  DES 11  VIT 8  INT 18");

    // Regras de consagrar/desfazer.
    State s;
    assert(canConsecrate(s) != nullptr);
    s.available = true;
    s.level = 5;
    s.skillsSane = true;
    assert(canConsecrate(s) == nullptr);
    assert(canRevert(s) != nullptr);
    s.isMage = true;
    assert(canConsecrate(s) != nullptr);
    assert(canRevert(s) == nullptr);
    s.isMage = false;
    s.skillsSane = false;
    assert(canConsecrate(s) != nullptr);

    // Reembolso de habilidades (conservacao, igual a build 70).
    std::array<uint8_t, kSkillCount> levels{};
    levels.fill(0);
    levels[0] = 3;
    levels[6] = 2;
    int refund = -1;
    assert(skillRefund(levels, refund) && refund == 5);
    levels[1] = 31;
    assert(!skillRefund(levels, refund));

    // Sidecar: ida e volta, vazio, varias marcas.
    Book book;
    Book back;
    std::string error;
    assert(parse(serialize(book), back, error));
    for (const auto &m : back.marks) assert(!m.present);
    book.marks[2] = Mark{true, 0, 1, 20270101};
    book.marks[9] = Mark{true, 1, 50, 20270102};
    const std::string text = serialize(book);
    assert(parse(text, back, error));
    assert(back.marks[2].present && back.marks[2].baseClass == 0 &&
           back.marks[2].level == 1 &&
           back.marks[2].dateKey == 20270101);
    assert(back.marks[9].present && back.marks[9].baseClass == 1);
    assert(serialize(back) == text);

    // Parse estrito: qualquer adulteracao recusa tudo.
    std::string bad = text;
    bad[20] = bad[20] == '0' ? '1' : '0';
    assert(!parse(bad, back, error));
    assert(!parse("", back, error));
    assert(!parse("DESTINIA_MAGE_1\n", back, error));
    Book dup;
    dup.marks[1] = Mark{true, 0, 1, 20270101};
    std::string dupText = serialize(dup);
    // Linha duplicada com checksum refeito tambem recusa.
    std::string body = "DESTINIA_MAGE_1\nmage 1 0 1 20270101\n"
                       "mage 1 0 1 20270101\n";
    char tail[64];
    std::snprintf(tail, sizeof(tail), "checksum %016llx\n",
                  static_cast<unsigned long long>(fnv1a64(body)));
    assert(!parse(body + tail, back, error));
    // Slot fora do intervalo recusa.
    body = "DESTINIA_MAGE_1\nmage 10 0 1 20270101\n";
    std::snprintf(tail, sizeof(tail), "checksum %016llx\n",
                  static_cast<unsigned long long>(fnv1a64(body)));
    assert(!parse(body + tail, back, error));
    (void)dupText;

    std::cout << "Mago OK: perfil soma zero, regras e sidecar "
                 "estrito.\n";
    return 0;
}

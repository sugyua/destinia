#include "destinia_codex.h"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  namespace cat = destinia_catalog;
  namespace cod = destinia_codex;
  static_assert(std::size(cat::itens) == 64 && cat::count() == 320);
  assert(!cat::itemAt(-1) && !cat::itemAt(64));
  const int levels[] = {1, 10, 20, 35, 50, 65, 80, 100};
  const unsigned colors[] = {0xffff, 0x07e0, 0x041f, 0xbb9f, 0xfc08};
  for (int c = 1; c <= 4; ++c)
    for (int k = 0; k < 2; ++k) {
      const auto rows = cat::filter(c, k);
      assert(rows.size() == 8);
      for (int i = 0; i < 8; ++i) {
        auto item = cat::itemAt(rows[i]);
        assert(item->id == 1000 * c + 100 * k + i + 1 &&
               item->level == levels[i]);
        auto lines = cat::detail(rows[i]);
        assert(lines.size() == 13);
        for (int g = 0; g < 5; ++g)
          assert(lines[4 + g].color == colors[g] &&
                 lines[4 + g].text == cat::raridades[g].nome);
        for (auto &line : lines)
          assert(line.text.find('%') == std::string::npos);
      }
    }
  for (int id = 100; id < 110; ++id)
    assert(cat::findBossDrop(id)->species == id);
  assert(!cat::findBossDrop(99) && !cat::findBossDrop(110));
  cod::CodexMetadata db;
  assert(!db.load("pasta-inexistente-codex"));
  if (argc < 2) {
    std::cout << "Catalogo OK. Teste com assets pulado.\n";
    return 0;
  }
  assert(db.load(argv[1]));
  using F = cod::CodexCategoryFilter;
  const auto all = db.filter(F::All);
  assert(all.size() == 73 && db.filter(F::Bosses).size() == 10 &&
         db.filter(F::Common).size() == 63);
  int previous = -1;
  for (auto &s : all) {
    assert(s.id > previous);
    previous = s.id;
    auto v = db.view(s.id);
    assert(v.sections.size() == 3 &&
           !v.sections[1].groups.front().rows.empty());
    bool gold = false, exclusive = false, recipe = false;
    for (auto &g : v.sections[0].groups) {
      gold |= g.id == "gold";
      exclusive |= g.id == "boss-exclusive";
      recipe |= g.id.find("recipe-") == 0;
      if (s.boss)
        assert(g.id != "equipment-0" && g.id != "equipment-1");
    }
    // Igual ao PC: ouro/receita so p/ comum; exclusivo so chefe.
    assert(gold != s.boss && exclusive == s.boss && recipe != s.boss);
  }
  assert(!db.load("pasta-inexistente-codex") && db.filter(F::All).empty());
  std::cout << "Catalogo OK. Assets e tres paginas das 73 especies OK.\n";
}

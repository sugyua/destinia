// Teste puro do bau compartilhado (build 69): formato do sidecar
// com ida/volta sem perda, parse estrito, regras de transferencia
// e pintura do aviso. Sem UIKit/ARM/arquivo.
#include "destinia_stash.h"

#include <cassert>
#include <cstdio>
#include <cstring>

namespace st = destinia_stash;

static st::Item equip(int pool, int rank, int type, int level) {
    st::Item item;
    item.kind = 0;
    item.id = pool;
    item.qty = 1;
    item.bag = 0;
    item.rank = rank;
    item.type = type;
    item.level = level;
    const int header = (level & 0x1f) | (type << 5) | (rank << 8);
    item.equip[0] = static_cast<uint8_t>(header & 0xff);
    item.equip[1] = static_cast<uint8_t>(header >> 8);
    for (int i = 2; i < 20; ++i)
        item.equip[static_cast<size_t>(i)] =
            static_cast<uint8_t>(pool + i * 7);
    return item;
}
static st::Item consumable(int id, int qty, int bag) {
    st::Item item;
    item.kind = 1;
    item.id = id;
    item.qty = qty;
    item.bag = bag;
    return item;
}

int main() {
    // Ida/volta sem perda: equipamento (20 bytes) + consumivel.
    std::vector<st::Item> items = {equip(17, 4, 0, 25),
                                   consumable(3, 12, 1),
                                   equip(199, 0, 6, 1)};
    const std::string text = st::serialize(items);
    std::vector<st::Item> back;
    std::string error;
    assert(st::parse(text, back, error));
    assert(back.size() == 3);
    assert(back[0].kind == 0 && back[0].id == 17 &&
           back[0].equip == items[0].equip && back[0].rank == 4 &&
           back[0].type == 0 && back[0].level == 25);
    assert(back[1].kind == 1 && back[1].id == 3 && back[1].qty == 12 &&
           back[1].bag == 1);
    assert(back[2].id == 199 && back[2].equip == items[2].equip);
    // Serializar o lido devolve o mesmo texto (deterministico).
    assert(st::serialize(back) == text);

    // Bau vazio e bau cheio (48) ida/volta.
    assert(st::parse(st::serialize({}), back, error) && back.empty());
    std::vector<st::Item> full;
    for (int i = 0; i < 48; ++i) full.push_back(consumable(i % 158, 1, 1));
    assert(st::parse(st::serialize(full), back, error) &&
           back.size() == 48);

    // Parse estrito: nada parcial, out intocado no erro.
    back = items;
    auto recusado = [&](const std::string &bad) {
        std::vector<st::Item> out = items;
        std::string err;
        assert(!st::parse(bad, out, err));
        assert(!err.empty());
        assert(out.size() == items.size() &&
               out[0].equip == items[0].equip);
    };
    recusado("");
    recusado("shared_stash_version 2\ncapacity 48\ncount 0\n"
             "checksum 0000000000000000\n");
    recusado(text.substr(0, text.size() - 3));       // truncado
    recusado(text + "item 1 2 3 1 -\n");             // sobra no fim
    {
        std::string bad = text;                      // checksum mexido
        bad[bad.size() - 3] = bad[bad.size() - 3] == '0' ? '1' : '0';
        recusado(bad);
    }
    {
        std::string bad = text;                      // conteudo mexido
        const size_t at = bad.find("item 1 3 12");
        assert(at != std::string::npos);
        bad[at + 9] = '9';
        recusado(bad);
    }
    // 49 itens mesmo com checksum certo: contagem fora do intervalo.
    {
        std::vector<st::Item> many = full;
        many.push_back(consumable(1, 1, 1));
        recusado(st::serialize(many));
    }
    // Item invalido com checksum certo (kind/id/qty/bag/raridade).
    recusado(st::serialize({consumable(158, 1, 1)}));
    recusado(st::serialize({consumable(3, 0, 1)}));
    recusado(st::serialize({consumable(3, 1, 4)}));
    recusado(st::serialize({equip(200, 0, 0, 1)}));
    recusado(st::serialize({equip(5, 5, 0, 1)}));   // raridade 5

    // Regras: equipado nao deposita, cheio nao deposita, bloqueado
    // mostra motivo, indisponivel nao transfere, indice invalido.
    st::State state;
    state.available = true;
    state.bagItems = {equip(1, 2, 0, 10), consumable(0, 5, 1)};
    state.bagItems[0].equipped = true;
    assert(st::canDeposit(state, 0) != nullptr);
    assert(st::canDeposit(state, 1) == nullptr);
    assert(st::canDeposit(state, 2) != nullptr);
    assert(st::canDeposit(state, -1) != nullptr);
    state.stashItems = full;
    assert(st::canDeposit(state, 1) != nullptr);     // bau cheio
    assert(st::canWithdraw(state, 0) == nullptr);
    state.stashItems[0].blocked = true;
    state.stashItems[0].blockedReason = "MOCHILA CHEIA";
    assert(std::strcmp(st::canWithdraw(state, 0), "MOCHILA CHEIA") == 0);
    state.available = false;
    assert(st::canWithdraw(state, 1) != nullptr);
    assert(st::canDeposit(state, 1) != nullptr);

    // Nomes/cores derivados.
    assert(st::displayName(equip(1, 4, 0, 25)) == "ARMA LENDARIO NV25");
    assert(st::displayLine(consumable(3, 12, 1)) == "ITEM 3 x12");
    assert(st::rarityColor(4) == 0xfc08 && st::rarityColor(9) == 0xffff);

    // Aviso pinta dentro do framebuffer e nao escreve fora.
    std::vector<uint8_t> frame(478 * 240 * 2, 0);
    st::paintNotice565(frame.data(), 478, 240, "BAU: ITEM GUARDADO",
                       true);
    int painted = 0;
    for (uint8_t b : frame) painted += b != 0;
    assert(painted > 100);
    std::vector<uint8_t> small(64 * 32 * 2, 0);
    st::paintNotice565(small.data(), 64, 32,
                       "TEXTO LONGO DEMAIS P/ CABER AQUI", false);
    st::paintNotice565(nullptr, 478, 240, "X", true);

    std::printf("bau compartilhado: ida/volta, parse estrito, "
                "regras e aviso OK\n");
    return 0;
}

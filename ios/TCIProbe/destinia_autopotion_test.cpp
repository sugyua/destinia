// Teste puro da regra da auto-pocao (build 65), sem UIKit/Unicorn:
// limiar estrito, cheio/morto/invalido nao gasta, menor frasco
// primeiro, tabela de itens validada, espera de 60 quadros e pintura
// do indicador/aviso no framebuffer RGB565.
#include "destinia_autopotion.h"

#include <cstdio>
#include <vector>

using namespace destinia_autopotion;

static int failures = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FALHOU linha %d: %s\n", __LINE__, #cond);         \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static std::vector<uint8_t> makeTable() {
    std::vector<uint8_t> table(158u * 166u, 0);
    for (int id = 0; id < 10; ++id) {
        const size_t at = static_cast<size_t>(id) * 166u;
        auto put = [&](size_t offset, int value) {
            table[at + offset] = static_cast<uint8_t>(value & 0xff);
            table[at + offset + 1] =
                static_cast<uint8_t>((value >> 8) & 0xff);
        };
        put(0, id);
        put(4, id / 5);
        put(6, id % 5);
    }
    return table;
}

int main() {
    // Padrao do PC: ligado, PV < 35%, PM < 25%.
    Config config;
    CHECK(config.enabled);
    CHECK(config.hpThreshold == 35);
    CHECK(config.mpThreshold == 25);

    // Limiar estrito: exatamente 35% nao usa, abaixo usa.
    CHECK(!belowThreshold(350, 1000, 35));
    CHECK(belowThreshold(349, 1000, 35));
    CHECK(!belowThreshold(250, 1000, 25));
    CHECK(belowThreshold(249, 1000, 25));
    CHECK(belowThreshold(0, 1000, 25)); // PM zerado usa
    // Cheio nao gasta, nem com limiar no maximo.
    CHECK(!belowThreshold(1000, 1000, 90));
    CHECK(!belowThreshold(1200, 1000, 90));
    // Invalido nao gasta.
    CHECK(!belowThreshold(10, 0, 35));
    CHECK(!belowThreshold(-1, 1000, 35));
    // Limiar fora da faixa e preso em 5..90.
    CHECK(clampThreshold(0) == 5);
    CHECK(clampThreshold(200) == 90);
    CHECK(belowThreshold(40, 1000, 0));
    CHECK(!belowThreshold(60, 1000, 0));

    // Tabela: so pocao do tipo/faixa certos valida.
    const std::vector<uint8_t> table = makeTable();
    CHECK(validPotionData(table, 0, kTypeHp));
    CHECK(validPotionData(table, 4, kTypeHp));
    CHECK(validPotionData(table, 5, kTypeMp));
    CHECK(validPotionData(table, 9, kTypeMp));
    CHECK(!validPotionData(table, 5, kTypeHp));
    CHECK(!validPotionData(table, 0, kTypeMp));
    CHECK(!validPotionData(table, 10, kTypeMp));
    CHECK(!validPotionData(std::vector<uint8_t>(100, 0), 0, kTypeHp));
    std::vector<uint8_t> broken = table;
    broken[4] = 1; // id 0 dizendo ser PM
    CHECK(!validPotionData(broken, 0, kTypeHp));

    // Escolha: menor frasco primeiro, ignora vazio/equipamento/outro
    // tipo e item que a tabela nao confirma.
    const std::vector<BagRecord> bag = {
        {1, 3, 2},  // PV faixa 3
        {1, 1, 1},  // PV faixa 1 (menor)
        {1, 0, 0},  // PV faixa 0, sem quantidade
        {2, 2, 5},  // nao e consumivel
        {1, 7, 4},  // PM faixa 2
        {1, 5, 1},  // PM faixa 0 (menor)
    };
    CHECK(choosePotionId(bag, table, kTypeHp) == 1);
    CHECK(choosePotionId(bag, table, kTypeMp) == 5);
    CHECK(choosePotionId({}, table, kTypeHp) == -1);
    CHECK(choosePotionId({{1, 42, 3}}, table, kTypeHp) == -1);

    // Espera: tentativa trava o tipo por 60 quadros; o outro tipo
    // continua livre (PV e PM baixos juntos usam os dois).
    Controller controller;
    CHECK(controller.ready(kTypeHp) && controller.ready(kTypeMp));
    controller.attempted(kTypeHp);
    controller.consumed(kTypeHp);
    CHECK(!controller.ready(kTypeHp));
    CHECK(controller.ready(kTypeMp));
    CHECK(controller.used[kTypeHp] == 1);
    CHECK(controller.noticeTimer == kNoticeFrames);
    for (int i = 0; i < kCooldownFrames - 1; ++i) controller.tick();
    CHECK(!controller.ready(kTypeHp));
    controller.tick();
    CHECK(controller.ready(kTypeHp));
    // Desligado nao tenta; erro desliga e avisa.
    controller.config.enabled = false;
    CHECK(!controller.ready(kTypeMp));
    controller.config.enabled = true;
    controller.disabledByError();
    CHECK(!controller.config.enabled);
    CHECK(controller.noticeType == 2);

    // Pintura: indicador e aviso escrevem pixels sem sair do quadro.
    std::vector<uint8_t> frame(478u * 240u * 2u, 0);
    paintIndicator565(frame.data(), 478, 240);
    paintNotice565(frame.data(), 478, 240, kTypeHp);
    paintNotice565(frame.data(), 478, 240, kTypeMp);
    paintNotice565(frame.data(), 478, 240, 2);
    size_t painted = 0;
    for (uint8_t byte : frame)
        if (byte) ++painted;
    CHECK(painted > 500);
    // Quadro minimo nao quebra.
    std::vector<uint8_t> tiny(400u * 240u * 2u, 0);
    paintIndicator565(tiny.data(), 400, 240);
    paintNotice565(tiny.data(), 400, 240, kTypeHp);

    if (failures) {
        std::printf("AUTO-POCAO: %d falha(s)\n", failures);
        return 1;
    }
    std::printf("AUTO-POCAO OK\n");
    return 0;
}

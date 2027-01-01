// Teste diferencial do Grp_fillRect nativo (build 52): a logica
// pura de destinia_fillrect.h contra uma transcricao independente
// do corpo ARM32 original (+0xab40), em casos de borda e aleatorios
// com semente fixa. Compara o framebuffer inteiro e os globais de
// rascunho do ALPHA16.
#include "destinia_fillrect.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {

int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::fprintf(stderr, "FALHOU linha %d: %s\n", __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

// Referencia: transcricao direta da desmontagem, sem reusar o header.
int16_t refI16(int32_t v) {
    return static_cast<int16_t>(static_cast<uint16_t>(v));
}

uint16_t refAlpha16(uint16_t dst, uint16_t color, uint32_t alpha,
                    uint32_t scratch[3]) {
    const uint32_t mask = 0x07e0f81fu;
    const uint32_t a = (dst | (uint32_t(dst) << 16)) & mask;
    const uint32_t b = (color | (uint32_t(color) << 16)) & mask;
    const uint32_t prod = uint32_t(uint64_t(a - b) * alpha);
    int32_t sp = 0;
    std::memcpy(&sp, &prod, 4);
    const uint32_t mixed = (b + uint32_t(sp >> 4)) & mask;
    scratch[0] = a;
    scratch[1] = b;
    scratch[2] = mixed;
    return uint16_t((mixed | (mixed >> 16)) & 0xffffu);
}

void refFillRect(std::vector<uint16_t> &fb, uint32_t fbW, uint32_t fbH,
                 int32_t x, int32_t y, int32_t w, int32_t h,
                 uint16_t color, bool alphaMode, uint32_t alpha,
                 uint32_t scratch[3]) {
    if (x < 0) {
        w = refI16(w - x);
        x = 0;
        if (x + w > int32_t(fbW)) w = refI16(int32_t(fbW) - x);
    } else if (x + w > int32_t(fbW)) {
        w = refI16(int32_t(fbW) - x);
    }
    if (y < 0) {
        h = refI16(y + h);
        y = 0;
        if (y + h > int32_t(fbH)) h = refI16(int32_t(fbH) - y);
    } else if (y + h > int32_t(fbH)) {
        h = refI16(int32_t(fbH) - y);
    }
    if (h <= 0 || w <= 0) return;
    const uint16_t wu = uint16_t(w);
    const int32_t strideRemain = refI16(int32_t(fbW) - wu);
    int64_t ptr = (int64_t(y) * fbW + x);
    for (int32_t row = 0; row < h; ++row) {
        for (uint32_t i = 0; i < wu; ++i) {
            uint16_t &dst = fb[size_t(ptr + i)];
            dst = alphaMode ? refAlpha16(dst, color, alpha, scratch)
                            : color;
        }
        ptr += int64_t(wu) + strideRemain;
    }
}

void runCase(uint32_t fbW, uint32_t fbH, int32_t x, int32_t y, int32_t w,
             int32_t h, uint16_t color, bool alphaMode, uint32_t alpha,
             std::mt19937 &rng) {
    std::vector<uint16_t> expected(size_t(fbW) * fbH);
    for (auto &px : expected) px = uint16_t(rng());
    std::vector<uint16_t> actual = expected;
    uint32_t refScratch[3] = {0xdead, 0xbeef, 0xcafe};
    refFillRect(expected, fbW, fbH, x, y, w, h, color, alphaMode, alpha,
                refScratch);

    const auto plan = destinia_fillrect::clip(x, y, w, h, fbW, fbH);
    destinia_fillrect::AlphaScratch scratch{0xdead, 0xbeef, 0xcafe};
    if (plan.draws()) {
        uint16_t *first = actual.data() + size_t(plan.y) * fbW + plan.x;
        if (alphaMode)
            destinia_fillrect::fillAlpha(first, plan, color, alpha,
                                         &scratch);
        else
            destinia_fillrect::fillSolid(first, plan, color);
    }
    CHECK(actual == expected);
    if (alphaMode && plan.draws()) {
        CHECK(scratch.a == refScratch[0]);
        CHECK(scratch.b == refScratch[1]);
        CHECK(scratch.mixed == refScratch[2]);
    }
}

} // namespace

int main() {
    std::mt19937 rng(52);
    // Bordas: tela 400x240, retangulos dentro/fora/negativos/zero.
    const int32_t cases[][4] = {
        {0, 0, 400, 240}, {10, 10, 100, 50}, {-20, 10, 100, 50},
        {10, -20, 100, 50}, {-20, -20, 100, 50}, {390, 230, 100, 50},
        {400, 0, 10, 10}, {0, 240, 10, 10}, {0, 0, 0, 10},
        {0, 0, 10, 0}, {0, 0, -5, 10}, {0, 0, 10, -5},
        {-400, 0, 100, 10}, {0, -240, 10, 100}, {399, 239, 1, 1},
        {200, 120, 1, 240}, {0, 0, 400, 1}, {-1, -1, 402, 242},
    };
    for (const auto &c : cases) {
        runCase(400, 240, c[0], c[1], c[2], c[3], 0xf800, false, 0, rng);
        runCase(400, 240, c[0], c[1], c[2], c[3], 0x07e0, true, 8, rng);
        runCase(400, 240, c[0], c[1], c[2], c[3], 0x001f, true, 15, rng);
        runCase(400, 240, c[0], c[1], c[2], c[3], 0xffff, true, 0, rng);
    }
    // Off-screen menor e maior que a tela.
    for (int i = 0; i < 300; ++i) {
        const uint32_t fbW = 16 + rng() % 500;
        const uint32_t fbH = 16 + rng() % 300;
        const int32_t x = int32_t(rng() % (fbW + 80)) - 40;
        const int32_t y = int32_t(rng() % (fbH + 80)) - 40;
        const int32_t w = int32_t(rng() % (fbW + 40)) - 10;
        const int32_t h = int32_t(rng() % (fbH + 40)) - 10;
        runCase(fbW, fbH, x, y, w, h, uint16_t(rng()), rng() % 2,
                rng() % 32, rng);
    }
    if (failures) {
        std::fprintf(stderr, "%d falhas\n", failures);
        return 1;
    }
    std::puts("PASSOU: fillRect nativo == transcricao do original "
              "(clip, solido, alpha e rascunho).");
    return 0;
}

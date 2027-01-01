// Teste diferencial do Grp_drawSimpleClipWImageP nativo (build 59):
// destinia_simpleclip.h contra uma transcricao de referencia direta
// da desmontagem (+0xb4bc): clip, modos 6/7/10 e copia opaca, com a
// regra da cor-chave de cada modo. Bordas + aleatorios.
#include "destinia_simpleclip.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace sc = destinia_simpleclip;
namespace dc = destinia_drawclip;

static uint32_t rngState = 0x59c110u;
static uint32_t rnd() {
    rngState = rngState * 1664525u + 1013904223u;
    return rngState >> 8;
}
static int32_t rndRange(int32_t lo, int32_t hi) {
    return lo + static_cast<int32_t>(rnd() % static_cast<uint32_t>(hi - lo + 1));
}

static uint16_t refPixel(uint16_t dst, uint16_t color,
                         const dc::Context &ctx, dc::Scratch *sc) {
    auto pack = [](uint16_t p) {
        return (p | (static_cast<uint32_t>(p) << 16)) & 0x07e0f81fu;
    };
    auto fold = [](uint32_t v) {
        return static_cast<uint16_t>((v | (v >> 16)) & 0xffffu);
    };
    if (ctx.drawOp == 6) { // bright (_Grp_drawBright16 via 0x8abc)
        const uint32_t m = pack(color);
        const uint32_t diff = 0x07e0f81fu - m;
        const int32_t prod = static_cast<int32_t>(diff * ctx.alpha);
        const uint32_t g =
            (m + static_cast<uint32_t>(prod >> 4)) & 0x07e0f81fu;
        sc->b = m; sc->hasB = true;
        sc->mixed = g; sc->hasMixed = true;
        return fold(g);
    }
    if (ctx.drawOp == 7) { // dark inline
        const uint32_t packed = pack(color);
        const int32_t factor = 16 - static_cast<int32_t>(ctx.alpha);
        const uint32_t v = static_cast<uint32_t>(
            (static_cast<int32_t>(packed) * factor) >> 4) & 0x07e0f81fu;
        sc->mixed = v; sc->hasMixed = true;
        return fold(v);
    }
    if (ctx.drawOp == 10) { // dodge com cor fixa, mascaras dos globais
        uint32_t out = 0;
        for (uint32_t m : {ctx.maskG, ctx.maskR, ctx.maskB}) {
            const uint32_t sum = (color & m) + (ctx.dodgeColor & m);
            out |= (static_cast<int32_t>(sum) < static_cast<int32_t>(m))
                       ? sum : m;
        }
        return static_cast<uint16_t>(out & 0xffffu);
    }
    (void)dst;
    return color; // copia opaca
}

static int failures = 0;
static void check(bool ok, const char *what, int trial) {
    if (!ok) {
        std::fprintf(stderr, "FALHA %s (caso %d)\n", what, trial);
        ++failures;
    }
}

int main() {
    const uint32_t ops[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 22, 99};
    for (int trial = 0; trial < 4000; ++trial) {
        const int32_t fbW = rndRange(1, 64);
        const int32_t fbH = rndRange(1, 48);
        const int32_t x = rndRange(-70, 70);
        const int32_t y = rndRange(-55, 55);
        const int32_t sx = rndRange(0, 20);
        const int32_t sy = rndRange(0, 20);
        const int32_t sw = rndRange(-5, 80);
        const int32_t sh = rndRange(-5, 60);
        const sc::Plan p = sc::plan(x, y, sx, sy, sw, sh, fbW, fbH);
        // Referencia do clip, na ordem do original.
        int32_t rx = x, ry = y, rsx = sx, rsy = sy, rsw = sw, rsh = sh;
        if (rx < 0) { rsw += rx; rsx -= rx; rx = 0; }
        if (fbW < rsw + rx) rsw = fbW - rx;
        if (ry < 0) { rsh += ry; rsy -= ry; ry = 0; }
        if (fbH < rsh + ry) rsh = fbH - ry;
        check(p.x == rx && p.y == ry && p.sx == rsx && p.sy == rsy &&
                  p.sw == rsw && p.sh == rsh,
              "clip", trial);
        if (!p.draws()) continue;
        check(p.x >= 0 && p.y >= 0 && p.x + p.sw <= fbW &&
                  p.y + p.sh <= fbH,
              "clip dentro do fb", trial);

        dc::Context ctx;
        ctx.drawOp = ops[rnd() % (sizeof(ops) / sizeof(ops[0]))];
        ctx.alpha = rndRange(0, 20);
        ctx.key = (trial % 7 == 0) ? 0x12345u : (rnd() & 0xffffu);
        ctx.dodgeColor = static_cast<uint16_t>(rnd());
        ctx.maskR = 0xf800; ctx.maskB = 0x001f; ctx.maskG = 0x07e0;

        std::vector<uint16_t> palette(256);
        for (auto &c : palette) c = static_cast<uint16_t>(rnd());
        if (ctx.key <= 0xffffu) palette[3] = static_cast<uint16_t>(ctx.key);
        std::vector<uint8_t> indices(
            static_cast<size_t>(p.sw) * p.sh);
        for (auto &i : indices) i = static_cast<uint8_t>(rnd());
        indices[0] = 3; // garante a cor-chave no caminho

        std::vector<uint16_t> dstA(
            static_cast<size_t>(fbW) * fbH), dstB;
        for (auto &v : dstA) v = static_cast<uint16_t>(rnd());
        dstB = dstA;
        dc::Scratch scratchA, scratchB;
        sc::draw(dstA.data() + p.y * fbW + p.x, fbW, indices.data(),
                 palette.data(), p, ctx, &scratchA);
        for (int32_t row = 0; row < p.sh; ++row) {
            for (int32_t col = 0; col < p.sw; ++col) {
                const uint16_t color =
                    palette[indices[static_cast<size_t>(row) * p.sw + col]];
                uint16_t &dst = dstB[(p.y + row) * fbW + p.x + col];
                if (ctx.drawOp == 6 &&
                    static_cast<uint32_t>(color) == ctx.key)
                    continue;
                dst = refPixel(dst, color, ctx, &scratchB);
            }
        }
        check(dstA == dstB, "pixels", trial);
        check(scratchA.hasA == scratchB.hasA &&
                  scratchA.hasB == scratchB.hasB &&
                  scratchA.hasMixed == scratchB.hasMixed &&
                  (!scratchA.hasB || scratchA.b == scratchB.b) &&
                  (!scratchA.hasMixed || scratchA.mixed == scratchB.mixed),
              "scratch", trial);
    }
    if (failures) {
        std::fprintf(stderr, "%d falhas\n", failures);
        return 1;
    }
    std::printf("destinia_simpleclip: OK (4000 casos)\n");
    return 0;
}

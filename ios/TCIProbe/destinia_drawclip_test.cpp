// Teste diferencial do Grp_drawClipWImageP nativo (build 53): a
// logica pura de destinia_drawclip.h contra uma transcricao de
// referencia escrita direto da desmontagem (clip por eixo, flip/
// transposicao, formulas de modo, aura, scratch). Casos de borda +
// aleatorios deterministicos em todos os drawOp e flips.
#include "destinia_drawclip.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace dc = destinia_drawclip;

static uint32_t rngState = 0x53d00d5u;
static uint32_t rnd() {
    rngState = rngState * 1664525u + 1013904223u;
    return rngState >> 8;
}
static int32_t rndRange(int32_t lo, int32_t hi) {
    return lo + static_cast<int32_t>(rnd() % static_cast<uint32_t>(hi - lo + 1));
}

// Referencia: clip de um eixo na forma fechada (s=+1/-1).
static void refClipAxis(int32_t &pos, int32_t &off, int32_t &ext,
                        int32_t lim, int32_t s) {
    if (s > 0) {
        if (pos < 0) { off += -pos; ext += pos; pos = 0; }
        if (pos + ext > lim) ext = lim - pos;
    } else {
        if (pos > lim - 1) { off += pos - (lim - 1); ext -= pos - (lim - 1); pos = lim - 1; }
        if (ext - 1 > pos) ext = pos + 1;
    }
}

static uint16_t refBlend(uint16_t dst, uint16_t color,
                         const dc::Context &ctx, dc::Scratch *sc) {
    auto pack = [](uint16_t p) {
        return (p | (static_cast<uint32_t>(p) << 16)) & 0x07e0f81fu;
    };
    auto fold = [](uint32_t v) {
        return static_cast<uint16_t>((v | (v >> 16)) & 0xffffu);
    };
    auto alpha = [&](uint16_t d, uint16_t c) {
        const uint32_t a = pack(d), b = pack(c);
        const int32_t prod = static_cast<int32_t>((a - b) * ctx.alpha);
        const uint32_t mixed = (b + static_cast<uint32_t>(prod >> 4)) & 0x07e0f81fu;
        sc->a = a; sc->hasA = true;
        sc->b = b; sc->hasB = true;
        sc->mixed = mixed; sc->hasMixed = true;
        return fold(mixed);
    };
    auto mul = [](uint16_t a, uint16_t b) {
        return static_cast<uint16_t>(
            ((((a >> 11) & 31) * ((b >> 11) & 31) >> 5) << 11) |
            ((((a >> 5) & 63) * ((b >> 5) & 63) >> 6) << 5) |
            (((a & 31) * (b & 31)) >> 5));
    };
    auto screen = [](uint16_t d, uint16_t c) {
        const uint32_t r = 31 - ((31 - (d >> 11)) * (31 - (c >> 11)) >> 5);
        const uint32_t g = 63 - ((63 - ((d >> 5) & 63)) * (63 - ((c >> 5) & 63)) >> 6);
        const uint32_t b = 31 - ((31 - (d & 31)) * (31 - (c & 31)) >> 5);
        return static_cast<uint16_t>((r << 11) | (g << 5) | b);
    };
    auto dodge = [&](uint16_t d, uint16_t c) {
        uint32_t out = 0;
        for (uint32_t m : {0x07e0u, 0xf800u, 0x001fu}) {
            const uint32_t sum = (d & m) + (c & m);
            out |= sum < m ? sum : m;
        }
        return static_cast<uint16_t>(out);
    };
    switch (ctx.drawOp) {
    case 1: return alpha(dst, color);
    case 2: {
        uint32_t out = 0;
        for (uint32_t m : {0x07e0u, 0xf800u, 0x001fu})
            out |= (dst & m) >= (color & m) ? (dst & m) : (color & m);
        return static_cast<uint16_t>(out);
    }
    case 3: return mul(dst, color);
    case 4: return dodge(dst, color);
    case 5: return screen(dst, color);
    case 6: {
        const uint32_t m = pack(color);
        const int32_t prod =
            static_cast<int32_t>((0x07e0f81fu - m) * ctx.alpha);
        const uint32_t g = (m + static_cast<uint32_t>(prod >> 4)) & 0x07e0f81fu;
        sc->b = m; sc->hasB = true;
        sc->mixed = g; sc->hasMixed = true;
        return fold(g);
    }
    case 7: {
        const uint32_t v = static_cast<uint32_t>(
            (static_cast<int32_t>(pack(color)) *
             (16 - static_cast<int32_t>(ctx.alpha))) >> 4) & 0x07e0f81fu;
        sc->mixed = v; sc->hasMixed = true;
        return fold(v);
    }
    case 8: {
        const uint32_t gray =
            ((color & 0x1fu) + (color >> 11) + ((color & 0x7e0u) >> 5)) >> 2;
        sc->mixed = gray; sc->hasMixed = true;
        return static_cast<uint16_t>((gray << 11) | (gray << 6) | gray);
    }
    case 10: return dodge(color, ctx.dodgeColor);
    case 20: return alpha(dst, mul(dst, color));
    case 21: return alpha(dst, screen(dst, color));
    case 22: return alpha(dst, dodge(dst, color));
    default: return color;
    }
}

static int failures = 0;
#define CHECK(cond, ...)                                       \
    do {                                                       \
        if (!(cond)) {                                         \
            std::printf("FALHOU %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                          \
            std::printf("\n");                                 \
            ++failures;                                        \
        }                                                      \
    } while (0)

// Um caso completo: imagem imgW x imgH, framebuffer fbW x fbH com
// margem (p/ o aura ler fora do retangulo), compara plano, buffer
// e scratch entre a logica pura e a referencia.
static void runCase(int32_t fbW, int32_t fbH, int32_t imgW, int32_t imgH,
                    int32_t x, int32_t y, int32_t sx, int32_t sy,
                    int32_t sw, int32_t sh, int32_t flip,
                    int16_t anchorX, int16_t anchorY,
                    const dc::Context &ctx) {
    std::vector<uint16_t> palette(256);
    for (auto &c : palette) c = static_cast<uint16_t>(rnd());
    palette[3] = static_cast<uint16_t>(ctx.key); // alguns pixels key
    std::vector<uint8_t> image(static_cast<size_t>(imgW) * imgH);
    for (auto &v : image) v = static_cast<uint8_t>(rnd() % 256);

    const dc::Plan p = dc::plan(x, y, sx, sy, sw, sh, flip, anchorX,
                                anchorY, fbW, fbH);
    // Referencia do plano.
    int32_t sb = (flip & 1) ? -1 : 1, sl = (flip & 2) ? -1 : 1;
    int32_t rRectX, rRectY, rSx = sx, rSy = sy, rSw = sw, rSh = sh;
    int32_t rB, rC;
    if (flip <= 3) {
        rRectX = x - sb * anchorX; rRectY = y - sl * anchorY;
        refClipAxis(rRectX, rSx, rSw, fbW, sb);
        refClipAxis(rRectY, rSy, rSh, fbH, sl);
        rB = sb; rC = sl * fbW - sb * rSw;
    } else {
        if (flip & 4) { const int32_t t = sb; sb = sl; sl = -t; }
        else if (flip & 8) { const int32_t t = sb; sb = -sl; sl = t; }
        rRectX = x - sb * anchorY; rRectY = y - sl * anchorX;
        refClipAxis(rRectX, rSy, rSh, fbW, sb);
        refClipAxis(rRectY, rSx, rSw, fbH, sl);
        rB = sl * fbW; rC = sb - rSw * sl * fbW;
    }
    CHECK(p.rectX == rRectX && p.rectY == rRectY && p.sx == rSx &&
              p.sy == rSy && p.sw == rSw && p.sh == rSh && p.b == rB &&
              p.c == rC,
          "plano flip=%d op=%u: (%d,%d,%d,%d,%d,%d,b=%d,c=%d) != ref "
          "(%d,%d,%d,%d,%d,%d,b=%d,c=%d)",
          flip, ctx.drawOp, p.rectX, p.rectY, p.sx, p.sy, p.sw, p.sh,
          p.b, p.c, rRectX, rRectY, rSx, rSy, rSw, rSh, rB, rC);
    if (!p.draws()) return;
    // Fora da imagem o runtime cai p/ fallback; o teste so desenha
    // dentro dela, como o caminho nativo.
    if (p.sx < 0 || p.sy < 0 || p.sx + p.sw > imgW || p.sy + p.sh > imgH)
        return;

    std::vector<uint8_t> indices(static_cast<size_t>(p.sw) * p.sh);
    for (int32_t row = 0; row < p.sh; ++row)
        for (int32_t col = 0; col < p.sw; ++col)
            indices[static_cast<size_t>(row) * p.sw + col] =
                image[static_cast<size_t>(p.sy + row) * imgW + p.sx + col];

    // Buffer fbW x (fbH+4): margem vertical p/ o aura ler a linha
    // acima/abaixo do retangulo, como no framebuffer real.
    std::vector<uint16_t> gotFb(static_cast<size_t>(fbW) * (fbH + 4));
    std::vector<uint16_t> wantFb(static_cast<size_t>(fbW) * (fbH + 4));
    for (size_t i = 0; i < gotFb.size(); ++i)
        gotFb[i] = wantFb[i] = static_cast<uint16_t>(rnd());
    uint16_t *g = gotFb.data() + (2 + p.rectY) * fbW + p.rectX;
    uint16_t *w = wantFb.data() + (2 + p.rectY) * fbW + p.rectX;
    dc::Scratch gotScratch, wantScratch;
    dc::draw(g, indices.data(), palette.data(), p, ctx, &gotScratch);
    const int32_t auraOff =
        (ctx.drawOp == 9) ? dc::auraOffsetPixels(p.b, p.c, ctx.screenW) : 0;
    for (int32_t outer = 0; outer < p.sh; ++outer) {
        for (int32_t inner = 0; inner < p.sw; ++inner) {
            const uint16_t color =
                palette[indices[static_cast<size_t>(outer) * p.sw + inner]];
            if (color == ctx.key) continue;
            uint16_t *pixel = w + outer * (static_cast<int64_t>(p.b) * p.sw + p.c) +
                              inner * p.b;
            if (ctx.drawOp == 9) {
                if (outer == 0 || inner == 0 || outer >= p.sh - 1 ||
                    inner >= p.sw - 1)
                    continue;
                *pixel = *(pixel + auraOff);
            } else {
                *pixel = refBlend(*pixel, color, ctx, &wantScratch);
            }
        }
    }
    CHECK(gotFb == wantFb, "buffer flip=%d op=%u alpha=%u", flip,
          ctx.drawOp, ctx.alpha);
    CHECK(gotScratch.hasA == wantScratch.hasA &&
              gotScratch.hasB == wantScratch.hasB &&
              gotScratch.hasMixed == wantScratch.hasMixed &&
              (!gotScratch.hasA || gotScratch.a == wantScratch.a) &&
              (!gotScratch.hasB || gotScratch.b == wantScratch.b) &&
              (!gotScratch.hasMixed ||
               gotScratch.mixed == wantScratch.mixed),
          "scratch flip=%d op=%u", flip, ctx.drawOp);
}

int main() {
    const uint32_t ops[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
                            19, 20, 21, 22, 23, 100};
    const int32_t flips[] = {-2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 16};
    for (uint32_t op : ops) {
        for (int32_t flip : flips) {
            dc::Context ctx;
            ctx.drawOp = op;
            ctx.alpha = 5;
            ctx.key = 0xf81f;
            ctx.dodgeColor = 0x07e0;
            ctx.screenW = 400;
            runCase(400, 240, 64, 48, 100, 80, 4, 4, 40, 30, flip, 8, 6, ctx);
            // Clip nos quatro lados.
            runCase(400, 240, 64, 48, -10, -5, 0, 0, 64, 48, flip, 0, 0, ctx);
            runCase(400, 240, 64, 48, 390, 230, 0, 0, 64, 48, flip, 0, 0, ctx);
            runCase(400, 240, 64, 48, 10, 10, 0, 0, 64, 48, flip, 60, 44, ctx);
            // Fora da tela / tamanho zero.
            runCase(400, 240, 64, 48, -200, 0, 0, 0, 64, 48, flip, 0, 0, ctx);
            runCase(400, 240, 64, 48, 0, 0, 0, 0, 1, 1, flip, 0, 0, ctx);
            runCase(400, 240, 64, 48, 0, 0, 0, 0, 2, 2, flip, 0, 0, ctx);
            runCase(400, 240, 64, 48, 0, 0, 0, 0, 3, 3, flip, 0, 0, ctx);
        }
    }
    // Alpha nas bordas.
    for (uint32_t alpha : {0u, 1u, 16u, 256u}) {
        for (uint32_t op : {1u, 6u, 7u, 20u, 21u, 22u}) {
            dc::Context ctx;
            ctx.drawOp = op; ctx.alpha = alpha; ctx.key = 0xf81f;
            ctx.screenW = 400;
            runCase(400, 240, 32, 32, 50, 50, 0, 0, 32, 32, 0, 0, 0, ctx);
        }
    }
    // Aleatorios.
    for (int i = 0; i < 600; ++i) {
        dc::Context ctx;
        ctx.drawOp = ops[rnd() % (sizeof(ops) / sizeof(ops[0]))];
        ctx.alpha = rndRange(0, 16);
        ctx.key = 0xf81f;
        ctx.dodgeColor = static_cast<uint16_t>(rnd());
        const int32_t fbW = rndRange(40, 400), fbH = rndRange(40, 240);
        ctx.screenW = static_cast<uint16_t>(fbW);
        const int32_t imgW = rndRange(1, 80), imgH = rndRange(1, 80);
        runCase(fbW, fbH, imgW, imgH, rndRange(-60, fbW + 20),
                rndRange(-60, fbH + 20), rndRange(0, imgW - 1),
                rndRange(0, imgH - 1), rndRange(1, imgW),
                rndRange(1, imgH), flips[rnd() % 13],
                static_cast<int16_t>(rndRange(-20, 40)),
                static_cast<int16_t>(rndRange(-20, 40)), ctx);
    }
    if (failures) {
        std::printf("FALHOU: %d casos\n", failures);
        return 1;
    }
    std::printf("PASSOU: drawClip nativo == transcricao do original "
                "(todos os ops/flips, clip, aura, scratch)\n");
    return 0;
}

#pragma once
// Build 53: Grp_drawClipWImageP inteiro em nativo (antes so a coluna
// do modo normal, em +0xbd96, era substituida; a medicao ao vivo na
// gameplay da build 52 mostrou 872.440 instrucoes/quadro dentro da
// funcao -- setup, clipping, laco de colunas e os modos inline --
// mais 137.408 do _Grp_drawAura16).
//
// Semantica transcrita da desmontagem de Grp_drawClipWImageP
// (+0xbb90, 1548 bytes, Android 1.0.6) e dos callees de modo:
//   Grp_drawClipWImageP(handle, x, y, img, sx, sy, sw, sh, flip,
//                       palIndex)   // sx..palIndex na pilha
//   - handle == Grp[0] (tela): nao faz nada, nem muta a pilha
//   - flip: bit0 = passo X -1, bit1 = passo Y -1; flip>3 transpõe
//     os eixos (bits 2/3 trocam os sinais) e as ancoras
//   - Grp_setValidRect clipa sx/sy/sw/sh contra o framebuffer e
//     MUTa os valores na pilha do chamador (write-back obrigatorio
//     sempre que o clip rodou, mesmo sem desenhar)
//   - cor = paleta[src]; cor == Grp+0x50 (key) pula o pixel
//   - Grp+0x64 (drawOp) escolhe a formula: 0/11-19/>22 normal,
//     1 alpha, 2 lighten, 3 multiply, 4 dodge, 5 screen, 6 bright,
//     7 dark, 8 gray, 9 aura, 10 dodge-cor, 20 alp-multiply,
//     21 alp-screen, 22 alp-dodge
// Este cabecalho e a parte pura (clip + formulas + travessia num
// buffer RGB565); o hook no runtime resolve contexto/framebuffer/
// paleta e cai para o corpo emulado fora dos casos cobertos
// (sobreposicao destino/fonte/paleta/globais, leitura fora da
// imagem, handle>4, ponteiros nulos). Prova no CI: teste
// diferencial + quadros com hash identico ao original.
#include <cstdint>
#include <cstring>

namespace destinia_drawclip {

// Um eixo do Grp_setValidRect (+0x9ec0), transcrito com a mesma
// aritmetica i32 (wrap incluido via uint32 nas multiplicacoes).
inline void clipAxis(int32_t &pos, int32_t &srcOff, int32_t &ext,
                     int32_t lim, int32_t s) {
    const int32_t t = (s > 0) ? 0 : lim - 1;
    const int32_t lo = (s > 0) ? 0 : s * (lim - 1);
    const int32_t hi = (s > 0) ? s * (lim - 1) : 0;
    const int32_t edge = (s > 0) ? lim - 1 : 0;
    if (s * pos < lo) {
        srcOff += s * (t - pos);
        ext += s * (pos - t);
        pos = t;
    }
    if (s * (pos + s * (ext - 1)) > hi) ext = s * (edge - pos) + 1;
}

struct Plan {
    int32_t rectX = 0, rectY = 0; // canto de destino pos-ancora/clip
    int32_t sx = 0, sy = 0, sw = 0, sh = 0; // mutados pelo clip
    int32_t a = 0; // extra externo da fonte (bytes): imgW - sw
    int32_t b = 0; // passo interno do destino (pixels)
    int32_t c = 0; // extra externo do destino (pixels)
    bool draws() const { return sw > 0 && sh > 0; }
};

// Setup + clip identicos ao original. anchorX/anchorY sao os i16 da
// imagem (+0xc/+0xe); fbW/fbH i32 cheios (sem truncar p/ u16).
inline Plan plan(int32_t x, int32_t y, int32_t sx, int32_t sy,
                 int32_t sw, int32_t sh, int32_t flip, int16_t anchorX,
                 int16_t anchorY, int32_t fbW, int32_t fbH) {
    int32_t sb = (flip & 1) ? -1 : 1;
    int32_t sl = (flip & 2) ? -1 : 1;
    Plan p;
    if (flip <= 3) {
        p.rectX = x - sb * anchorX;
        p.rectY = y - sl * anchorY;
        p.sx = sx; p.sy = sy; p.sw = sw; p.sh = sh;
        clipAxis(p.rectX, p.sx, p.sw, fbW, sb);
        clipAxis(p.rectY, p.sy, p.sh, fbH, sl);
        p.b = sb;
        p.c = sl * fbW - sb * p.sw;
    } else {
        if (flip & 4) { const int32_t t = sb; sb = sl; sl = -t; }
        else if (flip & 8) { const int32_t t = sb; sb = -sl; sl = t; }
        p.rectX = x - sb * anchorY;
        p.rectY = y - sl * anchorX;
        p.sx = sx; p.sy = sy; p.sw = sw; p.sh = sh;
        // Eixos trocados: eixo1 = rectX/sy/sh, eixo2 = rectY/sx/sw.
        clipAxis(p.rectX, p.sy, p.sh, fbW, sb);
        clipAxis(p.rectY, p.sx, p.sw, fbH, sl);
        p.b = sl * fbW;
        p.c = sb - p.sw * sl * fbW;
    }
    return p;
}

struct Context {
    uint32_t drawOp = 0;
    uint32_t alpha = 0;       // Grp+0x68
    uint32_t key = 0;         // Grp+0x50
    uint16_t dodgeColor = 0;  // Grp+0x70 (u16)
    uint16_t screenW = 0;     // Grp+0x5c (u16, so o aura)
    // Mascaras de canal lidas dos globais (GOT +0x7c/+0x214/+0x2c8).
    uint32_t maskR = 0xf800, maskB = 0x001f, maskG = 0x07e0;
};

// Globais de rascunho que o original deixa escritos (ultimo pixel
// nao-key): +0x2bc (a), +0x20c (b), +0x264 (mixed). has* diz quais
// foram tocados nesta chamada.
struct Scratch {
    uint32_t a = 0, b = 0, mixed = 0;
    bool hasA = false, hasB = false, hasMixed = false;
};

inline uint32_t pack565(uint16_t p) {
    return (p | (static_cast<uint32_t>(p) << 16)) & 0x07e0f81fu;
}
inline uint16_t fold565(uint32_t v) {
    return static_cast<uint16_t>((v | (v >> 16)) & 0xffffu);
}

// ALPHA16 original (+0x8a6c), igual ao do fillRect nativo.
inline uint16_t alpha16(uint16_t dst, uint16_t color, uint32_t alpha,
                        Scratch *scratch) {
    const uint32_t a = pack565(dst);
    const uint32_t b = pack565(color);
    const uint32_t product =
        static_cast<uint32_t>(static_cast<uint64_t>(a - b) * alpha);
    int32_t signedProduct = 0;
    std::memcpy(&signedProduct, &product, sizeof(product));
    const uint32_t mixed =
        (b + static_cast<uint32_t>(signedProduct >> 4)) & 0x07e0f81fu;
    if (scratch) {
        scratch->a = a; scratch->hasA = true;
        scratch->b = b; scratch->hasB = true;
        scratch->mixed = mixed; scratch->hasMixed = true;
    }
    return fold565(mixed);
}

// _Grp_pxlMultiply (+0x9014) com os parametros RGB565 validados.
inline uint16_t pxlMultiply(uint16_t a, uint16_t b) {
    const uint32_t hi = (((a >> 11) & 31u) * ((b >> 11) & 31u) >> 5) << 11;
    const uint32_t mid = (((a >> 5) & 63u) * ((b >> 5) & 63u) >> 6) << 5;
    const uint32_t low = ((a & 31u) * (b & 31u)) >> 5;
    return static_cast<uint16_t>((hi | mid | low) & 0xffffu);
}

inline uint16_t screen565(uint16_t dst, uint16_t color) {
    const uint32_t r = 31u - (((31u - (dst >> 11)) * (31u - (color >> 11))) >> 5);
    const uint32_t g = 63u - (((63u - ((dst >> 5) & 63u)) *
                               (63u - ((color >> 5) & 63u))) >> 6);
    const uint32_t b = 31u - (((31u - (dst & 31u)) * (31u - (color & 31u))) >> 5);
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// Dodge/lighten por canal com as mascaras dos globais; comparacoes
// signed como no original (valores sao pequenos, mas replicado).
inline uint16_t dodge565(uint16_t dst, uint16_t color, const Context &ctx) {
    uint32_t out = 0;
    const uint32_t masks[3] = {ctx.maskG, ctx.maskR, ctx.maskB};
    for (uint32_t m : masks) {
        const uint32_t sum = (dst & m) + (color & m);
        out |= (static_cast<int32_t>(sum) < static_cast<int32_t>(m)) ? sum : m;
    }
    return static_cast<uint16_t>(out & 0xffffu);
}
inline uint16_t lighten565(uint16_t dst, uint16_t color, const Context &ctx) {
    uint32_t out = 0;
    const uint32_t masks[3] = {ctx.maskG, ctx.maskR, ctx.maskB};
    for (uint32_t m : masks) {
        const uint32_t d = dst & m, c = color & m;
        out |= (static_cast<int32_t>(d) >= static_cast<int32_t>(c)) ? d : c;
    }
    return static_cast<uint16_t>(out & 0xffffu);
}

// Deslocamento do aura em pixels (i16), de _Grp_drawAura16: depende
// dos sinais de B/C e da largura da tela Grp+0x5c.
inline int32_t auraOffsetPixels(int32_t b, int32_t c, uint16_t screenW) {
    uint16_t aura;
    if (c > 0) aura = (b > 0) ? static_cast<uint16_t>(screenW - 1)
                    : (b < 0) ? static_cast<uint16_t>(screenW + 1)
                              : static_cast<uint16_t>(~screenW);
    else if (c == 0) aura = static_cast<uint16_t>(~screenW);
    else aura = (b > 0) ? static_cast<uint16_t>(1 - screenW)
                        : static_cast<uint16_t>(~screenW);
    return static_cast<int16_t>(aura);
}

// Formula de um pixel (cor != key garantido por quem chama), exceto
// o aura (op 9), que copia do proprio destino e e tratado na
// travessia. dst e o pixel atual do destino.
inline uint16_t blendPixel(uint16_t dst, uint16_t color,
                           const Context &ctx, Scratch *scratch) {
    switch (ctx.drawOp) {
    case 1:
        return alpha16(dst, color, ctx.alpha, scratch);
    case 2:
        return lighten565(dst, color, ctx);
    case 3:
        return pxlMultiply(dst, color);
    case 4:
        return dodge565(dst, color, ctx);
    case 5:
        return screen565(dst, color);
    case 6: { // bright: ignora dst
        const uint32_t m = pack565(color);
        const uint32_t diff = 0x07e0f81fu - m;
        const uint32_t product =
            static_cast<uint32_t>(static_cast<uint64_t>(diff) * ctx.alpha);
        int32_t signedProduct = 0;
        std::memcpy(&signedProduct, &product, sizeof(product));
        const uint32_t g =
            (m + static_cast<uint32_t>(signedProduct >> 4)) & 0x07e0f81fu;
        if (scratch) {
            scratch->b = m; scratch->hasB = true;
            scratch->mixed = g; scratch->hasMixed = true;
        }
        return fold565(g);
    }
    case 7: { // dark: ignora dst
        const uint32_t packed = pack565(color);
        const int32_t factor = 16 - static_cast<int32_t>(ctx.alpha);
        const uint32_t v = static_cast<uint32_t>(
            (static_cast<int32_t>(packed) * factor) >> 4) & 0x07e0f81fu;
        if (scratch) { scratch->mixed = v; scratch->hasMixed = true; }
        return fold565(v);
    }
    case 8: { // gray: ignora dst
        const uint32_t gray =
            ((color & ctx.maskB) + (color >> 11) +
             ((color & ctx.maskG) >> 5)) >> 2;
        if (scratch) { scratch->mixed = gray; scratch->hasMixed = true; }
        return static_cast<uint16_t>((gray << 11) | (gray << 6) | gray);
    }
    case 10: // dodge com cor fixa, ignora dst
        return dodge565(color, ctx.dodgeColor, ctx);
    case 20:
        return alpha16(dst, pxlMultiply(dst, color), ctx.alpha, scratch);
    case 21:
        return alpha16(dst, screen565(dst, color), ctx.alpha, scratch);
    case 22:
        return alpha16(dst, dodge565(dst, color, ctx), ctx.alpha, scratch);
    default: // 0, 11-19, >22: normal
        return color;
    }
}

// Travessia comum: externo sh, interno sw. `indices` sao as linhas
// da fonte ja recortadas (sw bytes por linha, sh linhas); `palette`
// tem 256 cores; `dst` aponta p/ o primeiro pixel de destino dentro
// de um buffer onde 1 pixel = 1 uint16_t e os passos b/c sao em
// pixels. Quem chama garante que toda a faixa acessada (incl. a
// fonte do aura) cabe no buffer. Processa em ordem, como o
// original (o aura le pixels que podem ja ter sido escritos).
inline void draw(uint16_t *dst, const uint8_t *indices,
                 const uint16_t *palette, const Plan &p,
                 const Context &ctx, Scratch *scratch) {
    const int64_t innerStep = p.b;
    const int64_t outerStep =
        static_cast<int64_t>(p.b) * p.sw + p.c;
    const int32_t auraOff =
        (ctx.drawOp == 9) ? auraOffsetPixels(p.b, p.c, ctx.screenW) : 0;
    for (int32_t outer = 0; outer < p.sh; ++outer) {
        uint16_t *rowDst = dst + outer * outerStep;
        const uint8_t *rowSrc = indices + static_cast<size_t>(outer) * p.sw;
        for (int32_t inner = 0; inner < p.sw; ++inner) {
            const uint16_t color = palette[rowSrc[inner]];
            if (color == ctx.key) continue;
            uint16_t *pixel = rowDst + inner * innerStep;
            if (ctx.drawOp == 9) {
                // So o interior desenha; copia do destino deslocado.
                if (outer == 0 || inner == 0 || outer >= p.sh - 1 ||
                    inner >= p.sw - 1)
                    continue;
                *pixel = *(pixel + auraOff);
            } else {
                *pixel = blendPixel(*pixel, color, ctx, scratch);
            }
        }
    }
}

} // namespace destinia_drawclip

#pragma once
// Build 59: Grp_drawSimpleClipWImageP (+0xb4bc, 664 bytes) inteiro
// em nativo. Antes so o laco interno de pixels do modo normal
// (+0xb5f2) era substituido; o SLOW_PROFILE da build 58 mediu o
// quadro do golpe critico em ~970 ms com simpleClip:908-911 ms em
// 416 chamadas -- o custo era o setup/clipping/lacos ARM32 em volta
// do laco, repetido por chamada.
//
// Semantica transcrita da desmontagem:
//   Grp_drawSimpleClipWImageP(handle, x, y, img, sx, sy, sw, sh,
//                             palIndex u16)  // sx..palIndex na pilha
//   - handle == Grp[0] (tela): nao faz nada, nem muta a pilha
//   - clip simples contra o framebuffer (sem ancora/flip): x<0
//     desloca sx e encolhe sw; idem y/sy/sh; direita/baixo encolhem
//     sw/sh. Write-back na pilha: sx (so se x<0), sy (so se y<0) e
//     sh; sw nunca e escrito de volta.
//   - sem imagem (DPTR 0) ou bpp != 16: retorna apos o clip
//   - drawOp (Grp+0x64): 6 bright (pula a cor-chave Grp+0x50,
//     formula do _Grp_drawBright16), 7 dark (sem pular chave),
//     10 dodge com cor fixa Grp+0x70 (sem pular chave), qualquer
//     outro = copia opaca da paleta (sem pular chave)
// Formulas reusadas de destinia_drawclip.h (ops 6/7/10 identicas,
// incl. scratch). Este cabecalho e a parte pura; o hook no runtime
// resolve contexto/framebuffer/paleta e cai para o corpo emulado
// fora dos casos cobertos.
#include "destinia_drawclip.h"
#include <cstdint>

namespace destinia_simpleclip {

struct Plan {
    int32_t x = 0, y = 0;       // destino pos-clip
    int32_t sx = 0, sy = 0;     // fonte pos-clip (write-back)
    int32_t sw = 0, sh = 0;     // extensoes pos-clip (sh write-back)
    bool draws() const { return sw > 0 && sh > 0; }
};

// Clip identico ao original (aritmetica i32; quem chama garante
// valores longe de overflow, senao fallback).
inline Plan plan(int32_t x, int32_t y, int32_t sx, int32_t sy,
                 int32_t sw, int32_t sh, int32_t fbW, int32_t fbH) {
    Plan p;
    p.x = x; p.y = y; p.sx = sx; p.sy = sy; p.sw = sw; p.sh = sh;
    if (p.x < 0) {
        p.sw += p.x;
        p.sx -= p.x;
        p.x = 0;
    }
    if (fbW < p.sw + p.x) p.sw = fbW - p.x;
    if (p.y < 0) {
        p.sh += p.y;
        p.sy -= p.y;
        p.y = 0;
    }
    if (fbH < p.sh + p.y) p.sh = fbH - p.y;
    return p;
}

// Travessia: externo sh, interno sw, destino com passo fbW.
// `indices` sao as linhas da fonte ja recortadas (sw bytes/linha);
// `palette` tem 256 cores; ctx.drawOp/key/alpha/dodgeColor/mascaras
// como no drawClip. So os ops 6/7/10 usam formula; o resto copia.
inline void draw(uint16_t *dst, int32_t fbW, const uint8_t *indices,
                 const uint16_t *palette, const Plan &p,
                 const destinia_drawclip::Context &ctx,
                 destinia_drawclip::Scratch *scratch) {
    for (int32_t row = 0; row < p.sh; ++row) {
        uint16_t *rowDst = dst + static_cast<int64_t>(row) * fbW;
        const uint8_t *rowSrc =
            indices + static_cast<size_t>(row) * p.sw;
        for (int32_t col = 0; col < p.sw; ++col) {
            const uint16_t color = palette[rowSrc[col]];
            switch (ctx.drawOp) {
            case 6: // bright: unico modo que pula a cor-chave
                // cmp de 32 bits: chave > 0xffff nunca casa.
                if (static_cast<uint32_t>(color) == ctx.key) continue;
                rowDst[col] = destinia_drawclip::blendPixel(
                    rowDst[col], color, ctx, scratch);
                break;
            case 7:  // dark
            case 10: // dodge com cor fixa
                rowDst[col] = destinia_drawclip::blendPixel(
                    rowDst[col], color, ctx, scratch);
                break;
            default: // copia opaca, chave incluida
                rowDst[col] = color;
                break;
            }
        }
    }
}

} // namespace destinia_simpleclip

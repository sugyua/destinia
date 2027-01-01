#pragma once
// Build 52: Grp_fillRect inteiro em nativo (antes so o loop de pixels
// da linha, em +0xac70, era substituido; o custo medido ao vivo na
// selecao de personagens era o ARM32 em volta: entrada, clipping,
// laco de linhas e chamadas repetidas).
//
// Semantica transcrita da desmontagem de Grp_fillRect (+0xab40, 448
// bytes, Android 1.0.6):
//   Grp_fillRect(handle, x, y, w, h)  // h int16 na pilha
//   - handle == Grp[0] (tela): nao faz nada
//   - clip x contra a largura do framebuffer; x<0 vira 0 e
//     w = (int16)(w - x)  [sic: o original SOMA |x| a largura; o
//     clip da direita depois apara. Replicado p/ igualdade pixel a
//     pixel, nao "corrigido".]
//   - clip y contra a altura; y<0 vira 0 e h = (int16)(y + h)
//   - Grp+0x48 (bpp) != 16: nao faz nada
//   - cor = (uint16)Grp+0x6c; destino = fb + ((y*fbW)+x)*2
//   - Grp+0x64 == 1: mistura ALPHA16(dst, cor, Grp+0x68) por pixel
//   - senao: preenche com a cor. Linhas avancam
//     2*(uint16)w + 2*(int16)(fbW-(uint16)w) bytes.
// Este cabecalho e a parte pura (clip + preenchimento num buffer
// RGB565); o hook no runtime resolve contexto/framebuffer e cai
// para o corpo emulado fora dos casos cobertos. Prova no CI:
// teste diferencial + 50 quadros com hash identico ao original.
#include <cstdint>
#include <cstring>

namespace destinia_fillrect {

struct Plan {
    int32_t x = 0;
    int32_t y = 0;
    int32_t w = 0;
    int32_t h = 0;
    uint16_t wu = 0;          // (uint16)w, largura real da linha
    int32_t strideRemain = 0; // (int16)(fbW - wu)
    bool draws() const { return w > 0 && h > 0 && wu > 0; }
};

inline int16_t asI16(int32_t v) {
    return static_cast<int16_t>(static_cast<uint16_t>(v));
}

// Clip identico ao original, na mesma ordem e com os mesmos
// truncamentos de 16 bits. fbW/fbH ja vem truncados p/ uint16
// (o original faz lsl/lsr 16 nos retornos de largura/altura).
inline Plan clip(int32_t x, int32_t y, int32_t w, int32_t h,
                 uint32_t fbW, uint32_t fbH) {
    if (x < 0) {
        w = asI16(w - x);
        x = 0;
        if (x + w > static_cast<int32_t>(fbW))
            w = asI16(static_cast<int32_t>(fbW) - x);
    } else if (x + w > static_cast<int32_t>(fbW)) {
        w = asI16(static_cast<int32_t>(fbW) - x);
    }
    if (y < 0) {
        h = asI16(y + h);
        y = 0;
        if (y + h > static_cast<int32_t>(fbH))
            h = asI16(static_cast<int32_t>(fbH) - y);
    } else if (y + h > static_cast<int32_t>(fbH)) {
        h = asI16(static_cast<int32_t>(fbH) - y);
    }
    Plan p;
    p.x = x;
    p.y = y;
    p.w = w;
    p.h = h;
    p.wu = static_cast<uint16_t>(w);
    p.strideRemain = asI16(static_cast<int32_t>(fbW) - p.wu);
    return p;
}

// ALPHA16 original: mesma conta do hook nativo existente
// (onFastAlpha16), incluindo os valores dos globais de rascunho
// que o original deixa escritos (a, b, mixed).
struct AlphaScratch {
    uint32_t a = 0;
    uint32_t b = 0;
    uint32_t mixed = 0;
};

inline uint16_t alpha16(uint16_t dst, uint16_t color, uint32_t alpha,
                        AlphaScratch *scratch) {
    constexpr uint32_t mask = 0x07e0f81fu;
    const uint32_t a = (dst | (static_cast<uint32_t>(dst) << 16)) & mask;
    const uint32_t b = (color | (static_cast<uint32_t>(color) << 16)) & mask;
    const uint32_t product =
        static_cast<uint32_t>(static_cast<uint64_t>(a - b) * alpha);
    int32_t signedProduct = 0;
    std::memcpy(&signedProduct, &product, sizeof(product));
    const uint32_t mixed =
        (b + static_cast<uint32_t>(signedProduct >> 4)) & mask;
    if (scratch) {
        scratch->a = a;
        scratch->b = b;
        scratch->mixed = mixed;
    }
    return static_cast<uint16_t>((mixed | (mixed >> 16)) & 0xffffu);
}

// Preenche a partir de `first` (primeiro pixel do retangulo ja
// clipado). O avanco entre linhas e wu + strideRemain pixels,
// igual ao original. Quem chama garante que a faixa inteira cabe
// no buffer (validacao antes de escrever qualquer pixel).
inline void fillSolid(uint16_t *first, const Plan &p, uint16_t color) {
    const int64_t rowStep =
        static_cast<int64_t>(p.wu) + p.strideRemain;
    for (int32_t row = 0; row < p.h; ++row) {
        uint16_t *dst = first + row * rowStep;
        for (uint32_t i = 0; i < p.wu; ++i) dst[i] = color;
    }
}

inline void fillAlpha(uint16_t *first, const Plan &p, uint16_t color,
                      uint32_t alpha, AlphaScratch *lastScratch) {
    const int64_t rowStep =
        static_cast<int64_t>(p.wu) + p.strideRemain;
    for (int32_t row = 0; row < p.h; ++row) {
        uint16_t *dst = first + row * rowStep;
        for (uint32_t i = 0; i < p.wu; ++i)
            dst[i] = alpha16(dst[i], color, alpha, lastScratch);
    }
}

} // namespace destinia_fillrect

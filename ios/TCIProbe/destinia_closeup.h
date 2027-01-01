#pragma once
// Build 55: Grp_closeupScreen2 (+0xa788) inteiro em nativo.
//
// Causa provada do travamento restante do golpe critico na build 54
// (~890 ms/quadro, 3 quadros, 1,1 FPS): heroHitProc retorna 2 no
// critico e checkMonsterBeaten grava 4 no campo GameCanvas+0x4862;
// GameCanvas_mPaint, com esse campo > 0, chama
// Grp_closeupScreen2(handle, campo+64) -- zoom de tela cheia
// (400x240, 4 quadrantes espelhados) rodando inteiro em ARM32
// emulado, sem nenhuma peca nativa. O campo conta 4,3,2,1: um
// closeup por quadro, custo fixo por quadro, como medido na ponte.
//
// Semantica transcrita da desmontagem (+0xa788, 432 bytes):
//   Grp_closeupScreen2(handle, zoom)
//   - bpp (Grp+0x48) != 0x10: nao faz nada
//   - passo da fonte s = 4096/zoom (__aeabi_idiv, trunca p/ zero);
//     zoom 64 = identidade (s=64, 1 pixel da fonte por pixel de
//     destino, quadrantes se copiam sobre si mesmos)
//   - origem da fonte recuada de xoff/yoff = (metade-1) -
//     ((metade-1)*s>>6), p/ o zoom sair do centro
//   - laco externo halfH=ceil(H/2) linhas; interno halfW=ceil(W/2)
//     colunas; cada iteracao escreve 4 pixels (superior-esquerdo,
//     inferior-esquerdo, superior-direito, inferior-direito), lendo
//     da propria tela em ordem -- leituras podem pegar pixels ja
//     escritos nesta chamada, igual ao original (sem copia previa)
// Este cabecalho e a parte pura (offsets em bytes relativos ao
// framebuffer, aritmetica i32 igual ao Thumb); o hook no runtime
// resolve handle/dimensoes/ponteiro e cai para o corpo emulado fora
// dos casos cobertos (zoom<64 leria fora da tela no original,
// dimensoes absurdas, destino fora do heap direto sem buffer).
// Prova: teste diferencial destinia_closeup_test.cpp (identidade
// zoom 64 em varios tamanhos + hashes de referencia da transcricao)
// e quadros com hash identico no CI.
#include <cstdint>

namespace destinia_closeup {

inline int32_t halfCeil(int32_t v) {
    // (v>>31) + ((v + (v>>31)) & 1) - (v>>31) + ((v + (v>>31)) >> 1),
    // na forma do Thumb: metade arredondada p/ cima, v>0 nos casos
    // cobertos.
    const int32_t sign = static_cast<int32_t>(
        static_cast<uint32_t>(v) >> 31);
    const int32_t r = ((v + sign) & 1) - sign;
    return static_cast<int32_t>(
               (static_cast<uint32_t>(sign + v) >> 1)) +
           r;
}

struct Setup {
    int32_t halfW = 0, halfH = 0;
    int32_t step = 0;    // s = 4096/zoom
    int32_t sp28 = 0;    // y da fonte superior <<6
    int32_t sp24 = 0;    // y da fonte inferior <<6
    int32_t sp3c = 0;    // x da fonte direita <<6
    int32_t sp40 = 0;    // x da fonte esquerda <<6
    int32_t sp48 = 0;    // byte offset destino inferior-esquerdo
    int32_t sp4c = 0;    // byte offset destino inferior-direito+2
    int32_t sp44 = 0;    // 2*W-2
    int32_t sp38 = 0;    // -2*W
};

inline Setup setup(int32_t w, int32_t h, int32_t zoom) {
    Setup st;
    st.halfH = halfCeil(h);
    st.halfW = halfCeil(w);
    st.step = (zoom != 0) ? (4096 / zoom) : 0;
    const int32_t xoff =
        (st.halfW - 1) - (((st.halfW - 1) * st.step) >> 6);
    const int32_t yoff =
        (st.halfH - 1) - (((st.halfH - 1) * st.step) >> 6);
    st.sp28 = yoff << 6;
    st.sp24 = (h - 1 - yoff) << 6;
    st.sp3c = ((w - 1) - xoff) << 6;
    st.sp40 = xoff << 6;
    st.sp48 = 2 * ((h - 1) * w);
    st.sp4c = 2 * (((h - 1) * w) + w);
    st.sp44 = 2 * w - 2;
    st.sp38 = -2 * w;
    return st;
}

// Casos cobertos: zoom>=64 (passo <=64, fonte dentro da tela),
// dimensoes plausiveis. Fora disso o hook cai p/ o corpo emulado.
inline bool covered(int32_t w, int32_t h, int32_t zoom) {
    return zoom >= 64 && zoom <= 4096 && w >= 2 && h >= 2 &&
           w <= 2048 && h <= 2048;
}

// Zoom no proprio framebuffer (w*h pixels RGB565), em ordem, igual
// ao original. Quem chama garante covered() e que fb tem w*h pixels.
inline void draw(uint16_t *fb, int32_t w, int32_t h, int32_t zoom) {
    const Setup st = setup(w, h, zoom);
    if (st.halfH <= 0) return;
    int32_t sp28 = st.sp28, sp24 = st.sp24;
    int32_t sp14 = 0, sp18 = 0;
    for (int32_t outer = 0; outer < st.halfH; ++outer) {
        const int32_t srcTop = w * (sp28 >> 6);
        const int32_t srcBottom = w * (sp24 >> 6);
        if (st.halfW > 0) {
            int32_t topRight = st.sp44 + sp18;  // byte offset
            const int32_t topLeft = sp18;
            const int32_t bottomLeft = st.sp48 + sp14;
            const int32_t bottomRight = st.sp4c + sp14;
            int32_t srcXLeft = st.sp40;
            int32_t srcXRight = st.sp3c;
            for (int32_t inner = 0; inner < st.halfW; ++inner) {
                const int32_t byteOff = inner * 2;
                fb[(topLeft + byteOff) / 2] =
                    fb[srcTop + (srcXLeft >> 6)];
                fb[(bottomLeft + byteOff) / 2] =
                    fb[srcBottom + (srcXLeft >> 6)];
                fb[topRight / 2] = fb[srcTop + (srcXRight >> 6)];
                topRight -= 2;
                fb[(bottomRight - byteOff - 2) / 2] =
                    fb[srcBottom + (srcXRight >> 6)];
                srcXLeft += st.step;
                srcXRight -= st.step;
            }
        }
        sp18 += 2 * w;
        sp14 += st.sp38;
        sp28 += st.step;
        sp24 -= st.step;
    }
}

} // namespace destinia_closeup

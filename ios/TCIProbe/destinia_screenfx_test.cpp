// Teste da matematica dos efeitos de tela nativos (Fase 4).
//
// Compila sem Unicorn e sem iPhone:
//   g++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_screenfx_test.cpp -o /tmp/screenfx-test
//   /tmp/screenfx-test
//
// O que este teste prova: que as funcoes de destinia_screenfx.h batem
// com a desmontagem da libdestinia_jni.so 1.0.6 (valores esperados
// calculados a mao a partir do Thumb original). O que ele NAO prova:
// igualdade pixel a pixel com o original rodando — isso e o teste de
// hash de quadros no CI (macOS) e o teste de 10 minutos no iPhone.
#include <array>
#include <cstdio>

#include "destinia_screenfx.h"

namespace {

int failures = 0;

void check(bool ok, const char *what) {
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FALHOU: %s\n", what);
    }
}

} // namespace

int main() {
    using namespace destinia;

    // Fator de brilho/escuro: (15*nivel + 105) >> 8, nivel 1..256.
    check(screenFxFactor(1) == 0, "fator nivel 1");
    check(screenFxFactor(2) == 0, "fator nivel 2");
    check(screenFxFactor(15) == 1, "fator nivel 15");
    check(screenFxFactor(16) == 1, "fator nivel 16");
    check(screenFxFactor(128) == 7, "fator nivel 128");
    check(screenFxFactor(241) == 14, "fator nivel 241");
    check(screenFxFactor(255) == 15, "fator nivel 255");
    check(screenFxFactor(256) == 15, "fator nivel 256");

    // BRIGHT16: branco continua branco, preto clareia, fator 0 nao muda.
    {
        const Bright16Result white = bright16Pixel(0xFFFF, 8);
        check(white.pixel == 0xFFFF, "brilho branco k8");
        check(white.scratchMasked == 0x07E0F81Fu, "brilho branco k8 G1");
        check(white.scratchResult == 0x07E0F81Fu, "brilho branco k8 G2");
        const Bright16Result black = bright16Pixel(0x0000, 8);
        check(black.pixel == 0x7BEF, "brilho preto k8");
        check(black.scratchMasked == 0u, "brilho preto k8 G1");
        check(black.scratchResult == 0x03E0780Fu, "brilho preto k8 G2");
        const Bright16Result black15 = bright16Pixel(0x0000, 15);
        check(black15.pixel == 0xEF7D, "brilho preto k15");
        check(black15.scratchResult == 0x0760E81Du, "brilho preto k15 G2");
        const Bright16Result black1 = bright16Pixel(0x0000, 1);
        check(black1.pixel == 0x0861, "brilho preto k1");
        check(black1.scratchResult == 0x00600801u, "brilho preto k1 G2");
        const Bright16Result red = bright16Pixel(0xF800, 8);
        check(red.pixel == 0xFBEF, "brilho vermelho k8");
        check(red.scratchMasked == 0x0000F800u, "brilho vermelho k8 G1");
        check(red.scratchResult == 0x03E0F80Fu, "brilho vermelho k8 G2");
        const Bright16Result any = bright16Pixel(0x1234, 8);
        check(any.pixel == 0x8519, "brilho 0x1234 k8");
        check(any.scratchMasked == 0x02201014u, "brilho 0x1234 k8 G1");
        check(any.scratchResult == 0x05008019u, "brilho 0x1234 k8 G2");
        const Bright16Result same = bright16Pixel(0x1234, 0);
        check(same.pixel == 0x1234, "brilho k0 nao muda o pixel");
    }

    // darkScreen: branco escurece, preto continua preto, fator 0 nao muda.
    // Simetria com o brilho: escuro com fator 1 == brilho com fator 15.
    {
        const Dark16Result white = dark16Pixel(0xFFFF, 8);
        check(white.pixel == 0x7BEF, "escuro branco k8");
        check(white.scratch == 0x03E0780Fu, "escuro branco k8 rascunho");
        const Dark16Result white15 = dark16Pixel(0xFFFF, 15);
        check(white15.pixel == 0x0861, "escuro branco k15");
        check(white15.scratch == 0x00600801u, "escuro branco k15 rascunho");
        const Dark16Result white1 = dark16Pixel(0xFFFF, 1);
        check(white1.pixel == 0xEF7D, "escuro branco k1");
        check(white1.scratch == 0x0760E81Du, "escuro branco k1 rascunho");
        const Dark16Result any = dark16Pixel(0x1234, 8);
        check(any.pixel == 0x090A, "escuro 0x1234 k8");
        check(any.scratch == 0x0100080Au, "escuro 0x1234 k8 rascunho");
        const Dark16Result same = dark16Pixel(0x1234, 0);
        check(same.pixel == 0x1234, "escuro k0 nao muda o pixel");
        check(dark16Pixel(0x0000, 8).pixel == 0x0000, "escuro preto k8");
    }

    // grayScreen: cinza = (R + G + B) >> 2, mesmo valor nos 3 canais.
    // Branco vira 0xFFDF (o verde so chega a 31), nao 0xFFFF.
    {
        const Gray16Result white = gray16Pixel(0xFFFF, 0x1F, 0x7E0);
        check(white.pixel == 0xFFDF && white.gray == 31, "cinza branco");
        const Gray16Result red = gray16Pixel(0xF800, 0x1F, 0x7E0);
        check(red.pixel == 0x39C7 && red.gray == 7, "cinza vermelho");
        const Gray16Result green = gray16Pixel(0x07E0, 0x1F, 0x7E0);
        check(green.pixel == 0x7BCF && green.gray == 15, "cinza verde");
        const Gray16Result blue = gray16Pixel(0x001F, 0x1F, 0x7E0);
        check(blue.pixel == 0x39C7 && blue.gray == 7, "cinza azul");
        const Gray16Result black = gray16Pixel(0x0000, 0x1F, 0x7E0);
        check(black.pixel == 0x0000 && black.gray == 0, "cinza preto");
        const Gray16Result any = gray16Pixel(0x1234, 0x1F, 0x7E0);
        check(any.pixel == 0x4A49 && any.gray == 9, "cinza 0x1234");
    }

    // blurScreen: no lugar, em ordem de linha; a borda escurece porque
    // o vizinho fora do buffer soma 0; cima/esquerda ja estao desfocados.
    {
        std::array<uint16_t, 9> allWhite = {0xFFFF, 0xFFFF, 0xFFFF,
                                            0xFFFF, 0xFFFF, 0xFFFF,
                                            0xFFFF, 0xFFFF, 0xFFFF};
        blurScreenPixels(allWhite.data(), 3, 3);
        const std::array<uint16_t, 9> expectWhite = {
            0xBDF7, 0xD6BA, 0xD6BA, 0xEF7D, 0xF7BE,
            0xF7BE, 0xD6DA, 0xD6BA, 0xB5B6};
        check(allWhite == expectWhite, "desfoque 3x3 branco");
        std::array<uint16_t, 1> oneWhite = {0xFFFF};
        blurScreenPixels(oneWhite.data(), 1, 1);
        check(oneWhite[0] == 0x7BEF, "desfoque 1x1 branco");
        std::array<uint16_t, 1> oneBlack = {0x0000};
        blurScreenPixels(oneBlack.data(), 1, 1);
        check(oneBlack[0] == 0x0000, "desfoque 1x1 preto");
        std::array<uint16_t, 4> mixed = {0xFFFF, 0x0000, 0x0000, 0x0000};
        blurScreenPixels(mixed.data(), 2, 2);
        const std::array<uint16_t, 4> expectMixed = {0x7BEF, 0x0861,
                                                     0x1082, 0x0000};
        check(mixed == expectMixed, "desfoque 2x2 misto");
        std::array<uint16_t, 9> center = {0x0000, 0x0000, 0x0000,
                                          0x0000, 0xFFFF, 0x0000,
                                          0x0000, 0x0000, 0x0000};
        blurScreenPixels(center.data(), 3, 3);
        const std::array<uint16_t, 9> expectCenter = {
            0x0000, 0x18E3, 0x0000, 0x18E3, 0x8430,
            0x1082, 0x0020, 0x1082, 0x0020};
        check(center == expectCenter, "desfoque 3x3 centro branco");
    }

    if (failures) {
        std::fprintf(stderr, "screenfx: %d falha(s)\n", failures);
        return 1;
    }
    std::puts("screenfx: PASSOU (fator, brilho, escuro, cinza, desfoque)");
    return 0;
}

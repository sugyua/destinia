// Fase 4 — efeitos de tela inteira nativos: Grp_blurScreen,
// Grp_brightScreen, Grp_darkScreen, Grp_grayScreen (RGB565, 400x240).
//
// Matematica extraida por desmontagem da libdestinia_jni.so 1.0.6
// (Android ARM32, SHA256 auditado em ios/tools/audit_game_source.py).
// Enderecos Thumb na .so: blurScreen +0xa3e0, brightScreen +0xa4f8,
// darkScreen +0xa5bc, grayScreen +0xa6bc. Auxiliar BRIGHT16 +0x8abc.
//
// O que cada funcao original faz (todas recebem o identificador do
// framebuffer MC em R0; bright/dark recebem o nivel em R1):
// - brightScreen: nivel 1..256 (maior que 256 vira 256; <=0 nao faz nada).
//   fator = (15*nivel + 105) >> 8 (0..15). Se fator == 15, preenche a
//   tela com Grp+0x54 (branco). Senao, cada pixel passa por BRIGHT16.
// - darkScreen: mesmo fator. Se fator == 0, nao faz nada. Se fator == 15,
//   preenche a tela de preto. Senao, cada pixel e escurecido.
// - grayScreen: sem nivel; cada pixel vira cinza.
// - blurScreen: sem nivel; cada pixel vira a media dos vizinhos.
//   bright/dark/gray NAO mexem no framebuffer da tela (handle == Grp[0]
//   retorna sem fazer nada); blur NAO tem essa guarda e desfoca a tela.
//   Todas so agem quando Grp+0x48 == 0x10 (16 bpp, RGB565).
//
// Mascara RGB565 duplicada 0x07E0F81F: os canais R e B vivem na metade
// baixa de um uint32 e o G na metade alta, para multiplicar os tres
// canais de uma vez sem vazar de um canal para o outro.
//
// As mascaras do cinza NAO sao fixas aqui: o original as le de dois
// globais do jogo (GOT+0x214 e GOT+0x2c8, valores 0x1F e 0x7E0). O hook
// em arm_import_runtime.cpp le esses globais em runtime e passa os
// valores para gray16Pixel. Os globais de rascunho (GOT+0x20c e +0x264)
// tambem sao escritos pelo hook, com o valor do ultimo pixel, igual ao
// original — nada le esses valores no meio do loop.
//
// VERIFICACAO (ler antes de ligar): este arquivo so prova a matematica
// contra a desmontagem (teste destinia_screenfx_test.cpp, valores
// calculados a mao). A igualdade pixel a pixel com o original AINDA
// depende do teste de hash de quadros no CI (macOS, 360/420 quadros) e
// do teste de 10 minutos no iPhone. Por isso os hooks ficam DESLIGADOS
// por padrao: so ligam com DESTINIA_FAST_BRIGHT / _DARK / _GRAY / _BLUR
// no teste, ou com -DDESTINIA_NATIVE_SCREENFX=1 (que o workflow do
// iPhone ainda NAO define). Ligar sem a prova seria trocar sem conferir.
#pragma once

#include <cstddef>
#include <cstdint>

namespace destinia {

// Mascara RGB565 duplicada nas duas metades de um uint32:
// metade baixa = R (0xF800) + B (0x001F), metade alta = G (0x07E0).
constexpr uint32_t kScreenFxMask = 0x07E0F81Fu;

// Junta as duas metades de volta num pixel RGB565, como o original
// (or com o valor deslocado de 16 e guarda so os 16 bits baixos).
constexpr uint16_t screenFxFold(uint32_t value) {
    return static_cast<uint16_t>((value | (value >> 16)) & 0xFFFFu);
}

// Duplica um pixel RGB565 nas duas metades de um uint32.
constexpr uint32_t screenFxDup(uint16_t pixel) {
    return static_cast<uint32_t>(pixel) |
           (static_cast<uint32_t>(pixel) << 16);
}

// Fator 0..15 de brightScreen/darkScreen para um nivel 1..256.
// O chamador limita o nivel a 256 antes; nivel <= 0 nao chega aqui.
constexpr int screenFxFactor(int level) {
    return (15 * level + 105) >> 8;
}

struct Bright16Result {
    uint16_t pixel;
    // Valores que o BRIGHT16 original guarda nos globais GOT+0x20c e
    // GOT+0x264 a cada pixel; o hook grava os do ultimo pixel.
    uint32_t scratchMasked;
    uint32_t scratchResult;
};

// BRIGHT16 original (+0x8abc): clareia cada canal em direcao ao branco
// por fator/16. pixel=0 com fator 8 vira 0x7BEF; branco continua branco.
constexpr Bright16Result bright16Pixel(uint16_t pixel, int factor) {
    const uint32_t masked = screenFxDup(pixel) & kScreenFxMask;
    const uint32_t grown =
        (masked + (((kScreenFxMask - masked) *
                    static_cast<uint32_t>(factor)) >>
                   4)) &
        kScreenFxMask;
    return Bright16Result{screenFxFold(grown), masked, grown};
}

struct Dark16Result {
    uint16_t pixel;
    // Valor que o darkScreen original guarda no global GOT+0x264 a cada
    // pixel; o hook grava o do ultimo pixel.
    uint32_t scratch;
};

// darkScreen original: escurece cada canal multiplicando por
// (16 - fator)/16. Branco com fator 8 vira 0x7BEF; preto continua preto.
constexpr Dark16Result dark16Pixel(uint16_t pixel, int factor) {
    const uint32_t scaled =
        ((screenFxDup(pixel) & kScreenFxMask) *
         static_cast<uint32_t>(16 - factor) >> 4) &
        kScreenFxMask;
    return Dark16Result{screenFxFold(scaled), scaled};
}

struct Gray16Result {
    uint16_t pixel;
    // Valor que o grayScreen original guarda no global GOT+0x264 a cada
    // pixel; o hook grava o do ultimo pixel.
    uint32_t gray;
};

// grayScreen original: cinza = (R + G + B) >> 2, com R de 5 bits, G de
// 6 bits e B de 5 bits, e o mesmo cinza nos tres canais (o G so chega
// a 31, por isso branco vira 0xFFDF e nao 0xFFFF). As mascaras vem dos
// globais do jogo; os valores de fabrica sao 0x1F (B) e 0x7E0 (G).
constexpr Gray16Result gray16Pixel(uint16_t pixel, uint32_t maskBlue,
                                   uint32_t maskGreen) {
    const uint32_t blue = pixel & maskBlue;
    const uint32_t red = pixel >> 11;
    const uint32_t green = (pixel & maskGreen) >> 5;
    const uint32_t gray = (blue + red + green) >> 2;
    const uint16_t out = static_cast<uint16_t>(
        ((gray << 11) | (gray << 6) | gray) & 0xFFFFu);
    return Gray16Result{out, gray};
}

// blurScreen original (+0xa3e0), no proprio framebuffer, em ordem de
// linha: cada pixel vira (4*centro + cima + baixo + esquerda + direita)
// >> 3, tudo na mascara duplicada. Vizinho fora do buffer (indice < 0
// ou >= largura*altura) e pulado e soma 0 — por isso a borda escurece.
// Os vizinhos de cima e da esquerda ja estao desfocados quando sao
// lidos; os de baixo e da direita ainda sao os originais. Replicar a
// ordem e obrigatorio: desfocar numa copia e copiar de volta muda o
// resultado.
inline void blurScreenPixels(uint16_t *pixels, uint32_t width,
                             uint32_t height) {
    const size_t total = static_cast<size_t>(width) * height;
    for (size_t i = 0; i < total; ++i) {
        uint32_t acc =
            (screenFxDup(pixels[i]) & kScreenFxMask) << 2;
        if (i >= width) {
            acc += screenFxDup(pixels[i - width]) & kScreenFxMask;
        }
        if (i + width < total) {
            acc += screenFxDup(pixels[i + width]) & kScreenFxMask;
        }
        if (i > 0) {
            acc += screenFxDup(pixels[i - 1]) & kScreenFxMask;
        }
        if (i + 1 < total) {
            acc += screenFxDup(pixels[i + 1]) & kScreenFxMask;
        }
        pixels[i] = screenFxFold((acc >> 3) & kScreenFxMask);
    }
}

} // namespace destinia

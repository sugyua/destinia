#pragma once
// Build 60: viewport larga sem barras pretas, do mesmo jeito do PC
// (host_zoom 800x480): o jogo recebe uma largura maior na proporcao
// da tela real e renderiza mais mundo nas laterais (zoom out), sem
// esticar nem cortar sprite/HUD. Altura continua 240; so a largura
// cresce (400 -> ~520 num iPhone 2,17:1). Este cabecalho e a parte
// pura (calculo da largura, centralizacao de mapa pequeno, tile fora
// do mapa, margens cinza); os hooks no runtime aplicam no convidado,
// espelhando host_zoom/main.cpp do PC (centerSmallMapCamera,
// mapEdgeHook, mapEdgeClearHook, MAP_BACKGROUND 0x8410).
#include <cstdint>

namespace destinia_viewport {

inline constexpr int32_t kBaseWidth = 400;
inline constexpr int32_t kHeight = 240;
// Teto de seguranca: telas mais largas que 2,67:1 nao alargam alem
// disso (area de desenho = custo; 640 ja e +60% de pixels vs 400).
inline constexpr int32_t kMaxWidth = 640;
inline constexpr uint16_t kMapBackground = 0x8410; // cinza medio RGB565

// Largura do jogo p/ uma tela de screenW x screenH pontos/pixels
// (qualquer orientacao: usa lado maior/menor). Mantem a altura 240
// e a proporcao da tela: W = round(240 * maior/menor), par, entre
// 400 (nunca mais estreito que o original) e 640.
inline int32_t widthForScreen(double screenW, double screenH) {
    if (screenW <= 0 || screenH <= 0) return kBaseWidth;
    const double longer = screenW > screenH ? screenW : screenH;
    const double shorter = screenW > screenH ? screenH : screenW;
    double w = 240.0 * longer / shorter;
    int32_t width = static_cast<int32_t>(w + 0.5);
    if (width % 2 != 0) ++width; // par: metade exata p/ centralizar
    if (width < kBaseWidth) width = kBaseWidth;
    if (width > kMaxWidth) width = kMaxWidth;
    return width;
}

// Build 61: a viewport inteira (mundo + HUD/menus/hitboxes, que o
// jogo desenha nas bordas do framebuffer) fica dentro da safe area
// do aparelho em landscape. Na build 60 a largura vinha da tela
// inteira e a Dynamic Island cobria o canto do HUD (LV/HP). Agora a
// largura vem da area segura (safeAreaInsets reais em runtime, sem
// assumir modelo) e a imagem e apresentada encaixada nela: margem
// so a da safe area, sem voltar as barras pretas grandes, zoom out
// mantido na proporcao da area util. Aparelho sem Dynamic Island/
// notch (insets zero) nao muda nada.
struct Insets {
    double left = 0, top = 0, right = 0, bottom = 0;
};

// Tamanho da area segura em landscape a partir dos bounds/insets
// atuais. Se o app ainda estiver em retrato na abertura (a janela
// gira p/ landscape em seguida), a lateral em landscape e a altura
// da Dynamic Island/notch (inset superior em retrato) dos dois
// lados; a altura usa o lado menor inteiro (o inset inferior em
// landscape so aparece apos girar e o encaixe final absorve a
// diferenca com uma margem minima dentro da area segura).
inline void safeSizeForLandscape(double boundsW, double boundsH,
                                 Insets insets, double &safeW,
                                 double &safeH) {
    if (boundsW <= 0 || boundsH <= 0) {
        safeW = 0;
        safeH = 0;
        return;
    }
    if (boundsW >= boundsH) { // ja em landscape: insets reais
        safeW = boundsW - insets.left - insets.right;
        safeH = boundsH - insets.top - insets.bottom;
    } else { // retrato na abertura: deriva o landscape
        double side = insets.top;
        if (insets.left > side) side = insets.left;
        if (insets.right > side) side = insets.right;
        safeW = boundsH - 2 * side;
        safeH = boundsW;
    }
    if (safeW < 0) safeW = 0;
    if (safeH < 0) safeH = 0;
}

// Largura do jogo p/ a area segura: mesma conta da build 60, mas
// sobre a area util em vez da tela inteira.
inline int32_t widthForSafeArea(double safeW, double safeH) {
    return widthForScreen(safeW, safeH);
}

// Retangulo de apresentacao: framebuffer gameW x gameH encaixado
// (aspect fit, centrado) dentro da safe area dos bounds. Com
// insets zero e o encaixe na tela inteira da build 60.
struct FitRect {
    double x = 0, y = 0, w = 0, h = 0, scale = 0;
};

inline FitRect fitInSafeArea(double boundsW, double boundsH,
                             Insets insets, double gameW,
                             double gameH) {
    FitRect r;
    if (boundsW <= 0 || boundsH <= 0 || gameW <= 0 || gameH <= 0)
        return r;
    double left = insets.left > 0 ? insets.left : 0;
    double top = insets.top > 0 ? insets.top : 0;
    double right = insets.right > 0 ? insets.right : 0;
    double bottom = insets.bottom > 0 ? insets.bottom : 0;
    double safeW = boundsW - left - right;
    double safeH = boundsH - top - bottom;
    if (safeW <= 0 || safeH <= 0) { // insets invalidos: tela inteira
        left = top = 0;
        safeW = boundsW;
        safeH = boundsH;
    }
    double scale = safeW / gameW;
    const double scaleH = safeH / gameH;
    if (scaleH < scale) scale = scaleH;
    r.scale = scale;
    r.w = gameW * scale;
    r.h = gameH * scale;
    r.x = left + (safeW - r.w) / 2;
    r.y = top + (safeH - r.h) / 2;
    return r;
}

// Camera de um eixo quando o mapa e menor que a viewport: negativa,
// centrando o mapa (mesma conta do PC: (dimensao - tela) / 2).
// Devolve false quando o eixo nao precisa centralizar (mapa cobre a
// viewport ou dimensao invalida) e nao mexe na camera do jogo.
inline bool centeredCamera(int32_t mapPixels, int32_t screenPixels,
                           int32_t &cameraOut) {
    if (mapPixels <= 0 || screenPixels <= 0) return false;
    if (mapPixels >= screenPixels) return false;
    cameraOut = (mapPixels - screenPixels) / 2;
    return true;
}

// Tile desenhado por Map_drawBuff fora dos limites do mapa: o
// original le tiles sem checar limite e repete o cenario na faixa
// fora do mapa. wx/wy = posicao na tela + camera = posicao no mundo.
inline bool tileOutsideMap(int32_t x, int32_t y, int32_t camX,
                           int32_t camY, int32_t mapTilesW,
                           int32_t mapTilesH) {
    if (mapTilesW <= 0 || mapTilesH <= 0) return false;
    const int32_t wx = x + camX;
    const int32_t wy = y + camY;
    return wx < 0 || wx >= mapTilesW * 16 || wy < 0 ||
           wy >= mapTilesH * 16;
}

// Retangulo do mapa dentro do framebuffer (p/ pintar de cinza o que
// fica fora). coversAll=true quando o mapa cobre a tela inteira e
// nada precisa ser pintado.
struct MapRect {
    int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    bool coversAll = true;
};

inline int32_t clampI32(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline MapRect mapRect(int32_t camX, int32_t camY, int32_t mapTilesW,
                       int32_t mapTilesH, int32_t fbW, int32_t fbH) {
    MapRect r;
    if (mapTilesW <= 0 || mapTilesH <= 0 || fbW <= 0 || fbH <= 0)
        return r; // mapa nao carregado: nao pinta nada
    r.x0 = clampI32(-camX, 0, fbW);
    r.x1 = clampI32(-camX + mapTilesW * 16, 0, fbW);
    r.y0 = clampI32(-camY, 0, fbH);
    r.y1 = clampI32(-camY + mapTilesH * 16, 0, fbH);
    r.coversAll = (r.x0 == 0 && r.x1 == fbW && r.y0 == 0 && r.y1 == fbH);
    return r;
}

} // namespace destinia_viewport

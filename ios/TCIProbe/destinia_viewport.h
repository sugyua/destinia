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

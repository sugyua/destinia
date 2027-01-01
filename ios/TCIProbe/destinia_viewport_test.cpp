// Teste puro da viewport larga (build 60): largura pela proporcao
// da tela, centralizacao de mapa pequeno, tile fora do mapa e
// retangulo/margens cinza. Sem Unicorn: so a matematica do header,
// conferida contra os casos do host_zoom do PC (800x480, mapa
// 30x30 tiles = 480 px com margens de 160 por lado).
#include "destinia_viewport.h"
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char *what) {
    if (!ok) {
        std::printf("FALHOU: %s\n", what);
        ++failures;
    }
}

int main() {
    using namespace destinia_viewport;

    // Largura pela tela: altura fixa 240, proporcao preservada.
    check(widthForScreen(932, 430) == 520, "iPhone 932x430 -> 520");
    check(widthForScreen(430, 932) == 520, "retrato usa maior/menor");
    check(widthForScreen(800, 480) == 400, "5:3 volta ao original 400");
    check(widthForScreen(400, 240) == 400, "original 400x240");
    check(widthForScreen(3440, 1440) == 574, "ultrawide 3440x1440");
    check(widthForScreen(10000, 1000) == kMaxWidth, "teto 640");
    check(widthForScreen(0, 0) == kBaseWidth, "tela invalida -> 400");
    check(widthForScreen(852, 393) % 2 == 0, "largura sempre par");

    // Centralizacao: so eixo menor que a viewport.
    int32_t cam = 0;
    check(centeredCamera(480, 800, cam) && cam == -160,
          "PC: mapa 480 em 800 centra com camera -160");
    check(centeredCamera(480, 520, cam) && cam == -20,
          "mapa 480 em 520 centra com camera -20");
    check(!centeredCamera(800, 800, cam), "mapa igual nao centra");
    check(!centeredCamera(1600, 520, cam), "mapa maior nao centra");
    check(!centeredCamera(0, 520, cam), "mapa nao carregado nao centra");
    check(!centeredCamera(480, 240, cam), "eixo vertical coberto");

    // Tile fora do mapa (mundo = tela + camera).
    check(tileOutsideMap(0, 0, -20, 0, 30, 30), "tile a esquerda fora");
    check(!tileOutsideMap(20, 0, -20, 0, 30, 30), "primeiro tile dentro");
    check(!tileOutsideMap(499, 239, -20, 0, 30, 30), "ultimo tile dentro");
    check(tileOutsideMap(500, 0, -20, 0, 30, 30), "tile a direita fora");
    check(tileOutsideMap(100, 240, 0, 0, 30, 15), "tile abaixo fora");
    check(!tileOutsideMap(0, 0, 0, 0, 0, 0), "sem mapa nao rejeita");

    // Margens cinza: retangulo do mapa no framebuffer.
    MapRect r = mapRect(-160, 0, 30, 30, 800, 480);
    check(!r.coversAll && r.x0 == 160 && r.x1 == 640 && r.y0 == 0 &&
              r.y1 == 480,
          "PC: margens de 160 por lado em 800x480");
    r = mapRect(-20, 0, 30, 30, 520, 240);
    check(!r.coversAll && r.x0 == 20 && r.x1 == 500 && r.y1 == 240,
          "margens de 20 por lado em 520x240");
    r = mapRect(100, 50, 100, 100, 520, 240);
    check(r.coversAll, "mapa grande cobre a tela");
    r = mapRect(0, 0, 0, 0, 520, 240);
    check(r.coversAll, "mapa nao carregado nao pinta");

    // Build 61: safe area em landscape (Dynamic Island). Exemplo
    // 932x430 com insets L59 R59 B21: area segura 814x409, largura
    // 478 (zoom out mantido, menor que os 520 da tela inteira) e a
    // imagem encaixada dentro da area segura, sem cobrir o HUD.
    {
        double safeW = 0, safeH = 0;
        safeSizeForLandscape(932, 430, {59, 0, 59, 21}, safeW, safeH);
        check(safeW == 814 && safeH == 409, "safe 932x430 -> 814x409");
        check(widthForSafeArea(safeW, safeH) == 478,
              "largura da safe area -> 478");
        FitRect fit = fitInSafeArea(932, 430, {59, 0, 59, 21}, 478, 240);
        check(fit.x >= 59 && fit.x + fit.w <= 932 - 59 + 0.01 &&
                  fit.y >= 0 && fit.y + fit.h <= 430 - 21 + 0.01,
              "imagem dentro da safe area (HUD fora da ilha)");
        check(fit.w > 800 && fit.h > 400,
              "margem so a da safe area, sem barra preta grande");
    }
    // Abertura em retrato: deriva o landscape do inset superior.
    {
        double safeW = 0, safeH = 0;
        safeSizeForLandscape(430, 932, {0, 59, 0, 34}, safeW, safeH);
        check(safeW == 814 && safeH == 430,
              "retrato na abertura deriva safe landscape");
        check(widthForSafeArea(safeW, safeH) == 454,
              "largura derivada -> 454");
        // Encaixe final na safe area real continua dentro dela.
        FitRect fit = fitInSafeArea(932, 430, {59, 0, 59, 21}, 454, 240);
        check(fit.x >= 59 && fit.x + fit.w <= 932 - 59 + 0.01 &&
                  fit.y + fit.h <= 430 - 21 + 0.01,
              "encaixe derivado dentro da safe area real");
    }
    // Sem Dynamic Island/notch (insets zero): nada muda vs build 60.
    {
        double safeW = 0, safeH = 0;
        safeSizeForLandscape(800, 480, {0, 0, 0, 0}, safeW, safeH);
        check(safeW == 800 && safeH == 480 &&
                  widthForSafeArea(safeW, safeH) == 400,
              "sem insets 800x480 -> 400 (quadro da 59)");
        FitRect fit = fitInSafeArea(800, 480, {0, 0, 0, 0}, 400, 240);
        check(fit.x == 0 && fit.y == 0 && fit.w == 800 && fit.h == 480,
              "sem insets encaixe = tela inteira");
        safeSizeForLandscape(932, 430, {0, 0, 0, 0}, safeW, safeH);
        check(widthForSafeArea(safeW, safeH) ==
                  widthForScreen(932, 430),
              "sem insets largura = build 60");
    }
    // Insets invalidos nao quebram o encaixe.
    {
        FitRect fit = fitInSafeArea(932, 430, {900, 0, 900, 0}, 478, 240);
        check(fit.w > 0 && fit.h > 0 && fit.x >= 0 && fit.y >= 0,
              "insets invalidos caem p/ tela inteira");
    }

    if (failures) {
        std::printf("%d falha(s)\n", failures);
        return 1;
    }
    std::printf("PASSOU: viewport larga + safe area (largura/centro/tile/margem/encaixe).\n");
    return 0;
}

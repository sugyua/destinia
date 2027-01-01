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

    if (failures) {
        std::printf("%d falha(s)\n", failures);
        return 1;
    }
    std::printf("PASSOU: viewport larga (largura/centro/tile/margem).\n");
    return 0;
}

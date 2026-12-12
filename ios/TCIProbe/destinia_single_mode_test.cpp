// Teste puro (sem Unicorn, sem UIKit) da Fase 7, opcao (a).
// Compilar: g++ -std=c++17 -O2 -Wall -Wextra -Werror
//   ios/TCIProbe/destinia_single_mode_test.cpp -o /tmp/destinia-single-mode-test
// Os bytes do local do login foram lidos da libdestinia_jni.so
// (SHA256 f12f1d20ab42646ef81df27516851acccb9fffe7be07a054db83890d992df7e9).
#include "destinia_single_mode.h"

#include <cstdint>
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char *what) {
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FALHOU: %s\n", what);
    }
}
}  // namespace

int main() {
    using namespace destinia::single_mode;

    // Os bytes reais do local do login sao aceitos.
    const uint8_t real[6] = {0xec, 0xf7, 0x87, 0xf8, 0xa0, 0xe5};
    check(validateLoginSite(real, sizeof(real)), "bytes reais aceitos");
    check(validateLoginSite(real, 6), "tamanho exato aceito");

    // Qualquer byte diferente reprova (biblioteca trocada nao instala).
    for (std::size_t i = 0; i < sizeof(real); ++i) {
        uint8_t mutated[6] = {0xec, 0xf7, 0x87, 0xf8, 0xa0, 0xe5};
        mutated[i] ^= 0xff;
        check(!validateLoginSite(mutated, sizeof(mutated)),
              "byte trocado reprova");
    }
    check(!validateLoginSite(real, 5), "janela curta reprova");
    check(!validateLoginSite(nullptr, 6), "ponteiro nulo reprova");

    // Decisao de desfazer o login: so estado 8 + espera de rede.
    check(shouldUndoLogin(8, 1), "estado 8 + netState 1 desfaz");
    check(!shouldUndoLogin(8, 0), "estado 8 sem espera nao desfaz");
    check(!shouldUndoLogin(1, 1), "menu principal nao desfaz");
    check(!shouldUndoLogin(20, 1), "menu online nao desfaz");
    check(!shouldUndoLogin(2, 1), "selecao individual nao desfaz");
    check(!shouldUndoLogin(8, 2), "popup de erro nao desfaz");

    // Constantes batem com o mapa (readelf + desmontagem).
    check(kMenuOffset == 0x83ac0u, "Menu em 0x83ac0");
    check(kMMainOffset == 0x73dc0u, "MMain em 0x73dc0");
    check(kCommOffset == 0x70b9cu, "Comm em 0x70b9c");
    check(kMenuStateOffset == 0x9cu, "Menu.state em +0x9c");
    check(kMMainNetStateOffset == 0x3920u, "netState em +0x3920");
    check(kCommPendingSendLenOffset == 0x2f90u, "pendingSendLen em +0x2f90");
    check(kLoginFlushCallSite == 0x22cc6u, "BL em 0x22cc6");
    check(kLoginFlushReturnSite == 0x22ccau, "retorno em 0x22cca");
    check(kMenuStateMainMenu == 1u, "menu principal e 1");
    check(kMenuStateMultiSelect == 8u, "selecao Multi e 8");

    if (failures) {
        std::fprintf(stderr, "%d verificacao(oes) falharam\n", failures);
        return 1;
    }
    std::printf("destinia_single_mode_test: tudo certo\n");
    return 0;
}

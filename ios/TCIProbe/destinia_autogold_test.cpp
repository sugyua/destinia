#include "destinia_autogold.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace destinia_autogold;
    std::array<DropInfo, 20> drops{};
    std::array<uint64_t, 20> retry{};

    // Sem drops: nenhum alvo.
    assert(pickTarget(0, drops, retry, -1) == -1);
    // Ritmo do PC: so a cada 4 quadros.
    drops[3] = {true, 5, 120};
    assert(pickTarget(1, drops, retry, -1) == -1);
    assert(pickTarget(4, drops, retry, -1) == 3);
    // So ouro: equipamento (0), material (1), pocao (2) e ouro
    // inativo ou sem valor nunca sao alvo.
    drops = {};
    drops[0] = {true, 0, 300};
    drops[1] = {true, 1, 79};
    drops[2] = {true, 2, 10};
    drops[3] = {false, 5, 120};
    drops[4] = {true, 5, 0};
    assert(pickTarget(8, drops, retry, -1) == -1);
    // Raio maximo: posicao nao entra na escolha; ouro em qualquer
    // slot do mapa e alvo.
    drops[19] = {true, 5, 55};
    assert(pickTarget(8, drops, retry, -1) == 19);
    // Espera de 32 quadros apos tentativa sem coleta.
    retry[19] = 8 + 32;
    assert(pickTarget(12, drops, retry, 19) == -1);
    assert(pickTarget(40, drops, retry, 19) == 19);
    // Gira a partir do ultimo alvo.
    drops[5] = {true, 5, 10};
    retry = {};
    assert(pickTarget(44, drops, retry, 5) == 19);
    assert(pickTarget(44, drops, retry, 19) == 5);
    std::printf("destinia_autogold_test OK\n");
    return 0;
}

#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Build 62: coleta automatica de ouro do chao, igual ao PC
// (common/loot_qol_runtime.h) mas com raio maximo a pedido do
// Marcio: qualquer ouro carregado no mapa e coletado, um alvo a
// cada 4 quadros, espera de 32 quadros apos tentativa sem coleta.
// So ouro (type 5, id > 0); equipamento/pocao/receita/item de
// missao/material nunca. A coleta em si usa o caminho original
// (GameCanvas_mKeyPressed(6) com guardas no runtime); aqui fica
// so a escolha do alvo, pura e testavel.
namespace destinia_autogold {

struct DropInfo {
    bool active = false;
    int type = 0;
    int id = 0;
};

inline bool eligibleGold(const DropInfo &drop) {
    return drop.active && drop.type == 5 && drop.id > 0;
}

// Devolve o indice do proximo alvo ou -1. Gira a partir do ultimo
// alvo (igual ao PC) pra nao favorecer sempre o slot 0.
inline int pickTarget(uint64_t frame,
                      const std::array<DropInfo, 20> &drops,
                      const std::array<uint64_t, 20> &retryAfter,
                      int lastTarget) {
    if (frame % 4 != 0) return -1;
    for (int n = 1; n <= 20; ++n) {
        const int i = (lastTarget + n) % 20;
        if (i < 0) continue;
        if (frame < retryAfter[static_cast<size_t>(i)]) continue;
        if (!eligibleGold(drops[static_cast<size_t>(i)])) continue;
        return i;
    }
    return -1;
}

}  // namespace destinia_autogold

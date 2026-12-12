// Medicao de tempo por regiao do jogo (build 50) — regras puras, sem
// Unicorn/UIKit, para testar no CI sem iPhone.
//
// Como mede (versao segura): so observa a ENTRADA das funcoes-regiao
// (mesmo tipo de hook de entrada que os checkpoints de travamento ja
// usam desde a build 29). O tempo entre a entrada de uma regiao e a
// entrada da proxima e atribuido a primeira; o rabo do quadro vai para
// a ultima regiao vista. Chamadas sao exatas; o tempo e atribuicao
// aproximada (inclui o que a regiao chama por dentro e, depois que ela
// retorna, o trecho ate a proxima regiao observada). Nao muda RNG, ordem
// nem gameplay: e so relogio + contador, fora de qualquer decisao do jogo.
// Limite conhecido: funcao-regiao chamada em rajada (mapCheck) so le o
// relogio na primeira da rajada; as demais so incrementam o contador.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace destinia_region_perf {

// Ordem fixa: main.mm, telemetria e planilha usam estes indices/nomes.
enum Region : std::size_t {
    kProcNewAction = 0,  // Monster_procNewAction
    kProcSkill,          // Monster_procSkill
    kMoveMonster,        // moveMonster
    kProcMonster,        // procMonster
    kMapCheck,           // GameCanvas_mapCheck
    kMPaint,             // GameCanvas_mPaint
    kDrawBuff,           // Map_drawBuff
    kRegionCount
};

inline const char *regionName(std::size_t region) {
    switch (region) {
        case kProcNewAction: return "proc_new_action";
        case kProcSkill: return "proc_skill";
        case kMoveMonster: return "move_monster";
        case kProcMonster: return "proc_monster";
        case kMapCheck: return "map_check";
        case kMPaint: return "m_paint";
        case kDrawBuff: return "draw_buff";
        default: return "desconhecida";
    }
}

struct RegionPerf {
    std::array<uint64_t, kRegionCount> calls{};
    std::array<uint64_t, kRegionCount> attributedNs{};
    int current = -1;          // regiao aberta agora (-1 = nenhuma)
    uint64_t lastEntryNs = 0;  // relogio monotono da ultima troca

    // Entrada numa regiao. Devolve false quando e a mesma regiao da
    // rajada atual (quem chama pode pular a leitura do relogio).
    bool wantsClock(std::size_t region) const {
        return static_cast<int>(region) != current;
    }
    void onEntry(std::size_t region, uint64_t nowNs) {
        if (region >= kRegionCount) return;
        ++calls[region];
        if (static_cast<int>(region) == current) return;
        if (current >= 0 && nowNs > lastEntryNs)
            attributedNs[static_cast<std::size_t>(current)] +=
                nowNs - lastEntryNs;
        current = static_cast<int>(region);
        lastEntryNs = nowNs;
    }
    // Contador sem relogio (rajada da mesma regiao).
    void onEntryNoClock(std::size_t region) {
        if (region < kRegionCount) ++calls[region];
    }
    // Fim do quadro: o rabo vai para a ultima regiao e fecha a janela.
    void onFrameEnd(uint64_t nowNs) {
        if (current >= 0 && nowNs > lastEntryNs)
            attributedNs[static_cast<std::size_t>(current)] +=
                nowNs - lastEntryNs;
        current = -1;
        lastEntryNs = nowNs;
    }
    // Le e zera (janela da amostra de telemetria, ~2 s).
    void takeSnapshot(std::array<uint64_t, kRegionCount> &callsOut,
                      std::array<double, kRegionCount> &msOut) {
        callsOut = calls;
        for (std::size_t i = 0; i < kRegionCount; ++i)
            msOut[i] = static_cast<double>(attributedNs[i]) / 1.0e6;
        calls.fill(0);
        attributedNs.fill(0);
    }
};

}  // namespace destinia_region_perf

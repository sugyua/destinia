// Diagnostico do quadro lento (build 58) — regras puras, sem
// Unicorn/UIKit, para testar no CI sem iPhone.
//
// Contexto: o critico seguiu com um quadro de ~566-596 ms nas builds
// 56 e 57, mesmo com closeup (55) e screenfx (57) nativos — a
// hipotese ScreenFx foi refutada pela remedida na ponte. O
// profile_next manual nao pega o quadro certo e o SLOW_FRAME sai
// profiled=0, entao a 58 captura automaticamente, em todo quadro,
// a atribuicao por ENTRADA de funcao (mesmo mecanismo seguro da
// medicao por regiao da build 50: hook so na entrada, relogio so
// quando a funcao muda, rajada da mesma funcao so conta). No fim
// do quadro, se ele passou do limiar, o topo vai p/ a ponte como
// SLOW_PROFILE. Nao muda RNG, ordem nem gameplay: so relogio e
// contador, fora de qualquer decisao do jogo.
//
// A atribuicao e aproximada por desenho: o tempo entre a entrada
// de uma funcao observada e a entrada da proxima vai p/ a primeira
// (inclui o que ela chama por dentro e o trecho apos o retorno ate
// a proxima observada). Chamadas sao exatas. Funcao cara fora da
// lista aparece como tempo da ultima observada antes dela — por
// isso a lista cobre o caminho do critico inteiro (acerto, efeito,
// desenho, tela) e os suspeitos de carregamento.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace destinia_slow_profile {

// Teto de funcoes observadas (a lista vive em elf_probe.cpp).
inline constexpr std::size_t kMaxFunctions = 48;
// So quadro acima disso vira SLOW_PROFILE na ponte (o critico mede
// ~566-596 ms; gameplay normal fica ~45-55 ms).
inline constexpr double kReportThresholdMs = 150.0;

struct SlowProfile {
    std::array<uint64_t, kMaxFunctions> calls{};
    std::array<uint64_t, kMaxFunctions> attributedNs{};
    std::size_t count = 0;   // funcoes registradas
    int current = -1;        // funcao aberta agora (-1 = nenhuma)
    uint64_t lastEntryNs = 0;

    void reset(std::size_t functionCount) {
        calls.fill(0);
        attributedNs.fill(0);
        count = std::min(functionCount, kMaxFunctions);
        current = -1;
        lastEntryNs = 0;
    }
    // Rajada da mesma funcao nao precisa de relogio.
    bool wantsClock(std::size_t fn) const {
        return static_cast<int>(fn) != current;
    }
    void onEntry(std::size_t fn, uint64_t nowNs) {
        if (fn >= count) return;
        ++calls[fn];
        if (static_cast<int>(fn) == current) return;
        if (current >= 0 && nowNs > lastEntryNs)
            attributedNs[static_cast<std::size_t>(current)] +=
                nowNs - lastEntryNs;
        current = static_cast<int>(fn);
        lastEntryNs = nowNs;
    }
    void onEntryNoClock(std::size_t fn) {
        if (fn < count) ++calls[fn];
    }
    // Fim do quadro: o rabo vai p/ a ultima funcao vista.
    void onFrameEnd(uint64_t nowNs) {
        if (current >= 0 && nowNs > lastEntryNs)
            attributedNs[static_cast<std::size_t>(current)] +=
                nowNs - lastEntryNs;
        current = -1;
        lastEntryNs = nowNs;
    }
    double ms(std::size_t fn) const {
        return fn < count
            ? static_cast<double>(attributedNs[fn]) / 1.0e6
            : 0.0;
    }
    // Indices ordenados por tempo atribuido (desempate: chamadas),
    // so os que tiveram alguma chamada ou tempo.
    std::vector<std::size_t> top(std::size_t limit) const {
        std::vector<std::size_t> order;
        for (std::size_t i = 0; i < count; ++i)
            if (calls[i] > 0 || attributedNs[i] > 0) order.push_back(i);
        std::sort(order.begin(), order.end(),
                  [this](std::size_t a, std::size_t b) {
                      if (attributedNs[a] != attributedNs[b])
                          return attributedNs[a] > attributedNs[b];
                      return calls[a] > calls[b];
                  });
        if (order.size() > limit) order.resize(limit);
        return order;
    }
};

}  // namespace destinia_slow_profile

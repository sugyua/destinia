// Teste puro do diagnostico de quadro lento (build 58): atribuicao
// por entrada, rajada sem relogio, rabo do quadro e ordenacao do topo.
#include "destinia_slow_profile.h"

#include <cmath>
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "FALHOU: %s\n", what);
        ++failures;
    }
}
bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }
}  // namespace

int main() {
    using destinia_slow_profile::SlowProfile;
    SlowProfile p;
    p.reset(4);
    // Quadro: fn0 entra em 0, fn1 em 10 ms, rajada de fn1, fn2 em
    // 60 ms, fim do quadro em 100 ms. fn3 nunca entra.
    p.onEntry(0, 0);
    check(!p.wantsClock(0), "rajada da mesma funcao nao quer relogio");
    check(p.wantsClock(1), "funcao nova quer relogio");
    p.onEntry(1, 10'000'000);
    p.onEntryNoClock(1);
    p.onEntryNoClock(1);
    p.onEntry(2, 60'000'000);
    p.onFrameEnd(100'000'000);
    check(p.calls[0] == 1 && p.calls[1] == 3 && p.calls[2] == 1,
          "chamadas exatas, rajada incluida");
    check(near(p.ms(0), 10.0), "fn0 fica com 0-10 ms");
    check(near(p.ms(1), 50.0), "fn1 fica com 10-60 ms");
    check(near(p.ms(2), 40.0), "rabo do quadro vai p/ a ultima (60-100 ms)");
    check(p.calls[3] == 0 && near(p.ms(3), 0.0), "fn3 intocada");

    const auto top = p.top(8);
    check(top.size() == 3, "topo so lista quem rodou");
    check(top[0] == 1 && top[1] == 2 && top[2] == 0,
          "topo ordenado por tempo atribuido");
    check(p.top(2).size() == 2, "limite do topo respeitado");

    // Reset limpa tudo e respeita o teto de funcoes.
    p.reset(1000);
    check(p.count == destinia_slow_profile::kMaxFunctions,
          "count limitado ao teto");
    check(p.calls[1] == 0 && near(p.ms(1), 0.0), "reset zera contadores");
    p.onEntry(999, 0);
    check(p.current == -1, "indice fora da lista e ignorado");

    // Relogio andando p/ tras nao gera tempo negativo.
    p.reset(2);
    p.onEntry(0, 50'000'000);
    p.onEntry(1, 40'000'000);
    p.onFrameEnd(30'000'000);
    check(near(p.ms(0), 0.0) && near(p.ms(1), 0.0),
          "relogio p/ tras nao atribui tempo");

    if (failures) {
        std::fprintf(stderr, "%d falha(s)\n", failures);
        return 1;
    }
    std::printf("destinia_slow_profile_test OK\n");
    return 0;
}

// Teste das regras de medicao por regiao (build 50): chamadas exatas,
// atribuicao de tempo entre entradas, rabo do quadro e snapshot que zera.
#include "destinia_region_perf.h"

#include <array>
#include <cstdio>
#include <cstring>

namespace r = destinia_region_perf;

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FALHOU linha %d: %s\n", __LINE__, #cond);      \
            ++failures;                                                 \
        }                                                               \
    } while (0)

int main() {
    r::RegionPerf perf;
    const uint64_t ms = 1000000ULL;

    // Quadro: procMonster entra, chama procNewAction, depois mPaint;
    // o rabo ate o fim do quadro vai para mPaint.
    perf.onEntry(r::kProcMonster, 0);
    perf.onEntry(r::kProcNewAction, 10 * ms);
    perf.onEntry(r::kMPaint, 25 * ms);
    perf.onFrameEnd(60 * ms);
    CHECK(perf.calls[r::kProcMonster] == 1);
    CHECK(perf.attributedNs[r::kProcMonster] == 10 * ms);
    CHECK(perf.attributedNs[r::kProcNewAction] == 15 * ms);
    CHECK(perf.attributedNs[r::kMPaint] == 35 * ms);

    // Rajada da mesma regiao: contador sobe, relogio nao precisa ler e
    // o tempo inteiro da rajada fica com a regiao.
    CHECK(perf.wantsClock(r::kMapCheck));
    perf.onEntry(r::kMapCheck, 100 * ms);
    CHECK(!perf.wantsClock(r::kMapCheck));
    perf.onEntryNoClock(r::kMapCheck);
    perf.onEntryNoClock(r::kMapCheck);
    perf.onEntry(r::kDrawBuff, 108 * ms);
    perf.onFrameEnd(110 * ms);
    CHECK(perf.calls[r::kMapCheck] == 3);
    CHECK(perf.attributedNs[r::kMapCheck] == 8 * ms);
    CHECK(perf.attributedNs[r::kDrawBuff] == 2 * ms);

    // Regiao invalida nao quebra nem conta.
    perf.onEntry(999, 200 * ms);
    perf.onEntryNoClock(999);
    perf.onFrameEnd(200 * ms);

    // Snapshot devolve a janela em ms e zera para a proxima.
    std::array<uint64_t, r::kRegionCount> calls{};
    std::array<double, r::kRegionCount> msOut{};
    perf.takeSnapshot(calls, msOut);
    CHECK(calls[r::kMapCheck] == 3);
    CHECK(msOut[r::kMPaint] == 35.0);
    CHECK(msOut[r::kProcMonster] == 10.0);
    perf.takeSnapshot(calls, msOut);
    CHECK(calls[r::kMapCheck] == 0);
    CHECK(msOut[r::kMPaint] == 0.0);

    // Nomes estaveis (planilha/telemetria dependem deles).
    CHECK(std::strcmp(r::regionName(r::kProcNewAction), "proc_new_action") == 0);
    CHECK(std::strcmp(r::regionName(r::kDrawBuff), "draw_buff") == 0);
    CHECK(r::kRegionCount == 7);

    if (failures == 0) std::printf("destinia_region_perf_test: OK\n");
    return failures == 0 ? 0 : 1;
}

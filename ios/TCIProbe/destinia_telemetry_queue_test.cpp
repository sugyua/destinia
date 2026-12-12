// Teste das regras da fila persistente de telemetria.
// Cobre: teto com descarte do mais antigo, espera crescente entre
// retentativas, elegibilidade do relatorio detalhado e gatilho de envio.
#include "destinia_telemetry_queue.h"

#include <cstdio>

namespace q = destinia_telemetry_queue;

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FALHOU linha %d: %s\n", __LINE__, #cond);      \
            ++failures;                                                 \
        }                                                               \
    } while (0)

int main() {
    // Teto da fila: abaixo nao descarta, acima descarta so o excedente
    // (as entradas mais antigas, na ordem em que a fila e mantida).
    CHECK(q::trimCount(0) == 0);
    CHECK(q::trimCount(q::kMaxEntries) == 0);
    CHECK(q::trimCount(q::kMaxEntries + 1) == 1);
    CHECK(q::trimCount(q::kMaxEntries + 500) == 500);

    // Espera entre retentativas: cresce e para em 5 minutos.
    CHECK(q::backoffSeconds(0) == 0.0);
    CHECK(q::backoffSeconds(1) == 15.0);
    CHECK(q::backoffSeconds(2) == 30.0);
    CHECK(q::backoffSeconds(3) == 60.0);
    CHECK(q::backoffSeconds(4) == 120.0);
    CHECK(q::backoffSeconds(5) == 240.0);
    CHECK(q::backoffSeconds(6) == 300.0);
    CHECK(q::backoffSeconds(50) == 300.0);

    // Relatorio detalhado espera o servidor novo; o resto sempre vai.
    CHECK(q::kindEligible("sample", false));
    CHECK(q::kindEligible("stall", false));
    CHECK(!q::kindEligible("slow_frame", false));
    CHECK(q::kindEligible("slow_frame", true));
    CHECK(q::kindEligible(nullptr, false));

    // Gatilho de envio: lote cheio ou entrada velha demais.
    CHECK(!q::shouldSendNow(0, 9999.0));
    CHECK(!q::shouldSendNow(1, 0.0));
    CHECK(!q::shouldSendNow(q::kSendThreshold - 1, q::kSendMaxAgeSeconds - 1));
    CHECK(q::shouldSendNow(q::kSendThreshold, 0.0));
    CHECK(q::shouldSendNow(1, q::kSendMaxAgeSeconds));

    // Lote menor que o teto, senao um envio nunca esvaziaria a fila.
    CHECK(q::kBatchSize < q::kMaxEntries);
    CHECK(q::kSendThreshold <= q::kBatchSize);

    // Recusa do servidor divide o lote ate 1; sucesso faz crescer de volta.
    CHECK(q::batchLimitAfterServerRefusal(25) == 12);
    CHECK(q::batchLimitAfterServerRefusal(12) == 6);
    CHECK(q::batchLimitAfterServerRefusal(2) == 1);
    CHECK(q::batchLimitAfterServerRefusal(1) == 1);
    CHECK(q::batchLimitAfterSuccess(1) == 2);
    CHECK(q::batchLimitAfterSuccess(12) == 24);
    CHECK(q::batchLimitAfterSuccess(24) == q::kBatchSize);
    CHECK(q::batchLimitAfterSuccess(q::kBatchSize) == q::kBatchSize);

    // Quarentena so para relatorio unico e so nas primeiras recusas
    // seguidas; lote grande nunca quarentena, e falha em massa e do
    // servidor (para de quarentenar).
    CHECK(q::shouldQuarantine(1, 1));
    CHECK(q::shouldQuarantine(1, q::kMaxQuarantineStreak));
    CHECK(!q::shouldQuarantine(1, q::kMaxQuarantineStreak + 1));
    CHECK(!q::shouldQuarantine(25, 1));

    if (failures == 0) std::printf("destinia_telemetry_queue_test: OK\n");
    return failures == 0 ? 0 : 1;
}

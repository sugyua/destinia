// Fila persistente de telemetria — regras puras (sem UIKit/Foundation),
// para poder testar no CI sem iPhone. O DestiniaCloudTelemetry.mm usa
// exatamente estas constantes e funcoes; nada aqui roda na fila do jogo.
//
// Pedido do Marcio (2026-12-12): se o envio falhar, quando a conexao
// voltar o jogo manda tudo de novo, inclusive o que falhou antes.
// Por isso a fila mora em disco, o lote tem id estavel entre tentativas
// (o servidor ignora lote repetido) e a retentativa tem espera crescente
// para nao martelar a rede nem gastar bateria.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace destinia_telemetry_queue {

// Teto da fila em disco. Amostra comum chega a cada ~2 s; 1500 entradas
// guardam mais de meia hora de jogo mesmo sem conexao. Passou do teto,
// descarta a entrada mais antiga (nunca a mais nova).
inline constexpr std::size_t kMaxEntries = 1500;

// Quantas entradas vao num POST. Mantem o corpo pequeno para o Apps Script.
inline constexpr std::size_t kBatchSize = 120;

// Envia sozinho quando juntar isto de entradas elegiveis...
inline constexpr std::size_t kSendThreshold = 10;
// ...ou quando a entrada elegivel mais antiga passar desta idade (segundos),
// para relatorio curto nao ficar preso esperando juntar lote.
inline constexpr double kSendMaxAgeSeconds = 30.0;

// Espera antes da proxima tentativa depois de uma falha, em segundos:
// 15, 30, 60, 120, 240 e depois fica em 300 (5 min). Sucesso zera a conta.
inline double backoffSeconds(std::size_t consecutiveFailures) {
    if (consecutiveFailures == 0) return 0.0;
    double wait = 15.0;
    for (std::size_t i = 1; i < consecutiveFailures && wait < 300.0; ++i) {
        wait *= 2.0;
    }
    return wait > 300.0 ? 300.0 : wait;
}

// Quantas entradas antigas descartar para caber no teto.
inline std::size_t trimCount(std::size_t count) {
    return count > kMaxEntries ? count - kMaxEntries : 0;
}

// O relatorio detalhado de quadros lentos (slow_frame) so pode ir para um
// servidor que ja respondeu diagnostics_schema 2; o servidor antigo gravaria
// essas linhas na aba errada. Enquanto o servidor nao confirma, a entrada
// fica guardada na fila (nao e descartada como antes) e sai no primeiro
// envio depois da confirmacao. Amostra comum e travamento sempre podem ir.
inline bool kindEligible(const char *kind, bool supportsExtendedDiagnostics) {
    if (kind == nullptr) return true;
    if (std::strcmp(kind, "slow_frame") == 0) return supportsExtendedDiagnostics;
    return true;
}

// Deve tentar enviar agora? (sem contar retentativa agendada nem flush)
inline bool shouldSendNow(std::size_t eligibleCount, double oldestEligibleAgeSeconds) {
    if (eligibleCount == 0) return false;
    if (eligibleCount >= kSendThreshold) return true;
    return oldestEligibleAgeSeconds >= kSendMaxAgeSeconds;
}

}  // namespace destinia_telemetry_queue

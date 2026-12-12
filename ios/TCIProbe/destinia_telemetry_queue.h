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

// Quantas entradas vao num POST. Lote pequeno de proposito: o servidor
// antigo recusou o lote de 120 da build 48 com erro_interno (teste do
// Marcio em 2026-12-12, fila com 110+ segurando). 25 mantem o corpo leve
// e, se ainda recusar, o lote divide ate isolar o relatorio problematico.
inline constexpr std::size_t kBatchSize = 25;

// Depois de uma recusa do servidor (erro_interno), o proximo lote vai com
// metade do tamanho, ate 1. Assim um relatorio envenenado nao trava a
// fila inteira: os bons saem nos lotes menores e ele fica isolado.
inline std::size_t batchLimitAfterServerRefusal(std::size_t currentLimit) {
    if (currentLimit <= 1) return 1;
    return currentLimit / 2;
}

// Depois de um envio confirmado, o lote volta a crescer (dobra) ate o teto.
inline std::size_t batchLimitAfterSuccess(std::size_t currentLimit) {
    if (currentLimit >= kBatchSize) return kBatchSize;
    std::size_t grown = currentLimit * 2;
    return grown > kBatchSize ? kBatchSize : grown;
}

// Relatorio unico recusado varias vezes seguidas vai para quarentena
// (guardado em disco, fora da fila de envio) para nao travar os demais.
// Mas se muitos seguidos falham, o problema e do servidor, nao dos
// relatorios: para de quarentenar e volta a espera crescente normal.
inline constexpr std::size_t kMaxQuarantineStreak = 3;
inline bool shouldQuarantine(std::size_t sentCount, std::size_t singleRefusalStreak) {
    return sentCount == 1 && singleRefusalStreak <= kMaxQuarantineStreak;
}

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

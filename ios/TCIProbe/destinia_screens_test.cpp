// Teste das partes puras da Fase 5 (sem UIKit, sem iPhone):
// - resumo curto da telemetria (DeepTelemetry::summaryText, deep_telemetry.h)
// Compilar: g++ -std=c++17 -O2 -Wall -Wextra -Werror destinia_screens_test.cpp -o /tmp/destinia-screens-test && /tmp/destinia-screens-test
#include "deep_telemetry.h"
#include <cassert>
#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { ++failures; std::printf("FALHOU: %s (linha %d)\n", #cond, __LINE__); } \
} while (0)

int main() {
    // --- Resumo da telemetria ---
    destinia::DeepTelemetry t;
    destinia::DeepFrame f;
    f.uptimeMs = 1000; f.frame = 1; f.armMs = 80.0f; f.gapMs = 62.5f;
    t.record(f);
    f.uptimeMs = 2000; f.frame = 2; f.armMs = 300.0f; f.gapMs = 300.0f;
    t.record(f);
    f.uptimeMs = 3000; f.frame = 3; f.armMs = 50.0f; f.gapMs = 62.5f;
    t.record(f);
    const std::string summary = t.summaryText();
    CHECK(summary.find("DEEP_SUMMARY frames_total=3") != std::string::npos);
    CHECK(summary.find("arm_over250=1") != std::string::npos);
    CHECK(summary.find("slow_gap_70=1") != std::string::npos);
    CHECK(summary.find("peak_arm_ms=300.00") != std::string::npos);
    CHECK(summary.find("DEEP_PERCENTILES") != std::string::npos);
    CHECK(summary.find("DEEP_HISTOGRAM") != std::string::npos);
    // O resumo NAO traz as linhas por quadro (sao centenas de KB).
    CHECK(summary.find("DEEP_FRAME") == std::string::npos);
    // O relatorio completo continua igual: resumo + linhas por quadro.
    const std::string full = t.reportText();
    CHECK(full.find("DEEP_SUMMARY frames_total=3") != std::string::npos);
    CHECK(full.find("DEEP_FRAME uptime_ms=1000") != std::string::npos);
    CHECK(full.find("DEEP_FRAME uptime_ms=3000") != std::string::npos);
    // Resumo vazio nao quebra.
    destinia::DeepTelemetry empty;
    CHECK(empty.summaryText().find("DEEP_SUMMARY frames_total=0") != std::string::npos);
    CHECK(empty.reportText().find("DEEP_FRAME") == std::string::npos);

    if (failures == 0) {
        std::printf("destinia_screens_test: TODOS OS TESTES PASSARAM\n");
        return 0;
    }
    std::printf("destinia_screens_test: %d FALHA(S)\n", failures);
    return 1;
}

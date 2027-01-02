#pragma once
// Build 70: reset de atributos/habilidades (item 8 de 10), regra
// do PC (SANTUARIO DO PODER do Mago dos Bosses, 0.11.0: 5.000 G
// cada reset), com a escrita original do jogo provada no binario
// ARM32 (libdestinia_jni.so), porque a rotina do PC
// (common/stat_reset.h) foi desativada na 0.17.4 por nao restaurar
// os pontos corretamente:
//
// - ATRIBUTOS: nao ha pontos de atributo p/ redistribuir; subir de
//   nivel soma +1 em FOR/DES/VIT/INT (GameCanvas_gainExpProc). O
//   pergaminho original "Stat Reset Scroll" (uso de item em
//   MainMenu_mKeyPressed) zera a regiao de bonus/derivados
//   (Game+0x48d4, 26 bytes), poe FOR=DES=VIT=INT=nivel+10,
//   Game+0x48c2=nivel-1, chama GameUI_calcHeroStat (recalcula
//   derivados e bonus de equipamento) e GameCanvas_SaveGame.
//   Replicamos exatamente essa escrita, cobrando 5.000 G.
// - HABILIDADES (especialidades): niveis sao 28 bytes em
//   Game+0x489e..0x48b9 e os pontos livres ficam em Game+0x48ee
//   (+1 a cada nivel par, gainExpProc). Reset zera os 28 bytes e
//   devolve a soma deles aos pontos livres (conservacao: gasto +
//   livre nao muda), depois GameUI_setSkillData +
//   GameUI_calcHeroStat + SaveGame originais.
//
// Nucleo puro testavel (sem UIKit/ARM): estado p/ a tela, regras
// de bloqueio e o plano de escrita. Quem le/escreve a memoria ARM,
// cobra o ouro (getMyGold/setMyGold), faz o snapshot da build 64
// antes e o rollback em falha e o runtime, na fila do jogo.
#include <array>
#include <cstdint>
#include <string>

namespace destinia_reset {

constexpr int kGoldCost = 5000;      // regra do PC, por reset
constexpr int kSkillCount = 28;      // bytes Game+0x489e..0x48b9
constexpr int kMaxSkillByte = 30;    // sanidade: acima = ilegivel
constexpr int kMaxRefund = 200;      // sanidade da soma devolvida

struct State {
    bool available = false;
    std::string reason; // motivo quando indisponivel
    int level = 0;
    int gold = -1;
    // FOR/DES/VIT/INT totais (com bonus de equipamento), como a
    // tela de STATUS original mostra (Game+0x48ba..0x48c0).
    std::array<int, 4> attrs{{0, 0, 0, 0}};
    int attrTarget = 0;  // nivel+10: valor apos o reset
    int skillPoints = 0; // livres (Game+0x48ee)
    int skillSpent = 0;  // soma dos 28 bytes (volta no reset)
    bool skillsSane = false;
};

// kind: 0 = atributos, 1 = habilidades.
inline const char *canReset(const State &state, int kind) {
    if (!state.available)
        return state.reason.empty() ? "RESET INDISPONIVEL"
                                    : state.reason.c_str();
    if (kind != 0 && kind != 1) return "RESET INVALIDO";
    if (state.level < 1) return "PERSONAGEM NAO CARREGADO";
    if (state.gold < 0) return "OURO ILEGIVEL";
    if (state.gold < kGoldCost) return "OURO INSUFICIENTE (5.000 G)";
    if (kind == 1) {
        if (!state.skillsSane) return "HABILIDADES ILEGIVEIS";
        if (state.skillSpent <= 0) return "NADA P/ RESETAR";
    }
    return nullptr;
}

// Soma devolvida e sanidade dos 28 bytes de habilidade.
inline bool skillRefund(const std::array<uint8_t, kSkillCount> &levels,
                        int &refund) {
    refund = 0;
    for (uint8_t v : levels) {
        if (v > kMaxSkillByte) return false;
        refund += v;
    }
    return refund <= kMaxRefund;
}

inline std::string attrLine(const State &state) {
    return "FOR " + std::to_string(state.attrs[0]) + "  DES " +
           std::to_string(state.attrs[1]) + "  VIT " +
           std::to_string(state.attrs[2]) + "  INT " +
           std::to_string(state.attrs[3]);
}

} // namespace destinia_reset

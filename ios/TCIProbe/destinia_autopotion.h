#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "destinia_pixel_font.h"

// Build 65: auto-pocao inteligente opcional, igual ao PC
// (common/auto_potion*.h da 0.17.4, regra original da 0.11): PV
// abaixo de 35% usa pocao vermelha da bolsa, PM abaixo de 25% usa a
// azul, pelo caminho original do jogo (_pressedQuickSlot com o
// atalho temporariamente apontado p/ a pocao, restaurado e
// conferido depois — quem consome, cura e grava e o codigo ARM).
// Aqui fica so a regra pura e testavel; o runtime
// (arm_import_runtime.cpp) le a memoria do jogo, chama a rotina
// original e pinta o indicador/aviso no framebuffer.
//
// Guardas (iguais as do PC, conferidas nos testes dele): morto nao
// usa, cheio nao usa, limiar e "abaixo de" estrito, tentativa (com
// ou sem pocao na bolsa) espera 60 quadros antes de repetir, e fora
// de gameplay (pausa/menu/cena) o runtime nem chama a regra.
namespace destinia_autopotion {

inline constexpr int kTypeHp = 0; // pocao vermelha, ids 0..4
inline constexpr int kTypeMp = 1; // pocao azul, ids 5..9
inline constexpr int kCooldownFrames = 60;
inline constexpr int kNoticeFrames = 90;
inline constexpr int kMinThreshold = 5;
inline constexpr int kMaxThreshold = 90;
inline constexpr int kThresholdStep = 5;

// Chaves no NSUserDefaults (a tela AUTO-POCAO usa os mesmos textos).
inline constexpr const char *kEnabledKey = "destinia.autopotion.enabled";
inline constexpr const char *kHpThresholdKey = "destinia.autopotion.hp";
inline constexpr const char *kMpThresholdKey = "destinia.autopotion.mp";

struct Config {
    bool enabled = true;
    int hpThreshold = 35; // PV abaixo de 35% (padrao do PC)
    int mpThreshold = 25; // PM abaixo de 25% (padrao do PC)
};

inline int clampThreshold(int value) {
    if (value < kMinThreshold) return kMinThreshold;
    if (value > kMaxThreshold) return kMaxThreshold;
    return value;
}

// "Abaixo do limiar" estrito, sem gastar com o recurso cheio nem com
// valor invalido (maximo zerado ou atual negativo, como o PC trata
// o campo assinado). Morto (PV 0) e guarda do chamador.
inline bool belowThreshold(int current, int maximum, int threshold) {
    if (maximum <= 0 || current < 0 || current >= maximum) return false;
    return current * 100 < maximum * clampThreshold(threshold);
}

// Tabela de itens original (item_en.gdt: 158 registros de 166
// bytes). Pocao valida: o registro do id confirma id, tipo (0 = PV,
// 1 = PM) e faixa (id % 5), igual a validacao do PC — item
// desconhecido nunca e consumido.
inline bool validPotionData(const std::vector<uint8_t> &table, int id,
                            int type) {
    if (table.size() != 158u * 166u || (type != kTypeHp && type != kTypeMp))
        return false;
    if (id < type * 5 || id >= type * 5 + 5) return false;
    const size_t at = static_cast<size_t>(id) * 166u;
    auto u16 = [&](size_t offset) {
        return static_cast<int>(table[at + offset] |
                                (table[at + offset + 1] << 8));
    };
    return u16(0) == id && u16(4) == type && u16(6) == id % 5;
}

// Um registro de bolsa lido da memoria do jogo (kind/id/qty).
struct BagRecord {
    int kind = 0;
    int id = 0;
    int qty = 0;
};

// Escolhe a pocao do tipo pedido: o MENOR frasco primeiro (faixa
// mais baixa), p/ guardar os grandes p/ quando precisar — e o
// "inteligente" da tela. Devolve o id ou -1 se nao houver pocao
// valida com quantidade na bolsa.
inline int choosePotionId(const std::vector<BagRecord> &records,
                          const std::vector<uint8_t> &table, int type) {
    int chosen = -1;
    for (const BagRecord &record : records) {
        if (record.kind != 1 || record.qty <= 0) continue;
        if (!validPotionData(table, record.id, type)) continue;
        if (chosen < 0 || record.id < chosen) chosen = record.id;
    }
    return chosen;
}

// Estado entre quadros: espera de 60 quadros por tipo depois de cada
// tentativa e aviso temporario no HUD quando uma pocao e usada (ou
// quando o recurso se desliga por erro de acesso, como no PC).
struct Controller {
    Config config;
    int cooldown[2] = {0, 0};
    int noticeType = -1; // 0 = PV, 1 = PM, 2 = erro/desligada
    int noticeTimer = 0;
    uint64_t used[2] = {0, 0};

    void tick() {
        for (int &timer : cooldown)
            if (timer > 0) --timer;
        if (noticeTimer > 0) --noticeTimer;
    }
    bool ready(int type) const {
        return config.enabled && cooldown[type] == 0;
    }
    void attempted(int type) { cooldown[type] = kCooldownFrames; }
    void consumed(int type) {
        ++used[type];
        noticeType = type;
        noticeTimer = kNoticeFrames;
    }
    void disabledByError() {
        config.enabled = false;
        noticeType = 2;
        noticeTimer = kNoticeFrames * 2;
    }
};

// Cores RGB565 da paleta Gamevil (as mesmas de DestiniaPixelUI).
inline constexpr uint16_t kGold565 = 0xdd06;
inline constexpr uint16_t kOrange565 = 0xfc64;
inline constexpr uint16_t kWhite565 = 0xf79c;
inline constexpr uint16_t kRed565 = 0xda06;
inline constexpr uint16_t kBlue565 = 0x33be;

// Indicador discreto junto as barras PV/PM (canto superior
// esquerdo, logo abaixo da caixa do LV): caixinha escura com moldura
// dourada e frasquinho vermelho dentro. So aparece com o recurso
// ligado em gameplay; desligado, nada e pintado. 11x11 pixels de
// jogo, sem cobrir barra nem numero.
inline void paintIndicator565(uint8_t *pixels, int width, int height) {
    const int x = 3, y = 21, s = 11;
    destinia_pixel::paintBox565(pixels, width, height, x, y, s, s,
                                kGold565);
    // Frasco: gargalo dourado, corpo vermelho com brilho.
    static const char *rows[7] = {
        "..GG...", "..GG...", ".GRRG..", "GRWRRG.",
        "GRRRRG.", "GRRRRG.", ".GRRG..",
    };
    for (int row = 0; row < 7; ++row) {
        for (int col = 0; col < 7; ++col) {
            const char c = rows[row][col];
            if (c == '.') continue;
            const uint16_t color = c == 'G'   ? kGold565
                                   : c == 'W' ? kWhite565
                                              : kRed565;
            destinia_pixel::fillRect565(pixels, width, height,
                                        x + 2 + col, y + 2 + row, 1, 1,
                                        color);
        }
    }
}

// Aviso temporario quando a pocao entra (ou o recurso desliga por
// erro): caixa escura com moldura dourada e texto pixelado no rodape
// do quadro, como o aviso do PC. Sem UI moderna.
inline void paintNotice565(uint8_t *pixels, int width, int height,
                           int noticeType) {
    const char *text = noticeType == kTypeHp   ? "AUTO-POCAO: PV RECUPERANDO!"
                       : noticeType == kTypeMp ? "AUTO-POCAO: PM RECUPERANDO!"
                                               : "AUTO-POCAO DESATIVADA: ERRO";
    const uint16_t color = noticeType == 2 ? kOrange565 : kWhite565;
    const int textW = destinia_pixel::textWidth(text);
    const int boxW = textW + 12;
    const int boxH = 15;
    const int x = (width - boxW) / 2;
    const int y = height - 30;
    destinia_pixel::paintBox565(pixels, width, height, x, y, boxW, boxH,
                                noticeType == 2 ? kOrange565 : kGold565);
    destinia_pixel::paintText565(pixels, width, height, x + 6, y + 4,
                                 text, color);
}

} // namespace destinia_autopotion

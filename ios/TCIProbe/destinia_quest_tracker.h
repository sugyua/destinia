#pragma once
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>

#include "destinia_pixel_font.h"

// Build 66: rastreador de missao no HUD, visual de atualizacao
// oficial da Gamevil (mesma diretriz das builds 64/65): caixa escura
// com moldura dourada, pergaminho pixel, titulo laranja, objetivo
// branco — pintado no framebuffer pronto, sem UI moderna.
//
// Espirito do PC (common/quest_tracker_ui.h): titulo + objetivo com
// progresso, discreto, minimizavel la; aqui liga/desliga na tela
// MISSAO da fileira existente. Diferenca: o PC mostra o contrato de
// bounty (ou texto fixo sem contrato); aqui le a missao ORIGINAL
// ativa da memoria do jogo, mapeada na desmontagem (u5):
//   Game+0x7494 (u16) = nº de missoes ativas
//   Game+0x4b54 + slot*176 = registro; +0x04 kind, +0x06 required,
//   +0x14 name, +0x88 task, +0xac progress (u32 runtime).
// So leitura: nao escreve na memoria, nao toca no save. O runtime
// rele a cada 16 quadros e pinta o texto em cache (poucos pixels),
// entao o quadro de gameplay nao paga a leitura nem formatacao.
namespace destinia_quest {

inline constexpr const char *kEnabledKey = "destinia.questtracker.enabled";
inline constexpr uint32_t kActiveCountOffset = 0x7494;
inline constexpr uint32_t kRecordBaseOffset = 0x4b54;
inline constexpr uint32_t kRecordStep = 176;
inline constexpr int kMaxSlots = 8;      // trava de sanidade
inline constexpr int kRefreshFrames = 16; // rele 1x por segundo
inline constexpr size_t kTitleMax = 25;   // chars na caixa
inline constexpr size_t kObjectiveMax = 25;

struct Lines {
    bool valid = false;
    std::string title;
    std::string objective;
};

// Texto do jogo -> fonte pixelada 5x7 (maiusculas ASCII). Acento e
// qualquer byte fora do ASCII viram espaco; espacos repetidos e das
// pontas somem. Nunca inventa texto: so limpa o que o jogo guardou.
inline std::string sanitize(const char *text, size_t maxLen) {
    std::string out;
    if (!text) return out;
    for (size_t i = 0; text[i] && out.size() < maxLen; ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 'a' + 'A');
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        c == ' ' || c == '.' || c == ',' || c == ':' ||
                        c == '!' || c == '?' || c == '-' || c == '/' ||
                        c == '(' || c == ')' || c == '\'' || c == '%';
        if (!ok) c = ' ';
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out.push_back(static_cast<char>(c));
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Le um texto inline do registro (terminado em 0 dentro do limite
// inferido do campo vizinho; sem 0, para no limite).
inline std::string fieldText(const uint8_t *record, size_t offset,
                             size_t limit, size_t maxLen) {
    char buffer[96];
    size_t n = 0;
    while (n < limit && n + 1 < sizeof(buffer) && record[offset + n]) {
        buffer[n] = static_cast<char>(record[offset + n]);
        ++n;
    }
    buffer[n] = 0;
    return sanitize(buffer, maxLen);
}

inline uint16_t u16At(const uint8_t *record, size_t offset) {
    return static_cast<uint16_t>(record[offset] |
                                 (record[offset + 1] << 8));
}
inline uint32_t u32At(const uint8_t *record, size_t offset) {
    return static_cast<uint32_t>(record[offset]) |
           (static_cast<uint32_t>(record[offset + 1]) << 8) |
           (static_cast<uint32_t>(record[offset + 2]) << 16) |
           (static_cast<uint32_t>(record[offset + 3]) << 24);
}

// Monta as 2 linhas a partir de um registro cru de 176 bytes.
// kind 2/3/5 tem progresso contavel (abates/itens): objetivo e o
// texto task do jogo + " progresso/exigido" (mesmo formato "%s
// %d/%d" que o proprio jogo usa na mensagem). Sem task, so a
// contagem. kind 0/1/4: task se houver, senao so o titulo.
// Registro vazio (sem nome) nao e missao: valid=false.
inline Lines linesFromRecord(const uint8_t *record) {
    Lines lines;
    if (!record) return lines;
    lines.title = fieldText(record, 0x14, 0x24, kTitleMax);
    if (lines.title.empty()) return lines;
    const uint16_t kind = u16At(record, 0x04);
    const uint16_t required = u16At(record, 0x06);
    const uint32_t progress = u32At(record, 0xac);
    std::string task = fieldText(record, 0x88, 0x24, kObjectiveMax);
    const bool countable = (kind == 2 || kind == 3 || kind == 5) &&
                           required > 0;
    if (countable) {
        char count[24];
        std::snprintf(count, sizeof(count), "%u/%u",
                      progress > required ? required : progress,
                      required);
        if (task.empty()) {
            lines.objective = count;
        } else {
            // Corta a task p/ a contagem caber inteira na linha.
            const size_t room =
                kObjectiveMax > std::strlen(count) + 1
                    ? kObjectiveMax - std::strlen(count) - 1
                    : 0;
            if (task.size() > room) task.resize(room);
            while (!task.empty() && task.back() == ' ') task.pop_back();
            lines.objective = task.empty() ? count : task + " " + count;
        }
    } else {
        lines.objective = task;
    }
    lines.valid = true;
    return lines;
}

// Cores RGB565 da paleta Gamevil (as mesmas da auto-pocao).
inline constexpr uint16_t kGold565 = 0xdd06;
inline constexpr uint16_t kOrange565 = 0xfc64;
inline constexpr uint16_t kWhite565 = 0xf79c;
inline constexpr uint16_t kParchment565 = 0xf6b1;
inline constexpr uint16_t kParchmentDark565 = 0xdd06;
inline constexpr uint16_t kInk565 = 0x8a43;

// Caixa do rastreador: canto superior esquerdo, logo abaixo da
// caixa LV/PV/PM e do frasquinho da auto-pocao (y=21..31) — nao
// cobre barras, minimapa (canto direito), controles (rodape) nem
// sai da safe area (o framebuffer inteiro ja e a safe area, b61).
// Largura pela linha mais longa; altura 26 (2 linhas) ou 17 (1).
inline void paintTracker565(uint8_t *pixels, int width, int height,
                            const Lines &lines) {
    if (!pixels || !lines.valid) return;
    const int x = 3, y = 34;
    const int textW = destinia_pixel::textWidth(
        lines.title.size() >= lines.objective.size()
            ? lines.title.c_str()
            : lines.objective.c_str());
    const int boxW = 16 + textW + 5;
    const int boxH = lines.objective.empty() ? 17 : 26;
    if (x + boxW > width || y + boxH > height) return;
    destinia_pixel::paintBox565(pixels, width, height, x, y, boxW, boxH,
                                kGold565);
    // Pergaminho pixel 9x9: rolo dourado em cima/baixo, folha clara
    // com linhas de tinta — mesmo desenho do PC, na paleta daqui.
    static const char *rows[9] = {
        ".DDDDDD.", "DPPPPPPD", ".PIIIP..", ".P...P..", ".PII.P..",
        ".P...P..", ".PIIIP..", "DPPPPPPD", ".DDDDDD.",
    };
    for (int row = 0; row < 9; ++row) {
        for (int col = 0; col < 8; ++col) {
            const char c = rows[row][col];
            if (c == '.') continue;
            const uint16_t color = c == 'D'   ? kParchmentDark565
                                   : c == 'I' ? kInk565
                                              : kParchment565;
            destinia_pixel::fillRect565(pixels, width, height,
                                        x + 4 + col, y + 4 + row, 1, 1,
                                        color);
        }
    }
    destinia_pixel::paintText565(pixels, width, height, x + 16, y + 4,
                                 lines.title.c_str(), kOrange565);
    if (!lines.objective.empty())
        destinia_pixel::paintText565(pixels, width, height, x + 16,
                                     y + 14, lines.objective.c_str(),
                                     kWhite565);
}

}  // namespace destinia_quest

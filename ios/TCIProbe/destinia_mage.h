#pragma once
// Build 72: classe Mago (item 10 de 10, o maior), visual de
// atualizacao oficial da Gamevil.
//
// O que o PC tem (0.17.4, CHANGELOG + common/weapons_catalog*):
// jobClass 4 so no catalogo — 8 cajados (4001-4008) e 8 robes
// (4101-4108), nome "Mago"/"Mage" e weaponTypeForJob(4)=0. Nao ha
// Mago criavel/jogavel no PC: a investigacao de classes do PC
// (docs/INVESTIGACAO_CLASSES.md) provou que as tabelas ARM sao
// fixas p/ 3 classes-base (SKILL_DATA_T 91x3 bytes, ATTR_UP_DATA_T
// 84x3) e que gravar um 4o indice de classe (Game+0x4888) faria
// GameUI_setSkillData/GameUI_calcHeroStat indexarem FORA das
// tabelas originais. Por isso o Mago aqui e um ARQUETIPO NO HOST
// (opcao prevista na investigacao), sem tocar o indice de classe
// do save — personagem continua carregavel em qualquer build e
// nenhum save/personagem existente e convertido sem o toque dele:
//
// - CRIACAO: personagem novo em slot proprio pela tela original
//   (Guerreiro recomendado: arvore com Espada de Fogo, Redemoinho
//   e Ataque Meteoro), entra no jogo e consagra na tela MAGO.
//   Consagrar personagem existente tambem pode (confirmacao em 2
//   toques mostrando o que muda); desfazer restaura os atributos.
// - ATRIBUTOS: escrita original do pergaminho de reset (build 70:
//   bonus zerado, base em Game+0x48ba..0x48c0, tail nivel-1,
//   calcHeroStat), mas com o perfil do Mago em vez de tudo igual:
//   FOR-4 DES+0 VIT-3 INT+7 sobre nivel+10 (soma zero: troca
//   corpo por magia, nao infla o total). Subir de nivel soma +1
//   nos quatro (original), entao a diferenca persiste. Ajustavel
//   nas constantes abaixo — e o balanceamento inicial documentado.
// - HABILIDADES: pontos gastos devolvidos de graca na consagracao
//   (mesma escrita provada do reset da 70, conservacao gasto+livre)
//   p/ ele montar a build de mago na tela original de habilidades.
//   Nao escrevemos niveis de skill direto: o mapa byte->habilidade
//   dos 28 bytes nao e provado, e inventar preset poderia passar
//   do teto de alguma habilidade.
// - EQUIPAMENTO: cajados/robes do catalogo do PC entram no
//   catalogo da build 68 (aba MAGO, 16 itens, 320 entradas).
//   Nao fabricamos item na bolsa: o registro de 20 bytes do pool
//   nao tem semantica provada p/ criar equipamento do nada.
// - IDENTIDADE: sidecar mage-v1.txt (slot -> classe-base bruta,
//   nivel e data da consagracao), atomico com checksum + .bak
//   igual ao bau/bounties, sem tocar os save*.dat. Snapshot da
//   build 64 antes da 1a consagracao/desfazer da sessao, SaveGame
//   original com assinatura conferida, rollback completo em falha.
//
// Nucleo puro testavel (sem UIKit/ARM). Quem le/escreve a memoria,
// grava o sidecar e chama o SaveGame e o runtime, na fila do jogo.
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace destinia_mage {

constexpr int kSlots = 10;       // slots de personagem 0-9
constexpr int kSkillCount = 28;  // bytes Game+0x489e..0x48b9 (70)
constexpr int kMaxSkillByte = 30;
constexpr int kMaxRefund = 200;
// Balanceamento inicial (ajustavel): deslocamento sobre nivel+10.
// Soma zero de proposito. INT alto = PM/dano magico; FOR/VIT
// baixos = fragil no corpo a corpo, como mago classico.
constexpr std::array<int, 4> kAttrOffset{{-4, 0, -3, 7}};  // F D V I
static_assert(kAttrOffset[0] + kAttrOffset[1] + kAttrOffset[2] +
                      kAttrOffset[3] ==
                  0,
              "perfil do Mago tem que somar zero");

inline std::array<int, 4> mageAttrs(int level) {
    std::array<int, 4> out{};
    for (int i = 0; i < 4; ++i) {
        out[i] = level + 10 + kAttrOffset[i];
        if (out[i] < 1) out[i] = 1;
    }
    return out;
}
inline std::array<int, 4> baseAttrs(int level) {
    return {{level + 10, level + 10, level + 10, level + 10}};
}

// Identidade persistida por slot (sidecar mage-v1.txt).
struct Mark {
    bool present = false;
    int baseClass = -1;  // Game+0x4888 bruto na consagracao
    int level = 0;       // nivel na consagracao
    int dateKey = 0;     // AAAAMMDD
};
struct Book {
    std::array<Mark, kSlots> marks{};
};

struct State {
    bool available = false;
    std::string reason;  // motivo quando indisponivel
    int slot = -1;
    int level = 0;
    int baseClass = -1;  // valor bruto de Game+0x4888
    bool isMage = false;
    int mageSinceLevel = 0;
    int mageSinceDate = 0;
    // FOR/DES/VIT/INT atuais (com bonus), como a tela STATUS.
    std::array<int, 4> attrs{{0, 0, 0, 0}};
    std::array<int, 4> target{{0, 0, 0, 0}};  // perfil Mago no NV
    int skillPoints = 0;  // livres (Game+0x48ee)
    int skillSpent = 0;   // soma dos 28 bytes (volta na consagr.)
    bool skillsSane = false;
};

inline const char *canConsecrate(const State &state) {
    if (!state.available)
        return state.reason.empty() ? "MAGO INDISPONIVEL"
                                    : state.reason.c_str();
    if (state.level < 1) return "PERSONAGEM NAO CARREGADO";
    if (state.isMage) return "ESTE PERSONAGEM JA E MAGO";
    if (!state.skillsSane) return "HABILIDADES ILEGIVEIS";
    return nullptr;
}
inline const char *canRevert(const State &state) {
    if (!state.available)
        return state.reason.empty() ? "MAGO INDISPONIVEL"
                                    : state.reason.c_str();
    if (state.level < 1) return "PERSONAGEM NAO CARREGADO";
    if (!state.isMage) return "ESTE PERSONAGEM NAO E MAGO";
    return nullptr;
}

// Soma devolvida e sanidade dos 28 bytes (igual a build 70).
inline bool skillRefund(const std::array<uint8_t, kSkillCount> &levels,
                        int &refund) {
    refund = 0;
    for (uint8_t v : levels) {
        if (v > kMaxSkillByte) return false;
        refund += v;
    }
    return refund <= kMaxRefund;
}

inline std::string attrLine(const std::array<int, 4> &a) {
    return "FOR " + std::to_string(a[0]) + "  DES " +
           std::to_string(a[1]) + "  VIT " + std::to_string(a[2]) +
           "  INT " + std::to_string(a[3]);
}

// Habilidades de mago recomendadas (arvore do Guerreiro, textos
// originais skill0_desc_en.tdt traduzidos no PC): nome + efeito.
struct SkillTip {
    const char *nome;
    const char *efeito;
};
inline constexpr SkillTip kSkillTips[] = {
    {"ESPADA DE FOGO", "200% DANO - LAMINA EM CHAMAS"},
    {"ATAQUE METEORO", "CHUVA DE METEOROS EM AREA"},
    {"REDEMOINHO", "100% DANO POR 10 SEG EM VOLTA"},
    {"AURA COMBATIVA", "+ATAQUE POR 60 SEG"},
    {"AURA REGENERATIVA", "+100% RECUP. PV POR 60 SEG"},
    {"AURA DE IMUNIDADE", "-30% DANO RECEBIDO (10 SEG)"},
};

// ---- Sidecar mage-v1.txt (igual ao bau/bounties) ----
// DESTINIA_MAGE_1
// mage <slot> <classeBaseBruta> <nivel> <AAAAMMDD>
// checksum <fnv1a64 hex 16>   (do conteudo anterior)
inline uint64_t fnv1a64(const std::string &text) {
    uint64_t hash = 1469598103934665603ull;
    for (unsigned char ch : text) {
        hash ^= ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

inline std::string serialize(const Book &book) {
    std::string out = "DESTINIA_MAGE_1\n";
    char line[128];
    for (int slot = 0; slot < kSlots; ++slot) {
        const Mark &m = book.marks[slot];
        if (!m.present) continue;
        std::snprintf(line, sizeof(line), "mage %d %d %d %d\n", slot,
                      m.baseClass, m.level, m.dateKey);
        out += line;
    }
    std::snprintf(line, sizeof(line), "checksum %016llx\n",
                  static_cast<unsigned long long>(fnv1a64(out)));
    out += line;
    return out;
}

inline std::vector<std::string> splitWords(const std::string &line) {
    std::vector<std::string> words;
    std::string word;
    for (char ch : line) {
        if (ch == ' ' || ch == '\t' || ch == '\r') {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word.push_back(ch);
        }
    }
    if (!word.empty()) words.push_back(word);
    return words;
}

inline bool parseInt(const std::string &text, int &value) {
    if (text.empty() || text.size() > 10) return false;
    long long v = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') return false;
        v = v * 10 + (ch - '0');
        if (v > 2000000000ll) return false;
    }
    value = static_cast<int>(v);
    return true;
}

inline bool validDateKey(int key) {
    const int year = key / 10000, month = (key / 100) % 100,
              day = key % 100;
    return year >= 2020 && year <= 2100 && month >= 1 && month <= 12 &&
           day >= 1 && day <= 31;
}

// Parse estrito tudo-ou-nada, igual as bounties: arquivo invalido
// e preservado pelo runtime e desliga so o Mago, nunca apagado.
inline bool parse(const std::string &text, Book &out,
                  std::string &error) {
    auto fail = [&error](const char *why) {
        error = why;
        return false;
    };
    std::vector<std::string> lines;
    std::string current;
    for (char ch : text) {
        if (ch == '\n') {
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) lines.push_back(current);
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.size() < 2) return fail("arquivo curto");
    const std::vector<std::string> tail = splitWords(lines.back());
    if (tail.size() != 2 || tail[0] != "checksum" ||
        tail[1].size() != 16)
        return fail("checksum ausente");
    uint64_t expected = 0;
    for (char ch : tail[1]) {
        expected <<= 4;
        if (ch >= '0' && ch <= '9')
            expected |= uint64_t(ch - '0');
        else if (ch >= 'a' && ch <= 'f')
            expected |= uint64_t(ch - 'a' + 10);
        else
            return fail("checksum invalido");
    }
    size_t bodyBytes = 0;
    for (size_t i = 0; i + 1 < lines.size(); ++i)
        bodyBytes += lines[i].size() + 1;
    if (bodyBytes > text.size() ||
        fnv1a64(text.substr(0, bodyBytes)) != expected)
        return fail("checksum nao confere");
    if (lines[0] != "DESTINIA_MAGE_1")
        return fail("cabecalho invalido");

    Book book;
    for (size_t i = 1; i + 1 < lines.size(); ++i) {
        const std::vector<std::string> w = splitWords(lines[i]);
        if (w.empty()) return fail("linha vazia");
        if (w[0] != "mage") return fail("linha desconhecida");
        int slot = -1, baseClass = -1, level = 0, date = 0;
        if (w.size() != 5 || !parseInt(w[1], slot) ||
            !parseInt(w[2], baseClass) || !parseInt(w[3], level) ||
            !parseInt(w[4], date) || slot < 0 || slot >= kSlots ||
            baseClass < 0 || baseClass > 9 || level < 1 ||
            level > 999 || !validDateKey(date) ||
            book.marks[slot].present)
            return fail("marca invalida");
        book.marks[slot] = Mark{true, baseClass, level, date};
    }
    out = book;
    return true;
}

}  // namespace destinia_mage

#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "destinia_pixel_font.h"

// Build 69: bau compartilhado entre personagens, igual ao PC
// (common/shared_stash*.h da 0.17.4): 48 slots em 2 paginas de 24,
// acessivel a qualquer momento, equipamentos e consumiveis entre
// todos os personagens, sidecar shared-stash-v1.txt atomico sem
// tocar a estrutura binaria dos save*.dat, destaque por cor de
// raridade. Aqui fica o nucleo puro e testavel: formato do sidecar
// (texto com checksum, parse estrito tudo-ou-nada), regras de
// deposito/retirada e o aviso pixelado. Quem le/escreve a memoria
// do jogo, grava o arquivo e chama o SaveGame original e o runtime
// (arm_import_runtime.cpp); a tela (DestiniaStashScreen) so mostra
// o estado e pede a transferencia com confirmacao.
//
// Diferenca p/ o formato do PC: o item guardado e SEM PERDA.
// Equipamento (kind 0) guarda os 20 bytes crus do pool original
// (header/atributos/durabilidade/refino embutidos), nao so
// pool/count como o host do PC — retirar devolve o item identico,
// em qualquer personagem. Consumivel (kind 1) guarda id + pilha.
// O nome nao vai no arquivo: e derivado na leitura (tabela
// item_en.gdt p/ consumivel, tipo/raridade/nivel do header p/
// equipamento), entao nunca fica velho.
namespace destinia_stash {

inline constexpr int kCapacity = 48;   // 2 paginas de 24, igual ao PC
inline constexpr int kPageSize = 24;
inline constexpr int kBags = 4;        // bolsas do inventario original
inline constexpr int kBagSlots = 24;   // registros por bolsa
inline constexpr int kPoolSize = 200;  // pool de equipamentos
inline constexpr int kItemTable = 158; // item_en.gdt: 158 registros

struct Item {
    int kind = -1;  // 0 = equipamento, 1 = item/consumivel
    int id = -1;    // kind 0: pool 0..199; kind 1: item 0..157
    int qty = 0;    // kind 0: 1; kind 1: tamanho da pilha
    int bag = -1;   // bolsa de origem (0..3), p/ devolver no lugar
    int rank = -1;  // equipamento: raridade 0..4 do header
    int type = -1;  // equipamento: tipo 0..7 do header
    int level = 0;  // equipamento: nivel minimo (header & 0x1f)
    bool equipped = false;
    // Preenchidos pelo runtime quando ESTE item nao pode transferir
    // agora (bolsa cheia, pool ambiguo...); a tela mostra o motivo.
    bool blocked = false;
    std::string blockedReason;
    std::string name;                    // derivado, nao persistido
    std::array<uint8_t, 20> equip{};     // kind 0: bytes crus do pool
};

struct State {
    bool available = false;
    std::string reason;  // por que indisponivel (tela mostra)
    std::vector<Item> bagItems;    // mochila do personagem atual
    std::vector<Item> stashItems;  // bau (0..48)
};

inline bool validItem(const Item &item) {
    if (item.bag < 0 || item.bag >= kBags) return false;
    if (item.kind == 0)
        return item.id >= 0 && item.id < kPoolSize && item.qty == 1;
    if (item.kind == 1)
        return item.id >= 0 && item.id < kItemTable && item.qty >= 1 &&
               item.qty <= 0xffff;
    return false;
}

// Cores/nomes de raridade originais (os mesmos do catalogo da 68).
inline const char *rarityName(int rank) {
    static const char *names[] = {"COMUM", "MAGICO", "RARO", "EPICO",
                                  "LENDARIO"};
    return rank >= 0 && rank <= 4 ? names[rank] : "";
}
inline uint16_t rarityColor(int rank) {
    static const uint16_t colors[] = {0xffff, 0x07e0, 0x041f, 0xbb9f,
                                      0xfc08};
    return rank >= 0 && rank <= 4 ? colors[rank] : 0xffff;
}
inline const char *typeName(int type) {
    static const char *names[] = {"ARMA",   "ARMADURA", "ELMO",
                                  "LUVA",   "BOTA",     "ANEL",
                                  "AMULETO", "EQUIPAMENTO"};
    return type >= 0 && type <= 7 ? names[type] : "EQUIPAMENTO";
}

// Linha curta do slot/detalhe. Nome derivado quando o runtime nao
// resolveu (equipamento sem nome da tabela): TIPO + raridade + NV.
inline std::string displayName(const Item &item) {
    if (!item.name.empty()) return item.name;
    if (item.kind == 0) {
        std::string out = typeName(item.type);
        if (item.rank >= 0) {
            out += " ";
            out += rarityName(item.rank);
        }
        if (item.level > 0) out += " NV" + std::to_string(item.level);
        return out;
    }
    return "ITEM " + std::to_string(item.id);
}
inline std::string displayLine(const Item &item) {
    std::string out = displayName(item);
    if (item.kind == 1 && item.qty > 1)
        out += " x" + std::to_string(item.qty);
    if (item.equipped) out += " [EQUIPADO]";
    return out;
}

// Regras de transferencia. Devolve nullptr se pode, ou o motivo
// curto (ASCII, p/ fonte pixelada) se nao pode. O runtime confere
// de novo na hora de executar, com o estado relido.
inline const char *canDeposit(const State &state, int bagIndex) {
    if (!state.available) return "BAU INDISPONIVEL";
    if (bagIndex < 0 ||
        bagIndex >= static_cast<int>(state.bagItems.size()))
        return "ITEM INVALIDO";
    const Item &item = state.bagItems[static_cast<size_t>(bagIndex)];
    if (!validItem(item)) return "ITEM INVALIDO";
    if (item.equipped) return "DESEQUIPE ANTES DE GUARDAR";
    if (item.blocked)
        return item.blockedReason.empty() ? "ITEM BLOQUEADO"
                                          : item.blockedReason.c_str();
    if (static_cast<int>(state.stashItems.size()) >= kCapacity)
        return "BAU CHEIO (48/48)";
    return nullptr;
}
inline const char *canWithdraw(const State &state, int stashIndex) {
    if (!state.available) return "BAU INDISPONIVEL";
    if (stashIndex < 0 ||
        stashIndex >= static_cast<int>(state.stashItems.size()))
        return "ITEM INVALIDO";
    const Item &item = state.stashItems[static_cast<size_t>(stashIndex)];
    if (!validItem(item)) return "ITEM INVALIDO";
    if (item.blocked)
        return item.blockedReason.empty() ? "ITEM BLOQUEADO"
                                          : item.blockedReason.c_str();
    return nullptr;
}

// ---- Sidecar shared-stash-v1.txt ---------------------------------
// shared_stash_version 1
// capacity 48
// count N
// item <kind> <id> <qty> <bag> <hex40|->   (N linhas)
// checksum <fnv1a64 hex 16>                (do conteudo anterior)
inline uint64_t fnv1a64(const std::string &text) {
    uint64_t hash = 1469598103934665603ull;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    return hash;
}

inline std::string serialize(const std::vector<Item> &items) {
    std::string out = "shared_stash_version 1\ncapacity " +
                      std::to_string(kCapacity) + "\ncount " +
                      std::to_string(items.size()) + "\n";
    for (const Item &item : items) {
        out += "item " + std::to_string(item.kind) + " " +
               std::to_string(item.id) + " " +
               std::to_string(item.qty) + " " +
               std::to_string(item.bag) + " ";
        if (item.kind == 0) {
            char hex[41];
            for (int i = 0; i < 20; ++i)
                std::snprintf(hex + 2 * i, 3, "%02x", item.equip[i]);
            out += hex;
        } else {
            out += "-";
        }
        out += "\n";
    }
    char tail[40];
    std::snprintf(tail, sizeof(tail), "checksum %016llx\n",
                  static_cast<unsigned long long>(fnv1a64(out)));
    out += tail;
    return out;
}

namespace detail {
inline bool parseInt(const std::string &text, int &out) {
    if (text.empty() || text.size() > 6) return false;
    long value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
    }
    out = static_cast<int>(value);
    return true;
}
inline std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> parts;
    size_t at = 0;
    while (at < line.size()) {
        const size_t space = line.find(' ', at);
        parts.push_back(line.substr(
            at, space == std::string::npos ? std::string::npos
                                           : space - at));
        if (space == std::string::npos) break;
        at = space + 1;
    }
    return parts;
}
} // namespace detail

// Parse estrito, tudo ou nada: qualquer desvio = erro e `out` fica
// intocado. Arquivo ausente nao passa por aqui (quem chama trata
// como bau vazio); arquivo presente e invalido NUNCA vira bau
// parcial nem e apagado — o recurso fica indisponivel.
inline bool parse(const std::string &text, std::vector<Item> &out,
                  std::string &error) {
    auto fail = [&error](const char *message) {
        error = message;
        return false;
    };
    if (text.empty() || text.size() > 64 * 1024)
        return fail("arquivo do bau invalido");
    // Linhas exatas, sem CR, terminando em \n.
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < text.size()) {
        const size_t nl = text.find('\n', at);
        if (nl == std::string::npos) return fail("linha truncada");
        std::string line = text.substr(at, nl - at);
        if (line.empty() || line.back() == '\r')
            return fail("linha invalida");
        lines.push_back(line);
        at = nl + 1;
    }
    if (lines.size() < 4) return fail("arquivo curto demais");
    if (lines[0] != "shared_stash_version 1")
        return fail("versao do bau desconhecida");
    if (lines[1] != "capacity " + std::to_string(kCapacity))
        return fail("capacidade do bau invalida");
    int count = -1;
    {
        const auto parts = detail::split(lines[2]);
        if (parts.size() != 2 || parts[0] != "count" ||
            !detail::parseInt(parts[1], count) || count < 0 ||
            count > kCapacity)
            return fail("contagem do bau invalida");
    }
    if (lines.size() != static_cast<size_t>(4 + count))
        return fail("quantidade de itens nao confere");
    // Checksum sobre tudo antes da linha checksum.
    {
        const auto parts = detail::split(lines.back());
        if (parts.size() != 2 || parts[0] != "checksum" ||
            parts[1].size() != 16)
            return fail("checksum ausente");
        uint64_t expected = 0;
        for (char c : parts[1]) {
            expected <<= 4;
            if (c >= '0' && c <= '9') expected |= uint64_t(c - '0');
            else if (c >= 'a' && c <= 'f')
                expected |= uint64_t(c - 'a' + 10);
            else return fail("checksum invalido");
        }
        const size_t bodyBytes = text.size() - lines.back().size() - 1;
        if (fnv1a64(text.substr(0, bodyBytes)) != expected)
            return fail("checksum nao confere");
    }
    std::vector<Item> items;
    for (int i = 0; i < count; ++i) {
        const auto parts = detail::split(lines[3 + i]);
        if (parts.size() != 6 || parts[0] != "item")
            return fail("linha de item invalida");
        Item item;
        if (!detail::parseInt(parts[1], item.kind) ||
            !detail::parseInt(parts[2], item.id) ||
            !detail::parseInt(parts[3], item.qty) ||
            !detail::parseInt(parts[4], item.bag) ||
            !validItem(item))
            return fail("item fora do intervalo");
        if (item.kind == 0) {
            if (parts[5].size() != 40) return fail("equipamento truncado");
            for (int b = 0; b < 20; ++b) {
                int value = 0;
                for (int d = 0; d < 2; ++d) {
                    const char c = parts[5][2 * b + d];
                    value <<= 4;
                    if (c >= '0' && c <= '9') value |= c - '0';
                    else if (c >= 'a' && c <= 'f') value |= c - 'a' + 10;
                    else return fail("equipamento invalido");
                }
                item.equip[static_cast<size_t>(b)] =
                    static_cast<uint8_t>(value);
            }
            const int header = item.equip[0] | (item.equip[1] << 8);
            item.level = header & 0x1f;
            item.type = (header >> 5) & 7;
            item.rank = (header >> 8) & 7;
            if (item.rank > 4) return fail("raridade invalida");
        } else if (parts[5] != "-") {
            return fail("item com dados de equipamento");
        }
        items.push_back(item);
    }
    out = std::move(items);
    error.clear();
    return true;
}

// Aviso pixelado no rodape do framebuffer (mesmo estilo do
// teleporte/auto-pocao). A transferencia acontece com a tela aberta,
// entao o aviso principal e na tela; este fica p/ o runtime usar se
// precisar avisar ja de volta ao gameplay.
inline void paintNotice565(uint8_t *pixels, int width, int height,
                           const char *text, bool ok) {
    if (!pixels || !text || width <= 0 || height <= 0) return;
    const int textW = destinia_pixel::textWidth(text);
    const int boxW = textW + 12;
    const int boxH = 15;
    if (boxW > width) return;
    const int x = (width - boxW) / 2;
    const int y = height - 30;
    destinia_pixel::paintBox565(pixels, width, height, x, y, boxW,
                                boxH, ok ? 0xdd06 : 0xfc64);
    destinia_pixel::paintText565(pixels, width, height, x + 6, y + 4,
                                 text, ok ? 0xf79c : 0xfc64);
}

} // namespace destinia_stash

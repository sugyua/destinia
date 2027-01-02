#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// Build 71: bounties diarias (MURAL DE CONTRATOS), visual de
// atualizacao oficial da Gamevil igual as telas 64-70. Regra do PC
// (common/bounties*.h da 0.17.4, F8/C): 3 contratos por personagem
// — caca comum (15 Soldados Imperiais, especies 61-63), caca a
// chefe (Diablo, especie 108) e caca epica (Guardiao Ancestral,
// especie 105) — abates contados no hook ARM de derrota
// (checkQuestMonster, HP<=0, dedup de cadaver igual ao codex do
// PC), resgate com o estado gravado ANTES de creditar (sem resgate
// duplo) e persistencia em sidecar bounties-v1.txt sem tocar os
// save*.dat.
//
// Diferencas p/ o PC (que gerava os 3 fixos uma vez, sem rotacao
// real): aqui os contratos giram pela data LOCAL — o chefe do dia
// anda pela tabela de chefes do PC (100-109, boss_rush_ui.h), a
// caca epica e o chefe de 5 posicoes adiante e a quantidade da
// caca comum alterna 10/15/20 — e a recompensa em ouro e
// proporcional ao nivel, ancorada nos valores do PC no nivel 50
// (15.000 / 35.000 / 25.000 G). Cash do PC (200/500/350) nao
// entra: no iOS nao ha caminho provado de creditar cash, entao a
// recompensa e so ouro (nada prometido sem credito real).
//
// Aqui fica o nucleo puro e testavel: geracao do dia, regras de
// contagem/resgate e formato do sidecar (texto com checksum
// FNV-1a64, parse estrito tudo-ou-nada, igual ao bau da 69). Quem
// instala o hook, le nivel/ouro, grava o arquivo, credita via
// setMyGold conferido e chama o SaveGame original e o runtime
// (arm_import_runtime.cpp); a tela (DestiniaBountyScreen) so
// mostra o estado e pede o resgate com confirmacao em 2 toques.
namespace destinia_bounty {

inline constexpr int kContracts = 3;
inline constexpr int kSlots = 10;

// Chefes 100-109 (nomes da tabela do PC, common/boss_rush_ui.h).
inline const char *bossName(int species) {
    switch (species) {
        case 100: return "GUARDIAO DA MASMORRA";
        case 101: return "DEFCAN";
        case 102: return "SALAS";
        case 103: return "DEFCAN DESPERTO";
        case 104: return "SILETH";
        case 105: return "BERSERK TAMUR";
        case 106: return "IMPERADOR KAISER";
        case 107: return "BARAMOS";
        case 108: return "DIABLO";
        case 109: return "GUARDIAO DE LAVA";
        default: return "CHEFE";
    }
}

struct Contract {
    int id = 0;          // 1 comum, 2 chefe do dia, 3 epica
    int species = 0;     // especie alvo (61 = 61-63 na caca comum)
    int target = 1;      // abates exigidos
    int progress = 0;    // abates contados hoje
    int rewardGold = 0;  // fixado na geracao (nivel do dia)
    bool claimed = false;
    bool complete() const { return progress >= target; }
};

struct DayState {
    int dateKey = 0;  // AAAAMMDD local
    std::array<Contract, kContracts> contracts{};
};

// Estado completo persistido: um dia por personagem (slot 0-9).
struct Book {
    std::array<DayState, kSlots> days{};
    std::array<bool, kSlots> present{};
};

struct State {
    bool available = false;
    std::string reason;  // por que indisponivel (tela mostra)
    int level = 0;
    int gold = 0;
    int dateKey = 0;
    std::array<Contract, kContracts> contracts{};
};

// Dias desde a epoch civil (algoritmo de Hinnant), p/ rotacao
// estavel sem depender de fuso: a data ja vem local do runtime.
inline int daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy =
        (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u +
        static_cast<unsigned>(d - 1);
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + static_cast<int>(doe) - 719468;
}

inline int dateKeyOf(int y, int m, int d) {
    return y * 10000 + m * 100 + d;
}
inline bool validDateKey(int key) {
    const int y = key / 10000, m = (key / 100) % 100, d = key % 100;
    return y >= 2020 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 &&
           d <= 31;
}

// Recompensas proporcionais ao nivel, ancoradas no PC no nivel 50
// (15.000 comum c/ 15 abates, 35.000 chefe, 25.000 epica),
// arredondadas p/ centena. Nivel fora de 1..999 e limitado.
inline int clampLevel(int level) {
    return level < 1 ? 1 : (level > 999 ? 999 : level);
}
inline int round100(int value) { return (value + 50) / 100 * 100; }
inline int rewardCommon(int level, int target) {
    return round100((750 + 285 * clampLevel(level)) * target / 15);
}
inline int rewardBoss(int level) {
    return round100(1500 + 670 * clampLevel(level));
}
inline int rewardEpic(int level) {
    return round100(1000 + 480 * clampLevel(level));
}

// Gera os 3 contratos do dia (deterministico pela data local).
// O nivel entra so na recompensa: se o personagem subir de nivel
// no mesmo dia, a recompensa do dia nao muda (fixada na geracao).
inline DayState generateDay(int y, int m, int d, int level) {
    DayState day;
    day.dateKey = dateKeyOf(y, m, d);
    const int days = daysFromCivil(y, m, d);
    const int bossOfDay = 100 + ((days % 10) + 10) % 10;
    const int epicBoss = 100 + (bossOfDay - 100 + 5) % 10;
    const int commonTarget = 10 + 5 * (((days % 3) + 3) % 3);
    Contract &common = day.contracts[0];
    common.id = 1;
    common.species = 61;
    common.target = commonTarget;
    common.rewardGold = rewardCommon(level, commonTarget);
    Contract &boss = day.contracts[1];
    boss.id = 2;
    boss.species = bossOfDay;
    boss.target = 1;
    boss.rewardGold = rewardBoss(level);
    Contract &epic = day.contracts[2];
    epic.id = 3;
    epic.species = epicBoss;
    epic.target = 1;
    epic.rewardGold = rewardEpic(level);
    return day;
}

// Titulos/objetivos curtos p/ fonte pixelada (ASCII maiusculo).
inline std::string titleOf(const Contract &c) {
    if (c.id == 1) return "CACA: SOLDADOS IMPERIAIS";
    if (c.id == 2) return std::string("CHEFE DO DIA: ") + bossName(c.species);
    return std::string("CACA EPICA: ") + bossName(c.species);
}
inline std::string objectiveOf(const Contract &c) {
    if (c.id == 1)
        return "ELIMINE " + std::to_string(c.target) +
               " SOLDADOS IMPERIAIS";
    return std::string("DERROTE ") + bossName(c.species);
}

// Conta um abate nos contratos do dia. Devolve true se algum
// progresso mudou (p/ o runtime marcar o sidecar p/ gravar).
// Contrato resgatado ou completo nao conta mais; especie fora dos
// alvos nao conta. Caca comum aceita 61/62/63 (igual ao PC).
inline bool onKill(DayState &day, int species) {
    bool changed = false;
    for (Contract &c : day.contracts) {
        if (c.claimed || c.complete()) continue;
        const bool matches =
            c.id == 1
                ? (species == 61 || species == 62 || species == 63)
                : species == c.species;
        if (!matches) continue;
        ++c.progress;
        if (c.progress > c.target) c.progress = c.target;
        changed = true;
    }
    return changed;
}

// Regra de resgate. Devolve nullptr se pode, ou o motivo curto.
inline const char *canClaim(const State &state, int index) {
    if (!state.available) return "CONTRATOS INDISPONIVEIS";
    if (index < 0 || index >= kContracts) return "CONTRATO INVALIDO";
    const Contract &c = state.contracts[index];
    if (c.claimed) return "JA RESGATADO HOJE";
    if (!c.complete()) return "CONTRATO INCOMPLETO";
    return nullptr;
}

// Linha do rastreador (build 66): contrato prioritario = primeiro
// incompleto nao resgatado; se todos completos e ha resgate
// pendente, avisa p/ resgatar. Vazio = nada a mostrar.
inline bool trackerLines(const DayState &day, std::string &title,
                         std::string &objective) {
    for (const Contract &c : day.contracts) {
        if (c.claimed || c.complete()) continue;
        title = "CONTRATO DIARIO";
        objective = objectiveOf(c) + " " +
                    std::to_string(c.progress) + "/" +
                    std::to_string(c.target);
        return true;
    }
    for (const Contract &c : day.contracts) {
        if (c.complete() && !c.claimed) {
            title = "CONTRATO DIARIO";
            objective = "RESGATE NO MURAL DE CONTRATOS";
            return true;
        }
    }
    return false;
}

// ---- Sidecar bounties-v1.txt (igual ao bau da 69) ----
// DESTINIA_BOUNTIES_1
// slot <0-9> date <AAAAMMDD>
// bounty <slot> <id> <species> <target> <progress> <reward> <claimed>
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
    std::string out = "DESTINIA_BOUNTIES_1\n";
    char line[128];
    for (int slot = 0; slot < kSlots; ++slot) {
        if (!book.present[slot]) continue;
        const DayState &day = book.days[slot];
        std::snprintf(line, sizeof(line), "slot %d date %d\n", slot,
                      day.dateKey);
        out += line;
        for (const Contract &c : day.contracts) {
            std::snprintf(line, sizeof(line),
                          "bounty %d %d %d %d %d %d %d\n", slot, c.id,
                          c.species, c.target, c.progress,
                          c.rewardGold, c.claimed ? 1 : 0);
            out += line;
        }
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

// Parse estrito tudo-ou-nada: qualquer linha invalida, checksum
// errado ou contrato fora do esperado recusa o arquivo inteiro
// sem tocar a saida (o runtime preserva o arquivo e avisa; nada e
// apagado nem regenerado por cima).
inline bool parse(const std::string &text, Book &out,
                  std::string &error) {
    auto fail = [&error](const char *why) {
        error = why;
        return false;
    };
    // Separa corpo e linha de checksum (ultima linha nao vazia).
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
        if (ch >= '0' && ch <= '9') expected |= uint64_t(ch - '0');
        else if (ch >= 'a' && ch <= 'f') expected |= uint64_t(ch - 'a' + 10);
        else return fail("checksum invalido");
    }
    size_t bodyBytes = 0;
    for (size_t i = 0; i + 1 < lines.size(); ++i)
        bodyBytes += lines[i].size() + 1;
    if (bodyBytes > text.size() ||
        fnv1a64(text.substr(0, bodyBytes)) != expected)
        return fail("checksum nao confere");
    if (lines[0] != "DESTINIA_BOUNTIES_1")
        return fail("cabecalho invalido");

    Book book;
    int currentSlot = -1;
    std::array<int, kSlots> seen{};
    for (size_t i = 1; i + 1 < lines.size(); ++i) {
        const std::vector<std::string> w = splitWords(lines[i]);
        if (w.empty()) return fail("linha vazia");
        if (w[0] == "slot") {
            int slot = -1, date = 0;
            if (w.size() != 4 || w[2] != "date" ||
                !parseInt(w[1], slot) || !parseInt(w[3], date) ||
                slot < 0 || slot >= kSlots || book.present[slot] ||
                !validDateKey(date))
                return fail("slot invalido");
            book.present[slot] = true;
            book.days[slot].dateKey = date;
            currentSlot = slot;
        } else if (w[0] == "bounty") {
            int slot = -1, id = 0, species = 0, target = 0,
                progress = 0, reward = 0, claimed = 0;
            if (w.size() != 8 || !parseInt(w[1], slot) ||
                !parseInt(w[2], id) || !parseInt(w[3], species) ||
                !parseInt(w[4], target) || !parseInt(w[5], progress) ||
                !parseInt(w[6], reward) || !parseInt(w[7], claimed) ||
                slot != currentSlot || id < 1 || id > kContracts ||
                target < 1 || target > 99 || progress < 0 ||
                progress > target || reward < 0 ||
                reward > 10000000 || (claimed != 0 && claimed != 1))
                return fail("contrato invalido");
            // Especie coerente com o tipo do contrato.
            if (id == 1 && species != 61) return fail("especie invalida");
            if (id > 1 && (species < 100 || species > 109))
                return fail("especie invalida");
            Contract &c = book.days[slot].contracts[id - 1];
            if (c.id != 0) return fail("contrato duplicado");
            c.id = id;
            c.species = species;
            c.target = target;
            c.progress = progress;
            c.rewardGold = reward;
            c.claimed = claimed != 0;
            ++seen[slot];
        } else {
            return fail("linha desconhecida");
        }
    }
    for (int slot = 0; slot < kSlots; ++slot)
        if (book.present[slot] && seen[slot] != kContracts)
            return fail("slot incompleto");
    out = book;
    return true;
}

}  // namespace destinia_bounty

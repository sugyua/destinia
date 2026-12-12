// Update 5 — mapa, NPCs e missoes nativos. Ver destinia_map.h.
// Cada funcao foi transcrita da desmontagem Thumb de libdestinia_jni.so
// e conferida contra um modelo Python independente (ref_model_map.py).
#include "destinia_map.h"

#include <cstring>

namespace destinia {

namespace {

// Leitor sequencial do .mpd: o original le byte a byte com um cursor
// em +0xc da struct leitora; aqui o cursor e um indice, com checagem
// de tamanho (o original nao confere e leria alem do buffer).
struct Reader {
    const uint8_t *data = nullptr;
    size_t size = 0;
    size_t cursor = 0;
    bool need(size_t n) const { return cursor + n <= size; }
    uint8_t u8() { return data[cursor++]; }
};

uint16_t readU16LE(const uint8_t *p) {
    return static_cast<uint16_t>(p[0] |
                                 (static_cast<uint16_t>(p[1]) << 8));
}
uint32_t readU32LE(const uint8_t *p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

}  // namespace

// ------------------------------------------------------------- .mpd
bool parseMpd(const uint8_t *data, size_t size, bool fullLoad,
              uint16_t game145eLimit, uint16_t game4884,
              const uint16_t *rand100Values, size_t rand100Count,
              const uint8_t *priorMapBytes, MapData &out) {
    if (data == nullptr) return false;
    Reader r{data, size, 0};
    MapData m;

    // Cabecalho (0x1d3fc-0x1d42c): 4 bytes, 1 por campo.
    if (!r.need(4)) return false;
    const uint8_t w = r.u8();
    const uint8_t h = r.u8();
    const uint8_t countA = r.u8();
    const uint8_t countB = r.u8();
    m.width = toI16(w);
    m.height = toI16(h);
    m.countA = toI16(countA);
    m.countB = toI16(countB);
    // total = largura*altura, guardado como i16 (muls + strh).
    m.total = toI16(static_cast<int32_t>(w) * static_cast<int32_t>(h));
    const uint32_t totalU = static_cast<uint32_t>(w) * h;

    // Listas de tilesets (0x1d42e-0x1d47e): countA + countB bytes.
    if (!r.need(countA + countB)) return false;
    m.listA.assign(data + r.cursor, data + r.cursor + countA);
    r.cursor += countA;
    m.listB.assign(data + r.cursor, data + r.cursor + countB);
    r.cursor += countB;

    // Camadas 0..3 (0x1d480-0x1d522): w*h bytes cada.
    for (int layer = 0; layer < 4; ++layer) {
        if (!r.need(totalU)) return false;
        m.layers[layer].assign(data + r.cursor,
                               data + r.cursor + totalU);
        r.cursor += totalU;
    }

    // Bloco 11 (0x1d524-0x1d536): N + N*3 bytes para Map+0x70.
    if (!r.need(1)) return false;
    m.warpCount = r.u8();
    const size_t warpBytes = static_cast<size_t>(m.warpCount) * 3;
    if (!r.need(warpBytes)) return false;
    m.warpBytes.assign(data + r.cursor, data + r.cursor + warpBytes);
    r.cursor += warpBytes;

    // Bytes soltos (0x1d53a-0x1d55c): Map+0x2ca e Map+0x2cb.
    if (!r.need(2)) return false;
    m.byte2ca = r.u8();
    m.byte2cb = r.u8();

    if (!fullLoad) {
        out = std::move(m);
        return true;
    }

    // Bloco 14 (0x1d5e0-0x1d688): countD + countD registros de 7 bytes
    // do arquivo para 8 bytes em memoria (o byte [3] nao e escrito).
    if (!r.need(1)) return false;
    m.countD = r.u8();
    if (!r.need(static_cast<size_t>(m.countD) * 7)) return false;
    m.entriesD.reserve(m.countD);
    for (uint16_t i = 0; i < m.countD; ++i) {
        MapEntryD e;
        e.b0 = r.u8();
        e.b1 = r.u8();
        e.b2 = r.u8();
        e.v45 = readU16LE(data + r.cursor);
        r.cursor += 2;
        e.b6 = r.u8();
        e.b7 = r.u8();
        // e.b3 fica 0 (o original nao escreve; ver destinia_map.h).
        m.entriesD.push_back(e);
    }

    // Bloco 16 (0x1d68a-0x1d778): countE + countE registros de 5 bytes.
    if (!r.need(1)) return false;
    m.countE = r.u8();
    if (!r.need(static_cast<size_t>(m.countE) * 5)) return false;
    m.entriesE.reserve(m.countE);
    for (uint16_t i = 0; i < m.countE; ++i) {
        std::array<uint8_t, 5> e{};
        for (int k = 0; k < 5; ++k) e[k] = r.u8();
        m.entriesE.push_back(e);
    }

    // Bloco 19 (0x1d77a-0x1d886): countF (Game+0x29f0) + registros de
    // 6 bytes; entrada invalida nao ocupa slot (countF--, indice parado).
    if (!r.need(1)) return false;
    uint32_t countF = r.u8();
    // O loop le 7 bytes por registro (6 do registro + 1 de validacao,
    // o primeiro byte do registro seguinte / do bloco 20).
    uint32_t i = 0;
    while (i < countF) {
        if (!r.need(7)) return false;
        const size_t base = r.cursor;
        const uint8_t b0 = data[base + 0];
        const uint8_t b2 = data[base + 2];
        const uint8_t b3 = data[base + 3];
        const uint8_t b4 = data[base + 4];
        const uint8_t b5 = data[base + 5];
        const uint8_t b6 = data[base + 6];
        // Validacao (0x1d838-0x1d85a): (b4-10) u8 <= 9 E b5 < limite
        // E limite <= b6. O limite e o u16 de Game+0x145e.
        const bool valid =
            static_cast<uint8_t>(b4 - 10) <= 9 &&
            static_cast<uint32_t>(b5) < game145eLimit &&
            game145eLimit <= static_cast<uint32_t>(b6);
        r.cursor += 6;
        if (!valid) {
            --countF;  // Game+0x29f0--; o indice nao avanca
            continue;
        }
        NpcSpawn s;
        s.gdtIndex = b3;
        s.posX = toU16(static_cast<int32_t>(b0) * 16 + 8);
        s.posY = toU16(static_cast<int32_t>(b2) * 16 + 8);
        s.typeByte = b4;
        m.npcSpawns.push_back(s);
        ++i;
    }
    m.npcCount = countF;

    // Bloco 20 (0x1d88c-0x1d8c8): 4 entradas de 3 bytes em layout SoA.
    if (!r.need(12)) return false;
    for (int k = 0; k < 4; ++k) {
        m.soa[0][k] = r.u8();
        m.soa[1][k] = r.u8();
        m.soa[2][k] = r.u8();
    }

    // Bloco 21 (0x1d8ca-0x1d8e6): contador do bloco 22 (Game+0x1f9c).
    if (!r.need(1)) return false;
    m.monsterCount = r.u8();
    if (m.monsterCount == 0) {
        out = std::move(m);
        return true;
    }

    // Bloco 22 (0x1d8e8-0x1da14): monsterCount registros de 4 bytes
    // (3 usados + 1 ignorado). Os bytes Map[0x2d8+b2]/Map[0x2dc+b2]
    // sao lidos do struct Map: linhas SoA frescas para b2 < 12, e os
    // bytes anteriores (priorMapBytes) para b2 >= 12. A janela cobre
    // Map+0x2d8 .. Map+0x2dc+255 (indices 0..259).
    uint8_t mapWindow[260] = {};
    for (int k = 0; k < 4; ++k) {
        mapWindow[k] = m.soa[0][k];
        mapWindow[4 + k] = m.soa[1][k];
        mapWindow[8 + k] = m.soa[2][k];
    }
    if (priorMapBytes != nullptr) {
        for (int k = 12; k < 260; ++k) mapWindow[k] = priorMapBytes[k];
    }
    if (!r.need(static_cast<size_t>(m.monsterCount) * 4)) return false;
    m.monsterSpawns.reserve(m.monsterCount);
    for (uint32_t j = 0; j < m.monsterCount; ++j) {
        const uint8_t b0 = r.u8();
        const uint8_t b1 = r.u8();
        const uint8_t b2 = r.u8();
        r.u8();  // 4o byte ignorado
        MonsterSpawn s;
        s.posX = toU16(static_cast<int32_t>(b0) * 16 + 8);  // +0x16
        s.posY = toU16(static_cast<int32_t>(b1) * 16 + 8);  // +0x18
        const uint16_t vD8 = mapWindow[b2];                  // Map+0x2d8+b2
        s.field8 = vD8;                                      // +0x08
        // (vD8-1)/3 com divisao com sinal que trunca para zero.
        s.fieldA = toU16(armDiv(static_cast<int32_t>(vD8) - 1, 3));  // +0x0a
        // +0x10: Map[0x2dc+b2] + 49*Game4884 (u16, com wrap), ajuste
        // de getRandom(100) (<=19: +1; 20..80: fica; >80: -1) e clamp
        // final a [1,99] lido como i16.
        const uint16_t wDc = mapWindow[4 + b2];  // Map+0x2dc+b2
        uint16_t v10 = toU16(armMul(static_cast<int32_t>(game4884), 49) +
                             static_cast<int32_t>(wDc));
        const uint16_t rand100 =
            (rand100Values != nullptr && j < rand100Count)
                ? rand100Values[j]
                : 50;
        if (rand100 <= 19) {
            v10 = toU16(static_cast<int32_t>(v10) + 1);
        } else if (rand100 > 80) {
            v10 = toU16(static_cast<int32_t>(v10) - 1);
        }
        int32_t clamped = toI16(v10);
        if (clamped <= 0) clamped = 1;
        if (clamped > 99) clamped = 99;
        s.field10 = toU16(clamped);
        s.fieldE = 0;  // +0x0e
        m.monsterSpawns.push_back(s);
    }

    out = std::move(m);
    return true;
}

// ------------------------------------------------------- lookup de tile
int32_t mapTileAt(const MapData &m, int layer, int32_t tx, int32_t ty) {
    if (layer < 0 || layer > 3) return -1;
    if (tx < 0 || ty < 0 || tx >= m.width || ty >= m.height) return -1;
    const uint32_t idx = static_cast<uint32_t>(ty) *
                             static_cast<uint32_t>(m.width) +
                         static_cast<uint32_t>(tx);
    if (idx >= m.layers[layer].size()) return -1;
    return m.layers[layer][idx];
}

// ------------------------------------------------------------ mapCheck
int mapCheck(const MapData &m, int32_t x, int32_t y) {
    // 0x15012-0x15016: x < 0 ou y < 0 -> 0.
    if (y < 0 || x < 0) return 0;
    // 0x1501a-0x1501c / 0x15036-0x15038: tile = (coord<<12)>>16 logico.
    const int32_t tx =
        static_cast<int32_t>((static_cast<uint32_t>(x) << 12) >> 16);
    const int32_t ty =
        static_cast<int32_t>((static_cast<uint32_t>(y) << 12) >> 16);
    // 0x15028-0x15034: (tx+1) >= largura -> 0.
    if (tx + 1 >= m.width) return 0;
    // 0x1503a-0x15046: altura <= (ty+1) -> 0.
    if (m.height <= ty + 1) return 0;
    // 0x15048-0x1507a: os 4 bytes do bloco 2x2 tem que ser 0.
    const int32_t w = m.width;
    const uint32_t base = static_cast<uint32_t>(armMul(ty, w));
    const uint8_t *col = m.layers[3].data();
    const uint32_t n = static_cast<uint32_t>(m.layers[3].size());
    const uint32_t i00 = base + static_cast<uint32_t>(tx);
    const uint32_t i10 = base + static_cast<uint32_t>(tx) + 1;
    const uint32_t i01 = base + static_cast<uint32_t>(w) +
                         static_cast<uint32_t>(tx);
    const uint32_t i11 = i01 + 1;
    if (i00 >= n || i10 >= n || i01 >= n || i11 >= n) return 0;
    if (col[i00] != 0) return 0;
    if (col[i10] != 0) return 0;
    if (col[i01] != 0) return 0;
    if (col[i11] != 0) return 0;
    return 1;
}

// ----------------------------------------------------------- setMapView
void setMapView(int32_t x, int32_t y, int32_t screenW, int32_t screenH,
                int32_t mapW, int32_t mapH, int32_t &camX, int32_t &camY) {
    // 0x11b5a-0x11b6a: metade da tela com divisao que trunca para zero.
    // 0x11b6c-0x11b8e: clamp inferior (negativo vira 0) e superior
    // (maior que largMapa*16 - largTela vira o maximo).
    int32_t vx = x - screenW / 2;
    if (vx < 0) vx = 0;
    const int32_t mx = mapW * 16 - screenW;
    if (vx > mx) vx = mx;
    camX = vx;
    int32_t vy = y - screenH / 2;
    if (vy < 0) vy = 0;
    const int32_t my = mapH * 16 - screenH;
    if (vy > my) vy = my;
    camY = vy;
}

// -------------------------------------------------------- tabelas de tile
int32_t fillTileTables(const TileSetDim *dims, size_t count,
                       uint8_t chip[256], uint8_t srcY[256],
                       uint8_t srcX[256]) {
    int32_t total = 0;
    for (size_t j = 0; j < count; ++j) {
        // 0x1b2b2-0x1b2bc / 0x1b3e0-0x1b3ea: cols = larg>>4 (logico),
        // rows = alt>>4, n = cols*rows.
        const int32_t cols =
            static_cast<int32_t>(dims[j].widthPx >> 4);
        const int32_t rows =
            static_cast<int32_t>(dims[j].heightPx >> 4);
        const int32_t n = armMul(cols, rows);
        if (n <= 0) continue;
        for (int32_t k = 0; k < n; ++k) {
            const int32_t idx = total + k;
            if (idx < 0 || idx >= 256) continue;
            chip[idx] = static_cast<uint8_t>(j & 0xFF);
            // idiv/idivmod com truncamento para zero (k, cols >= 0).
            srcY[idx] = static_cast<uint8_t>(armDiv(k, cols));
            srcX[idx] = static_cast<uint8_t>(k % cols);
        }
        total += n;
    }
    return total;
}

// -------------------------------------------------------------- missoes
uint32_t QuestRecord::uid() const { return readU32LE(raw.data() + 0x00); }
uint16_t QuestRecord::kind() const { return readU16LE(raw.data() + 0x04); }
uint16_t QuestRecord::required() const {
    return readU16LE(raw.data() + 0x06);
}
uint16_t QuestRecord::targetId() const {
    return readU16LE(raw.data() + 0x08);
}
uint32_t QuestRecord::expReward() const {
    return readU32LE(raw.data() + 0x0c);
}
uint16_t QuestRecord::goldBonus() const {
    return readU16LE(raw.data() + 0x10);
}
uint16_t QuestRecord::rewardItemIdx() const {
    return readU16LE(raw.data() + 0x12);
}
const char *QuestRecord::name() const {
    return reinterpret_cast<const char *>(raw.data() + 0x14);
}

const char *questFileName(bool hardMode, bool korean) {
    if (hardMode) return korean ? "quest_hard.gdt" : "quest_hard_en.gdt";
    return korean ? "quest.gdt" : "quest_en.gdt";
}

bool parseQuestRecord(const uint8_t *fileBytes, size_t fileSize,
                      uint32_t headerOff, uint16_t questId,
                      QuestRecord &out) {
    if (fileBytes == nullptr) return false;
    // 0x1b98a-0x1b99e: destino = base + questId*172 + headerOff;
    // memcpy de 172 bytes; dest+172 (progresso) zerado.
    const uint64_t off =
        static_cast<uint64_t>(headerOff) +
        static_cast<uint64_t>(questId) * 172u;
    if (off + 172 > fileSize) return false;
    std::memcpy(out.raw.data(), fileBytes + off, 172);
    out.progress = 0;
    return true;
}

int checkQuestComplete(QuestRecord &q, int32_t petActive, int32_t petCount,
                       uint32_t bagCount) {
    // 0x1401e-0x14026: kind lido em +0x04; kind > 5 -> 1.
    const uint16_t kind = q.kind();
    if (kind > 5) return 1;
    switch (kind) {
        case 0:
            return 0;  // 0x14052
        case 1:
            return 1;  // 0x14026
        case 2:
        case 5: {
            // 0x14056-0x14072: progress >= required (sem sinal).
            return q.progress >= q.required() ? 1 : 0;
        }
        case 3: {
            // 0x14074-0x140b2: progress = min(searchBag, required).
            const uint16_t req = q.required();
            if (bagCount >= req) {
                q.progress = req;
                return 1;
            }
            q.progress = bagCount;
            return 0;
        }
        case 4: {
            // 0x1403a-0x14054: 0 <= petAtivo < nº de pets.
            return (petActive >= 0 && petActive < petCount) ? 1 : 0;
        }
    }
    return 1;  // inalcançavel (kind <= 5 acima)
}

QuestStepOutcome checkQuestMonsterStep(QuestRecord &q,
                                       int16_t monsterField8) {
    QuestStepOutcome o;
    // 0x178fa-0x1791e: tipo 2, targetId == campo +8 do monstro e
    // progress < required; senao nada muda.
    if (q.kind() != 2) return o;
    if (q.targetId() != static_cast<uint16_t>(monsterField8)) return o;
    if (q.progress >= q.required()) return o;
    ++q.progress;
    o.matched = true;
    o.showTaskMsg = true;
    o.showCompleteMsg = (q.progress == q.required());
    return o;
}

QuestStepOutcome checkQuestItemStep(QuestRecord &q, uint16_t itemId,
                                    uint32_t bagCount) {
    QuestStepOutcome o;
    // 0x179fc-0x17a1e: tipo 3, targetId == itemId; progress = bolsa.
    if (q.kind() != 3) return o;
    if (q.targetId() != itemId) return o;
    q.progress = bagCount;
    o.matched = true;
    // 0x17a1a-0x17a40: se progress > required, sem mensagem; senao a
    // mensagem da tarefa; se == required, tambem a de conclusao.
    o.showTaskMsg = (bagCount <= q.required());
    o.showCompleteMsg = (bagCount == q.required());
    return o;
}

std::array<bool, 7> endupQuestTitleAwards(
    uint32_t completedTotal, const std::array<uint32_t, 7> &titleFlags) {
    std::array<bool, 7> awarded{};
    // 0x17e12-0x17e4a: para k = 0..6 (titulos 8..14): se o limiar
    // NICK_CON_ACQUIRE[8+k] > total, pula; se a flag ja esta marcada,
    // pula; senao entrega o titulo.
    for (size_t k = 0; k < 7; ++k) {
        if (kQuestTitleThresholds[k] > completedTotal) continue;
        if (titleFlags[k] != 0) continue;
        awarded[k] = true;
    }
    return awarded;
}

// ------------------------------------------------------------------ NPCs
NpcDef npcDefFromSpawn(const NpcSpawn &spawn) {
    NpcDef def;
    def.gdtIndex = spawn.gdtIndex;
    def.posX = spawn.posX;
    def.posY = spawn.posY;
    def.typeByte = spawn.typeByte;
    return def;
}

bool loadNpcData(const uint8_t *npcGdt, size_t size, uint32_t headerOff,
                 NpcDef &def) {
    if (npcGdt == nullptr) return false;
    // 0x1b7ea-0x1b7fc: registro = base + gdtIndex*84 + headerOff.
    const uint64_t off =
        static_cast<uint64_t>(headerOff) +
        static_cast<uint64_t>(def.gdtIndex) * 84u;
    if (off + 84 > size) return false;
    const uint8_t *rec = npcGdt + off;
    // 0x1b7fe-0x1b80a: bytes 0-1 (LE) -> npcId.
    def.npcId = readU16LE(rec + 0);
    // 0x1b80c-0x1b81a: bytes 2-3 (LE) -> nº de entradas de dialogo.
    const uint16_t count = readU16LE(rec + 2);
    // 0x1b81c-0x1b84c: count entradas de 10 bytes para def+0x22.
    // O struct tem espaco para 8; acima disso o original escreveria
    // alem de +0x72 (aqui o excedente e descartado).
    def.dialogCount = count > 8 ? 8 : count;
    for (uint16_t i = 0; i < def.dialogCount; ++i) {
        std::memcpy(def.dialog[i].data(), rec + 4 + i * 10, 10);
    }
    return true;
}

void createOneNpcLink(NpcDef &def, uint32_t agdSlotAddr,
                      uint32_t stateSlotAddr, uint16_t direction) {
    // 0x1d1f4-0x1d228: def+0 = slot AGD, def+4 = slot de estado,
    // def+0x16 = getRandom(4), def+0x18/+0x1c/+0x1e = 0, def+0x74 = 1.
    def.agdSlot = agdSlotAddr;
    def.stateSlot = stateSlotAddr;
    def.direction = direction;
    def.field74 = 1;
}

uint32_t npcInteractionFlag(uint8_t typeByte) {
    // 0x1d322-0x1d334: __aeabi_uidivmod(typeByte, 10); flag = 1 se o
    // resto for 1.
    return (typeByte % 10 == 1) ? 1u : 0u;
}

}  // namespace destinia

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Build 54: inflate nativo p/ os recursos "ZCP" do jogo.
//
// Causa provada das travadas de troca de menu / golpe critico /
// inicio e fim de cutscene (ponte, build 53, 01/01/2027): ao
// trocar de tela o jogo chama IO_loadRes (+0xd958), que reconhece
// o cabecalho "ZCP\0" + u32 tamanho comprimido + u32 tamanho
// descomprimido e chama Zlib_inflate (+0xd904) — DEFLATE inteiro
// em ARM32 emulado (Zlib_readBits sozinho: 14.718.947 instrucoes
// no profile da transicao, quadro de ate ~8,9 s). O stream apos o
// cabecalho de 12 bytes e zlib comum (78 9c ...), conferido nos
// assets reais (title.wmb, menubg.wmb, effect_bsword.wmb,
// touch_ok.wpn): descomprime p/ exatamente o tamanho do cabecalho.
//
// Este header e um inflate DEFLATE (RFC 1951) proprio, sem
// dependencia de libz no link do iPhone/host. So aceita o stream
// zlib completo e devolve false em qualquer desvio — o chamador
// cai p/ o corpo emulado original, que decide igual.
namespace destinia_inflate {

struct BitReader {
    const uint8_t *data;
    size_t size;
    size_t bytePos = 0;
    uint32_t bitBuf = 0;
    int bitCnt = 0;
    bool ok = true;
    uint32_t bits(int n) {
        while (bitCnt < n) {
            if (bytePos >= size) { ok = false; return 0; }
            bitBuf |= static_cast<uint32_t>(data[bytePos++]) << bitCnt;
            bitCnt += 8;
        }
        const uint32_t v = n ? (bitBuf & ((1u << n) - 1u)) : 0;
        bitBuf >>= n;
        bitCnt -= n;
        return v;
    }
    void alignByte() {
        const int drop = bitCnt & 7;
        bitBuf >>= drop;
        bitCnt -= drop;
    }
};

struct Huffman {
    // Decodificacao canonica simples: counts por comprimento e
    // simbolos ordenados; busca linear por comprimento (max 15).
    uint16_t counts[16] = {};
    std::vector<uint16_t> symbols;
    bool build(const uint8_t *lengths, size_t n) {
        std::memset(counts, 0, sizeof(counts));
        for (size_t i = 0; i < n; ++i) {
            if (lengths[i] > 15) return false;
            counts[lengths[i]]++;
        }
        if (counts[0] == n) return false; // nenhum codigo
        // Checa excesso/falta (permite 1 codigo de 1 bit, caso zlib).
        int left = 1;
        for (int len = 1; len <= 15; ++len) {
            left <<= 1;
            left -= counts[len];
            if (left < 0) return false;
        }
        uint16_t offs[16] = {};
        offs[1] = 0;
        for (int len = 1; len < 15; ++len)
            offs[len + 1] = static_cast<uint16_t>(offs[len] + counts[len]);
        symbols.assign(n, 0);
        size_t total = 0;
        for (size_t i = 0; i < n; ++i) {
            if (lengths[i]) {
                symbols[offs[lengths[i]]++] = static_cast<uint16_t>(i);
                ++total;
            }
        }
        symbols.resize(total);
        return true;
    }
    int decode(BitReader &br) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; ++len) {
            code |= static_cast<int>(br.bits(1));
            if (!br.ok) return -1;
            const int count = counts[len];
            if (code - first < count)
                return symbols[static_cast<size_t>(index + (code - first))];
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return -1;
    }
};

inline bool inflateBlock(BitReader &br, const Huffman &lit,
                         const Huffman &dist, std::vector<uint8_t> &out,
                         size_t outLimit) {
    static const uint16_t kLenBase[29] = {
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
        35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const uint8_t kLenExtra[29] = {
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,
        3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const uint16_t kDistBase[30] = {
        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,
        257,385,513,769,1025,1537,2049,3073,4097,6145,
        8193,12289,16385,24577};
    static const uint8_t kDistExtra[30] = {
        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,
        7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    for (;;) {
        const int sym = lit.decode(br);
        if (sym < 0) return false;
        if (sym < 256) {
            if (out.size() >= outLimit) return false;
            out.push_back(static_cast<uint8_t>(sym));
        } else if (sym == 256) {
            return true;
        } else {
            const int li = sym - 257;
            if (li >= 29) return false;
            const uint32_t len = kLenBase[li] + br.bits(kLenExtra[li]);
            const int dsym = dist.decode(br);
            if (!br.ok || dsym < 0 || dsym >= 30) return false;
            const uint32_t d = kDistBase[dsym] + br.bits(kDistExtra[dsym]);
            if (!br.ok || d == 0 || d > out.size()) return false;
            if (out.size() + len > outLimit) return false;
            size_t from = out.size() - d;
            for (uint32_t i = 0; i < len; ++i) out.push_back(out[from++]);
        }
    }
}

// Descomprime um stream zlib completo (cabecalho de 2 bytes +
// DEFLATE + Adler32). Exige produzir exatamente expectedSize
// bytes; qualquer desvio devolve false sem tocar em out alem do
// rascunho local.
inline bool zlibDecompress(const uint8_t *src, size_t srcSize,
                           size_t expectedSize,
                           std::vector<uint8_t> &out) {
    out.clear();
    if (!src || srcSize < 6) return false;
    const uint32_t cmf = src[0], flg = src[1];
    if ((cmf & 0x0f) != 8 || (cmf >> 4) > 7) return false;
    if (((cmf << 8) + flg) % 31 != 0) return false;
    if (flg & 0x20) return false; // dicionario preset: nao usado
    BitReader br{src + 2, srcSize - 2};
    std::vector<uint8_t> result;
    result.reserve(expectedSize);
    bool finalBlock = false;
    while (!finalBlock) {
        finalBlock = br.bits(1) != 0;
        const uint32_t type = br.bits(2);
        if (!br.ok) return false;
        if (type == 0) {
            br.alignByte();
            // LEN/NLEN alinhados: os bytes ja estao no buffer de
            // bits ou no stream; le pela posicao de byte efetiva.
            auto readByte = [&]() -> int {
                if (br.bitCnt >= 8) {
                    const int v = static_cast<int>(br.bitBuf & 0xff);
                    br.bitBuf >>= 8; br.bitCnt -= 8;
                    return v;
                }
                if (br.bytePos >= br.size) { br.ok = false; return -1; }
                return br.data[br.bytePos++];
            };
            const int l0 = readByte(), l1 = readByte();
            const int n0 = readByte(), n1 = readByte();
            if (!br.ok) return false;
            const uint32_t len = static_cast<uint32_t>(l0 | (l1 << 8));
            const uint32_t nlen = static_cast<uint32_t>(n0 | (n1 << 8));
            if (len != (nlen ^ 0xffffu)) return false;
            if (result.size() + len > expectedSize) return false;
            for (uint32_t i = 0; i < len; ++i) {
                const int v = readByte();
                if (!br.ok) return false;
                result.push_back(static_cast<uint8_t>(v));
            }
        } else if (type == 1 || type == 2) {
            Huffman lit, dist;
            if (type == 1) {
                uint8_t litLen[288], distLen[32];
                for (int i = 0; i < 288; ++i)
                    litLen[i] = static_cast<uint8_t>(
                        i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
                for (int i = 0; i < 32; ++i) distLen[i] = 5;
                if (!lit.build(litLen, 288) || !dist.build(distLen, 32))
                    return false;
            } else {
                const uint32_t hlit = br.bits(5) + 257;
                const uint32_t hdist = br.bits(5) + 1;
                const uint32_t hclen = br.bits(4) + 4;
                if (!br.ok || hlit > 288 || hdist > 32) return false;
                static const uint8_t kOrder[19] = {
                    16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                uint8_t clen[19] = {};
                for (uint32_t i = 0; i < hclen; ++i)
                    clen[kOrder[i]] = static_cast<uint8_t>(br.bits(3));
                if (!br.ok) return false;
                Huffman ch;
                if (!ch.build(clen, 19)) return false;
                uint8_t lengths[288 + 32] = {};
                const uint32_t total = hlit + hdist;
                uint32_t i = 0;
                while (i < total) {
                    const int sym = ch.decode(br);
                    if (sym < 0) return false;
                    if (sym < 16) {
                        lengths[i++] = static_cast<uint8_t>(sym);
                    } else if (sym == 16) {
                        if (i == 0) return false;
                        uint32_t rep = 3 + br.bits(2);
                        if (!br.ok || i + rep > total) return false;
                        const uint8_t prev = lengths[i - 1];
                        while (rep--) lengths[i++] = prev;
                    } else if (sym == 17) {
                        const uint32_t rep = 3 + br.bits(3);
                        if (!br.ok || i + rep > total) return false;
                        i += rep;
                    } else {
                        const uint32_t rep = 11 + br.bits(7);
                        if (!br.ok || i + rep > total) return false;
                        i += rep;
                    }
                }
                if (lengths[256] == 0) return false;
                if (!lit.build(lengths, hlit) ||
                    !dist.build(lengths + hlit, hdist))
                    return false;
            }
            if (!inflateBlock(br, lit, dist, result, expectedSize))
                return false;
        } else {
            return false;
        }
    }
    if (result.size() != expectedSize) return false;
    // Adler32 no fim do stream (alinhado a byte).
    br.alignByte();
    uint8_t adlerBytes[4];
    for (int i = 0; i < 4; ++i) {
        if (br.bitCnt >= 8) {
            adlerBytes[i] = static_cast<uint8_t>(br.bitBuf & 0xff);
            br.bitBuf >>= 8; br.bitCnt -= 8;
        } else if (br.bytePos < br.size) {
            adlerBytes[i] = br.data[br.bytePos++];
        } else {
            return false;
        }
    }
    const uint32_t expectedAdler =
        (static_cast<uint32_t>(adlerBytes[0]) << 24) |
        (static_cast<uint32_t>(adlerBytes[1]) << 16) |
        (static_cast<uint32_t>(adlerBytes[2]) << 8) |
        static_cast<uint32_t>(adlerBytes[3]);
    uint32_t a = 1, b = 0;
    for (uint8_t v : result) {
        a = (a + v) % 65521;
        b = (b + a) % 65521;
    }
    if (((b << 16) | a) != expectedAdler) return false;
    out = std::move(result);
    return true;
}

} // namespace destinia_inflate

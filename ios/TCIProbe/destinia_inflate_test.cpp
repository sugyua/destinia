// Build 54: teste diferencial do inflate nativo.
// Vetores sinteticos gerados com zlib (stored/fixed/dynamic/vazio)
// e assets reais ZCP do repo (title/menubg/effect_bsword/crieff/
// touch_ok): tamanho descomprimido + hash FNV-1a 64 conferidos
// contra a descompressao de referencia. Uso:
//   destinia-inflate-test [game/assets]
#include "destinia_inflate.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures = 0;
static void check(bool ok, const char *what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
static uint64_t fnv(const std::vector<uint8_t> &v) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (uint8_t b : v) { h ^= b; h *= 0x100000001b3ULL; }
    return h;
}
static std::vector<uint8_t> unhex(const char *s) {
    std::vector<uint8_t> out;
    for (size_t i = 0; s[i] && s[i + 1]; i += 2) {
        unsigned v = 0;
        std::sscanf(s + i, "%2x", &v);
        out.push_back(static_cast<uint8_t>(v));
    }
    return out;
}
static void synthetic(const char *name, const char *hex, size_t size,
                      uint64_t hash) {
    const auto stream = unhex(hex);
    std::vector<uint8_t> out;
    const bool ok = destinia_inflate::zlibDecompress(
        stream.data(), stream.size(), size, out);
    check(ok && out.size() == size && fnv(out) == hash, name);
    // Tamanho esperado errado e stream truncado tem que falhar.
    check(!destinia_inflate::zlibDecompress(
              stream.data(), stream.size(), size + 1, out),
          "wrong-size");
    if (stream.size() > 4)
        check(!destinia_inflate::zlibDecompress(
                  stream.data(), stream.size() - 3, size, out),
              "truncated");
}

int main(int argc, char **argv) {
    synthetic("stored",
        "7801015400abff68656c6c6f2064657374696e69612073746f72656420626c6f636b2068656c6c6f2064657374696e69612073746f72656420626c6f636b2068656c6c6f2064657374696e69612073746f72656420626c6f636b2047d41f84",
        84, 0xc3693675b5e919eULL);
    // stored: conteudo exato
    {
        const auto stream = unhex(
            "7801015400abff68656c6c6f2064657374696e69612073746f72656420626c6f636b2068656c6c6f2064657374696e69612073746f72656420626c6f636b2068656c6c6f2064657374696e69612073746f72656420626c6f636b2047d41f84");
        std::vector<uint8_t> out;
        check(destinia_inflate::zlibDecompress(
                  stream.data(), stream.size(), 84, out) &&
              std::memcmp(out.data(), "hello destinia stored block ", 28) == 0,
              "stored-content");
    }
    synthetic("dynamic",
        "78daedc2310d0030080030ad80890df588e0e069d3c80a555555555575f7fd560f0fbf3ea2db",
        6900, 0x443d4232596d3ba9ULL);
    synthetic("empty", "789c030000000001", 0, 0xcbf29ce484222325ULL);
    synthetic("one", "789c8b0200005b005b", 1, 0xaf64174c860250cdULL);
    // Adler corrompido falha.
    {
        auto stream = unhex("789c8b0200005b005b");
        stream.back() ^= 0xff;
        std::vector<uint8_t> out;
        check(!destinia_inflate::zlibDecompress(
                  stream.data(), stream.size(), 1, out),
              "bad-adler");
    }
    if (argc > 1) {
        struct Asset { const char *name; size_t size; uint64_t hash; };
        const Asset assets[] = {
            {"title.wmb", 99108, 0x5496c6139807a24fULL},
            {"menubg.wmb", 99108, 0x222f83c9298956bULL},
            {"effect_bsword.wmb", 41257, 0xa5cbc24b13b5f6bULL},
            {"crieff.wmb", 6555, 0xc067d32661c1b79ULL},
            {"touch_ok.wpn", 13460, 0xe836a471bbe5a60dULL},
        };
        for (const auto &a : assets) {
            const std::string path = std::string(argv[1]) + "/" + a.name;
            FILE *f = std::fopen(path.c_str(), "rb");
            check(f != nullptr, a.name);
            if (!f) continue;
            std::vector<uint8_t> file;
            uint8_t buf[8192];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
                file.insert(file.end(), buf, buf + n);
            std::fclose(f);
            check(file.size() > 12 &&
                  std::memcmp(file.data(), "ZCP\0", 4) == 0, a.name);
            if (file.size() <= 12) continue;
            const uint32_t comp = file[4] | (file[5] << 8) |
                (file[6] << 16) | (static_cast<uint32_t>(file[7]) << 24);
            const uint32_t decomp = file[8] | (file[9] << 8) |
                (file[10] << 16) | (static_cast<uint32_t>(file[11]) << 24);
            check(comp == file.size() - 12 && decomp == a.size, a.name);
            std::vector<uint8_t> out;
            const bool ok = destinia_inflate::zlibDecompress(
                file.data() + 12, comp, decomp, out);
            check(ok && out.size() == a.size && fnv(out) == a.hash, a.name);
            std::printf("asset %s ok=%d size=%zu\n", a.name, ok ? 1 : 0,
                        out.size());
        }
    }
    if (failures) {
        std::printf("inflate test: %d failures\n", failures);
        return 1;
    }
    std::printf("inflate test: all ok\n");
    return 0;
}

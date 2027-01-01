// Teste diferencial do Grp_closeupScreen2 nativo (build 55).
// - zoom 64 tem que ser identidade em qualquer tamanho (passo 64 =
//   1 pixel da fonte por pixel de destino, quadrantes sobre si).
// - hashes FNV-1a de referencia, calculados da transcricao
//   independente da desmontagem (modelo em Python), p/ os zooms do
//   critico (65..68) e outros.
#include "destinia_closeup.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
uint64_t fnv(const std::vector<uint16_t> &fb) {
    uint64_t h = 1469598103934665603ull;
    for (uint16_t v : fb) {
        h ^= static_cast<uint8_t>(v);
        h *= 1099511628211ull;
        h ^= static_cast<uint8_t>(v >> 8);
        h *= 1099511628211ull;
    }
    return h;
}
std::vector<uint16_t> pattern(int32_t w, int32_t h) {
    std::vector<uint16_t> fb(static_cast<size_t>(w) * h);
    for (size_t i = 0; i < fb.size(); ++i)
        fb[i] = static_cast<uint16_t>(i * 37 + 11);
    return fb;
}
int failures = 0;
void check(bool ok, const char *what) {
    if (!ok) {
        std::printf("FALHOU: %s\n", what);
        ++failures;
    }
}
} // namespace

int main() {
    const int32_t sizes[][2] = {
        {400, 240}, {16, 16}, {8, 6}, {7, 5}, {2, 2}, {3, 3}};
    for (const auto &s : sizes) {
        auto fb = pattern(s[0], s[1]);
        const auto before = fb;
        destinia_closeup::draw(fb.data(), s[0], s[1], 64);
        check(fb == before, "zoom 64 identidade");
    }
    struct Case {
        int32_t w, h, zoom;
        uint64_t hash;
    };
    const Case cases[] = {
        {400, 240, 65, 0xc4e5d96a0d9d4ee7ull},
        {400, 240, 68, 0xf6560f62d8e5cc2cull},
        {400, 240, 64, 0xd5816476f4f9d1a2ull},
        {16, 16, 96, 0xfa871ef2f0b21f11ull},
        {7, 5, 65, 0x42ceb8bcf0631139ull},
        {8, 6, 128, 0x8e6149bc595d6af4ull},
        {400, 240, 96, 0x408973a1bea9a12cull},
    };
    for (const auto &c : cases) {
        auto fb = pattern(c.w, c.h);
        destinia_closeup::draw(fb.data(), c.w, c.h, c.zoom);
        if (fnv(fb) != c.hash) {
            std::printf("FALHOU: hash %dx%d zoom %d: %016llx != %016llx\n",
                        c.w, c.h, c.zoom,
                        static_cast<unsigned long long>(fnv(fb)),
                        static_cast<unsigned long long>(c.hash));
            ++failures;
        }
    }
    check(destinia_closeup::covered(400, 240, 65), "covered critico");
    check(!destinia_closeup::covered(400, 240, 32), "zoom<64 fora");
    check(!destinia_closeup::covered(400, 240, 0), "zoom 0 fora");
    if (failures) {
        std::printf("%d falhas\n", failures);
        return 1;
    }
    std::printf("closeup: identidade + %zu hashes de referencia OK\n",
                sizeof(cases) / sizeof(cases[0]));
    return 0;
}

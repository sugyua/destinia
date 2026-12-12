// Update 5 — hook do mapa nativo. Ver destinia_map_hook.h.
#include "destinia_map_hook.h"

#include <cstdio>
#include <cstring>

namespace destinia {
namespace {

// Deslocamentos de Game/Grp/Map usados pelos hooks.
constexpr uint32_t kMapWidth = 0x00;
constexpr uint32_t kMapHeight = 0x02;
constexpr uint32_t kMapCollisionSlot = 0x60;  // handle da camada 3
constexpr uint32_t kGameCamX = 0x4878;
constexpr uint32_t kGameCamY = 0x487a;
constexpr uint32_t kGrpScreenW = 0x5c;
constexpr uint32_t kGrpScreenH = 0x5e;

// GOT (imageBase + offset) dos ponteiros usados.
constexpr uint32_t kGotGame = 0x44278;
constexpr uint32_t kGotGrp = 0x4422c;
constexpr uint32_t kGotCurMapData = 0x44344;
constexpr uint32_t kGotWipimem = 0x44194;

// Entradas Thumb das funcoes originais.
constexpr uint32_t kMapCheckAddr = 0x15008;
constexpr uint16_t kMapCheckOp0 = 0xb5f8;
constexpr uint16_t kMapCheckOp1 = 0x4b1c;
constexpr uint32_t kMapCheckLitAddr = 0x1507c;  // esperado 0x2f0b6

constexpr uint32_t kSetMapViewAddr = 0x11b44;
constexpr uint16_t kSetMapViewOp0 = 0xb5f0;
constexpr uint16_t kSetMapViewOp1 = 0x464f;
constexpr uint32_t kSetMapViewLitAddr = 0x11bd0;  // esperado 0x32572

// `bx lr` (0x4770), que devolve a chamada ao chamador. E o mesmo remendo
// que a Fase 6 usa: o hook do Unicorn executa o trabalho nativo e a
// funcao original nao roda.
constexpr uint16_t kBxLr = 0x4770;

bool readScalar(uc_engine *uc, uint32_t addr, void *out, size_t bytes) {
    return uc_mem_read(uc, static_cast<uint64_t>(addr), out, bytes) ==
           UC_ERR_OK;
}
bool writeScalar(uc_engine *uc, uint32_t addr, const void *in,
                 size_t bytes) {
    return uc_mem_write(uc, static_cast<uint64_t>(addr), in, bytes) ==
           UC_ERR_OK;
}

}  // namespace

bool NativeMap::readBytes(uint32_t addr, void *data, size_t bytes) {
    return readScalar(uc_, addr, data, bytes);
}
bool NativeMap::writeBytes(uint32_t addr, const void *data, size_t bytes) {
    return writeScalar(uc_, addr, data, bytes);
}
bool NativeMap::readReg(int reg, uint32_t &value) {
    return uc_reg_read(uc_, reg, &value) == UC_ERR_OK;
}
bool NativeMap::writeReg(int reg, uint32_t value) {
    return uc_reg_write(uc_, reg, &value) == UC_ERR_OK;
}
void NativeMap::fail(const char *what) {
    std::fprintf(stderr, "NativeMap: %s\n", what);
}

bool NativeMap::resolvePointers() {
    if (pointersResolved_) return true;
    if (!readBytes(imageBase_ + kGotGame, &gamePtr_, 4) || gamePtr_ == 0) {
        return false;
    }
    if (!readBytes(imageBase_ + kGotGrp, &grpPtr_, 4) || grpPtr_ == 0) {
        return false;
    }
    if (!readBytes(imageBase_ + kGotWipimem, &wipimemPtr_, 4) ||
        wipimemPtr_ == 0) {
        return false;
    }
    pointersResolved_ = true;
    return true;
}

bool NativeMap::readCurMapData(uint32_t &mapPtr) {
    return readBytes(imageBase_ + kGotCurMapData, &mapPtr, 4) && mapPtr != 0;
}

// MC_GETDPTR (0x7f0c): handle 1-based; indice handle-1; limite 4999.
// Handle 0 ou fora da faixa devolve ptr 0.
bool NativeMap::getDptr(uint32_t handle, uint32_t &ptr) {
    ptr = 0;
    if (handle == 0) return true;
    const uint32_t i = handle - 1;
    if (i > kGetDptrLimit) return true;
    return readBytes(wipimemPtr_ + i * 4, &ptr, 4);
}

void NativeMap::onMapCheck(uc_engine *uc, uint64_t address, uint32_t size,
                           void *opaque) {
    (void)uc;
    (void)address;
    (void)size;
    NativeMap *self = static_cast<NativeMap *>(opaque);
    ++self->mapCheckCalls_;
    int32_t result = 0;  // falha segura: bloqueado
    do {
        if (!self->resolvePointers()) break;
        uint32_t mapPtr = 0;
        if (!self->readCurMapData(mapPtr)) break;
        uint16_t width = 0, height = 0;
        if (!self->readBytes(mapPtr + kMapWidth, &width, 2)) break;
        if (!self->readBytes(mapPtr + kMapHeight, &height, 2)) break;
        uint32_t handle = 0;
        if (!self->readBytes(mapPtr + kMapCollisionSlot, &handle, 4)) break;
        uint32_t layerPtr = 0;
        if (!self->getDptr(handle, layerPtr)) break;
        if (layerPtr == 0) break;
        uint32_t x = 0, y = 0;
        if (!self->readReg(UC_ARM_REG_R0, x)) break;
        if (!self->readReg(UC_ARM_REG_R1, y)) break;
        // O nucleo trabalha com o MapData; aqui o mapa e lido direto
        // da memoria do convidado: os 4 bytes do bloco 2x2 na camada 3.
        const int32_t sx = static_cast<int32_t>(x);
        const int32_t sy = static_cast<int32_t>(y);
        if (sy < 0 || sx < 0) break;
        const int32_t tx = static_cast<int32_t>(
            (static_cast<uint32_t>(sx) << 12) >> 16);
        const int32_t ty = static_cast<int32_t>(
            (static_cast<uint32_t>(sy) << 12) >> 16);
        const int32_t w = static_cast<int16_t>(width);
        const int32_t h = static_cast<int16_t>(height);
        if (tx + 1 >= w) break;
        if (h <= ty + 1) break;
        const uint32_t base =
            static_cast<uint32_t>(armMul(ty, w)) +
            static_cast<uint32_t>(tx);
        uint8_t b00 = 0, b10 = 0, b01 = 0, b11 = 0;
        if (!self->readBytes(layerPtr + base, &b00, 1)) break;
        if (!self->readBytes(layerPtr + base + 1, &b10, 1)) break;
        if (!self->readBytes(layerPtr + base + static_cast<uint32_t>(w),
                             &b01, 1)) break;
        if (!self->readBytes(layerPtr + base +
                                 static_cast<uint32_t>(w) + 1,
                             &b11, 1)) break;
        result = (b00 == 0 && b10 == 0 && b01 == 0 && b11 == 0) ? 1 : 0;
    } while (false);
    // Em qualquer falha o resultado fica 0 (bloqueado): o personagem
    // nao anda, em vez de atravessar uma parede por erro de leitura.
    const uint32_t r0 = static_cast<uint32_t>(result);
    if (!self->writeReg(UC_ARM_REG_R0, r0)) {
        self->fail("mapCheck: nao consegui escrever R0");
    }
}

void NativeMap::onSetMapView(uc_engine *uc, uint64_t address, uint32_t size,
                             void *opaque) {
    (void)uc;
    (void)address;
    (void)size;
    NativeMap *self = static_cast<NativeMap *>(opaque);
    ++self->setMapViewCalls_;
    do {
        if (!self->resolvePointers()) break;
        uint32_t mapPtr = 0;
        if (!self->readCurMapData(mapPtr)) break;
        uint32_t x = 0, y = 0;
        if (!self->readReg(UC_ARM_REG_R0, x)) break;
        if (!self->readReg(UC_ARM_REG_R1, y)) break;
        uint16_t screenW = 0, screenH = 0;
        if (!self->readBytes(self->grpPtr_ + kGrpScreenW, &screenW, 2)) break;
        if (!self->readBytes(self->grpPtr_ + kGrpScreenH, &screenH, 2)) break;
        uint16_t mapW = 0, mapH = 0;
        if (!self->readBytes(mapPtr + kMapWidth, &mapW, 2)) break;
        if (!self->readBytes(mapPtr + kMapHeight, &mapH, 2)) break;
        int32_t camX = 0, camY = 0;
        setMapView(static_cast<int32_t>(x), static_cast<int32_t>(y),
                   screenW, screenH, static_cast<int16_t>(mapW),
                   static_cast<int16_t>(mapH), camX, camY);
        const uint16_t outX = toU16(camX);
        const uint16_t outY = toU16(camY);
        if (!self->writeBytes(self->gamePtr_ + kGameCamX, &outX, 2)) break;
        if (!self->writeBytes(self->gamePtr_ + kGameCamY, &outY, 2)) break;
    } while (false);
}

bool NativeMap::install(uint32_t imageBase, std::string &error) {
    imageBase_ = imageBase;
    // 1) Verificar as assinaturas das DUAS funcoes antes de remendar
    // qualquer uma (se uma nao bater, nada e tocado).
    uint16_t op0 = 0, op1 = 0;
    uint32_t lit = 0;
    auto checkSig = [&](uint32_t addr, uint16_t want0, uint16_t want1,
                        uint32_t litAddr, uint32_t wantLit,
                        const char *name) {
        if (!readBytes(imageBase_ + addr, &op0, 2) || op0 != want0 ||
            !readBytes(imageBase_ + addr + 2, &op1, 2) || op1 != want1 ||
            !readBytes(imageBase_ + litAddr, &lit, 4) || lit != wantLit) {
            error = std::string("assinatura de ") + name +
                    " nao bate com a .so esperada";
            return false;
        }
        return true;
    };
    if (!checkSig(kMapCheckAddr, kMapCheckOp0, kMapCheckOp1,
                  kMapCheckLitAddr, 0x2f0b6, "mapCheck")) {
        return false;
    }
    if (!checkSig(kSetMapViewAddr, kSetMapViewOp0, kSetMapViewOp1,
                  kSetMapViewLitAddr, 0x32572, "setMapView")) {
        return false;
    }

    // 2) Remendar as entradas com `bx lr` e instalar os hooks.
    // Se um hook falhar, os ja instalados sao desfeitos.
    uint16_t saved0[2] = {0, 0};
    uc_hook hooks[2] = {0, 0};
    const uint32_t addrs[2] = {kMapCheckAddr, kSetMapViewAddr};
    for (int i = 0; i < 2; ++i) {
        if (!readBytes(imageBase_ + addrs[i], &saved0[i], 2)) {
            error = "nao consegui ler a entrada da funcao";
            goto rollback;
        }
        if (!writeBytes(imageBase_ + addrs[i], &kBxLr, 2)) {
            error = "nao consegui remendar a entrada da funcao";
            goto rollback;
        }
        if (uc_hook_add(uc_, &hooks[i], UC_HOOK_CODE,
                        i == 0 ? reinterpret_cast<void *>(onMapCheck)
                               : reinterpret_cast<void *>(onSetMapView),
                        this, imageBase_ + addrs[i],
                        imageBase_ + addrs[i]) != UC_ERR_OK) {
            error = "uc_hook_add falhou";
            goto rollback;
        }
    }
    mapCheckHook_ = hooks[0];
    setMapViewHook_ = hooks[1];
    return true;

rollback:
    for (int i = 0; i < 2; ++i) {
        if (hooks[i] != 0) uc_hook_del(uc_, hooks[i]);
        if (saved0[i] != 0) {
            writeBytes(imageBase_ + addrs[i], &saved0[i], 2);
        }
    }
    return false;
}

}  // namespace destinia

#include "arm_import_runtime.h"
#include "DestiniaSound.h"
#include "destinia_fillrect.h"
#include "destinia_drawclip.h"
#include "destinia_simpleclip.h"
#include "destinia_inflate.h"
#include "destinia_closeup.h"
#include "destinia_screenfx.h"
#include "destinia_viewport.h"
#include "destinia_single_mode.h"
#include "stall_watchdog.h"
#include "portuguese_text.h"
#if DESTINIA_NATIVE_SAFE_SAVE
#include "destinia_save_backup.h"
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <map>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif

namespace destinia {
namespace {

// Fase 2: som nativo. Compilar com -DDESTINIA_NATIVE_SOUND=0 volta ao
// comportamento antigo (chamadas de som ignoradas).
#ifndef DESTINIA_NATIVE_SOUND
#define DESTINIA_NATIVE_SOUND 1
#endif

constexpr uint32_t kHeapBase = 0x30000000;
constexpr uint32_t kHeapSize = 0x04000000;
constexpr uint32_t kTestBase = 0x33ff0000;
constexpr uint32_t kReturn = 0x20002000;
constexpr uint32_t kMaxTransfer = 0x100000;
const char *const kImplemented[] = {
    "__aeabi_idiv", "__aeabi_idivmod", "__aeabi_ldivmod",
    "__aeabi_lmul", "__aeabi_uidiv", "__aeabi_uidivmod",
    "memcpy", "memset", "strlen", "strcpy", "strncmp",
    "strstr", "malloc", "free", "clock",
    "fopen", "fclose", "fread", "fwrite", "fseek", "ftell", "remove",
    "sprintf"
};

// Tabelas da mistura "screen" RGB565 (build 35, Fase 0): o mesmo calculo
// inteiro do desenho original, pre-computado. Troca varias multiplicacoes
// por pixel por uma consulta a tabela, sem mudar nenhum resultado.
constexpr std::array<std::array<uint16_t, 32>, 32> makeScreen5() {
    std::array<std::array<uint16_t, 32>, 32> t{};
    for (uint32_t d = 0; d < 32; ++d)
        for (uint32_t src = 0; src < 32; ++src)
            t[d][src] = static_cast<uint16_t>(31u - (((31u - d) * (31u - src)) >> 5));
    return t;
}
constexpr std::array<std::array<uint16_t, 64>, 64> makeScreen6() {
    std::array<std::array<uint16_t, 64>, 64> t{};
    for (uint32_t d = 0; d < 64; ++d)
        for (uint32_t src = 0; src < 64; ++src)
            t[d][src] = static_cast<uint16_t>(63u - (((63u - d) * (63u - src)) >> 6));
    return t;
}
constexpr auto kScreen5 = makeScreen5();
constexpr auto kScreen6 = makeScreen6();
inline uint16_t blendScreen16(uint16_t dstPixel, uint16_t color) {
    const uint16_t r = kScreen5[dstPixel >> 11][color >> 11];
    const uint16_t g = kScreen6[(dstPixel >> 5) & 63u][(color >> 5) & 63u];
    const uint16_t b = kScreen5[dstPixel & 31u][color & 31u];
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}
}

ArmImportRuntime::ArmImportRuntime(
    uc_engine *engine, const std::map<std::string, uint32_t> &addresses)
    : uc_(engine), names_(addresses) {
    for (const auto &entry : names_) reverse_[entry.second] = entry.first;
    for (const auto *name : kImplemented) {
        if (names_.count(name)) ++implemented_;
    }
}

ArmImportRuntime::~ArmImportRuntime() {
    for (const auto &entry : files_) std::fclose(entry.second);
    if (hook_) uc_hook_del(uc_, hook_);
    if (jniHook_) uc_hook_del(uc_, jniHook_);
    if (profileHook_) uc_hook_del(uc_, profileHook_);
    for (uc_hook hook:stallEntryHooks_) uc_hook_del(uc_,hook);
    for (uc_hook hook:regionEntryHooks_) uc_hook_del(uc_,hook);
    for (uc_hook hook:slowProfileEntryHooks_) uc_hook_del(uc_,hook);
    if (fastFillHook_) uc_hook_del(uc_, fastFillHook_);
    if (fastFillRectHook_) uc_hook_del(uc_, fastFillRectHook_);
    if (fastDrawClipHook_) uc_hook_del(uc_, fastDrawClipHook_);
    if (fastCloseupHook_) uc_hook_del(uc_, fastCloseupHook_);
    if (fastSpriteHook_) uc_hook_del(uc_, fastSpriteHook_);
    if (fastDodgeHook_) uc_hook_del(uc_, fastDodgeHook_);
    if (fastSimpleClipHook_) uc_hook_del(uc_, fastSimpleClipHook_);
    if (fastSimpleClipWholeHook_) uc_hook_del(uc_, fastSimpleClipWholeHook_);
    if (fastPxlMultiplyHook_) uc_hook_del(uc_, fastPxlMultiplyHook_);
    if (fastAlphaHook_) uc_hook_del(uc_, fastAlphaHook_);
    if (fastAlpha16Hook_) uc_hook_del(uc_,fastAlpha16Hook_);
    if (fastDrawScreenHook_) uc_hook_del(uc_,fastDrawScreenHook_);
    if (fastDrawAlpScreenHook_) uc_hook_del(uc_,fastDrawAlpScreenHook_);
    if (fastBrightScreenHook_) uc_hook_del(uc_,fastBrightScreenHook_);
    if (fastDarkScreenHook_) uc_hook_del(uc_,fastDarkScreenHook_);
    if (fastGrayScreenHook_) uc_hook_del(uc_,fastGrayScreenHook_);
    if (fastBlurScreenHook_) uc_hook_del(uc_,fastBlurScreenHook_);
    if (singleModeHook_) uc_hook_del(uc_,singleModeHook_);
    for (uc_hook hook:wideHooks_) uc_hook_del(uc_,hook);
    // Unicorn must release the borrowed host memory before vector storage dies.
    if (hasDirectHeap_)
        uc_mem_unmap(uc_,kHeapBase,kHeapSize);
}

unsigned ArmImportRuntime::implementedCount() const { return implemented_; }

const std::map<uint32_t,uint64_t> &ArmImportRuntime::profiledBlocks() const {
    return profileBlocks_;
}
std::pair<uint64_t,uint64_t> ArmImportRuntime::directAccessCounts() const {
    return {directFillRows_,directSpriteColumns_};
}

void ArmImportRuntime::onProfileBlock(
    uc_engine *,uint64_t address,uint32_t,void *user) {
    ++static_cast<ArmImportRuntime *>(user)->profileBlocks_[
        static_cast<uint32_t>(address)&~1u];
}

// Only selected guest function entries are observed; no per-block profiler is left enabled.
// An observed entry PC is a checkpoint, NOT the precise current PC during a freeze.
void ArmImportRuntime::onStallFunctionEntry(
    uc_engine *,uint64_t address,uint32_t,void *) {
    g_lastGuestFunctionEntryPc.store(
        static_cast<uint32_t>(address)&~1u,std::memory_order_relaxed);
}
bool ArmImportRuntime::enableStallFunctionCheckpoints(
    const std::vector<uint32_t> &entries,std::string &error) {
    std::set<uint32_t> unique;
    for(uint32_t pc:entries) {
        pc&=~1u;
        if (!unique.insert(pc).second) continue;
        uc_hook hook=0;
        const uc_err e=uc_hook_add(
            uc_,&hook,UC_HOOK_CODE,
            reinterpret_cast<void *>(onStallFunctionEntry),this,pc,pc);
        if (e!=UC_ERR_OK) {
            error=std::string("Stall entry hook: ")+uc_strerror(e);
            for (uc_hook old:stallEntryHooks_) uc_hook_del(uc_,old);
            stallEntryHooks_.clear();
            return false;
        }
        stallEntryHooks_.push_back(hook);
    }
    return true;
}

// Build 50: medicao por regiao. Hook de entrada igual ao dos checkpoints
// de travamento; o relogio so e lido quando a regiao MUDA (rajada da
// mesma funcao, ex. mapCheck, so incrementa o contador).
void ArmImportRuntime::onRegionEntry(
    uc_engine *,uint64_t address,uint32_t,void *user) {
    auto *runtime=static_cast<ArmImportRuntime *>(user);
    const uint32_t pc=static_cast<uint32_t>(address)&~1u;
    const auto it=runtime->regionByPc_.find(pc);
    if (it==runtime->regionByPc_.end()) return;
    g_lastGuestFunctionEntryPc.store(pc,std::memory_order_relaxed);
    if (!runtime->regionPerfEnabled_.load(std::memory_order_relaxed))
        return;
    if (!runtime->regionPerf_.wantsClock(it->second)) {
        runtime->regionPerf_.onEntryNoClock(it->second);
        return;
    }
    const uint64_t nowNs=static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    runtime->regionPerf_.onEntry(it->second,nowNs);
}
void ArmImportRuntime::setRegionPerfEnabled(bool enabled) {
    regionPerfEnabled_.store(enabled,std::memory_order_relaxed);
    if (!enabled) {
        // Zera a janela parcial p/ nao misturar medido com nao medido.
        std::array<uint64_t,destinia_region_perf::kRegionCount> calls{};
        std::array<double,destinia_region_perf::kRegionCount> ms{};
        regionPerf_.takeSnapshot(calls,ms);
    }
}
// Build 58 (diagnostico do quadro lento): mesmo hook de entrada da
// medicao por regiao, lista maior (caminho do critico inteiro).
// Relogio so quando a funcao muda; rajada so conta.
void ArmImportRuntime::onSlowProfileEntry(
    uc_engine *,uint64_t address,uint32_t,void *user) {
    auto *runtime=static_cast<ArmImportRuntime *>(user);
    const uint32_t pc=static_cast<uint32_t>(address)&~1u;
    const auto it=runtime->slowProfileByPc_.find(pc);
    if (it==runtime->slowProfileByPc_.end()) return;
    if (!runtime->slowProfile_.wantsClock(it->second)) {
        runtime->slowProfile_.onEntryNoClock(it->second);
        return;
    }
    const uint64_t nowNs=static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    runtime->slowProfile_.onEntry(it->second,nowNs);
}
bool ArmImportRuntime::enableSlowProfile(
    const std::vector<std::pair<uint32_t,std::size_t>> &entries,
    std::string &error) {
    for (const auto &entry:entries) {
        const uint32_t pc=entry.first&~1u;
        if (!slowProfileByPc_.emplace(pc,entry.second).second) continue;
        uc_hook hook=0;
        const uc_err e=uc_hook_add(
            uc_,&hook,UC_HOOK_CODE,
            reinterpret_cast<void *>(onSlowProfileEntry),this,pc,pc);
        if (e!=UC_ERR_OK) {
            error=std::string("Slow profile hook: ")+uc_strerror(e);
            for (uc_hook old:slowProfileEntryHooks_) uc_hook_del(uc_,old);
            slowProfileEntryHooks_.clear();
            slowProfileByPc_.clear();
            return false;
        }
        slowProfileEntryHooks_.push_back(hook);
    }
    slowProfile_.reset(entries.size());
    return true;
}
void ArmImportRuntime::resetSlowProfileFrame() {
    slowProfile_.reset(slowProfileByPc_.size());
}

bool ArmImportRuntime::enableRegionPerf(
    const std::vector<std::pair<uint32_t,std::size_t>> &entries,
    std::string &error) {
    for (const auto &entry:entries) {
        const uint32_t pc=entry.first&~1u;
        if (!regionByPc_.emplace(pc,entry.second).second) continue;
        uc_hook hook=0;
        const uc_err e=uc_hook_add(
            uc_,&hook,UC_HOOK_CODE,
            reinterpret_cast<void *>(onRegionEntry),this,pc,pc);
        if (e!=UC_ERR_OK) {
            error=std::string("Region perf hook: ")+uc_strerror(e);
            for (uc_hook old:regionEntryHooks_) uc_hook_del(uc_,old);
            regionEntryHooks_.clear();
            regionByPc_.clear();
            return false;
        }
        regionEntryHooks_.push_back(hook);
    }
    return true;
}

// Build 52: Grp_fillRect (+0xab40) inteiro em nativo. Antes so o
// loop de pixels da linha (+0xac70) era substituido; a medicao ao
// vivo na selecao de personagens (477.416 instrucoes no profile,
// ~104 ms/quadro) mostrou o custo no ARM32 em volta dele.
//
// A entrada NAO e remendada: o hook observa a entrada, executa os
// casos cobertos em C++ e volta pelo LR; fora deles nao toca em
// nada e o corpo original roda (com o hook de linha antigo ainda
// ativo como reserva do caminho solido). Semantica/clip em
// destinia_fillrect.h, transcrita da desmontagem.
bool ArmImportRuntime::enableNativeFillRect(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry=imageBase+0x0000ab40;
    const uint32_t loop=imageBase+0x0000ac70;
    uint16_t op0=0,op1=0,original=0;
    uint32_t literal=0,gotOffset=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(loop,&original,sizeof(original)) ||
        !readBytes(imageBase+0xacf8u,&literal,sizeof(literal)) ||
        !readBytes(imageBase+0xacfcu,&gotOffset,sizeof(gotOffset)) ||
        op0!=0xb5f0u || op1!=0x465fu || original!=0x801d ||
        literal!=0x00039568u || gotOffset!=0x164u) {
        error="Grp_fillRect: assinatura Thumb inesperada";
        return false;
    }
    // pc em +0xab5c vale +0xab60; +0xab60+0x39568 = GOT em +0x440c8.
    const uint32_t got=imageBase+0x440c8u;
    auto readSlot=[&](uint32_t offset,uint32_t &out,const char *what) {
        if (!readBytes(got+offset,&out,sizeof(out)) || !out) {
            error=std::string("Grp_fillRect: ponteiro invalido (")+what+")";
            return false;
        }
        return true;
    };
    if (!readSlot(0x164u,fillRectGrpCtxPtr_,"Grp") ||
        !readSlot(0x258u,fillRectFbTablePtr_,"tabela de framebuffers") ||
        !readSlot(0x24cu,fillRectScreenWidthPtr_,"largura da tela") ||
        !readSlot(0x2e0u,fillRectScreenHeightPtr_,"altura da tela") ||
        !readSlot(0x2bcu,fillRectAlphaWords_[0],"ALPHA16 a") ||
        !readSlot(0x20cu,fillRectAlphaWords_[1],"ALPHA16 b") ||
        !readSlot(0x264u,fillRectAlphaWords_[2],"ALPHA16 mixed"))
        return false;
    const uint16_t skipPixelLoop=0xe002; // Thumb: b +4 (to loop+8).
    if (!writeBytes(loop,&skipPixelLoop,sizeof(skipPixelLoop))) {
        error="Nao foi possivel ativar fast fill ARM32";
        return false;
    }
    uc_err e=uc_hook_add(
        uc_,&fastFillHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastFillRow),this,loop,loop);
    if (e!=UC_ERR_OK) {
        writeBytes(loop,&original,sizeof(original));
        error=std::string("Hook de preenchimento: ")+uc_strerror(e);
        return false;
    }
    e=uc_hook_add(
        uc_,&fastFillRectHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastFillRect),this,entry,entry);
    if (e!=UC_ERR_OK) {
        uc_hook_del(uc_,fastFillHook_);
        fastFillHook_=0;
        writeBytes(loop,&original,sizeof(original));
        error=std::string("Grp_fillRect hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastFillRect(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t handle=0,xRaw=0,yRaw=0,wRaw=0,sp=0,lr=0;
    uint16_t hRaw=0;
    if (!rt->readReg(UC_ARM_REG_R0,handle) ||
        !rt->readReg(UC_ARM_REG_R1,xRaw) ||
        !rt->readReg(UC_ARM_REG_R2,yRaw) ||
        !rt->readReg(UC_ARM_REG_R3,wRaw) ||
        !rt->readReg(UC_ARM_REG_SP,sp) ||
        !rt->readReg(UC_ARM_REG_LR,lr) ||
        !rt->readBytes(sp,&hRaw,sizeof(hRaw))) {
        ++rt->nativeFillRectFallbacks_;
        return; // corpo original decide (e falha igual, se for o caso)
    }
    auto fallback=[&]() { ++rt->nativeFillRectFallbacks_; };
    auto done=[&]() {
        ++rt->nativeFillRectCalls_;
        rt->writeReg(UC_ARM_REG_PC,lr);
    };
    uint32_t screenHandle=0,bpp=0,drawOp=0,colorRaw=0,alpha=0;
    if (!rt->readBytes(rt->fillRectGrpCtxPtr_,&screenHandle,4) ||
        !rt->readBytes(rt->fillRectGrpCtxPtr_+0x48u,&bpp,4) ||
        !rt->readBytes(rt->fillRectGrpCtxPtr_+0x64u,&drawOp,4) ||
        !rt->readBytes(rt->fillRectGrpCtxPtr_+0x68u,&alpha,4) ||
        !rt->readBytes(rt->fillRectGrpCtxPtr_+0x6cu,&colorRaw,4)) {
        fallback();
        return;
    }
    if (handle==screenHandle || bpp!=0x10u) { done(); return; }
    // Dimensoes/ponteiro iguais aos MC_GRP_GET_FRAME_BUFFER_*.
    uint32_t fbW=0,fbH=0,fbPtr=0;
    if (handle==0) {
        uint32_t w=0,h=0,entry=0;
        if (!rt->readBytes(rt->fillRectScreenWidthPtr_,&w,4) ||
            !rt->readBytes(rt->fillRectScreenHeightPtr_,&h,4) ||
            !rt->readBytes(rt->fillRectFbTablePtr_,&entry,4) || !entry ||
            !rt->readBytes(entry+8u,&fbPtr,4)) {
            fallback();
            return;
        }
        fbW=w&0xffffu;
        fbH=h&0xffffu;
    } else if (handle<=4u) {
        uint32_t entry=0,w=0,h=0;
        if (!rt->readBytes(rt->fillRectFbTablePtr_+handle*4u,&entry,4) ||
            !entry ||
            !rt->readBytes(entry,&w,4) ||
            !rt->readBytes(entry+4u,&h,4) ||
            !rt->readBytes(entry+8u,&fbPtr,4)) {
            fallback();
            return;
        }
        fbW=w&0xffffu;
        fbH=h&0xffffu;
    } else {
        // handle>4: largura/altura/ponteiro 0 no original; o clip
        // zera w/h e nada e desenhado.
        done();
        return;
    }
    const auto plan=destinia_fillrect::clip(
        static_cast<int32_t>(xRaw),static_cast<int32_t>(yRaw),
        static_cast<int32_t>(wRaw),
        static_cast<int32_t>(static_cast<int16_t>(hRaw)),fbW,fbH);
    if (!plan.draws()) { done(); return; }
    if (!fbPtr || fbW>2048u || fbH>2048u ||
        static_cast<uint64_t>(plan.wu)*static_cast<uint32_t>(plan.h)>
            2048u*2048u) {
        fallback();
        return;
    }
    // Destino igual ao original, com a mesma aritmetica de 32 bits.
    const uint32_t first=fbPtr+static_cast<uint32_t>(
        (static_cast<int64_t>(plan.y)*fbW+plan.x)*2);
    const int64_t rowStepBytes=
        (static_cast<int64_t>(plan.wu)+plan.strideRemain)*2;
    const int64_t lastRowOffset=rowStepBytes*(plan.h-1);
    const int64_t minOffset=std::min<int64_t>(0,lastRowOffset);
    const int64_t maxOffset=
        std::max<int64_t>(0,lastRowOffset)+plan.wu*2;
    const uint16_t color=static_cast<uint16_t>(colorRaw);
    const bool alphaMode=(drawOp==1u);
    destinia_fillrect::AlphaScratch scratch;
    // Caminho direto no heap do convidado (o do iPhone): valida a
    // faixa inteira antes de escrever o primeiro pixel.
    if (rt->hasDirectHeap_ && first>=kHeapBase) {
        const int64_t base=static_cast<int64_t>(first-kHeapBase);
        if (base+minOffset>=0 &&
            base+maxOffset<=static_cast<int64_t>(kHeapSize)) {
            uint16_t *dst=reinterpret_cast<uint16_t *>(
                rt->directHeap_.data()+base);
            if (alphaMode)
                destinia_fillrect::fillAlpha(dst,plan,color,alpha,&scratch);
            else
                destinia_fillrect::fillSolid(dst,plan,color);
            if (alphaMode) {
                rt->writeBytes(rt->fillRectAlphaWords_[0],
                               &scratch.a,sizeof(scratch.a));
                rt->writeBytes(rt->fillRectAlphaWords_[1],
                               &scratch.b,sizeof(scratch.b));
                rt->writeBytes(rt->fillRectAlphaWords_[2],
                               &scratch.mixed,sizeof(scratch.mixed));
            }
            done();
            return;
        }
        fallback();
        return;
    }
    // Fora do heap direto (teste no host): linha a linha pela
    // memoria do convidado, com buffer reutilizado.
    if (rt->fillRectScratch_.size()<plan.wu)
        rt->fillRectScratch_.resize(plan.wu);
    for (int32_t row=0;row<plan.h;++row) {
        const uint32_t rowAddr=static_cast<uint32_t>(
            static_cast<int64_t>(first)+rowStepBytes*row);
        uint16_t *buf=rt->fillRectScratch_.data();
        if (alphaMode) {
            if (!rt->readBytes(rowAddr,buf,plan.wu*2u)) {
                rt->fail("Grp_fillRect: leitura do destino falhou");
                return;
            }
            destinia_fillrect::Plan one=plan;
            one.h=1;
            destinia_fillrect::fillAlpha(buf,one,color,alpha,&scratch);
        } else {
            for (uint32_t i=0;i<plan.wu;++i) buf[i]=color;
        }
        if (!rt->writeBytes(rowAddr,buf,plan.wu*2u)) {
            rt->fail("Grp_fillRect: escrita do destino falhou");
            return;
        }
    }
    if (alphaMode) {
        rt->writeBytes(rt->fillRectAlphaWords_[0],
                       &scratch.a,sizeof(scratch.a));
        rt->writeBytes(rt->fillRectAlphaWords_[1],
                       &scratch.b,sizeof(scratch.b));
        rt->writeBytes(rt->fillRectAlphaWords_[2],
                       &scratch.mixed,sizeof(scratch.mixed));
    }
    done();
}


// Build 54: Zlib_inflate (+0xd904) inteiro em nativo.
//
// IO_loadRes (+0xd958) carrega o recurso, reconhece "ZCP\0" +
// u32 comprimido + u32 descomprimido e chama Zlib_inflate(src,
// dst) com structs Mem ([0]=handle [4]=tamanho [8]=dados
// [12]=cursor). Era o custo das travadas de troca de menu,
// golpe critico e inicio/fim de cutscene: DEFLATE emulado num
// quadro so (ate ~8,9 s na ponte da build 53).
//
// Hook na entrada sem remendar: valida cabecalho/tamanhos,
// descomprime com destinia_inflate.h (Adler conferido, tamanho
// exato) e escreve no destino; qualquer desvio cai p/ o corpo
// emulado original sem tocar em nada.
bool ArmImportRuntime::enableNativeInflate(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry=imageBase+0x0000d904u;
    uint16_t op0=0,op1=0;
    uint32_t literal=0,gotOffset=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0xd950u,&literal,sizeof(literal)) ||
        !readBytes(imageBase+0xd954u,&gotOffset,sizeof(gotOffset)) ||
        op0!=0xb510u || op1!=0x4b12u ||
        literal!=0x000367bau || gotOffset!=0x1e8u) {
        error="Zlib_inflate: assinatura Thumb inesperada";
        return false;
    }
    const uc_err e=uc_hook_add(
        uc_,&fastInflateHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastInflate),this,entry,entry);
    if (e!=UC_ERR_OK) {
        error=std::string("Zlib_inflate hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastInflate(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t srcStruct=0,dstStruct=0,lr=0;
    if (!rt->readReg(UC_ARM_REG_R0,srcStruct) ||
        !rt->readReg(UC_ARM_REG_R1,dstStruct) ||
        !rt->readReg(UC_ARM_REG_LR,lr)) {
        ++rt->nativeInflateFallbacks_;
        return;
    }
    auto fallback=[&]() { ++rt->nativeInflateFallbacks_; };
    uint32_t src[4]={},dst[4]={};
    if (!rt->readBytes(srcStruct,src,sizeof(src)) ||
        !rt->readBytes(dstStruct,dst,sizeof(dst))) {
        fallback();
        return;
    }
    // Tamanhos plausiveis e ponteiros de dados presentes.
    if (!src[2] || !dst[2] || src[1]<18u || src[1]>0x1000000u ||
        dst[1]==0 || dst[1]>0x1000000u) {
        fallback();
        return;
    }
    rt->inflateSrc_.resize(src[1]);
    if (!rt->readBytes(src[2],rt->inflateSrc_.data(),src[1])) {
        fallback();
        return;
    }
    const uint8_t *data=rt->inflateSrc_.data();
    if (std::memcmp(data,"ZCP\0",4)!=0) { fallback(); return; }
    const uint32_t comp=data[4]|(data[5]<<8)|(data[6]<<16)|
        (static_cast<uint32_t>(data[7])<<24);
    const uint32_t decomp=data[8]|(data[9]<<8)|(data[10]<<16)|
        (static_cast<uint32_t>(data[11])<<24);
    if (comp!=src[1]-12u || decomp!=dst[1]) { fallback(); return; }
    if (!destinia_inflate::zlibDecompress(
            data+12,comp,decomp,rt->inflateOut_)) {
        fallback();
        return;
    }
    if (!rt->writeBytes(dst[2],rt->inflateOut_.data(),decomp)) {
        rt->fail("Zlib_inflate: escrita do destino falhou");
        return;
    }
    ++rt->nativeInflateCalls_;
    rt->writeReg(UC_ARM_REG_PC,lr);
}

// Build 55: Grp_closeupScreen2 (+0xa788) inteiro em nativo.
//
// Era o custo restante do golpe critico depois da 54 (~890 ms por
// quadro, 3 quadros, medido na ponte): heroHitProc retorna 2 no
// critico, checkMonsterBeaten grava 4 em GameCanvas+0x4862 e o
// GameCanvas_mPaint chama Grp_closeupScreen2(handle, campo+64) --
// zoom de tela cheia 400x240 em 4 quadrantes, inteiro emulado, um
// por quadro enquanto o campo conta 4,3,2,1.
//
// Mesmo desenho das builds 52-54: hook na entrada sem remendar,
// casos cobertos (destinia_closeup.h) executam em C++ no proprio
// framebuffer e voltam pelo LR; fora deles nao toca em nada e o
// corpo emulado roda. bpp != 0x10 e no-op igual ao original.
bool ArmImportRuntime::enableNativeCloseup(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry=imageBase+0x0000a788u;
    uint16_t op0=0,op1=0;
    uint32_t literal=0,gotOffset=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0xa930u,&literal,sizeof(literal)) ||
        !readBytes(imageBase+0xa934u,&gotOffset,sizeof(gotOffset)) ||
        op0!=0xb5f0u || op1!=0x465fu ||
        literal!=0x00039918u || gotOffset!=0x164u) {
        error="Grp_closeupScreen2: assinatura Thumb inesperada";
        return false;
    }
    // add r4,pc em +0xa7ac (pc=+0xa7b0): +0xa7b0+0x39918 = GOT em
    // +0x440c8, mesma base das builds 52/53; slot +0x164 = Grp.
    const uint32_t got=imageBase+0x440c8u;
    auto readSlot=[&](uint32_t offset,uint32_t &out,const char *what) {
        if (!readBytes(got+offset,&out,sizeof(out)) || !out) {
            error=std::string("Grp_closeupScreen2: ponteiro invalido (")+
                  what+")";
            return false;
        }
        return true;
    };
    if (!readSlot(0x164u,closeupGrpCtxPtr_,"Grp") ||
        !readSlot(0x258u,closeupFbTablePtr_,"tabela de framebuffers") ||
        !readSlot(0x24cu,closeupScreenWidthPtr_,"largura da tela") ||
        !readSlot(0x2e0u,closeupScreenHeightPtr_,"altura da tela"))
        return false;
    const uc_err e=uc_hook_add(
        uc_,&fastCloseupHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastCloseup),this,entry,entry);
    if (e!=UC_ERR_OK) {
        error=std::string("Grp_closeupScreen2 hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastCloseup(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t handleRaw=0,zoomRaw=0,lr=0;
    if (!rt->readReg(UC_ARM_REG_R0,handleRaw) ||
        !rt->readReg(UC_ARM_REG_R1,zoomRaw) ||
        !rt->readReg(UC_ARM_REG_LR,lr)) {
        ++rt->nativeCloseupFallbacks_;
        return;
    }
    auto fallback=[&]() { ++rt->nativeCloseupFallbacks_; };
    auto done=[&]() {
        ++rt->nativeCloseupCalls_;
        rt->writeReg(UC_ARM_REG_PC,lr);
    };
    uint32_t bpp=0;
    if (!rt->readBytes(rt->closeupGrpCtxPtr_+0x48u,&bpp,4)) {
        fallback();
        return;
    }
    // Original: bpp != 16 retorna sem tocar em nada.
    if (bpp!=0x10u) { done(); return; }
    const int32_t handle=static_cast<int32_t>(handleRaw);
    const int32_t zoom=static_cast<int32_t>(zoomRaw);
    if (handle<0 || handle>4) { fallback(); return; }
    // Dimensoes/ponteiro iguais aos MC_GRP_GET_FRAME_BUFFER_*.
    int32_t fbW=0,fbH=0;
    uint32_t fbPtr=0;
    {
        uint32_t entry=0,w=0,h=0;
        if (!rt->readBytes(rt->closeupFbTablePtr_+
                           static_cast<uint32_t>(handle)*4u,&entry,4)) {
            fallback();
            return;
        }
        if (handle==0) {
            if (!rt->readBytes(rt->closeupScreenWidthPtr_,&w,4) ||
                !rt->readBytes(rt->closeupScreenHeightPtr_,&h,4)) {
                fallback();
                return;
            }
        } else if (entry) {
            if (!rt->readBytes(entry,&w,4) ||
                !rt->readBytes(entry+4u,&h,4)) {
                fallback();
                return;
            }
        }
        if (entry && !rt->readBytes(entry+8u,&fbPtr,4)) {
            fallback();
            return;
        }
        fbW=static_cast<int32_t>(w);
        fbH=static_cast<int32_t>(h);
    }
    if (!fbPtr || !destinia_closeup::covered(fbW,fbH,zoom)) {
        fallback();
        return;
    }
    const size_t pixels=static_cast<size_t>(fbW)*fbH;
    const uint64_t bytes=static_cast<uint64_t>(pixels)*2u;
    if (rt->hasDirectHeap_ && fbPtr>=kHeapBase &&
        static_cast<uint64_t>(fbPtr)+bytes<=
            static_cast<uint64_t>(kHeapBase)+kHeapSize) {
        uint16_t *fb=reinterpret_cast<uint16_t *>(
            rt->directHeap_.data()+(fbPtr-kHeapBase));
        destinia_closeup::draw(fb,fbW,fbH,zoom);
        done();
        return;
    }
    if (rt->hasDirectHeap_ && fbPtr>=kHeapBase) {
        fallback(); // destino no heap mas regiao fora dele
        return;
    }
    // Fora do heap direto (teste no host): copia a tela, aplica o
    // zoom na copia em ordem e devolve; o resultado e o mesmo do
    // original no lugar, porque as leituras sao da propria tela.
    rt->closeupScratch_.resize(pixels);
    if (!rt->readBytes(fbPtr,rt->closeupScratch_.data(),
                       static_cast<size_t>(bytes))) {
        fallback();
        return;
    }
    destinia_closeup::draw(rt->closeupScratch_.data(),fbW,fbH,zoom);
    if (!rt->writeBytes(fbPtr,rt->closeupScratch_.data(),
                        static_cast<size_t>(bytes))) {
        rt->fail("Grp_closeupScreen2: escrita do destino falhou");
        return;
    }
    done();
}

// Build 60: viewport larga sem barras pretas, igual ao host_zoom
// do PC (800x480 la; aqui W x 240 na proporcao da tela do iPhone,
// ~520x240). O jogo recebe a largura maior no initGame e renderiza
// mais mundo nas laterais; HUD/menus/hitboxes sao recalculados pelo
// proprio jogo a partir de mainScreenWidth, como no PC. O que o PC
// precisou corrigir por fora, espelhado aqui:
//  - mapa menor que a viewport: camera centrada por eixo
//    (Game+18552/18554 int16; curMapData+0/+2 = tiles 16px), nos 16
//    pontos de escrita de camera verificados no PC (APK 1.0.6,
//    simbolos conferidos no elf_probe);
//  - tile fora do mapa desenhado por Map_drawBuff (0x19308): x
//    jogado p/ 0x4000 e o clipping (nativo ou emulado) descarta,
//    sem faixa duplicada;
//  - margem fora do mapa pintada de cinza medio 0x8410 antes dos
//    tiles (chuva/efeitos desenhados antes nao vazam p/ a faixa).
// Com largura 400 nada disto instala e o quadro e o da build 59.
void ArmImportRuntime::setScreenWidth(uint32_t width) {
    if (width < 400) width = 400;
    if (width > 640) width = 640;
    if (width % 2 != 0) ++width;
    screenWidth_ = width;
}

bool ArmImportRuntime::enableWideViewport(
    uint32_t imageBase, std::string &error) {
    wideImageBase_ = imageBase;
    if (screenWidth_ <= 400) return true; // original: sem hooks
    // Mesmos 16 PCs de conclusao de STRH de camera do host_zoom.
    static const uint32_t kCameraWriterPCs[] = {
        0x11b96,0x11bc8,0x14e64,0x14eb8,0x14ee4,0x14f0c,0x14f7a,0x14f8e,
        0x19666,0x1966e,0x19d32,0x19d3c,0x1e3aa,0x1e3ac,0x1f92e,0x1f94c};
    auto addHook = [&](uint32_t offset, void *fn, const char *what) {
        uc_hook hook = 0;
        const uc_err e = uc_hook_add(
            uc_, &hook, UC_HOOK_CODE,
            reinterpret_cast<void *>(fn), this,
            imageBase + offset, imageBase + offset);
        if (e != UC_ERR_OK) {
            error = std::string("Viewport larga: hook ") + what +
                    ": " + uc_strerror(e);
            return false;
        }
        wideHooks_.push_back(hook);
        return true;
    };
    for (uint32_t pc : kCameraWriterPCs) {
        if (!addHook(pc, reinterpret_cast<void *>(onWideCameraWrite),
                     "camera"))
            return false;
    }
    // Tiles: Grp_drawClipWImageP 0xbb90 e Grp_drawSimpleClipWImageP
    // 0xb4bc (entradas; os hooks nativos das builds 53/59 coexistem:
    // todos rodam antes da 1a instrucao, em qualquer ordem o tile
    // fora do mapa cai no clipping com x=0x4000).
    if (!addHook(0xbb90u, reinterpret_cast<void *>(onWideMapEdge),
                 "drawClip") ||
        !addHook(0xb4bcu, reinterpret_cast<void *>(onWideMapEdge),
                 "simpleClip") ||
        !addHook(0x19308u, reinterpret_cast<void *>(onWideMapClear),
                 "Map_drawBuff"))
        return false;
    return true;
}

// Build 62: coleta automatica de ouro com raio maximo. Espelho do
// LootQolRuntime do PC (common/loot_qol_runtime.h, APK 1.0.6
// verificado), so ouro e sem a parte visual/materiais:
//  - a cada 4 quadros, antes do jniRun, se houver ouro ativo no
//    mapa chama GameCanvas_mKeyPressed(6), o caminho original de
//    coleta, com autoGoldTarget_ marcando o alvo;
//  - guarda em 0x12444 (checagem "drop coletavel": ativo e
//    |dx|,|dy| <= 19): durante a coleta automatica devolve 1 so
//    pro alvo e 0 pros outros, sem olhar distancia — e isso que
//    faz o raio ser o mapa inteiro em vez dos 19 px nativos;
//  - guardas em 0x209e4/0x208d2 cortam a cauda de NPC/ataque e o
//    efeito colateral de auto-target, igual ao PC;
//  - suspensa fora de gameplay (canvas != GameCanvas, modo
//    Game+0x4854 != 0) e com Game+0x4866 != 0, igual ao PC;
//  - tentativa sem coleta espera 32 quadros naquele slot.
// Nao escreve no save: quem credita o ouro e o codigo original.
bool ArmImportRuntime::enableAutoGold(
    uint32_t imageBase, uint32_t gameAddress,
    uint32_t canvasAddress, uint32_t pressAddress,
    std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress || !pressAddress) {
        error = "Autoloot: simbolos Game/GameCanvas/mKeyPressed ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Autoloot: layout ARM incompativel (Game)";
        return false;
    }
    autoGoldBase_ = imageBase;
    autoGoldGame_ = gameAddress;
    autoGoldCanvas_ = canvasAddress;
    autoGoldPress_ = pressAddress;
    for (uint32_t offset : {0x12444u, 0x209e4u, 0x208d2u}) {
        uc_hook hook = 0;
        const uc_err e = uc_hook_add(
            uc_, &hook, UC_HOOK_CODE,
            reinterpret_cast<void *>(onAutoGoldGuard), this,
            imageBase + offset, imageBase + offset);
        if (e != UC_ERR_OK) {
            error = std::string("Autoloot: hook guarda: ") +
                    uc_strerror(e);
            return false;
        }
        autoGoldHooks_.push_back(hook);
    }
    return true;
}

void ArmImportRuntime::onAutoGoldGuard(
    uc_engine *, uint64_t pc, uint32_t, void *data) {
    auto &self = *static_cast<ArmImportRuntime *>(data);
    if (self.autoGoldTarget_ < 0) return;
    const uint32_t offset =
        static_cast<uint32_t>(pc) - self.autoGoldBase_;
    if (offset == 0x12444u) {
        uint32_t lr = 0, index = 0;
        if (!self.readReg(UC_ARM_REG_LR, lr) ||
            !self.readReg(UC_ARM_REG_R0, index))
            return;
        if ((lr & ~1u) != self.autoGoldBase_ + 0x208f4u) return;
        self.writeReg(UC_ARM_REG_R0,
                      static_cast<int>(index) == self.autoGoldTarget_
                          ? 1u : 0u);
        self.writeReg(UC_ARM_REG_PC, lr);
    } else if (offset == 0x209e4u) {
        // Sem cauda de NPC/ataque na coleta automatica.
        self.writeReg(UC_ARM_REG_PC,
                      (self.autoGoldBase_ + 0x2019cu) | 1u);
    } else if (offset == 0x208d2u) {
        // Sem efeito colateral de auto-target.
        self.writeReg(UC_ARM_REG_PC,
                      (self.autoGoldBase_ + 0x208e2u) | 1u);
    }
}

bool ArmImportRuntime::collectAutoGold(
    uint32_t frameNumber, std::string &error) {
    if (!autoGoldPress_ || frameNumber % 4 != 0) return true;
    // Gameplay de verdade, igual ao PC: canvas atual e o
    // GameCanvas, modo 0 e Game+0x4866 zerado (pausa/menus/
    // transicoes suspendem).
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(autoGoldBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) ||
        canvas != autoGoldCanvas_ ||
        !readBytes(autoGoldGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(autoGoldGame_ + 0x4866u, &busy, 2) || busy != 0)
        return true;
    std::array<destinia_autogold::DropInfo, 20> drops{};
    for (int i = 0; i < 20; ++i) {
        int8_t active = 0;
        uint16_t type = 0, id = 0;
        const uint32_t record =
            autoGoldGame_ + 0x3e90u + static_cast<uint32_t>(i) * 60u;
        if (!readBytes(autoGoldGame_ + 0x3e76u +
                           static_cast<uint32_t>(i),
                       &active, 1) ||
            !readBytes(record + 48u, &type, 2) ||
            !readBytes(record + 50u, &id, 2))
            return true;
        drops[static_cast<size_t>(i)] = {active > 0, type, id};
    }
    const int target = destinia_autogold::pickTarget(
        frameNumber, drops, autoGoldRetryAfter_,
        autoGoldLastTarget_);
    if (target < 0) return true;
    autoGoldLastTarget_ = target;
    autoGoldTarget_ = target;
    lastError_.clear();
    bool configured =
        writeReg(UC_ARM_REG_R0, 6) &&
        writeReg(UC_ARM_REG_R1, 0) &&
        writeReg(UC_ARM_REG_R2, 0) &&
        writeReg(UC_ARM_REG_R3, 0) &&
        writeReg(UC_ARM_REG_SP, 0x7f01ffc0) &&
        writeReg(UC_ARM_REG_LR, kReturn);
    uc_err e = UC_ERR_OK;
    if (configured)
        e = uc_emu_start(uc_, autoGoldPress_, kReturn, 5000000, 0);
    autoGoldTarget_ = -1;
    if (!configured) {
        error = "Autoloot: nao inicializou registradores ARM32";
        return false;
    }
    if (!lastError_.empty()) {
        error = "Autoloot: " + lastError_;
        return false;
    }
    uint32_t pc = 0;
    if (e != UC_ERR_OK || !readReg(UC_ARM_REG_PC, pc) || pc != kReturn) {
        error = std::string("Autoloot: coleta nao retornou (") +
                uc_strerror(e) + ")";
        return false;
    }
    int8_t activeAfter = 0;
    if (readBytes(autoGoldGame_ + 0x3e76u +
                      static_cast<uint32_t>(target),
                  &activeAfter, 1)) {
        if (activeAfter > 0)
            autoGoldRetryAfter_[static_cast<size_t>(target)] =
                frameNumber + 32u;
        else {
            autoGoldRetryAfter_[static_cast<size_t>(target)] = 0;
            ++autoGoldCollections_;
        }
    }
    return true;
}


// Build 65: auto-pocao inteligente opcional, igual ao PC
// (common/auto_potion_native.h da 0.17.4 + regra da 0.11):
//  - PV abaixo do limiar (35% padrao) usa pocao vermelha da bolsa,
//    PM abaixo (25%) usa a azul; menor frasco primeiro;
//  - o uso e o caminho original: o atalho rapido atual
//    (Game+0x4a90+10*grupo, grupo em Game+0x4a8c) e apontado
//    temporariamente p/ a pocao (0x4000|id), _pressedQuickSlot(0)
//    roda no ARM, o atalho e restaurado e conferido, e o consumo so
//    conta se a quantidade na bolsa caiu exatamente 1 — quem
//    consome, cura (gradual) e grava e o codigo original;
//  - suspensa fora de gameplay (canvas != GameCanvas, modo
//    Game+0x4854 != 0, Game+0x4866 != 0: pausa/menus/transicoes),
//    morto nao usa, cheio nao usa, tentativa espera 60 quadros;
//  - erro de acesso (bolsa/grupo/tabela fora do esperado) desliga o
//    recurso com aviso, igual ao PC; restauracao do atalho nao
//    conferida e fatal (nunca seguir com atalho temporario).
// Nao escreve no save: so o atalho temporario, restaurado sempre.
bool ArmImportRuntime::enableAutoPotion(
    uint32_t imageBase, uint32_t gameAddress,
    uint32_t canvasAddress, uint32_t quickSlotAddress,
    std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress ||
        !quickSlotAddress) {
        error = "Auto-pocao: simbolos Game/GameCanvas/"
                "_pressedQuickSlot ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Auto-pocao: layout ARM incompativel (Game)";
        return false;
    }
    autoPotionBase_ = imageBase;
    autoPotionGame_ = gameAddress;
    autoPotionCanvas_ = canvasAddress;
    autoPotionQuickSlot_ = quickSlotAddress;
    return true;
}

void ArmImportRuntime::setAutoPotionConfig(bool enabled,
                                           int hpThreshold,
                                           int mpThreshold) {
    autoPotion_.config.enabled = enabled;
    autoPotion_.config.hpThreshold =
        destinia_autopotion::clampThreshold(hpThreshold);
    autoPotion_.config.mpThreshold =
        destinia_autopotion::clampThreshold(mpThreshold);
}

bool ArmImportRuntime::loadPotionTable() {
    if (potionTableTried_) return !potionTable_.empty();
    potionTableTried_ = true;
    if (assetsRoot_.empty()) return false;
    const auto source =
        std::filesystem::path(assetsRoot_) / "item_en.gdt";
    std::ifstream stream(source, std::ios::binary | std::ios::ate);
    if (!stream) return false;
    const auto length = stream.tellg();
    if (length != static_cast<std::streamoff>(158u * 166u))
        return false;
    potionTable_.assign(static_cast<size_t>(length), 0);
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char *>(potionTable_.data()),
                     length)) {
        potionTable_.clear();
        return false;
    }
    return true;
}

int ArmImportRuntime::useNativePotion(int type) {
    using namespace destinia_autopotion;
    if (!loadPotionTable()) return 2;
    uint16_t group = 0;
    if (!readBytes(autoPotionGame_ + 0x4a8cu, &group, 2) || group > 4)
        return 2;
    // Bolsas: 4 bases de 0x92, contagem u16 + registros de 6 bytes
    // (kind/id/qty), igual a leitura do PC.
    std::vector<BagRecord> records;
    for (uint32_t bag = 0; bag < 4; ++bag) {
        const uint32_t base = autoPotionGame_ + 0x433cu + bag * 0x92u;
        uint16_t count = 0;
        if (!readBytes(base, &count, 2) || count > 24) return 2;
        for (uint32_t slot = 0; slot < count; ++slot) {
            uint16_t kind = 0, id = 0, qty = 0;
            const uint32_t record = base + 2u + 6u * slot;
            if (!readBytes(record, &kind, 2) ||
                !readBytes(record + 2u, &id, 2) ||
                !readBytes(record + 4u, &qty, 2))
                return 2;
            records.push_back({kind, id, qty});
        }
    }
    const int chosen = choosePotionId(records, potionTable_, type);
    if (chosen < 0) return 1; // sem pocao valida: espera e tenta depois
    auto totalQty = [&]() -> int64_t {
        int64_t total = 0;
        for (uint32_t bag = 0; bag < 4; ++bag) {
            const uint32_t base =
                autoPotionGame_ + 0x433cu + bag * 0x92u;
            uint16_t count = 0;
            if (!readBytes(base, &count, 2) || count > 24) return -1;
            for (uint32_t slot = 0; slot < count; ++slot) {
                uint16_t kind = 0, id = 0, qty = 0;
                const uint32_t record = base + 2u + 6u * slot;
                if (!readBytes(record, &kind, 2) ||
                    !readBytes(record + 2u, &id, 2) ||
                    !readBytes(record + 4u, &qty, 2))
                    return -1;
                if (kind == 1 && id == chosen) total += qty;
            }
        }
        return total;
    };
    const int64_t before = totalQty();
    if (before <= 0) return 2;
    const uint32_t slot = autoPotionGame_ + 0x4a90u + 10u * group;
    uint16_t oldShortcut = 0;
    if (!readBytes(slot, &oldShortcut, 2)) return 2;
    auto restore = [&]() {
        uint16_t back = 0;
        return writeBytes(slot, &oldShortcut, 2) &&
               readBytes(slot, &back, 2) && back == oldShortcut;
    };
    const uint16_t temporary =
        static_cast<uint16_t>(0x4000u | static_cast<uint32_t>(chosen));
    if (!writeBytes(slot, &temporary, 2)) {
        if (!restore()) return 3;
        return 2;
    }
    lastError_.clear();
    const bool configured =
        writeReg(UC_ARM_REG_R0, 0) && writeReg(UC_ARM_REG_R1, 0) &&
        writeReg(UC_ARM_REG_R2, 0) && writeReg(UC_ARM_REG_R3, 0) &&
        writeReg(UC_ARM_REG_SP, 0x7f01ffc0) &&
        writeReg(UC_ARM_REG_LR, kReturn);
    uc_err e = UC_ERR_OK;
    if (configured)
        e = uc_emu_start(uc_, autoPotionQuickSlot_, kReturn,
                         5000000, 0);
    uint32_t pc = 0;
    const bool invoked = configured && e == UC_ERR_OK &&
                         lastError_.empty() &&
                         readReg(UC_ARM_REG_PC, pc) && pc == kReturn;
    if (!restore()) return 3;
    if (!invoked) return 2;
    const int64_t after = totalQty();
    if (after < 0) return 2;
    // So conta como uso se a bolsa caiu exatamente 1 (o jogo pode
    // recusar pelo intervalo nativo entre usos: espera 60 quadros).
    return before == after + 1 ? 0 : 1;
}

bool ArmImportRuntime::updateAutoPotion(std::string &error) {
    using namespace destinia_autopotion;
    autoPotion_.tick();
    autoPotionGameplay_ = false;
    if (!autoPotionQuickSlot_ || !autoPotion_.config.enabled)
        return true;
    // Gameplay de verdade, igual ao autoloot e ao PC: pausa, menus,
    // transicoes e cenas nao gastam pocao.
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(autoPotionBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) ||
        canvas != autoPotionCanvas_ ||
        !readBytes(autoPotionGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(autoPotionGame_ + 0x4866u, &busy, 2) || busy != 0)
        return true;
    // Campos que o proprio jogo usa (conferidos no PC 0.17.4):
    // PM atual/maximo em 0x48f2/0x48f6, PV atual/maximo em
    // 0x48f4/0x48f8 (o maximo que _pressedQuickSlot consulta).
    int16_t curMp = 0, curHp = 0, maxMp = 0, maxHp = 0;
    if (!readBytes(autoPotionGame_ + 0x48f2u, &curMp, 2) ||
        !readBytes(autoPotionGame_ + 0x48f4u, &curHp, 2) ||
        !readBytes(autoPotionGame_ + 0x48f6u, &maxMp, 2) ||
        !readBytes(autoPotionGame_ + 0x48f8u, &maxHp, 2))
        return true;
    if (curHp <= 0) return true; // morto nao usa pocao
    autoPotionGameplay_ = true;
    const int current[2] = {curHp, curMp};
    const int maximum[2] = {maxHp, maxMp};
    const int threshold[2] = {autoPotion_.config.hpThreshold,
                              autoPotion_.config.mpThreshold};
    for (int type = 0; type < 2; ++type) {
        if (!autoPotion_.ready(type)) continue;
        if (!belowThreshold(current[type], maximum[type],
                            threshold[type]))
            continue;
        autoPotion_.attempted(type);
        const int result = useNativePotion(type);
        if (result == 0) {
            autoPotion_.consumed(type);
        } else if (result == 3) {
            error = "Auto-pocao: restauracao do atalho nao "
                    "confirmada";
            return false;
        } else if (result == 2) {
            autoPotion_.disabledByError();
            break;
        }
        // result == 1: sem pocao ou recusado pelo jogo; a espera
        // de 60 quadros ja esta armada.
    }
    return true;
}

// Indicador/aviso no framebuffer ja pronto (depois do jniRun): custo
// de poucos pixels, so em gameplay com o recurso ligado ou com aviso
// ativo. Nada de UI moderna sobre o jogo.
void ArmImportRuntime::paintAutoPotionHud(
    std::vector<uint8_t> &frameBuffer) {
    using namespace destinia_autopotion;
    if (frameBuffer.size() !=
        static_cast<size_t>(screenWidth_) * 240u * 2u)
        return;
    const int width = static_cast<int>(screenWidth_);
    if (autoPotion_.config.enabled && autoPotionGameplay_)
        paintIndicator565(frameBuffer.data(), width, 240);
    if (autoPotion_.noticeTimer > 0 && autoPotionGameplay_)
        paintNotice565(frameBuffer.data(), width, 240,
                       autoPotion_.noticeType);
}

namespace {
// Build 71: data local de hoje (definida junto das bounties).
void bountyToday(int &year, int &month, int &day);
} // namespace

// Build 66: rastreador de missao. So leitura: contagem de missoes
// ativas (Game+0x7494, u16) e o primeiro registro valido do array
// (Game+0x4b54, passo 176; layout mapeado na desmontagem u5).
// Nao escreve na memoria nem no save. Fora de gameplay (canvas,
// modo Game+0x4854, Game+0x4866 — mesmo gate do autoloot e da
// auto-pocao) a caixa some; a releitura e 1x a cada 16 quadros e
// a pintura usa o cache, entao o custo por quadro e so a caixa.
bool ArmImportRuntime::enableQuestTracker(
    uint32_t imageBase, uint32_t gameAddress, uint32_t canvasAddress,
    std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Rastreador de missao: simbolos Game/GameCanvas "
                "ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Rastreador de missao: layout ARM incompativel (Game)";
        return false;
    }
    questBase_ = imageBase;
    questGame_ = gameAddress;
    questCanvas_ = canvasAddress;
    return true;
}

void ArmImportRuntime::updateQuestTracker(uint32_t frameNumber) {
    questGameplay_ = false;
    if (!questGame_ || !questTrackerEnabled_) return;
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(questBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) || canvas != questCanvas_ ||
        !readBytes(questGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(questGame_ + 0x4866u, &busy, 2) || busy != 0) {
        // Fora de gameplay: forca releitura no 1o quadro de volta
        // (revisao Codex: nada de missao velha por ate 1 s).
        questLastRefresh_ = 0xffffffffu;
        return;
    }
    questGameplay_ = true;
    if (questLastRefresh_ != 0xffffffffu &&
        frameNumber >= questLastRefresh_ &&
        frameNumber - questLastRefresh_ <
            static_cast<uint32_t>(destinia_quest::kRefreshFrames))
        return; // cache fresco (com ou sem missao): so pinta
    questLastRefresh_ = frameNumber;
    uint16_t count = 0;
    if (!readBytes(questGame_ + destinia_quest::kActiveCountOffset,
                   &count, 2) ||
        count > destinia_quest::kMaxSlots) {
        questLines_ = destinia_quest::Lines{};
        return;
    }
    destinia_quest::Lines found;
    for (uint16_t slot = 0; slot < count; ++slot) {
        std::array<uint8_t, destinia_quest::kRecordStep> record{};
        if (!readBytes(questGame_ +
                           destinia_quest::kRecordBaseOffset +
                           slot * destinia_quest::kRecordStep,
                       record.data(),
                       static_cast<uint32_t>(record.size())))
            break;
        found = destinia_quest::linesFromRecord(record.data());
        if (found.valid) break;
    }
    questLines_ = found;
    // Build 71: progresso das bounties gravado entre quadros
    // (1x/s, so se mudou) e contrato prioritario no rastreador
    // quando nao ha missao original ativa (espirito do PC, onde o
    // tracker mostra o contrato de bounty).
    bountyFlushDirty();
    if (!questLines_.valid && bountyAvailable() &&
        bountyBookLoaded_ && !bountyBookBroken_) {
        uint16_t slot = 0;
        if (readBytes(questGame_ + 0x4886u, &slot, 2) && slot <= 9 &&
            bountyBook_.present[slot]) {
            int year = 0, month = 0, day = 0;
            bountyToday(year, month, day);
            if (bountyBook_.days[slot].dateKey ==
                destinia_bounty::dateKeyOf(year, month, day)) {
                std::string title, objective;
                if (destinia_bounty::trackerLines(
                        bountyBook_.days[slot], title, objective)) {
                    questLines_.valid = true;
                    questLines_.title = destinia_quest::sanitize(
                        title.c_str(), destinia_quest::kTitleMax);
                    questLines_.objective =
                        destinia_quest::sanitize(
                            objective.c_str(),
                            destinia_quest::kObjectiveMax);
                }
            }
        }
    }
}

void ArmImportRuntime::paintQuestTrackerHud(
    std::vector<uint8_t> &frameBuffer) {
    if (!questTrackerEnabled_ || !questGameplay_) return;
    if (frameBuffer.size() !=
        static_cast<size_t>(screenWidth_) * 240u * 2u)
        return;
    destinia_quest::paintTracker565(
        frameBuffer.data(), static_cast<int>(screenWidth_), 240,
        questLines_);
}

// Build 67: teleporte (cidades gratis + chefes com custo do PC),
// executado entre quadros pelo caminho original Map_loadData, igual
// ao Mago dos Bosses do PC (host/main.cpp: teleport = Map_loadData,
// getGold/setGold = getMyGold/setMyGold). Restricoes: so de cidade
// segura (area 0, mapas 61-65) e em gameplay de verdade (canvas,
// modo Game+0x4854, Game+0x4866 — mesmo gate do autoloot e da
// auto-pocao), vivo; qualquer bloqueio cancela sem cobrar e avisa
// no HUD. Ouro cobrado so depois do Map_loadData retornar certo,
// com conferencia do saldo; se a cobranca nao conferir, avisa sem
// desfazer o teleporte (o jogo ja trocou de mapa). Nada escreve no
// save: quem grava posicao/ouro e o codigo original.
bool ArmImportRuntime::enableTeleport(
    uint32_t imageBase, uint32_t gameAddress, uint32_t canvasAddress,
    uint32_t mapLoadDataAddress, uint32_t getGoldAddress,
    uint32_t setGoldAddress, std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Teleporte: simbolos Game/GameCanvas ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Teleporte: layout ARM incompativel (Game)";
        return false;
    }
    teleportBase_ = imageBase;
    teleportGame_ = gameAddress;
    teleportCanvas_ = canvasAddress;
    // Map_loadData/getMyGold/setMyGold ausentes nao derrubam o jogo:
    // teleportAvailable() fica falso e a tela avisa indisponivel.
    teleportLoad_ = mapLoadDataAddress;
    teleportGetGold_ = getGoldAddress;
    teleportSetGold_ = setGoldAddress;
    return true;
}

bool ArmImportRuntime::invokeArm(uint32_t address, uint32_t a0,
                                 uint32_t a1, uint32_t a2,
                                 uint32_t &result) {
    if (!address) return false;
    lastError_.clear();
    const bool configured =
        writeReg(UC_ARM_REG_R0, a0) && writeReg(UC_ARM_REG_R1, a1) &&
        writeReg(UC_ARM_REG_R2, a2) && writeReg(UC_ARM_REG_R3, 0) &&
        writeReg(UC_ARM_REG_SP, 0x7f01ffc0) &&
        writeReg(UC_ARM_REG_LR, kReturn);
    if (!configured) return false;
    // Carregar mapa descomprime recursos: teto folgado de 30 s,
    // igual ao espirito do jniRun (60 s); no quadro normal nada
    // disso roda.
    const uc_err e =
        uc_emu_start(uc_, address, kReturn, 30000000, 0);
    uint32_t pc = 0;
    if (e != UC_ERR_OK || !lastError_.empty() ||
        !readReg(UC_ARM_REG_PC, pc) || pc != kReturn)
        return false;
    return readReg(UC_ARM_REG_R0, result);
}

void ArmImportRuntime::teleportState(int &area, int &map, int &gold) {
    area = -1;
    map = -1;
    gold = -1;
    if (!teleportGame_) return;
    uint16_t currentArea = 0, currentMap = 0;
    if (readBytes(teleportGame_ + 0x4870u, &currentArea, 2) &&
        readBytes(teleportGame_ + 0x4872u, &currentMap, 2)) {
        area = currentArea;
        map = currentMap;
    }
    uint32_t balance = 0;
    if (invokeArm(teleportGetGold_, 0, 0, 0, balance) &&
        balance <= 0x7fffffffu)
        gold = static_cast<int>(balance);
}

void ArmImportRuntime::updateTeleport() {
    teleportNotice_.tick();
    teleportGameplay_ = false;
    if (!teleportGame_) return;
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    const bool gameplay =
        readBytes(teleportBase_ + 0x44240u, &canvasPtr, 4) &&
        readBytes(canvasPtr, &canvas, 4) &&
        canvas == teleportCanvas_ &&
        readBytes(teleportGame_ + 0x4854u, &mode, 2) && mode == 0 &&
        readBytes(teleportGame_ + 0x4866u, &busy, 2) && busy == 0;
    teleportGameplay_ = gameplay;
    if (teleportPending_ < 0) return;
    const int index = teleportPending_;
    teleportPending_ = -1;
    auto fail = [this](const char *text) {
        teleportNotice_.startText(text, false);
    };
    if (!teleportAvailable()) {
        fail("TELEPORTE INDISPONIVEL");
        return;
    }
    if (!gameplay) {
        fail("TELEPORTE: AGUARDE O JOGO");
        return;
    }
    int16_t curHp = 0;
    if (!readBytes(teleportGame_ + 0x48f4u, &curHp, 2) || curHp <= 0) {
        fail("TELEPORTE: PERSONAGEM MORTO");
        return;
    }
    int area = -1, map = -1, gold = -1;
    teleportState(area, map, gold);
    const destinia_teleport::State state{area, map, gold, true};
    const destinia_teleport::Reason reason =
        destinia_teleport::canTeleport(state, index);
    if (reason != destinia_teleport::Reason::ok) {
        fail(destinia_teleport::reasonText(reason));
        return;
    }
    const destinia_teleport::Destination *dest =
        destinia_teleport::destinationAt(index);
    uint32_t ignored = 0;
    if (!invokeArm(teleportLoad_,
                   static_cast<uint32_t>(dest->area),
                   static_cast<uint32_t>(dest->map),
                   static_cast<uint32_t>(dest->entry), ignored)) {
        fail("TELEPORTE FALHOU");
        return;
    }
    ++teleportCount_;
    if (dest->cost > 0) {
        uint32_t after = 0;
        const bool charged =
            invokeArm(teleportSetGold_,
                      static_cast<uint32_t>(gold - dest->cost), 0, 0,
                      ignored) &&
            invokeArm(teleportGetGold_, 0, 0, 0, after) &&
            after == static_cast<uint32_t>(gold - dest->cost);
        if (!charged) {
            fail("TELEPORTE OK - COBRANCA FALHOU");
            return;
        }
    }
    teleportNotice_.start(index, true);
}

void ArmImportRuntime::paintTeleportHud(
    std::vector<uint8_t> &frameBuffer) {
    if (!teleportGameplay_ || teleportNotice_.frames <= 0) return;
    if (frameBuffer.size() !=
        static_cast<size_t>(screenWidth_) * 240u * 2u)
        return;
    destinia_teleport::paintNotice(
        frameBuffer.data(), frameBuffer.size(),
        static_cast<int>(screenWidth_), 240, teleportNotice_);
}


// Build 69: bau compartilhado entre personagens (48 slots), regra do
// PC (common/shared_stash*.h da 0.17.4: 2 paginas de 24, acessivel a
// qualquer momento, sidecar shared-stash-v1.txt atomico sem tocar o
// save binario, cor de raridade). No iOS a transferencia e uma
// transacao na fila do jogo, com a tela BAU aberta e o jogo pausado:
//
//   1. snapshot do save pelo sistema da build 64 (label
//      antes-do-bau) antes da 1a transferencia da sessao, e copia
//      .bak do sidecar antes de cada escrita dele;
//   2. estado relido na hora e item exato conferido (kind/id/qty +
//      20 bytes do equipamento); equipado, bau cheio, mochila cheia
//      e item ambiguo nao transferem;
//   3. DEPOSITO grava o bau (atomico, com checksum) ANTES de tirar
//      da bolsa; depois compacta a bolsa, desativa o pool, confere
//      a memoria e chama o GameCanvas_SaveGame original (o save
//      seguro da Fase 3 publica). Falha em qualquer passo: rollback
//      da memoria e do sidecar. Se o app morrer entre o sidecar e o
//      save, o item duplica — nunca some.
//   4. RETIRADA poe na bolsa (pool livre recebe os 20 bytes crus,
//      consumivel funde na pilha igual ou registro novo na bolsa de
//      origem), confere, SaveGame original, e SO DEPOIS tira do bau
//      e regrava o sidecar. Se o app morrer entre o save e o
//      sidecar, duplica — nunca some.
//
// O equipamento guardado e sem perda (20 bytes crus do pool), entao
// retirar em outro personagem devolve o item identico. Nada aqui
// roda no caminho do quadro: estado/transferencia so acontecem com
// a tela aberta, entre quadros, igual ao teleporte da 67.
namespace {
constexpr uint32_t kStashBagsOffset = 0x433cu;
constexpr uint32_t kStashBagStep = 0x92u;
constexpr uint32_t kStashPoolFlags = 0x2e0cu;
constexpr uint32_t kStashPoolData = 0x2ed6u;
constexpr uint32_t kStashEquipped = 0x4584u;

std::string stashItemName(const std::vector<uint8_t> &table, int id) {
    if (table.size() != 158u * 166u || id < 0 || id >= 158) return "";
    const size_t at = static_cast<size_t>(id) * 166u + 14u;
    std::string name;
    for (size_t i = 0; i < 32 && at + i < table.size(); ++i) {
        const char c = static_cast<char>(table[at + i]);
        if (c == '\0') break;
        if (c >= 'a' && c <= 'z')
            name += static_cast<char>(c - 'a' + 'A');
        else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                 c == ' ' || c == '-' || c == '/' || c == '(' ||
                 c == ')' || c == '+' || c == '.')
            name += c;
        else
            name += ' ';
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    return name;
}
} // namespace

bool ArmImportRuntime::enableStash(uint32_t imageBase,
                                   uint32_t gameAddress,
                                   uint32_t canvasAddress,
                                   uint32_t saveGameAddress,
                                   std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Bau: simbolos Game/GameCanvas ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Bau: layout ARM incompativel (Game)";
        return false;
    }
    stashBase_ = imageBase;
    stashGame_ = gameAddress;
    stashCanvas_ = canvasAddress;
    // GameCanvas_SaveGame ausente nao derruba o jogo: o bau fica
    // indisponivel e a tela avisa (sem SaveGame nao ha transacao
    // segura, entao nao transfere nada).
    stashSaveGame_ = saveGameAddress;
    return true;
}

std::filesystem::path ArmImportRuntime::stashSaveDir() const {
    const char *home = std::getenv("HOME");
    if (!home || !*home) return {};
    return std::filesystem::path(home) / "Documents" / "Destinia";
}

bool ArmImportRuntime::stashGate(std::string &reason, uint16_t &slot) {
    slot = 0;
    if (!stashGame_ || !stashSaveGame_) {
        reason = "BAU INDISPONIVEL NESTA BUILD";
        return false;
    }
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(stashBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) || canvas != stashCanvas_ ||
        !readBytes(stashGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(stashGame_ + 0x4866u, &busy, 2) || busy != 0) {
        reason = "ABRA O BAU DURANTE O JOGO";
        return false;
    }
    int16_t curHp = 0;
    if (!readBytes(stashGame_ + 0x48f4u, &curHp, 2) || curHp <= 0) {
        reason = "PERSONAGEM MORTO";
        return false;
    }
    if (!readBytes(stashGame_ + 0x4886u, &slot, 2) || slot > 9) {
        reason = "PERSONAGEM NAO CARREGADO";
        return false;
    }
    return true;
}

bool ArmImportRuntime::stashReadBags(destinia_stash::State &state,
                                     std::string &error) {
    using namespace destinia_stash;
    std::set<int> equippedPools;
    for (int worn = 0; worn < 6; ++worn) {
        uint32_t pointer = 0;
        if (!readBytes(stashGame_ + kStashEquipped + 4u * worn,
                       &pointer, 4))
            continue;
        const uint32_t poolBase = stashGame_ + kStashPoolData;
        if (pointer >= poolBase &&
            pointer < poolBase + kPoolSize * 20u &&
            (pointer - poolBase) % 20u == 0)
            equippedPools.insert(
                static_cast<int>((pointer - poolBase) / 20u));
    }
    std::map<int, int> poolRefs;
    struct Raw { int bag, slot, kind, id, qty; };
    std::vector<Raw> raw;
    for (int bag = 0; bag < kBags; ++bag) {
        const uint32_t base =
            stashGame_ + kStashBagsOffset + bag * kStashBagStep;
        uint16_t count = 0;
        if (!readBytes(base, &count, 2) || count > kBagSlots) {
            error = "MOCHILA ILEGIVEL";
            return false;
        }
        for (int slot = 0; slot < count; ++slot) {
            uint16_t kind = 0, id = 0, qty = 0;
            const uint32_t record = base + 2u + 6u * slot;
            if (!readBytes(record, &kind, 2) ||
                !readBytes(record + 2u, &id, 2) ||
                !readBytes(record + 4u, &qty, 2)) {
                error = "MOCHILA ILEGIVEL";
                return false;
            }
            if (qty == 0) continue; // registro morto, igual ao PC
            raw.push_back({bag, slot, kind, id, qty});
            if (kind == 0) ++poolRefs[id];
        }
    }
    loadPotionTable();
    for (const Raw &r : raw) {
        Item item;
        item.kind = r.kind;
        item.id = r.id;
        item.qty = r.qty;
        item.bag = r.bag;
        if (r.kind == 0) {
            item.qty = 1;
            uint8_t active = 0;
            if (r.id >= kPoolSize ||
                !readBytes(stashGame_ + kStashPoolFlags + r.id, &active,
                           1) ||
                active == 0 ||
                !readBytes(stashGame_ + kStashPoolData + 20u * r.id,
                           item.equip.data(), item.equip.size())) {
                item.blocked = true;
                item.blockedReason = "EQUIPAMENTO ILEGIVEL";
            } else {
                const int header =
                    item.equip[0] | (item.equip[1] << 8);
                item.level = header & 0x1f;
                item.type = (header >> 5) & 7;
                item.rank = (header >> 8) & 7;
                if (item.rank > 4) {
                    item.blocked = true;
                    item.blockedReason = "RARIDADE DESCONHECIDA";
                }
            }
            item.equipped = equippedPools.count(r.id) != 0;
            if (poolRefs[r.id] > 1) {
                item.blocked = true;
                item.blockedReason = "ITEM AMBIGUO NA MOCHILA";
            }
            if (r.qty != 1) {
                item.blocked = true;
                item.blockedReason = "EQUIPAMENTO AMBIGUO";
            }
        } else if (r.kind == 1) {
            item.name = stashItemName(potionTable_, r.id);
            if (r.id >= kItemTable) {
                item.blocked = true;
                item.blockedReason = "ITEM DESCONHECIDO";
            }
        } else {
            item.blocked = true;
            item.blockedReason = "TIPO DESCONHECIDO";
        }
        state.bagItems.push_back(item);
    }
    return true;
}

bool ArmImportRuntime::stashLoadFile(
    std::vector<destinia_stash::Item> &items, std::string &error) {
    items.clear();
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const auto path = dir / "shared-stash-v1.txt";
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return true; // bau vazio
    if (!std::filesystem::is_regular_file(path, ec)) {
        error = "ARQUIVO DO BAU INVALIDO";
        return false;
    }
    const uint64_t size =
        static_cast<uint64_t>(std::filesystem::file_size(path, ec));
    if (ec || size > 64u * 1024u) {
        error = "ARQUIVO DO BAU INVALIDO";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "NAO DEU P/ LER O BAU";
        return false;
    }
    const std::string text{std::istreambuf_iterator<char>(in),
                           std::istreambuf_iterator<char>()};
    std::string parseError;
    if (!destinia_stash::parse(text, items, parseError)) {
        // Nunca apaga nem "conserta" sozinho: bau indisponivel e o
        // arquivo fica intacto p/ o Marcio/backup resolver.
        error = "BAU ILEGIVEL: " + parseError;
        items.clear();
        return false;
    }
    loadPotionTable();
    for (auto &item : items)
        if (item.kind == 1) item.name = stashItemName(potionTable_, item.id);
    return true;
}

bool ArmImportRuntime::stashWriteFile(
    const std::vector<destinia_stash::Item> &items,
    std::string &error) {
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto path = dir / "shared-stash-v1.txt";
    // .bak do estado anterior antes de cada escrita.
    if (std::filesystem::is_regular_file(path, ec)) {
        std::filesystem::copy_file(
            path, dir / "shared-stash-v1.txt.bak",
            std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "NAO DEU P/ GUARDAR COPIA DO BAU";
            return false;
        }
    }
    const std::string text = destinia_stash::serialize(items);
    const auto temp = dir / ".destinia-stash-shared-stash-v1.txt.tmp";
    {
        std::FILE *file = std::fopen(temp.string().c_str(), "wb");
        if (!file) {
            error = "NAO DEU P/ GRAVAR O BAU";
            return false;
        }
        const bool wrote =
            std::fwrite(text.data(), 1, text.size(), file) == text.size();
        const bool flushed = std::fflush(file) == 0;
#if defined(__APPLE__) || defined(__linux__)
        const bool synced = flushed && ::fsync(::fileno(file)) == 0;
#else
        const bool synced = flushed;
#endif
        const bool closed = std::fclose(file) == 0;
        if (!wrote || !synced || !closed) {
            std::filesystem::remove(temp, ec);
            error = "NAO DEU P/ GRAVAR O BAU";
            return false;
        }
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        error = "NAO DEU P/ PUBLICAR O BAU";
        return false;
    }
    // Confere relendo: o que ficou no disco e o que a tela vai ver.
    std::vector<destinia_stash::Item> check;
    std::string checkError;
    if (!stashLoadFile(check, checkError) ||
        check.size() != items.size()) {
        error = "BAU GRAVADO NAO CONFERE";
        return false;
    }
    return true;
}

bool ArmImportRuntime::stashSnapshotBefore(std::string &error) {
#if !DESTINIA_NATIVE_SAFE_SAVE
    // Sem o save seguro (teste host do CI) nao ha snapshot da build
    // 64: o bau nao transfere nada nesta compilacao.
    error = "BACKUP DO SAVE INDISPONIVEL NESTA COMPILACAO";
    return false;
#else
    if (stashSnapshotDone_) return true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d-%02d%02d%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);
    std::filesystem::path outPath;
    std::string snapshotError;
    if (!destinia::savebackup::createSnapshot(
            dir, stamp, "antes-do-bau",
            static_cast<int64_t>(now), 69, outPath, snapshotError)) {
        error = "BACKUP ANTES DO BAU FALHOU: " + snapshotError;
        return false;
    }
    stashSnapshotDone_ = true;
    return true;
#endif
}

destinia_stash::State ArmImportRuntime::stashState() {
    using namespace destinia_stash;
    State state;
    std::string reason;
    uint16_t slot = 0;
    if (!stashGate(reason, slot)) {
        state.reason = reason;
        return state;
    }
    std::string error;
    if (!stashReadBags(state, error)) {
        state.reason = error;
        return state;
    }
    if (!stashLoadFile(state.stashItems, error)) {
        state.reason = error;
        state.stashItems.clear();
        return state;
    }
    // Retirada bloqueada quando nao ha onde por: equipamento precisa
    // de pool livre + vaga na bolsa de origem; consumivel funde em
    // pilha igual ou precisa de vaga na bolsa de origem.
    int bagCounts[kBags] = {0, 0, 0, 0};
    for (int bag = 0; bag < kBags; ++bag) {
        uint16_t count = 0;
        if (readBytes(stashGame_ + kStashBagsOffset + bag * kStashBagStep,
                      &count, 2) &&
            count <= kBagSlots)
            bagCounts[bag] = count;
    }
    int freePools = 0;
    for (int pool = 0; pool < kPoolSize; ++pool) {
        uint8_t active = 0;
        if (readBytes(stashGame_ + kStashPoolFlags + pool, &active, 1) &&
            active == 0)
            ++freePools;
    }
    for (auto &item : state.stashItems) {
        if (item.kind == 0) {
            if (freePools == 0) {
                item.blocked = true;
                item.blockedReason = "SEM ESPACO P/ EQUIPAMENTO";
            } else if (bagCounts[item.bag] >= kBagSlots) {
                item.blocked = true;
                item.blockedReason = "MOCHILA CHEIA";
            }
        } else {
            bool merges = false;
            for (const auto &held : state.bagItems)
                if (held.kind == 1 && held.id == item.id &&
                    held.qty + item.qty <= 0xffff)
                    merges = true;
            if (!merges && bagCounts[item.bag] >= kBagSlots) {
                item.blocked = true;
                item.blockedReason = "MOCHILA CHEIA";
            }
        }
    }
    state.available = true;
    return state;
}

bool ArmImportRuntime::stashTransfer(bool deposit, int index,
                                     std::string &message) {
    using namespace destinia_stash;
    State state = stashState();
    if (!state.available) {
        message = state.reason.empty() ? "BAU INDISPONIVEL" : state.reason;
        return false;
    }
    const char *blocked = deposit ? canDeposit(state, index)
                                  : canWithdraw(state, index);
    if (blocked) {
        message = blocked;
        return false;
    }
    std::string error;
    if (!stashSnapshotBefore(error)) {
        message = error;
        return false;
    }
    uint16_t slot = 0;
    std::string reason;
    if (!stashGate(reason, slot)) {
        message = reason;
        return false;
    }
    // Foto da memoria p/ rollback: bolsas + flags/pool de
    // equipamentos. So estas regioes sao tocadas.
    const uint32_t bagsAt = stashGame_ + kStashBagsOffset;
    const uint32_t poolAt = stashGame_ + kStashPoolFlags;
    const size_t bagsBytes = kBags * kStashBagStep;
    const size_t poolBytes =
        (kStashPoolData - kStashPoolFlags) + kPoolSize * 20u;
    std::vector<uint8_t> bagsBefore(bagsBytes), poolBefore(poolBytes);
    if (!readBytes(bagsAt, bagsBefore.data(),
                   static_cast<uint32_t>(bagsBytes)) ||
        !readBytes(poolAt, poolBefore.data(),
                   static_cast<uint32_t>(poolBytes))) {
        message = "MOCHILA ILEGIVEL";
        return false;
    }
    auto rollbackMemory = [&]() {
        writeBytes(bagsAt, bagsBefore.data(),
                   static_cast<uint32_t>(bagsBytes));
        writeBytes(poolAt, poolBefore.data(),
                   static_cast<uint32_t>(poolBytes));
    };
    // Assinatura dos saves vivos p/ conferir que o SaveGame gravou.
    auto saveSignature = [this]() {
        std::string signature;
        const auto dir = stashSaveDir();
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec))
            return signature;
        std::vector<std::filesystem::path> paths;
        for (const auto &entry :
             std::filesystem::directory_iterator(dir, ec))
            paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto &path : paths) {
            const std::string name = path.filename().string();
            if (name != "msave.dat" &&
                !(name.rfind("save", 0) == 0 &&
                  name.size() > 8 &&
                  name.compare(name.size() - 4, 4, ".dat") == 0))
                continue;
            const auto mtime =
                std::filesystem::last_write_time(path, ec);
            signature += name + ":" +
                         std::to_string(static_cast<uint64_t>(
                             std::filesystem::file_size(path, ec))) +
                         ":" +
                         std::to_string(
                             static_cast<int64_t>(
                                 mtime.time_since_epoch().count())) +
                         ";";
        }
        return signature;
    };
    auto runSaveGame = [&]() {
        const std::string before = saveSignature();
        uint32_t ignored = 0;
        if (!invokeArm(stashSaveGame_, slot, 0, 0, ignored))
            return false;
        return saveSignature() != before;
    };

    const Item item = deposit
                          ? state.bagItems[static_cast<size_t>(index)]
                          : state.stashItems[static_cast<size_t>(index)];
    const std::vector<Item> stashBefore = state.stashItems;

    if (deposit) {
        std::vector<Item> next = stashBefore;
        Item stored = item;
        stored.equipped = false;
        stored.blocked = false;
        stored.blockedReason.clear();
        stored.name.clear();
        next.push_back(stored);
        // 1) Bau gravado antes de tirar da bolsa.
        if (!stashWriteFile(next, error)) {
            message = error;
            return false;
        }
        auto failDeposit = [&](const char *why) {
            rollbackMemory();
            std::string ignored;
            stashWriteFile(stashBefore, ignored);
            message = why;
            return false;
        };
        // 2) Tira da bolsa: acha o registro exato, compacta, conta-1.
        bool removed = false;
        for (int bag = 0; bag < kBags && !removed; ++bag) {
            if (bag != item.bag) continue;
            const uint32_t base = bagsAt + bag * kStashBagStep;
            uint16_t count = 0;
            if (!readBytes(base, &count, 2) || count > kBagSlots)
                return failDeposit("MOCHILA ILEGIVEL");
            for (int at = 0; at < count; ++at) {
                uint16_t kind = 0, id = 0, qty = 0;
                const uint32_t record = base + 2u + 6u * at;
                if (!readBytes(record, &kind, 2) ||
                    !readBytes(record + 2u, &id, 2) ||
                    !readBytes(record + 4u, &qty, 2))
                    return failDeposit("MOCHILA ILEGIVEL");
                if (kind != item.kind || id != item.id ||
                    qty != static_cast<uint16_t>(item.qty))
                    continue;
                if (item.kind == 0) {
                    std::array<uint8_t, 20> bytes{};
                    if (!readBytes(stashGame_ + kStashPoolData +
                                       20u * id,
                                   bytes.data(), bytes.size()) ||
                        bytes != item.equip)
                        return failDeposit("ITEM MUDOU - REABRA O BAU");
                }
                for (int move = at; move + 1 < count; ++move) {
                    std::array<uint8_t, 6> nextRecord{};
                    if (!readBytes(base + 2u + 6u * (move + 1),
                                   nextRecord.data(),
                                   nextRecord.size()) ||
                        !writeBytes(base + 2u + 6u * move,
                                    nextRecord.data(),
                                    nextRecord.size()))
                        return failDeposit("FALHA AO TIRAR DA MOCHILA");
                }
                const std::array<uint8_t, 6> zero{};
                const uint16_t newCount =
                    static_cast<uint16_t>(count - 1);
                if (!writeBytes(base + 2u + 6u * (count - 1),
                                zero.data(), zero.size()) ||
                    !writeBytes(base, &newCount, 2))
                    return failDeposit("FALHA AO TIRAR DA MOCHILA");
                removed = true;
                break;
            }
        }
        if (!removed) return failDeposit("ITEM MUDOU - REABRA O BAU");
        // 3) Equipamento: desativa o pool (bytes ficam, flag sai).
        if (item.kind == 0) {
            const uint8_t inactive = 0;
            if (!writeBytes(stashGame_ + kStashPoolFlags + item.id,
                            &inactive, 1))
                return failDeposit("FALHA AO GUARDAR EQUIPAMENTO");
        }
        // 4) Save original grava a bolsa sem o item.
        if (!runSaveGame())
            return failDeposit("SAVE NAO GRAVOU - NADA MUDOU");
        ++stashTransfers_;
        message = "GUARDADO NO BAU: " + displayLine(item);
        return true;
    }

    // Retirada: 1) poe na bolsa, 2) SaveGame, 3) tira do bau.
    bool placed = false;
    if (item.kind == 0) {
        int freePool = -1;
        for (int pool = 0; pool < kPoolSize; ++pool) {
            uint8_t active = 0;
            if (readBytes(stashGame_ + kStashPoolFlags + pool, &active,
                          1) &&
                active == 0) {
                freePool = pool;
                break;
            }
        }
        const uint32_t base = bagsAt + item.bag * kStashBagStep;
        uint16_t count = 0;
        if (freePool < 0 || !readBytes(base, &count, 2) ||
            count >= kBagSlots) {
            message = "MOCHILA CHEIA";
            return false;
        }
        const uint16_t record[3] = {
            0, static_cast<uint16_t>(freePool), 1};
        const uint8_t active = 1;
        const uint16_t newCount = static_cast<uint16_t>(count + 1);
        if (!writeBytes(stashGame_ + kStashPoolData + 20u * freePool,
                        item.equip.data(), item.equip.size()) ||
            !writeBytes(stashGame_ + kStashPoolFlags + freePool,
                        &active, 1) ||
            !writeBytes(base + 2u + 6u * count, record, sizeof(record)) ||
            !writeBytes(base, &newCount, 2)) {
            rollbackMemory();
            message = "FALHA AO RETIRAR DO BAU";
            return false;
        }
        placed = true;
    } else {
        // Funde na pilha igual (mesma bolsa primeiro), senao registro
        // novo na bolsa de origem.
        for (int pass = 0; pass < 2 && !placed; ++pass) {
            for (int bag = 0; bag < kBags && !placed; ++bag) {
                if ((pass == 0) != (bag == item.bag)) continue;
                const uint32_t base = bagsAt + bag * kStashBagStep;
                uint16_t count = 0;
                if (!readBytes(base, &count, 2) || count > kBagSlots) {
                    rollbackMemory();
                    message = "MOCHILA ILEGIVEL";
                    return false;
                }
                for (int at = 0; at < count; ++at) {
                    uint16_t kind = 0, id = 0, qty = 0;
                    const uint32_t record = base + 2u + 6u * at;
                    if (!readBytes(record, &kind, 2) ||
                        !readBytes(record + 2u, &id, 2) ||
                        !readBytes(record + 4u, &qty, 2)) {
                        rollbackMemory();
                        message = "MOCHILA ILEGIVEL";
                        return false;
                    }
                    if (kind == 1 && id == item.id &&
                        qty + item.qty <= 0xffff) {
                        const uint16_t merged =
                            static_cast<uint16_t>(qty + item.qty);
                        if (!writeBytes(record + 4u, &merged, 2)) {
                            rollbackMemory();
                            message = "FALHA AO RETIRAR DO BAU";
                            return false;
                        }
                        placed = true;
                        break;
                    }
                }
            }
        }
        if (!placed) {
            const uint32_t base = bagsAt + item.bag * kStashBagStep;
            uint16_t count = 0;
            if (!readBytes(base, &count, 2) || count >= kBagSlots) {
                rollbackMemory();
                message = "MOCHILA CHEIA";
                return false;
            }
            const uint16_t record[3] = {
                1, static_cast<uint16_t>(item.id),
                static_cast<uint16_t>(item.qty)};
            const uint16_t newCount = static_cast<uint16_t>(count + 1);
            if (!writeBytes(base + 2u + 6u * count, record,
                            sizeof(record)) ||
                !writeBytes(base, &newCount, 2)) {
                rollbackMemory();
                message = "FALHA AO RETIRAR DO BAU";
                return false;
            }
            placed = true;
        }
    }
    if (!placed) {
        rollbackMemory();
        message = "MOCHILA CHEIA";
        return false;
    }
    if (!runSaveGame()) {
        rollbackMemory();
        message = "SAVE NAO GRAVOU - NADA MUDOU";
        return false;
    }
    // Save gravado com o item na bolsa: so agora sai do bau. Se esta
    // escrita falhar, o item fica nos dois lugares (duplica, nunca
    // some) e a mensagem diz isso sem desfazer o save.
    std::vector<Item> next = stashBefore;
    next.erase(next.begin() + index);
    if (!stashWriteFile(next, error)) {
        message = "RETIRADO, MAS O BAU NAO ATUALIZOU: " + error;
        return false;
    }
    ++stashTransfers_;
    message = "RETIRADO DO BAU: " + displayLine(item);
    return true;
}


// Build 70: reset de atributos/habilidades (SANTUARIO DO PODER,
// item 8 de 10). Regra do PC (0.11.0): 5.000 G por reset, no Mago
// dos Bosses; aqui mora na fileira existente (botao RESET), tela
// Gamevil com confirmacao em 2 toques. A rotina do PC
// (common/stat_reset.h) foi desativada na 0.17.4 por nao restaurar
// os pontos, entao a escrita e a ORIGINAL do jogo, provada
// desmontando libdestinia_jni.so (Thumb):
//
// - ATRIBUTOS (pergaminho "Stat Reset Scroll", uso de item em
//   MainMenu_mKeyPressed): memset(Game+0x48d4, 0, 26) zera bonus
//   de equipamento/derivados, FOR=DES=VIT=INT=nivel+10
//   (Game+0x48ba..0x48c0), Game+0x48c2=nivel-1, depois
//   GameUI_calcHeroStat e GameCanvas_SaveGame. Nao ha pontos de
//   atributo: subir de nivel soma +1 nos quatro
//   (GameCanvas_gainExpProc), entao o reset iguala no teto do
//   nivel, igual ao pergaminho original.
// - HABILIDADES (especialidades): niveis em 28 bytes
//   Game+0x489e..0x48b9, pontos livres em Game+0x48ee (+1 a cada
//   nivel par). Reset zera os bytes e devolve a soma aos pontos
//   livres (gasto+livre conservado), depois GameUI_setSkillData,
//   GameUI_calcHeroStat e SaveGame.
//
// Transacao na fila do jogo, tela aberta e jogo pausado, igual ao
// bau da 69: snapshot da build 64 (antes-do-reset) antes do 1o
// reset da sessao; foto da regiao tocada p/ rollback; aplica,
// recalcula e confere a memoria; so entao cobra os 5.000 G
// (setMyGold conferido via getMyGold) e grava pelo SaveGame
// original com assinatura dos saves conferida. Qualquer falha:
// rollback de memoria + ouro devolvido + recalc, nada muda.
// Nada novo no caminho do quadro.
namespace {
constexpr uint32_t kResetSkills = 0x489eu;   // 28 bytes de nivel
constexpr uint32_t kResetAttrs = 0x48bau;    // FOR/DES/VIT/INT
constexpr uint32_t kResetAttrTail = 0x48c2u; // nivel-1 no original
constexpr uint32_t kResetBonus = 0x48d4u;    // bonus/derivados
constexpr uint32_t kResetPoints = 0x48eeu;   // pontos livres
constexpr uint32_t kResetLevel = 0x48fau;
constexpr uint32_t kResetHp = 0x48f4u;
} // namespace

bool ArmImportRuntime::enableReset(uint32_t imageBase,
                                   uint32_t gameAddress,
                                   uint32_t canvasAddress,
                                   uint32_t saveGameAddress,
                                   uint32_t calcHeroStatAddress,
                                   uint32_t setSkillDataAddress,
                                   uint32_t getGoldAddress,
                                   uint32_t setGoldAddress,
                                   std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Reset: simbolos Game/GameCanvas ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Reset: layout ARM incompativel (Game)";
        return false;
    }
    resetBase_ = imageBase;
    resetGame_ = gameAddress;
    resetCanvas_ = canvasAddress;
    // Simbolo ausente nao derruba o jogo: o reset fica indisponivel
    // e a tela avisa (sem escrita original nao ha reset seguro).
    resetSaveGame_ = saveGameAddress;
    resetCalc_ = calcHeroStatAddress;
    resetSetSkill_ = setSkillDataAddress;
    resetGetGold_ = getGoldAddress;
    resetSetGold_ = setGoldAddress;
    return true;
}

bool ArmImportRuntime::resetGate(std::string &reason, uint16_t &slot) {
    slot = 0;
    if (!resetGame_ || !resetAvailable()) {
        reason = "RESET INDISPONIVEL NESTA BUILD";
        return false;
    }
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(resetBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) || canvas != resetCanvas_ ||
        !readBytes(resetGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(resetGame_ + 0x4866u, &busy, 2) || busy != 0) {
        reason = "ABRA O RESET DURANTE O JOGO";
        return false;
    }
    int16_t curHp = 0;
    if (!readBytes(resetGame_ + kResetHp, &curHp, 2) || curHp <= 0) {
        reason = "PERSONAGEM MORTO";
        return false;
    }
    if (!readBytes(resetGame_ + 0x4886u, &slot, 2) || slot > 9) {
        reason = "PERSONAGEM NAO CARREGADO";
        return false;
    }
    return true;
}

destinia_reset::State ArmImportRuntime::resetState() {
    using namespace destinia_reset;
    State state;
    std::string reason;
    uint16_t slot = 0;
    if (!resetGate(reason, slot)) {
        state.reason = reason;
        return state;
    }
    uint16_t level = 0, points = 0;
    std::array<uint16_t, 4> attrs{};
    std::array<uint8_t, kSkillCount> levels{};
    if (!readBytes(resetGame_ + kResetLevel, &level, 2) ||
        !readBytes(resetGame_ + kResetAttrs, attrs.data(), 8) ||
        !readBytes(resetGame_ + kResetPoints, &points, 2) ||
        !readBytes(resetGame_ + kResetSkills, levels.data(),
                   kSkillCount)) {
        state.reason = "PERSONAGEM ILEGIVEL";
        return state;
    }
    state.level = level;
    state.attrTarget = level + 10;
    for (int i = 0; i < 4; ++i) state.attrs[i] = attrs[i];
    state.skillPoints = points;
    state.skillsSane = skillRefund(levels, state.skillSpent);
    uint32_t balance = 0;
    if (invokeArm(resetGetGold_, 0, 0, 0, balance) &&
        balance <= 0x7fffffffu)
        state.gold = static_cast<int>(balance);
    state.available = true;
    return state;
}

bool ArmImportRuntime::resetSnapshotBefore(std::string &error) {
#if !DESTINIA_NATIVE_SAFE_SAVE
    error = "BACKUP DO SAVE INDISPONIVEL NESTA COMPILACAO";
    return false;
#else
    if (resetSnapshotDone_) return true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d-%02d%02d%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);
    std::filesystem::path outPath;
    std::string snapshotError;
    if (!destinia::savebackup::createSnapshot(
            dir, stamp, "antes-do-reset",
            static_cast<int64_t>(now), 70, outPath, snapshotError)) {
        error = "BACKUP ANTES DO RESET FALHOU: " + snapshotError;
        return false;
    }
    resetSnapshotDone_ = true;
    return true;
#endif
}

bool ArmImportRuntime::resetApply(int kind, std::string &message) {
    using namespace destinia_reset;
    State state = resetState();
    if (const char *blocked = canReset(state, kind)) {
        message = blocked;
        return false;
    }
    std::string error;
    if (!resetSnapshotBefore(error)) {
        message = error;
        return false;
    }
    std::string reason;
    uint16_t slot = 0;
    if (!resetGate(reason, slot)) {
        message = reason;
        return false;
    }
    // Foto da regiao tocada (habilidades..nivel) p/ rollback.
    const uint32_t regionAt = resetGame_ + kResetSkills;
    const size_t regionBytes = 0x4900u - kResetSkills;
    std::vector<uint8_t> before(regionBytes);
    if (!readBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes))) {
        message = "PERSONAGEM ILEGIVEL";
        return false;
    }
    uint32_t ignored = 0;
    auto recalc = [&]() {
        bool ok = true;
        if (kind == 1)
            ok = invokeArm(resetSetSkill_, 0, 0, 0, ignored) && ok;
        ok = invokeArm(resetCalc_, 0, 0, 0, ignored) && ok;
        return ok;
    };
    auto rollback = [&](const char *why) {
        writeBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes));
        uint32_t balance = 0;
        if (invokeArm(resetGetGold_, 0, 0, 0, balance) &&
            balance != static_cast<uint32_t>(state.gold))
            invokeArm(resetSetGold_,
                      static_cast<uint32_t>(state.gold), 0, 0, ignored);
        recalc();
        message = why;
        return false;
    };
    // Aplica a escrita original.
    if (kind == 0) {
        std::array<uint8_t, 26> zero{};
        zero.fill(0);
        const uint16_t target =
            static_cast<uint16_t>(state.attrTarget);
        const uint16_t tail =
            static_cast<uint16_t>(state.level - 1);
        bool wrote = writeBytes(resetGame_ + kResetBonus, zero.data(),
                                zero.size());
        for (int i = 0; i < 4; ++i)
            wrote = writeBytes(resetGame_ + kResetAttrs + 2u * i,
                               &target, 2) && wrote;
        wrote = writeBytes(resetGame_ + kResetAttrTail, &tail, 2) &&
                wrote;
        if (!wrote) return rollback("RESET FALHOU - NADA MUDOU");
    } else {
        std::array<uint8_t, kSkillCount> zero{};
        zero.fill(0);
        const uint16_t points = static_cast<uint16_t>(
            state.skillPoints + state.skillSpent);
        if (!writeBytes(resetGame_ + kResetSkills, zero.data(),
                        zero.size()) ||
            !writeBytes(resetGame_ + kResetPoints, &points, 2))
            return rollback("RESET FALHOU - NADA MUDOU");
    }
    if (!recalc()) return rollback("RESET FALHOU - NADA MUDOU");
    // Confere a memoria antes de cobrar.
    State after = resetState();
    bool applied = after.available;
    if (kind == 0) {
        // Total = base (nivel+10) + bonus de equipamento (>= 0 no
        // caminho normal); nunca abaixo do alvo.
        for (int i = 0; i < 4; ++i)
            applied = applied && after.attrs[i] >= state.attrTarget;
    } else {
        applied = applied && after.skillSpent == 0 &&
                  after.skillPoints ==
                      state.skillPoints + state.skillSpent;
    }
    if (!applied) return rollback("RESET NAO CONFERE - NADA MUDOU");
    // Cobra so depois de aplicar e conferir.
    uint32_t balance = 0;
    if (!invokeArm(resetSetGold_,
                   static_cast<uint32_t>(state.gold - kGoldCost), 0, 0,
                   ignored) ||
        !invokeArm(resetGetGold_, 0, 0, 0, balance) ||
        balance != static_cast<uint32_t>(state.gold - kGoldCost))
        return rollback("COBRANCA FALHOU - NADA MUDOU");
    // SaveGame original com assinatura conferida, igual ao bau.
    auto saveSignature = [this]() {
        std::string signature;
        const auto dir = stashSaveDir();
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec))
            return signature;
        std::vector<std::filesystem::path> paths;
        for (const auto &entry :
             std::filesystem::directory_iterator(dir, ec))
            paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto &path : paths) {
            const std::string name = path.filename().string();
            if (name != "msave.dat" &&
                !(name.rfind("save", 0) == 0 && name.size() > 8 &&
                  name.compare(name.size() - 4, 4, ".dat") == 0))
                continue;
            const auto mtime =
                std::filesystem::last_write_time(path, ec);
            signature +=
                name + ":" +
                std::to_string(static_cast<uint64_t>(
                    std::filesystem::file_size(path, ec))) +
                ":" +
                std::to_string(static_cast<int64_t>(
                    mtime.time_since_epoch().count())) +
                ";";
        }
        return signature;
    };
    const std::string signatureBefore = saveSignature();
    if (!invokeArm(resetSaveGame_, slot, 0, 0, ignored) ||
        saveSignature() == signatureBefore) {
        // Save nao gravou: volta memoria e ouro e tenta gravar o
        // estado original de novo, p/ disco e memoria concordarem.
        writeBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes));
        invokeArm(resetSetGold_, static_cast<uint32_t>(state.gold), 0,
                  0, ignored);
        recalc();
        invokeArm(resetSaveGame_, slot, 0, 0, ignored);
        message = "SAVE NAO GRAVOU - NADA MUDOU";
        return false;
    }
    ++resetCount_;
    message = kind == 0
        ? "ATRIBUTOS RESETADOS: TODOS " +
              std::to_string(state.attrTarget) + " (-5.000 G)"
        : "HABILIDADES RESETADAS: +" +
              std::to_string(state.skillSpent) + " PONTOS (-5.000 G)";
    return true;
}


// Build 71: bounties diarias (MURAL DE CONTRATOS, item 9 de 10).
// Regra do PC (common/bounties*.h da 0.17.4, F8/C): 3 contratos
// por personagem — caca comum (Soldados Imperiais 61-63), caca a
// chefe e caca epica — abates no hook ARM de derrota, resgate com
// o estado gravado antes de creditar e sidecar bounties-v1.txt
// sem tocar os save*.dat. O PC gerava os 3 fixos uma vez (sem
// rotacao real) com recompensa fixa + Cash; aqui os contratos
// giram pela data local, a recompensa em ouro e proporcional ao
// nivel ancorada nos valores do PC (nivel 50 = 15/35/25 mil G) e
// Cash nao entra (sem caminho provado de credito no iOS).
//
// Contagem igual ao codex/bounties do PC (common/codex_host.h):
// hook de entrada em checkQuestMonster (R0 = monstro; especie em
// +8 u16, HP em +0x20 i32; procMonster chama checkQuestMonster
// antes de gravar o estado morto, entao HP<=0 e a derrota), dedup
// de cadaver por ponteiro, limpo no respawn (Mon_initMonster) e
// na troca de mapa (Mon_createMonster). O hook so mexe em memoria
// (poucos bytes lidos por derrota, nada por quadro); a gravacao
// do progresso sai entre quadros, 1x/s se mudou, junto da
// releitura do rastreador de missao — que tambem mostra o
// contrato prioritario quando nao ha missao original ativa.
//
// Resgate na fila do jogo, tela aberta e jogo pausado, igual ao
// bau/reset: snapshot da build 64 antes do 1o resgate da sessao;
// marca "resgatado" e grava o sidecar ANTES de creditar (regra do
// PC: sem resgate duplo); credita via setMyGold conferido via
// getMyGold; grava pelo SaveGame original com assinatura dos
// saves conferida. Qualquer falha: ouro devolvido, contrato volta
// a resgatavel e o sidecar e regravado — nada muda alem do
// resgate confirmado. Arquivo de contratos ilegivel e preservado
// e desliga so as bounties (a tela avisa), nunca e apagado nem
// regenerado por cima. Simbolo ausente idem.
namespace {
constexpr uint32_t kBountyLevel = 0x48fau;
constexpr uint32_t kBountyHp = 0x48f4u;

void bountyToday(int &year, int &month, int &day) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    year = local.tm_year + 1900;
    month = local.tm_mon + 1;
    day = local.tm_mday;
}
} // namespace

bool ArmImportRuntime::enableBounty(uint32_t imageBase,
                                    uint32_t gameAddress,
                                    uint32_t canvasAddress,
                                    uint32_t checkQuestMonsterAddress,
                                    uint32_t initMonsterAddress,
                                    uint32_t createMonsterAddress,
                                    uint32_t saveGameAddress,
                                    uint32_t getGoldAddress,
                                    uint32_t setGoldAddress,
                                    std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Bounties: simbolos Game/GameCanvas ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Bounties: layout ARM incompativel (Game)";
        return false;
    }
    bountyBase_ = imageBase;
    bountyGame_ = gameAddress;
    bountyCanvas_ = canvasAddress;
    // Simbolo ausente nao derruba o jogo: as bounties ficam
    // indisponiveis e a tela avisa (sem hook nao ha contagem
    // honesta; sem SaveGame/ouro nao ha resgate seguro).
    bountyCheckQuest_ = checkQuestMonsterAddress;
    bountyInitMonster_ = initMonsterAddress;
    bountyCreateMonster_ = createMonsterAddress;
    bountySaveGame_ = saveGameAddress;
    bountyGetGold_ = getGoldAddress;
    bountySetGold_ = setGoldAddress;
    if (!bountyCheckQuest_) return true;
    for (uint32_t address : {bountyCheckQuest_, bountyInitMonster_,
                             bountyCreateMonster_}) {
        if (!address) continue;
        uc_hook hook = 0;
        const uint32_t at = address & ~1u; // Thumb: PC sem bit 0
        const uc_err e = uc_hook_add(
            uc_, &hook, UC_HOOK_CODE,
            reinterpret_cast<void *>(onBountyHook), this, at, at);
        if (e != UC_ERR_OK) {
            // Hook recusado desliga so as bounties, sem derrubar.
            bountyCheckQuest_ = 0;
            return true;
        }
        bountyHooks_.push_back(hook);
    }
    return true;
}

void ArmImportRuntime::onBountyHook(uc_engine *, uint64_t pc,
                                    uint32_t, void *data) {
    auto &self = *static_cast<ArmImportRuntime *>(data);
    if (!self.bountyCheckQuest_ || self.bountyBookBroken_) return;
    const uint32_t at = static_cast<uint32_t>(pc) & ~1u;
    uint32_t monster = 0;
    if (!self.readReg(UC_ARM_REG_R0, monster) || !monster) return;
    if (at == (self.bountyInitMonster_ & ~1u) &&
        self.bountyInitMonster_) {
        self.bountyCounted_.erase(monster); // respawn: pode contar
        return;
    }
    if (at == (self.bountyCreateMonster_ & ~1u) &&
        self.bountyCreateMonster_) {
        self.bountyCounted_.clear(); // mapa novo, igual ao PC
        return;
    }
    if (at != (self.bountyCheckQuest_ & ~1u)) return;
    uint16_t species = 0, slot = 0;
    int32_t hp = 0;
    if (!self.readBytes(monster + 8, &species, 2) ||
        !self.readBytes(monster + 0x20, &hp, 4) || hp > 0)
        return;
    if (!self.bountyCounted_.insert(monster).second) return;
    // Livro ainda nao lido (1a derrota antes de abrir o mural):
    // le agora; se estiver quebrado, nao conta nada.
    std::string error;
    if (!self.bountyLoadBook(error)) return;
    if (!self.readBytes(self.bountyGame_ + 0x4886u, &slot, 2) ||
        slot > 9)
        return;
    int year = 0, month = 0, day = 0;
    bountyToday(year, month, day);
    const int today = destinia_bounty::dateKeyOf(year, month, day);
    if (!self.bountyBook_.present[slot] ||
        self.bountyBook_.days[slot].dateKey != today) {
        // Dia novo sem mural aberto: gera com o nivel atual p/ o
        // abate de hoje nao se perder.
        uint16_t level = 0;
        self.readBytes(self.bountyGame_ + kBountyLevel, &level, 2);
        if (!self.bountyEnsureDay(slot, level, error)) return;
    }
    if (destinia_bounty::onKill(self.bountyBook_.days[slot],
                                 species))
        self.bountyDirty_ = true;
}

bool ArmImportRuntime::bountyGate(std::string &reason,
                                  uint16_t &slot) {
    slot = 0;
    if (!bountyGame_ || !bountyAvailable()) {
        reason = "CONTRATOS INDISPONIVEIS NESTA BUILD";
        return false;
    }
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(bountyBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) || canvas != bountyCanvas_ ||
        !readBytes(bountyGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(bountyGame_ + 0x4866u, &busy, 2) || busy != 0) {
        reason = "ABRA OS CONTRATOS DURANTE O JOGO";
        return false;
    }
    int16_t curHp = 0;
    if (!readBytes(bountyGame_ + kBountyHp, &curHp, 2) ||
        curHp <= 0) {
        reason = "PERSONAGEM MORTO";
        return false;
    }
    if (!readBytes(bountyGame_ + 0x4886u, &slot, 2) || slot > 9) {
        reason = "PERSONAGEM NAO CARREGADO";
        return false;
    }
    return true;
}

bool ArmImportRuntime::bountyLoadBook(std::string &error) {
    if (bountyBookLoaded_) return !bountyBookBroken_;
    bountyBookLoaded_ = true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        bountyBookBroken_ = true;
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const auto path = dir / "bounties-v1.txt";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        bountyBook_ = destinia_bounty::Book{}; // 1a vez: livro novo
        return true;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        bountyBookBroken_ = true;
        error = "ARQUIVO DE CONTRATOS ILEGIVEL";
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    std::string parseError;
    if (!destinia_bounty::parse(text, bountyBook_, parseError)) {
        // Preserva o arquivo como esta: nada apagado/regenerado.
        bountyBookBroken_ = true;
        error = "ARQUIVO DE CONTRATOS ILEGIVEL";
        return false;
    }
    return true;
}

bool ArmImportRuntime::bountyWriteBook(std::string &error) {
    if (bountyBookBroken_) {
        error = "ARQUIVO DE CONTRATOS ILEGIVEL";
        return false;
    }
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto path = dir / "bounties-v1.txt";
    if (std::filesystem::is_regular_file(path, ec)) {
        std::filesystem::copy_file(
            path, dir / "bounties-v1.txt.bak",
            std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "NAO DEU P/ GUARDAR COPIA DOS CONTRATOS";
            return false;
        }
    }
    const std::string text = destinia_bounty::serialize(bountyBook_);
    const auto temp = dir / ".destinia-bounty-bounties-v1.txt.tmp";
    {
        std::FILE *file = std::fopen(temp.string().c_str(), "wb");
        if (!file) {
            error = "NAO DEU P/ GRAVAR OS CONTRATOS";
            return false;
        }
        const bool wrote =
            std::fwrite(text.data(), 1, text.size(), file) ==
            text.size();
        const bool flushed = std::fflush(file) == 0;
#if defined(__APPLE__) || defined(__linux__)
        const bool synced = flushed && ::fsync(::fileno(file)) == 0;
#else
        const bool synced = flushed;
#endif
        const bool closed = std::fclose(file) == 0;
        if (!wrote || !synced || !closed) {
            std::filesystem::remove(temp, ec);
            error = "NAO DEU P/ GRAVAR OS CONTRATOS";
            return false;
        }
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        error = "NAO DEU P/ PUBLICAR OS CONTRATOS";
        return false;
    }
    // Confere relendo: o que ficou no disco e o espelho em memoria.
    std::ifstream in(path, std::ios::binary);
    const std::string back((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    destinia_bounty::Book check;
    std::string parseError;
    if (!in || !destinia_bounty::parse(back, check, parseError) ||
        destinia_bounty::serialize(check) != text) {
        error = "CONTRATOS GRAVADOS NAO CONFEREM";
        return false;
    }
    bountyDirty_ = false;
    return true;
}

bool ArmImportRuntime::bountyEnsureDay(uint16_t slot, int level,
                                       std::string &error) {
    if (!bountyLoadBook(error)) return false;
    int year = 0, month = 0, day = 0;
    bountyToday(year, month, day);
    const int today = destinia_bounty::dateKeyOf(year, month, day);
    if (bountyBook_.present[slot] &&
        bountyBook_.days[slot].dateKey == today)
        return true;
    // Dia virou (ou slot novo): contratos novos, progresso zero.
    // O dia anterior nao resgatado expira, igual a rotacao diaria.
    bountyBook_.present[slot] = true;
    bountyBook_.days[slot] =
        destinia_bounty::generateDay(year, month, day, level);
    return bountyWriteBook(error);
}

void ArmImportRuntime::bountyFlushDirty() {
    if (!bountyDirty_ || bountyBookBroken_) return;
    std::string error;
    bountyWriteBook(error); // falha mantem dirty p/ tentar de novo
}

bool ArmImportRuntime::bountySnapshotBefore(std::string &error) {
#if !DESTINIA_NATIVE_SAFE_SAVE
    error = "BACKUP DO SAVE INDISPONIVEL NESTA COMPILACAO";
    return false;
#else
    if (bountySnapshotDone_) return true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d-%02d%02d%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);
    std::filesystem::path outPath;
    std::string snapshotError;
    if (!destinia::savebackup::createSnapshot(
            dir, stamp, "antes-do-resgate",
            static_cast<int64_t>(now), 71, outPath, snapshotError)) {
        error = "BACKUP ANTES DO RESGATE FALHOU: " + snapshotError;
        return false;
    }
    bountySnapshotDone_ = true;
    return true;
#endif
}

destinia_bounty::State ArmImportRuntime::bountyState() {
    using namespace destinia_bounty;
    State state;
    std::string reason;
    uint16_t slot = 0;
    if (!bountyGate(reason, slot)) {
        state.reason = reason;
        return state;
    }
    uint16_t level = 0;
    if (!readBytes(bountyGame_ + kBountyLevel, &level, 2)) {
        state.reason = "PERSONAGEM ILEGIVEL";
        return state;
    }
    std::string error;
    if (!bountyEnsureDay(slot, level, error)) {
        state.reason = error;
        return state;
    }
    bountyFlushDirty();
    state.level = level;
    state.dateKey = bountyBook_.days[slot].dateKey;
    state.contracts = bountyBook_.days[slot].contracts;
    uint32_t balance = 0;
    if (invokeArm(bountyGetGold_, 0, 0, 0, balance) &&
        balance <= 0x7fffffffu)
        state.gold = static_cast<int>(balance);
    state.available = true;
    return state;
}

bool ArmImportRuntime::bountyClaim(int index, std::string &message) {
    using namespace destinia_bounty;
    State state = bountyState();
    if (const char *blocked = canClaim(state, index)) {
        message = blocked;
        return false;
    }
    std::string error;
    if (!bountySnapshotBefore(error)) {
        message = error;
        return false;
    }
    std::string reason;
    uint16_t slot = 0;
    if (!bountyGate(reason, slot) ||
        !bountyBook_.present[slot] ||
        bountyBook_.days[slot].dateKey != state.dateKey) {
        message = reason.empty() ? "CONTRATO MUDOU - REABRA O MURAL"
                                 : reason;
        return false;
    }
    Contract &contract = bountyBook_.days[slot].contracts[index];
    if (contract.claimed || !contract.complete()) {
        message = "CONTRATO MUDOU - REABRA O MURAL";
        return false;
    }
    const int reward = contract.rewardGold;
    uint32_t balance = 0, ignored = 0;
    if (!invokeArm(bountyGetGold_, 0, 0, 0, balance) ||
        balance > 0x7fffffffu) {
        message = "OURO ILEGIVEL - NADA MUDOU";
        return false;
    }
    // Regra do PC: "resgatado" gravado ANTES de creditar. Se o app
    // morrer no meio, nao ha resgate duplo (e o snapshot cobre o
    // save). Falha daqui p/ frente desfaz marca e ouro.
    contract.claimed = true;
    if (!bountyWriteBook(error)) {
        contract.claimed = false;
        message = error;
        return false;
    }
    auto rollback = [&](const char *why) {
        uint32_t current = 0;
        if (invokeArm(bountyGetGold_, 0, 0, 0, current) &&
            current != balance)
            invokeArm(bountySetGold_, balance, 0, 0, ignored);
        contract.claimed = false;
        std::string writeError;
        bountyWriteBook(writeError);
        message = why;
        return false;
    };
    const uint32_t credited = balance + static_cast<uint32_t>(reward);
    uint32_t after = 0;
    if (!invokeArm(bountySetGold_, credited, 0, 0, ignored) ||
        !invokeArm(bountyGetGold_, 0, 0, 0, after) ||
        after != credited)
        return rollback("CREDITO FALHOU - NADA MUDOU");
    // SaveGame original com assinatura conferida, igual ao bau.
    auto saveSignature = [this]() {
        std::string signature;
        const auto dir = stashSaveDir();
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec))
            return signature;
        std::vector<std::filesystem::path> paths;
        for (const auto &entry :
             std::filesystem::directory_iterator(dir, ec))
            paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto &path : paths) {
            const std::string name = path.filename().string();
            if (name != "msave.dat" &&
                !(name.rfind("save", 0) == 0 && name.size() > 8 &&
                  name.compare(name.size() - 4, 4, ".dat") == 0))
                continue;
            const auto mtime =
                std::filesystem::last_write_time(path, ec);
            signature +=
                name + ":" +
                std::to_string(static_cast<uint64_t>(
                    std::filesystem::file_size(path, ec))) +
                ":" +
                std::to_string(static_cast<int64_t>(
                    mtime.time_since_epoch().count())) +
                ";";
        }
        return signature;
    };
    const std::string signatureBefore = saveSignature();
    if (!invokeArm(bountySaveGame_, slot, 0, 0, ignored) ||
        saveSignature() == signatureBefore) {
        // Save nao gravou: volta ouro e marca, tenta gravar o
        // estado original de novo p/ disco e memoria concordarem.
        invokeArm(bountySetGold_, balance, 0, 0, ignored);
        contract.claimed = false;
        std::string writeError;
        bountyWriteBook(writeError);
        invokeArm(bountySaveGame_, slot, 0, 0, ignored);
        message = "SAVE NAO GRAVOU - NADA MUDOU";
        return false;
    }
    ++bountyClaims_;
    message = "RESGATADO: +" + std::to_string(reward) + " G";
    return true;
}


// Build 72: classe Mago (item 10 de 10). Arquetipo no host sobre
// a classe-base original: as tabelas ARM de skills/atributos sao
// fixas p/ 3 classes (investigacao do PC), entao NUNCA gravamos
// um 4o indice em Game+0x4888 — o save continua original e
// carregavel em qualquer build. A identidade do Mago mora no
// sidecar mage-v1.txt (slot -> classe-base bruta/nivel/data),
// atomico com checksum + .bak igual ao bau/bounties; o perfil de
// atributos usa a escrita original do pergaminho de reset
// (build 70) com FOR-4 DES+0 VIT-3 INT+7 sobre nivel+10 (soma
// zero, balanceamento em destinia_mage.h) e os pontos de
// habilidade gastos voltam de graca na consagracao (conservacao
// gasto+livre) p/ montar a build de magia na tela original.
// Transacao na fila do jogo, tela aberta e jogo pausado, igual ao
// bau/reset/bounties: snapshot da build 64 (antes-do-mago) antes
// da 1a consagracao/desfazer da sessao; sidecar gravado antes da
// escrita de memoria; foto da regiao p/ rollback; aplica,
// recalcula (setSkillData + calcHeroStat originais) e confere;
// SaveGame original com assinatura conferida. Qualquer falha:
// memoria e sidecar voltam e nada muda. Desfazer restaura o
// perfil base (nivel+10 nos quatro) sem mexer nas habilidades.
// Arquivo do Mago ilegivel e preservado e desliga so o Mago.
// Simbolo ausente idem. Nada novo no caminho do quadro.
namespace {
constexpr uint32_t kMageSkills = 0x489eu;   // 28 bytes de nivel
constexpr uint32_t kMageAttrs = 0x48bau;    // FOR/DES/VIT/INT
constexpr uint32_t kMageAttrTail = 0x48c2u; // nivel-1 no original
constexpr uint32_t kMageBonus = 0x48d4u;    // bonus/derivados
constexpr uint32_t kMagePoints = 0x48eeu;   // pontos livres
constexpr uint32_t kMageLevel = 0x48fau;
constexpr uint32_t kMageHp = 0x48f4u;
constexpr uint32_t kMageBaseClass = 0x4888u; // heroClass bruto

int mageTodayKey() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    return (local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 +
           local.tm_mday;
}
} // namespace

bool ArmImportRuntime::enableMage(uint32_t imageBase,
                                  uint32_t gameAddress,
                                  uint32_t canvasAddress,
                                  uint32_t saveGameAddress,
                                  uint32_t calcHeroStatAddress,
                                  uint32_t setSkillDataAddress,
                                  std::string &error) {
    if (!imageBase || !gameAddress || !canvasAddress) {
        error = "Mago: simbolos Game/GameCanvas ausentes";
        return false;
    }
    if (gameAddress - imageBase != 0x77ee0u) {
        error = "Mago: layout ARM incompativel (Game)";
        return false;
    }
    mageBase_ = imageBase;
    mageGame_ = gameAddress;
    mageCanvas_ = canvasAddress;
    // Simbolo ausente nao derruba o jogo: o Mago fica indisponivel
    // e a tela avisa (sem escrita original nao ha consagracao
    // segura).
    mageSaveGame_ = saveGameAddress;
    mageCalc_ = calcHeroStatAddress;
    mageSetSkill_ = setSkillDataAddress;
    return true;
}

bool ArmImportRuntime::mageGate(std::string &reason, uint16_t &slot) {
    slot = 0;
    if (!mageGame_ || !mageAvailable()) {
        reason = "MAGO INDISPONIVEL NESTA BUILD";
        return false;
    }
    uint32_t canvasPtr = 0, canvas = 0;
    uint16_t mode = 0, busy = 0;
    if (!readBytes(mageBase_ + 0x44240u, &canvasPtr, 4) ||
        !readBytes(canvasPtr, &canvas, 4) || canvas != mageCanvas_ ||
        !readBytes(mageGame_ + 0x4854u, &mode, 2) || mode != 0 ||
        !readBytes(mageGame_ + 0x4866u, &busy, 2) || busy != 0) {
        reason = "ABRA O MAGO DURANTE O JOGO";
        return false;
    }
    int16_t curHp = 0;
    if (!readBytes(mageGame_ + kMageHp, &curHp, 2) || curHp <= 0) {
        reason = "PERSONAGEM MORTO";
        return false;
    }
    if (!readBytes(mageGame_ + 0x4886u, &slot, 2) || slot > 9) {
        reason = "PERSONAGEM NAO CARREGADO";
        return false;
    }
    return true;
}

bool ArmImportRuntime::mageLoadBook(std::string &error) {
    if (mageBookLoaded_) return !mageBookBroken_;
    mageBookLoaded_ = true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        mageBookBroken_ = true;
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const auto path = dir / "mage-v1.txt";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        mageBook_ = destinia_mage::Book{}; // 1a vez: livro novo
        return true;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        mageBookBroken_ = true;
        error = "ARQUIVO DO MAGO ILEGIVEL";
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    std::string parseError;
    if (!destinia_mage::parse(text, mageBook_, parseError)) {
        // Preserva o arquivo como esta: nada apagado/regenerado.
        mageBookBroken_ = true;
        error = "ARQUIVO DO MAGO ILEGIVEL";
        return false;
    }
    return true;
}

bool ArmImportRuntime::mageWriteBook(std::string &error) {
    if (mageBookBroken_) {
        error = "ARQUIVO DO MAGO ILEGIVEL";
        return false;
    }
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto path = dir / "mage-v1.txt";
    if (std::filesystem::is_regular_file(path, ec)) {
        std::filesystem::copy_file(
            path, dir / "mage-v1.txt.bak",
            std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "NAO DEU P/ GUARDAR COPIA DO MAGO";
            return false;
        }
    }
    const std::string text = destinia_mage::serialize(mageBook_);
    const auto temp = dir / ".destinia-mage-mage-v1.txt.tmp";
    {
        std::FILE *file = std::fopen(temp.string().c_str(), "wb");
        if (!file) {
            error = "NAO DEU P/ GRAVAR O MAGO";
            return false;
        }
        const bool wrote =
            std::fwrite(text.data(), 1, text.size(), file) ==
            text.size();
        const bool flushed = std::fflush(file) == 0;
#if defined(__APPLE__) || defined(__linux__)
        const bool synced = flushed && ::fsync(::fileno(file)) == 0;
#else
        const bool synced = flushed;
#endif
        const bool closed = std::fclose(file) == 0;
        if (!wrote || !synced || !closed) {
            std::filesystem::remove(temp, ec);
            error = "NAO DEU P/ GRAVAR O MAGO";
            return false;
        }
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        error = "NAO DEU P/ PUBLICAR O MAGO";
        return false;
    }
    // Confere relendo: o que ficou no disco e o espelho em memoria.
    std::ifstream in(path, std::ios::binary);
    const std::string back((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    destinia_mage::Book check;
    std::string parseError;
    if (!in || !destinia_mage::parse(back, check, parseError) ||
        destinia_mage::serialize(check) != text) {
        error = "MAGO GRAVADO NAO CONFERE";
        return false;
    }
    return true;
}

bool ArmImportRuntime::mageSnapshotBefore(std::string &error) {
#if !DESTINIA_NATIVE_SAFE_SAVE
    error = "BACKUP DO SAVE INDISPONIVEL NESTA COMPILACAO";
    return false;
#else
    if (mageSnapshotDone_) return true;
    const auto dir = stashSaveDir();
    if (dir.empty()) {
        error = "PASTA DO SAVE INDISPONIVEL";
        return false;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(__APPLE__) || defined(__linux__)
    localtime_r(&now, &local);
#else
    local = *std::localtime(&now);
#endif
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d-%02d%02d%02d",
                  local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                  local.tm_hour, local.tm_min, local.tm_sec);
    std::filesystem::path outPath;
    std::string snapshotError;
    if (!destinia::savebackup::createSnapshot(
            dir, stamp, "antes-do-mago",
            static_cast<int64_t>(now), 72, outPath, snapshotError)) {
        error = "BACKUP ANTES DO MAGO FALHOU: " + snapshotError;
        return false;
    }
    mageSnapshotDone_ = true;
    return true;
#endif
}

destinia_mage::State ArmImportRuntime::mageState() {
    using namespace destinia_mage;
    State state;
    std::string reason;
    uint16_t slot = 0;
    if (!mageGate(reason, slot)) {
        state.reason = reason;
        return state;
    }
    std::string error;
    if (!mageLoadBook(error)) {
        state.reason = error;
        return state;
    }
    uint16_t level = 0, points = 0, baseClass = 0;
    std::array<uint16_t, 4> attrs{};
    std::array<uint8_t, kSkillCount> levels{};
    if (!readBytes(mageGame_ + kMageLevel, &level, 2) ||
        !readBytes(mageGame_ + kMageAttrs, attrs.data(), 8) ||
        !readBytes(mageGame_ + kMagePoints, &points, 2) ||
        !readBytes(mageGame_ + kMageBaseClass, &baseClass, 2) ||
        !readBytes(mageGame_ + kMageSkills, levels.data(),
                   kSkillCount)) {
        state.reason = "PERSONAGEM ILEGIVEL";
        return state;
    }
    state.slot = slot;
    state.level = level;
    state.baseClass = baseClass;
    const Mark &mark = mageBook_.marks[slot];
    state.isMage = mark.present;
    state.mageSinceLevel = mark.level;
    state.mageSinceDate = mark.dateKey;
    for (int i = 0; i < 4; ++i) state.attrs[i] = attrs[i];
    state.target = mageAttrs(level);
    state.skillPoints = points;
    state.skillsSane = skillRefund(levels, state.skillSpent);
    state.available = true;
    return state;
}

// kind 0 = consagrar, 1 = desfazer.
bool ArmImportRuntime::mageApply(int kind, std::string &message) {
    using namespace destinia_mage;
    State state = mageState();
    if (const char *blocked =
            kind == 0 ? canConsecrate(state) : canRevert(state)) {
        message = blocked;
        return false;
    }
    std::string error;
    if (!mageSnapshotBefore(error)) {
        message = error;
        return false;
    }
    std::string reason;
    uint16_t slot = 0;
    if (!mageGate(reason, slot) || slot != state.slot) {
        message = reason.empty() ? "PERSONAGEM MUDOU - REABRA O MAGO"
                                 : reason;
        return false;
    }
    // Foto da regiao tocada (habilidades..nivel) p/ rollback.
    const uint32_t regionAt = mageGame_ + kMageSkills;
    const size_t regionBytes = 0x4900u - kMageSkills;
    std::vector<uint8_t> before(regionBytes);
    if (!readBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes))) {
        message = "PERSONAGEM ILEGIVEL";
        return false;
    }
    const Book bookBefore = mageBook_;
    uint32_t ignored = 0;
    auto recalc = [&]() {
        bool ok = invokeArm(mageSetSkill_, 0, 0, 0, ignored);
        ok = invokeArm(mageCalc_, 0, 0, 0, ignored) && ok;
        return ok;
    };
    auto rollback = [&](const char *why) {
        writeBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes));
        recalc();
        mageBook_ = bookBefore;
        std::string writeError;
        mageWriteBook(writeError);
        message = why;
        return false;
    };
    // Identidade primeiro (sidecar antes da memoria, igual ao
    // resgate das bounties): se o app morrer no meio, a marca e o
    // snapshot contam a historia e desfazer restaura.
    if (kind == 0) {
        mageBook_.marks[slot] =
            Mark{true, state.baseClass, state.level, mageTodayKey()};
    } else {
        mageBook_.marks[slot] = Mark{};
    }
    if (!mageWriteBook(error)) {
        mageBook_ = bookBefore;
        message = error;
        return false;
    }
    // Escrita original do pergaminho (build 70) com o perfil do
    // Mago (consagrar) ou o perfil base (desfazer).
    const std::array<int, 4> target =
        kind == 0 ? mageAttrs(state.level) : baseAttrs(state.level);
    std::array<uint8_t, 26> zero{};
    zero.fill(0);
    bool wrote =
        writeBytes(mageGame_ + kMageBonus, zero.data(), zero.size());
    for (int i = 0; i < 4; ++i) {
        const uint16_t value = static_cast<uint16_t>(target[i]);
        wrote = writeBytes(mageGame_ + kMageAttrs + 2u * i, &value,
                           2) &&
                wrote;
    }
    const uint16_t tail = static_cast<uint16_t>(state.level - 1);
    wrote = writeBytes(mageGame_ + kMageAttrTail, &tail, 2) && wrote;
    // Consagrar devolve os pontos gastos (conservacao); desfazer
    // nao mexe nas habilidades.
    if (kind == 0 && state.skillSpent > 0) {
        std::array<uint8_t, kSkillCount> zeroSkills{};
        zeroSkills.fill(0);
        const uint16_t points = static_cast<uint16_t>(
            state.skillPoints + state.skillSpent);
        wrote = writeBytes(mageGame_ + kMageSkills, zeroSkills.data(),
                           zeroSkills.size()) &&
                wrote;
        wrote = writeBytes(mageGame_ + kMagePoints, &points, 2) &&
                wrote;
    }
    if (!wrote) return rollback("MAGO FALHOU - NADA MUDOU");
    if (!recalc()) return rollback("MAGO FALHOU - NADA MUDOU");
    // Confere a memoria antes de gravar o save.
    State after = mageState();
    bool applied = after.available && after.isMage == (kind == 0);
    for (int i = 0; i < 4; ++i)
        applied = applied && after.attrs[i] >= target[i];
    if (kind == 0)
        applied = applied && after.skillSpent == 0 &&
                  after.skillPoints ==
                      state.skillPoints + state.skillSpent;
    if (!applied) return rollback("MAGO NAO CONFERE - NADA MUDOU");
    // SaveGame original com assinatura conferida, igual ao bau.
    auto saveSignature = [this]() {
        std::string signature;
        const auto dir = stashSaveDir();
        std::error_code ec;
        if (dir.empty() || !std::filesystem::is_directory(dir, ec))
            return signature;
        std::vector<std::filesystem::path> paths;
        for (const auto &entry :
             std::filesystem::directory_iterator(dir, ec))
            paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto &path : paths) {
            const std::string name = path.filename().string();
            if (name != "msave.dat" &&
                !(name.rfind("save", 0) == 0 && name.size() > 8 &&
                  name.compare(name.size() - 4, 4, ".dat") == 0))
                continue;
            const auto mtime =
                std::filesystem::last_write_time(path, ec);
            signature +=
                name + ":" +
                std::to_string(static_cast<uint64_t>(
                    std::filesystem::file_size(path, ec))) +
                ":" +
                std::to_string(static_cast<int64_t>(
                    mtime.time_since_epoch().count())) +
                ";";
        }
        return signature;
    };
    const std::string signatureBefore = saveSignature();
    if (!invokeArm(mageSaveGame_, slot, 0, 0, ignored) ||
        saveSignature() == signatureBefore) {
        // Save nao gravou: volta memoria e marca e tenta gravar o
        // estado original de novo, p/ disco e memoria concordarem.
        writeBytes(regionAt, before.data(),
                   static_cast<uint32_t>(regionBytes));
        recalc();
        mageBook_ = bookBefore;
        std::string writeError;
        mageWriteBook(writeError);
        invokeArm(mageSaveGame_, slot, 0, 0, ignored);
        message = "SAVE NAO GRAVOU - NADA MUDOU";
        return false;
    }
    ++mageCount_;
    message = kind == 0
        ? "MAGO CONSAGRADO: " + attrLine(target) + ", +" +
              std::to_string(state.skillSpent) +
              " PONTOS P/ MAGIAS"
        : "MAGO DESFEITO: ATRIBUTOS BASE RESTAURADOS";
    return true;
}

bool ArmImportRuntime::readCameraMap(int32_t &camX, int32_t &camY,
                                     int32_t &mapTilesW,
                                     int32_t &mapTilesH) {
    int16_t values[4] = {};
    // Game+18552/18554 = camera X/Y; curMapData+0/+2 = tiles.
    if (!readBytes(wideImageBase_ + 0x77ee0u + 18552u, &values[0], 2) ||
        !readBytes(wideImageBase_ + 0x77ee0u + 18554u, &values[1], 2) ||
        !readBytes(wideImageBase_ + 0x80b18u, &values[2], 2) ||
        !readBytes(wideImageBase_ + 0x80b18u + 2u, &values[3], 2))
        return false;
    camX = values[0]; camY = values[1];
    mapTilesW = values[2]; mapTilesH = values[3];
    return true;
}

void ArmImportRuntime::centerSmallMapCamera() {
    int32_t camX = 0, camY = 0, mapW = 0, mapH = 0;
    if (!readCameraMap(camX, camY, mapW, mapH)) return;
    if (mapW <= 0 || mapH <= 0) return;
    const int32_t dims[2] = {mapW * 16, mapH * 16};
    const int32_t screen[2] = {static_cast<int32_t>(screenWidth_), 240};
    const int32_t cam[2] = {camX, camY};
    for (int axis = 0; axis < 2; ++axis) {
        int32_t centered = 0;
        if (!destinia_viewport::centeredCamera(dims[axis], screen[axis],
                                               centered))
            continue;
        if (cam[axis] == centered) continue;
        const int16_t value = static_cast<int16_t>(centered);
        writeBytes(wideImageBase_ + 0x77ee0u + 18552u +
                       static_cast<uint32_t>(2 * axis),
                   &value, sizeof(value));
    }
}

void ArmImportRuntime::onWideCameraWrite(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    static_cast<ArmImportRuntime *>(opaque)->centerSmallMapCamera();
}

void ArmImportRuntime::onWideMapEdge(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t lr = 0, xRaw = 0, yRaw = 0;
    if (!rt->readReg(UC_ARM_REG_LR, lr) ||
        !rt->readReg(UC_ARM_REG_R1, xRaw) ||
        !rt->readReg(UC_ARM_REG_R2, yRaw))
        return;
    // So tiles chamados de dentro de Map_drawBuff (660 bytes).
    const uint32_t caller = lr & ~1u;
    const uint32_t begin = rt->wideImageBase_ + 0x19308u;
    if (caller < begin || caller >= begin + 660u) return;
    rt->centerSmallMapCamera();
    int32_t camX = 0, camY = 0, mapW = 0, mapH = 0;
    if (!rt->readCameraMap(camX, camY, mapW, mapH)) return;
    if (destinia_viewport::tileOutsideMap(
            static_cast<int32_t>(xRaw), static_cast<int32_t>(yRaw),
            camX, camY, mapW, mapH)) {
        rt->writeReg(UC_ARM_REG_R1, 0x4000u); // clipping descarta
        ++rt->wideRejects_;
    }
}

void ArmImportRuntime::onWideMapClear(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    rt->centerSmallMapCamera();
    uint32_t idx = 0;
    if (!rt->readReg(UC_ARM_REG_R0, idx) || idx >= 5) return;
    // frameBuffer[idx] -> {largura, altura, pixels RGB565}; vetor
    // em 0x4ef5c (mesmo endereco do host_zoom).
    uint32_t entry = 0;
    if (!rt->readBytes(rt->wideImageBase_ + 0x4ef5cu + 4u * idx,
                       &entry, 4) || !entry)
        return;
    uint32_t dims[2] = {};
    uint32_t pixels = 0;
    if (!rt->readBytes(entry, dims, sizeof(dims)) ||
        !rt->readBytes(entry + 8u, &pixels, 4) || !pixels)
        return;
    const int32_t fbW = static_cast<int32_t>(dims[0]);
    const int32_t fbH = static_cast<int32_t>(dims[1]);
    if (fbW <= 0 || fbH <= 0 || fbW > 4096 || fbH > 4096) return;
    int32_t camX = 0, camY = 0, mapW = 0, mapH = 0;
    if (!rt->readCameraMap(camX, camY, mapW, mapH)) return;
    if (mapW <= 0 || mapH <= 0) return; // mapa ainda nao carregado
    const destinia_viewport::MapRect rect =
        destinia_viewport::mapRect(camX, camY, mapW, mapH, fbW, fbH);
    if (rect.coversAll) return; // mapa cobre a tela: nada a pintar
    // Pinta so as margens (linhas inteiras fora do mapa + faixas
    // laterais), direto no heap do convidado quando possivel.
    auto fillSpan = [&](int32_t x, int32_t y, int32_t count) {
        if (count <= 0) return;
        const uint32_t address = pixels +
            static_cast<uint32_t>((y * fbW + x) * 2);
        const size_t bytes = static_cast<size_t>(count) * 2u;
        if (rt->hasDirectHeap_ && address >= kHeapBase &&
            static_cast<uint64_t>(address) + bytes <=
                static_cast<uint64_t>(kHeapBase) + kHeapSize) {
            uint16_t *dst = reinterpret_cast<uint16_t *>(
                rt->directHeap_.data() + (address - kHeapBase));
            for (int32_t i = 0; i < count; ++i)
                dst[i] = destinia_viewport::kMapBackground;
            return;
        }
        if (static_cast<int32_t>(rt->wideMarginRow_.size()) < count)
            rt->wideMarginRow_.assign(
                static_cast<size_t>(count),
                destinia_viewport::kMapBackground);
        rt->writeBytes(address, rt->wideMarginRow_.data(), bytes);
    };
    for (int32_t y = 0; y < fbH; ++y) {
        if (y < rect.y0 || y >= rect.y1) {
            fillSpan(0, y, fbW);
            continue;
        }
        fillSpan(0, y, rect.x0);
        fillSpan(rect.x1, y, fbW - rect.x1);
    }
}

// Build 53: Grp_drawClipWImageP (+0xbb90) inteiro em nativo. Antes
// so a coluna do modo normal (+0xbd96) era substituida; a medicao
// ao vivo na gameplay da build 52 (872.440 instrucoes/quadro na
// funcao + 137.408 no _Grp_drawAura16, 8,7-9,5 FPS) mostrou o
// custo no setup/clipping/lacos e nos modos inline/callees.
//
// Mesmo desenho da build 52: hook na entrada sem remendar, casos
// cobertos executam em C++ e voltam pelo LR (com o write-back de
// sx/sy/sw/sh na pilha que o clip original faz); fora deles nao
// toca em nada e o corpo emulado roda com os hooks internos atuais
// (coluna normal, Dodge, ALPHA16, PxlMultiply, Screen/AlpScreen).
// Semantica/formulas em destinia_drawclip.h, transcritas da
// desmontagem de todos os drawOp (0-22 e normal).
bool ArmImportRuntime::enableNativeDrawClip(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry=imageBase+0x0000bb90u;
    uint16_t op0=0,op1=0;
    uint32_t literal=0,gotOffset=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0xbe94u,&literal,sizeof(literal)) ||
        !readBytes(imageBase+0xbe98u,&gotOffset,sizeof(gotOffset)) ||
        op0!=0xb5f0u || op1!=0x465fu ||
        literal!=0x00038520u || gotOffset!=0x164u) {
        error="Grp_drawClipWImageP: assinatura Thumb inesperada";
        return false;
    }
    // pc em +0xbba4 vale +0xbba8; +0xbba8+0x38520 = GOT em +0x440c8.
    const uint32_t got=imageBase+0x440c8u;
    auto readSlot=[&](uint32_t offset,uint32_t &out,const char *what) {
        if (!readBytes(got+offset,&out,sizeof(out)) || !out) {
            error=std::string("Grp_drawClipWImageP: ponteiro invalido (")+
                  what+")";
            return false;
        }
        return true;
    };
    if (!readSlot(0x164u,drawClipGrpCtxPtr_,"Grp") ||
        !readSlot(0x258u,drawClipFbTablePtr_,"tabela de framebuffers") ||
        !readSlot(0x24cu,drawClipScreenWidthPtr_,"largura da tela") ||
        !readSlot(0x2e0u,drawClipScreenHeightPtr_,"altura da tela") ||
        !readSlot(0x0ccu,drawClipDptrTablePtr_,"tabela DPTR") ||
        !readSlot(0x07cu,drawClipMaskPtrs_[0],"mascara R") ||
        !readSlot(0x214u,drawClipMaskPtrs_[1],"mascara B") ||
        !readSlot(0x2c8u,drawClipMaskPtrs_[2],"mascara G") ||
        !readSlot(0x2bcu,drawClipAlphaWords_[0],"ALPHA16 a") ||
        !readSlot(0x20cu,drawClipAlphaWords_[1],"ALPHA16 b") ||
        !readSlot(0x264u,drawClipAlphaWords_[2],"ALPHA16 mixed"))
        return false;
    const uc_err e=uc_hook_add(
        uc_,&fastDrawClipHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastDrawClip),this,entry,entry);
    if (e!=UC_ERR_OK) {
        error=std::string("Grp_drawClipWImageP hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastDrawClip(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t handleRaw=0,xRaw=0,yRaw=0,img=0,sp=0,lr=0;
    uint32_t stackArgs[6]={};
    if (!rt->readReg(UC_ARM_REG_R0,handleRaw) ||
        !rt->readReg(UC_ARM_REG_R1,xRaw) ||
        !rt->readReg(UC_ARM_REG_R2,yRaw) ||
        !rt->readReg(UC_ARM_REG_R3,img) ||
        !rt->readReg(UC_ARM_REG_SP,sp) ||
        !rt->readReg(UC_ARM_REG_LR,lr) ||
        !rt->readBytes(sp,stackArgs,sizeof(stackArgs))) {
        ++rt->nativeDrawClipFallbacks_;
        return; // corpo original decide (e falha igual, se for o caso)
    }
    const int32_t handle=static_cast<int32_t>(handleRaw);
    const int32_t x=static_cast<int32_t>(xRaw);
    const int32_t y=static_cast<int32_t>(yRaw);
    const int32_t sx=static_cast<int32_t>(stackArgs[0]);
    const int32_t sy=static_cast<int32_t>(stackArgs[1]);
    const int32_t sw=static_cast<int32_t>(stackArgs[2]);
    const int32_t sh=static_cast<int32_t>(stackArgs[3]);
    const int32_t flip=static_cast<int32_t>(stackArgs[4]);
    const int32_t palIndex=static_cast<int32_t>(stackArgs[5]);
    auto fallback=[&]() { ++rt->nativeDrawClipFallbacks_; };
    // Retorno pelo LR, com o write-back do clip quando ele rodou.
    auto done=[&](const destinia_drawclip::Plan *clipped) {
        if (clipped) {
            const uint32_t out[4]={
                static_cast<uint32_t>(clipped->sx),
                static_cast<uint32_t>(clipped->sy),
                static_cast<uint32_t>(clipped->sw),
                static_cast<uint32_t>(clipped->sh)};
            rt->writeBytes(sp,out,sizeof(out));
        }
        ++rt->nativeDrawClipCalls_;
        rt->writeReg(UC_ARM_REG_PC,lr);
    };
    uint32_t screenHandle=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_,&screenHandle,4)) {
        fallback();
        return;
    }
    // Tela: o original retorna antes de qualquer chamada/mutacao.
    if (handleRaw==screenHandle) { done(nullptr); return; }
    if (!img || handle<0 || handle>4) { fallback(); return; }
    // Dimensoes/ponteiro iguais aos MC_GRP_GET_FRAME_BUFFER_*.
    int32_t fbW=0,fbH=0;
    uint32_t fbPtr=0;
    {
        uint32_t entry=0,w=0,h=0;
        if (!rt->readBytes(rt->drawClipFbTablePtr_+
                           static_cast<uint32_t>(handle)*4u,&entry,4)) {
            fallback();
            return;
        }
        if (handle==0) {
            if (!rt->readBytes(rt->drawClipScreenWidthPtr_,&w,4) ||
                !rt->readBytes(rt->drawClipScreenHeightPtr_,&h,4)) {
                fallback();
                return;
            }
        } else if (entry) {
            if (!rt->readBytes(entry,&w,4) ||
                !rt->readBytes(entry+4u,&h,4)) {
                fallback();
                return;
            }
        }
        if (entry && !rt->readBytes(entry+8u,&fbPtr,4)) {
            fallback();
            return;
        }
        fbW=static_cast<int32_t>(w);
        fbH=static_cast<int32_t>(h);
    }
    if (fbW<=0 || fbH<=0 || fbW>2048 || fbH>2048) {
        fallback();
        return;
    }
    uint32_t imgId=0,desc=0;
    uint16_t imgW=0,imgH=0;
    int16_t anchorX=0,anchorY=0;
    if (!rt->readBytes(img,&imgId,4) ||
        !rt->readBytes(img+4u,&desc,4) || !desc ||
        !rt->readBytes(img+8u,&imgW,2) ||
        !rt->readBytes(img+0xau,&imgH,2) ||
        !rt->readBytes(img+0xcu,&anchorX,2) ||
        !rt->readBytes(img+0xeu,&anchorY,2)) {
        fallback();
        return;
    }
    const destinia_drawclip::Plan p=destinia_drawclip::plan(
        x,y,sx,sy,sw,sh,flip,anchorX,anchorY,fbW,fbH);
    if (!p.draws()) { done(&p); return; }
    auto getDptr=[&](uint32_t id,uint32_t &out) {
        out=0;
        if (id-1u>0x1387u) return true; // MC_GETDPTR devolve 0
        return rt->readBytes(rt->drawClipDptrTablePtr_+(id-1u)*4u,
                             &out,4);
    };
    uint32_t srcBase=0;
    if (!getDptr(imgId,srcBase)) { fallback(); return; }
    if (!srcBase) { done(&p); return; }
    uint32_t bpp=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_+0x48u,&bpp,4)) {
        fallback();
        return;
    }
    if (bpp!=0x10u) { done(&p); return; }
    uint32_t descId=0;
    uint16_t descEntries=0;
    if (!rt->readBytes(desc,&descId,4) ||
        !rt->readBytes(desc+6u,&descEntries,2)) {
        fallback();
        return;
    }
    uint32_t paletteBase=0;
    if (!getDptr(descId,paletteBase)) { fallback(); return; }
    const int64_t paletteAddr=static_cast<int64_t>(paletteBase)+
        static_cast<int64_t>(palIndex)*descEntries*2;
    // Fora destes casos o original leria fora da imagem/paleta ou
    // desenharia em ponteiro nulo: fallback preserva exato.
    if (!paletteBase || !fbPtr || palIndex<0 ||
        paletteAddr<0 || paletteAddr>0xffffffffLL ||
        p.sx<0 || p.sy<0 ||
        static_cast<int64_t>(p.sx)+p.sw>imgW ||
        static_cast<int64_t>(p.sy)+p.sh>imgH ||
        p.sw>2048 || p.sh>2048) {
        fallback();
        return;
    }
    const uint32_t palette=static_cast<uint32_t>(paletteAddr);
    destinia_drawclip::Context ctx;
    uint32_t dodgeRaw=0,screenWRaw=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_+0x50u,&ctx.key,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x64u,&ctx.drawOp,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x68u,&ctx.alpha,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x70u,&dodgeRaw,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x5cu,&screenWRaw,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[0],&ctx.maskR,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[1],&ctx.maskB,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[2],&ctx.maskG,4)) {
        fallback();
        return;
    }
    ctx.dodgeColor=static_cast<uint16_t>(dodgeRaw);
    ctx.screenW=static_cast<uint16_t>(screenWRaw);
    // Faixas acessadas (bytes no convidado): fonte recortada, paleta
    // e a caixa do destino (incl. a fonte deslocada do aura).
    const int64_t srcFirst=static_cast<int64_t>(srcBase)+
        static_cast<int64_t>(p.sy)*imgW+p.sx;
    const int64_t srcLast=srcFirst+
        static_cast<int64_t>(p.sh-1)*imgW+p.sw;
    const int64_t dstFirst=static_cast<int64_t>(fbPtr)+
        2*(static_cast<int64_t>(p.rectY)*fbW+p.rectX);
    const int64_t innerSpan=static_cast<int64_t>(p.b)*(p.sw-1);
    const int64_t outerSpan=
        (static_cast<int64_t>(p.b)*p.sw+p.c)*(p.sh-1);
    int64_t dstMin=dstFirst+2*std::min<int64_t>(
        0,std::min(innerSpan,std::min(outerSpan,innerSpan+outerSpan)));
    int64_t dstMax=dstFirst+2*std::max<int64_t>(
        0,std::max(innerSpan,std::max(outerSpan,innerSpan+outerSpan)))+2;
    int64_t regionMin=dstMin,regionMax=dstMax;
    if (ctx.drawOp==9) {
        const int64_t off=2LL*destinia_drawclip::auraOffsetPixels(
            p.b,p.c,ctx.screenW);
        regionMin=std::min(regionMin,dstMin+off);
        regionMax=std::max(regionMax,dstMax+off);
    }
    if (srcFirst<0 || srcLast>0xffffffffLL || dstMin<0 ||
        regionMin<0 || regionMax>0xffffffffLL ||
        regionMax-regionMin>16*1024*1024) {
        fallback();
        return;
    }
    // Sobreposicao destino x fonte/paleta/ctx/globais/pilha/structs:
    // o original rele key/alpha/mascaras e le fonte/paleta durante a
    // escrita; sem disjuncao, snapshot mudaria o resultado.
    auto overlaps=[&](int64_t lo,int64_t hi) {
        return dstMin<hi && lo<dstMax;
    };
    if (overlaps(srcFirst,srcLast) ||
        overlaps(palette,static_cast<int64_t>(palette)+512) ||
        overlaps(rt->drawClipGrpCtxPtr_,
                 static_cast<int64_t>(rt->drawClipGrpCtxPtr_)+0x7c) ||
        overlaps(sp,static_cast<int64_t>(sp)+0x18) ||
        overlaps(img,static_cast<int64_t>(img)+0x10) ||
        overlaps(desc,static_cast<int64_t>(desc)+8) ||
        overlaps(rt->drawClipMaskPtrs_[0],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[0])+4) ||
        overlaps(rt->drawClipMaskPtrs_[1],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[1])+4) ||
        overlaps(rt->drawClipMaskPtrs_[2],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[2])+4) ||
        overlaps(rt->drawClipAlphaWords_[0],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[0])+4) ||
        overlaps(rt->drawClipAlphaWords_[1],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[1])+4) ||
        overlaps(rt->drawClipAlphaWords_[2],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[2])+4)) {
        fallback();
        return;
    }
    // Fonte recortada + paleta em buffers reutilizados.
    rt->drawClipIndices_.resize(static_cast<size_t>(p.sw)*p.sh);
    for (int32_t row=0;row<p.sh;++row) {
        if (!rt->readBytes(
                static_cast<uint32_t>(srcFirst+
                    static_cast<int64_t>(row)*imgW),
                rt->drawClipIndices_.data()+
                    static_cast<size_t>(row)*p.sw,
                static_cast<size_t>(p.sw))) {
            fallback();
            return;
        }
    }
    std::array<uint16_t,256> colors{};
    if (!rt->readBytes(palette,colors.data(),512u)) {
        fallback();
        return;
    }
    destinia_drawclip::Scratch scratch;
    auto writeScratch=[&]() {
        if (scratch.hasA)
            rt->writeBytes(rt->drawClipAlphaWords_[0],
                           &scratch.a,sizeof(scratch.a));
        if (scratch.hasB)
            rt->writeBytes(rt->drawClipAlphaWords_[1],
                           &scratch.b,sizeof(scratch.b));
        if (scratch.hasMixed)
            rt->writeBytes(rt->drawClipAlphaWords_[2],
                           &scratch.mixed,sizeof(scratch.mixed));
    };
    // Caminho direto no heap do convidado (o do iPhone): valida a
    // regiao inteira antes de escrever o primeiro pixel; o aura le
    // do proprio destino, em ordem, como o original.
    if (rt->hasDirectHeap_ && regionMin>=kHeapBase &&
        regionMax<=static_cast<int64_t>(kHeapBase)+kHeapSize) {
        uint16_t *dst=reinterpret_cast<uint16_t *>(
            rt->directHeap_.data()+(dstFirst-kHeapBase));
        destinia_drawclip::draw(dst,rt->drawClipIndices_.data(),
                                colors.data(),p,ctx,&scratch);
        writeScratch();
        done(&p);
        return;
    }
    if (rt->hasDirectHeap_ && dstMin>=kHeapBase) {
        fallback(); // destino no heap mas regiao fora dele
        return;
    }
    // Fora do heap direto (teste no host): regiao inteira em buffer,
    // desenha e devolve; fora dos pixels do sprite os bytes voltam
    // iguais aos lidos (disjuncao ja garantida acima).
    const size_t regionBytes=static_cast<size_t>(regionMax-regionMin);
    rt->drawClipRegion_.resize(regionBytes/2);
    if (!rt->readBytes(static_cast<uint32_t>(regionMin),
                       rt->drawClipRegion_.data(),regionBytes)) {
        fallback();
        return;
    }
    uint16_t *dst=rt->drawClipRegion_.data()+(dstFirst-regionMin)/2;
    destinia_drawclip::draw(dst,rt->drawClipIndices_.data(),
                            colors.data(),p,ctx,&scratch);
    if (!rt->writeBytes(static_cast<uint32_t>(regionMin),
                        rt->drawClipRegion_.data(),regionBytes)) {
        rt->fail("Grp_drawClipWImageP: escrita do destino falhou");
        return;
    }
    writeScratch();
    done(&p);
}

void ArmImportRuntime::onFastFillRow(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *runtime=static_cast<ArmImportRuntime *>(opaque);
    uint32_t begin=0,end=0,color=0;
    if (!runtime->readReg(UC_ARM_REG_R3,begin) ||
        !runtime->readReg(UC_ARM_REG_R2,end) ||
        !runtime->readReg(UC_ARM_REG_R5,color)) {
        runtime->fail("RGB565 fill: falha nos registradores"); return;
    }
    if (end<=begin || (end-begin)>400u*240u*2u ||
        ((end-begin)&1u)) {
        runtime->fail("RGB565 fill: intervalo ARM32 invalido"); return;
    }
    const bool direct=runtime->hasDirectHeap_ &&
        begin>=kHeapBase &&
        static_cast<uint64_t>(end)<=
            static_cast<uint64_t>(kHeapBase)+kHeapSize;
    if (direct) {
        uint8_t *dst=runtime->directHeap_.data()+begin-kHeapBase;
        const uint8_t lo=static_cast<uint8_t>(color);
        const uint8_t hi=static_cast<uint8_t>(color>>8);
        for (size_t i=0;i<end-begin;i+=2) {
            dst[i]=lo;
            dst[i+1]=hi;
        }
        ++runtime->directFillRows_;
    } else {
        std::vector<uint16_t> pixels(
            (end-begin)/2,static_cast<uint16_t>(color));
        if (!runtime->writeBytes(begin,pixels.data(),end-begin))
            runtime->fail("RGB565 fill: destino ARM32 invalido");
    }
}

// Optimized version of the Thumb image/palette column at Grp_drawClipWImageP
// +0x206. The surrounding sprite clipping and rendering modes remain ARM32.
bool ArmImportRuntime::enableNativeSpriteColumn(
    uint32_t imageBase, std::string &error) {
    const uint32_t loop=imageBase+0x0000bd96;
    uint16_t original=0;
    if (!readBytes(loop,&original,sizeof(original)) || original!=0x5cf2) {
        error="Sprite ARM32 hot loop signature mismatch";
        return false;
    }
    const uint16_t skipColumn=0xe00c; // Thumb b to +0x1c, 0xbdb2.
    if (!writeBytes(loop,&skipColumn,sizeof(skipColumn))) {
        error="Nao foi possivel ativar native sprite";
        return false;
    }
    const uc_err e=uc_hook_add(
        uc_,&fastSpriteHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastSpriteColumn),this,loop,loop);
    if (e!=UC_ERR_OK) {
        writeBytes(loop,&original,sizeof(original));
        error=std::string("Sprite hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastSpriteColumn(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *runtime=static_cast<ArmImportRuntime *>(opaque);
    uint32_t src=0,dst=0,palette=0,grp=0,stack=0,col=0;
    if (!runtime->readReg(UC_ARM_REG_R6,src) ||
        !runtime->readReg(UC_ARM_REG_R5,dst) ||
        !runtime->readReg(UC_ARM_REG_R7,palette) ||
        !runtime->readReg(UC_ARM_REG_R8,grp) ||
        !runtime->readReg(UC_ARM_REG_SP,stack) ||
        !runtime->readReg(UC_ARM_REG_R3,col)) {
        runtime->fail("Sprite ARM32: registradores invalidos"); return;
    }
    uint32_t countRaw=0,stepRaw=0,key=0;
    if (!runtime->readBytes(stack+0x78,&countRaw,4) ||
        !runtime->readBytes(stack+0x24,&stepRaw,4) ||
        !runtime->readBytes(grp+0x50,&key,4)) {
        runtime->fail("Sprite ARM32: metadados invalidos"); return;
    }
    const int32_t count=static_cast<int32_t>(countRaw);
    const int32_t step=static_cast<int32_t>(stepRaw);
    if (col!=0 || count<1 || count>1024 || !step) {
        runtime->fail("Sprite ARM32: coluna fora dos limites"); return;
    }
    const int64_t last=static_cast<int64_t>(dst)+
        static_cast<int64_t>(count-1)*step;
    const int64_t first=std::min<int64_t>(dst,last);
    const int64_t after=std::max<int64_t>(dst,last)+2;
    if (first<1 || after>UINT32_MAX ||
        after-first>1024*1024) {
        runtime->fail("Sprite ARM32: framebuffer fora dos limites"); return;
    }
    // Hot path: avoid heap allocations for each of hundreds of columns.
    // Optimization: Cache palette lookup if palette pointer has not changed,
    // avoiding redundant 512-byte copies per column across the frame.
    std::array<uint8_t,1024> indices;
    if (!runtime->readBytes(src,indices.data(),static_cast<size_t>(count))) {
        runtime->fail("Sprite ARM32: leitura de indices invalida"); return;
    }
    if (runtime->lastSpritePalettePtr_ != palette) {
        if (!runtime->readBytes(palette,runtime->cachedSpriteColors_.data(),runtime->cachedSpriteColors_.size()*2)) {
            runtime->fail("Sprite ARM32: leitura de paleta invalida"); return;
        }
        runtime->lastSpritePalettePtr_ = palette;
    }
    const auto &colors = runtime->cachedSpriteColors_;
    const bool direct=runtime->hasDirectHeap_ &&
        first>=kHeapBase &&
        after<=static_cast<int64_t>(kHeapBase)+kHeapSize;
    if (direct) {
        uint8_t *heap=runtime->directHeap_.data();
        const int64_t base=static_cast<int64_t>(dst)-kHeapBase;
        for (int32_t i=0;i<count;++i) {
            const uint16_t color=colors[indices[static_cast<size_t>(i)]];
            if (color==key) continue;
            const size_t offset=static_cast<size_t>(
                base+static_cast<int64_t>(i)*step);
            heap[offset]=static_cast<uint8_t>(color);
            heap[offset+1]=static_cast<uint8_t>(color>>8);
        }
        ++runtime->directSpriteColumns_;
    } else {
        std::vector<uint8_t> pixels(static_cast<size_t>(after-first));
        if (!runtime->readBytes(
                static_cast<uint32_t>(first),pixels.data(),pixels.size())) {
            runtime->fail("Sprite ARM32: leitura de pixels invalida"); return;
        }
        for (int32_t i=0;i<count;++i) {
            const uint16_t color=colors[indices[static_cast<size_t>(i)]];
            if (color==key) continue;
            const auto position=static_cast<size_t>(
                static_cast<int64_t>(dst)+static_cast<int64_t>(i)*step-first);
            pixels[position]=static_cast<uint8_t>(color);
            pixels[position+1]=static_cast<uint8_t>(color>>8);
        }
        if (!runtime->writeBytes(
                static_cast<uint32_t>(first),pixels.data(),pixels.size())) {
            runtime->fail("Sprite ARM32: escrita de pixels invalida"); return;
        }
    }
    const uint32_t nextDst=static_cast<uint32_t>(
        static_cast<int64_t>(dst)+static_cast<int64_t>(count)*step);
    if (!runtime->writeReg(UC_ARM_REG_R5,nextDst) ||
        !runtime->writeReg(UC_ARM_REG_R3,static_cast<uint32_t>(count))) {
        runtime->fail("Sprite ARM32: falha ao atualizar coluna");
    }
}

// Original Thumb _Grp_pxlMultiply at Android ELF +0x9014.
// Only its RGB565 component multiplication is replaced by native C++.
// Game memory, clipping, scheduling and the original .so remain unchanged.
// The exact image signature and GOT layout are pinned to Android 1.0.6.
bool ArmImportRuntime::enableNativePxlMultiply(
    uint32_t imageBase,std::string &error) {
    const uint32_t entry=imageBase+0x00009014u;
    uint16_t op0=0,op1=0;
    uint32_t literal=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0x90a4u,&literal,sizeof(literal)) ||
        op0!=0xb5f0u || op1!=0x464fu || literal!=0x0003b0a2u) {
        error="PxlMultiply: assinatura Thumb original inesperada";
        return false;
    }
    // Original: add r3,pc at +0x9022 (Thumb PC = +4), plus literal.
    pxlMultiplyGotBase_=imageBase+0x9026u+literal;
    const uint16_t returnToLR=0x4770u; // Thumb bx lr
    if (!writeBytes(entry,&returnToLR,sizeof(returnToLR))) {
        error="PxlMultiply: nao foi possivel instalar codigo Thumb";
        return false;
    }
    const uc_err hooked=uc_hook_add(
        uc_,&fastPxlMultiplyHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastPxlMultiply),this,entry,entry);
    if (hooked!=UC_ERR_OK) {
        writeBytes(entry,&op0,sizeof(op0));
        error=std::string("PxlMultiply: hook: ")+uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastPxlMultiply(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    // Read the actual original ARM32 RGB565 configuration lazily: those
    // globals may be initialized by initGame after hooks are installed.
    if (!rt->pxlMultiplyConfigReady_) {
        constexpr std::array<uint32_t,8> offsets={
            0x2b0u,0xbcu,0x1e0u,0x198u,0x118u,0xf8u,0x1e4u,0x170u
        };
        for (size_t i=0;i<offsets.size();++i) {
            uint32_t pointer=0,value=0;
            if (!rt->readBytes(rt->pxlMultiplyGotBase_+offsets[i],
                               &pointer,sizeof(pointer)) ||
                !pointer ||
                !rt->readBytes(pointer,&value,sizeof(value))) {
                rt->fail("PxlMultiply: nao leu parametros RGB565");
                return;
            }
            rt->pxlMultiplyConfig_[i]=value;
        }
        // This acceleration must not silently change a different source
        // color model: refuse unexpected masks or shift counts.
        const auto &x=rt->pxlMultiplyConfig_;
        if (x[0]!=63u || x[1]!=11u || x[2]!=31u ||
            x[3]!=31u || x[4]!=5u || x[5]!=5u ||
            x[6]!=6u || x[7]!=5u) {
            char buf[200];
            std::snprintf(buf,sizeof(buf),
                "PxlMultiply: RGB565 inesperado %u/%u/%u/%u/%u/%u/%u/%u",
                x[0],x[1],x[2],x[3],x[4],x[5],x[6],x[7]);
            rt->fail(buf);
            return;
        }
        rt->pxlMultiplyConfigReady_=true;
    }
    uint32_t a=0,b=0,savedR8=0,savedR9=0;
    if (!rt->readReg(UC_ARM_REG_R0,a) ||
        !rt->readReg(UC_ARM_REG_R1,b) ||
        !rt->readReg(UC_ARM_REG_R8,savedR8) ||
        !rt->readReg(UC_ARM_REG_R9,savedR9)) {
        rt->fail("PxlMultiply: argumentos ARM32 invalidos");
        return;
    }
    // Faithful arithmetic order from original Thumb shifts/muls/orrs.
    const auto &x=rt->pxlMultiplyConfig_;
    const uint32_t hi=(((a>>x[1])&x[3])*((b>>x[1])&x[3])>>x[4])<<x[1];
    const uint32_t mid=(((a>>x[5])&x[0])*((b>>x[5])&x[0])>>x[6])<<x[5];
    const uint32_t low=((a&x[2])*(b&x[2]))>>x[7];
    const uint32_t result=(hi|mid|low)&0xffffu;
    // ARM r2/r3 get original r8/r9 during the function's pop sequence.
    // Original r1 finishes masked; r12 holds the masked second mid-channel.
    if (!rt->writeReg(UC_ARM_REG_R0,result) ||
        !rt->writeReg(UC_ARM_REG_R1,b&x[2]) ||
        !rt->writeReg(UC_ARM_REG_R2,savedR8) ||
        !rt->writeReg(UC_ARM_REG_R3,savedR9) ||
        !rt->writeReg(UC_ARM_REG_R12,(b>>x[5])&x[0])) {
        rt->fail("PxlMultiply: nao atualizou resultado ARM32");
        return;
    }
    ++rt->nativePxlMultiplyCalls_;
}

// Original Android 1.0.6 Thumb loop at ELF +0xb5f2. Only the opaque
// palette-copy pixel loop in Grp_drawSimpleClipWImageP is replaced;
// all clipping, draw modes, row strides and function returns stay in ARM32.
// The .so file on disk is NEVER modified.
bool ArmImportRuntime::enableNativeSimpleClipRow(
    uint32_t imageBase,std::string &error) {
    const uint32_t loop=imageBase+0x0000b5f2u;
    uint16_t original=0;
    if (!readBytes(loop,&original,sizeof(original)) ||
        original!=0x780du) {
        error="SimpleClip: assinatura Thumb inesperada";
        return false;
    }
    // Thumb B from 0xb5f2 (PC=b5f6) to 0xb604 (post-pixel row logic).
    const uint16_t skipPixelLoop=0xe007u;
    if (!writeBytes(loop,&skipPixelLoop,sizeof(skipPixelLoop))) {
        error="SimpleClip: nao foi possivel substituir pixel loop";
        return false;
    }
    const uc_err hooked=uc_hook_add(
        uc_,&fastSimpleClipHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastSimpleClipRow),this,loop,loop);
    if (hooked!=UC_ERR_OK) {
        writeBytes(loop,&original,sizeof(original));
        error=std::string("SimpleClip: hook: ")+uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastSimpleClipRow(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t src=0,dst=0,palette=0,width=0,col=0;
    if (!rt->readReg(UC_ARM_REG_R1,src) ||
        !rt->readReg(UC_ARM_REG_R0,dst) ||
        !rt->readReg(UC_ARM_REG_R2,palette) ||
        !rt->readReg(UC_ARM_REG_R4,width) ||
        !rt->readReg(UC_ARM_REG_R3,col)) {
        rt->fail("SimpleClip: registradores ARM32 invalidos"); return;
    }
    const uint64_t finalSrc=static_cast<uint64_t>(src)+width;
    const uint64_t finalDst=static_cast<uint64_t>(dst)+width*2u;
    if (col!=0 || width==0 || width>1024 ||
        finalSrc>UINT32_MAX || finalDst>UINT32_MAX ||
        static_cast<uint64_t>(palette)+512u>UINT32_MAX) {
        rt->fail("SimpleClip: endereco ou largura invalidos"); return;
    }
    std::array<uint8_t,1024> indices{};
    std::array<uint16_t,256> colors{};
    if (!rt->readBytes(src,indices.data(),width) ||
        !rt->readBytes(palette,colors.data(),512u)) {
        rt->fail("SimpleClip: fonte ou paleta invalida"); return;
    }
    const bool direct=rt->hasDirectHeap_ &&
        dst>=kHeapBase &&
        finalDst<=static_cast<uint64_t>(kHeapBase)+kHeapSize;
    std::array<uint8_t,2048> copy{};
    uint8_t *pixels=direct
        ? rt->directHeap_.data()+(dst-kHeapBase)
        : copy.data();
    uint16_t lastColor=0;
    for (uint32_t i=0;i<width;++i) {
        lastColor=colors[indices[i]];
        pixels[i*2]=static_cast<uint8_t>(lastColor);
        pixels[i*2+1]=static_cast<uint8_t>(lastColor>>8);
    }
    if (!direct && !rt->writeBytes(dst,copy.data(),width*2u)) {
        rt->fail("SimpleClip: escrita RGB565 invalida"); return;
    }
    if (!rt->writeReg(UC_ARM_REG_R0,static_cast<uint32_t>(finalDst)) ||
        !rt->writeReg(UC_ARM_REG_R1,static_cast<uint32_t>(finalSrc)) ||
        !rt->writeReg(UC_ARM_REG_R3,width) ||
        !rt->writeReg(UC_ARM_REG_R5,lastColor)) {
        rt->fail("SimpleClip: nao atualizou os registradores ARM32"); return;
    }
    ++rt->nativeSimpleClipRows_;
}

// Build 59: Grp_drawSimpleClipWImageP (+0xb4bc) inteiro em nativo.
// O SLOW_PROFILE da 58 mediu o critico em ~970 ms/quadro com
// simpleClip:908-911 ms em 416 chamadas: o laco de pixels ja era
// nativo, o custo era o setup/clipping/lacos ARM32 por chamada.
// Mesmo desenho da build 53: hook na entrada sem remendar, casos
// cobertos executam em C++ e voltam pelo LR (com o write-back de
// sx/sy/sh que o clip original faz); fora deles nao toca em nada e
// o corpo emulado roda com o laco de linha nativo atual.
// Semantica/formulas em destinia_simpleclip.h.
bool ArmImportRuntime::enableNativeSimpleClip(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry=imageBase+0x0000b4bcu;
    uint16_t op0=0,op1=0;
    uint32_t literal=0,gotOffset=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0xb738u,&literal,sizeof(literal)) ||
        !readBytes(imageBase+0xb73cu,&gotOffset,sizeof(gotOffset)) ||
        op0!=0xb5f0u || op1!=0x465fu ||
        literal!=0x00038beeu || gotOffset!=0x164u) {
        error="Grp_drawSimpleClipWImageP: assinatura Thumb inesperada";
        return false;
    }
    // Mesma GOT do drawClip (+0x440c8) e mesmos ponteiros; resolve
    // aqui tambem p/ o hook funcionar sozinho (teste no host).
    if (!drawClipGrpCtxPtr_) {
        const uint32_t got=imageBase+0x440c8u;
        auto readSlot=[&](uint32_t offset,uint32_t &out,const char *what) {
            if (!readBytes(got+offset,&out,sizeof(out)) || !out) {
                error=std::string(
                    "Grp_drawSimpleClipWImageP: ponteiro invalido (")+
                    what+")";
                return false;
            }
            return true;
        };
        if (!readSlot(0x164u,drawClipGrpCtxPtr_,"Grp") ||
            !readSlot(0x258u,drawClipFbTablePtr_,"tabela de framebuffers") ||
            !readSlot(0x24cu,drawClipScreenWidthPtr_,"largura da tela") ||
            !readSlot(0x2e0u,drawClipScreenHeightPtr_,"altura da tela") ||
            !readSlot(0x0ccu,drawClipDptrTablePtr_,"tabela DPTR") ||
            !readSlot(0x07cu,drawClipMaskPtrs_[0],"mascara R") ||
            !readSlot(0x214u,drawClipMaskPtrs_[1],"mascara B") ||
            !readSlot(0x2c8u,drawClipMaskPtrs_[2],"mascara G") ||
            !readSlot(0x2bcu,drawClipAlphaWords_[0],"ALPHA16 a") ||
            !readSlot(0x20cu,drawClipAlphaWords_[1],"ALPHA16 b") ||
            !readSlot(0x264u,drawClipAlphaWords_[2],"ALPHA16 mixed"))
            return false;
    }
    const uc_err e=uc_hook_add(
        uc_,&fastSimpleClipWholeHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastSimpleClip),this,entry,entry);
    if (e!=UC_ERR_OK) {
        error=std::string("Grp_drawSimpleClipWImageP hook: ")+
            uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastSimpleClip(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t handleRaw=0,xRaw=0,yRaw=0,img=0,sp=0,lr=0;
    uint32_t stackArgs[5]={};
    if (!rt->readReg(UC_ARM_REG_R0,handleRaw) ||
        !rt->readReg(UC_ARM_REG_R1,xRaw) ||
        !rt->readReg(UC_ARM_REG_R2,yRaw) ||
        !rt->readReg(UC_ARM_REG_R3,img) ||
        !rt->readReg(UC_ARM_REG_SP,sp) ||
        !rt->readReg(UC_ARM_REG_LR,lr) ||
        !rt->readBytes(sp,stackArgs,sizeof(stackArgs))) {
        ++rt->nativeSimpleClipFallbacks_;
        return; // corpo original decide (e falha igual, se for o caso)
    }
    const int32_t handle=static_cast<int32_t>(handleRaw);
    const int32_t x=static_cast<int32_t>(xRaw);
    const int32_t y=static_cast<int32_t>(yRaw);
    const int32_t sx=static_cast<int32_t>(stackArgs[0]);
    const int32_t sy=static_cast<int32_t>(stackArgs[1]);
    const int32_t sw=static_cast<int32_t>(stackArgs[2]);
    const int32_t sh=static_cast<int32_t>(stackArgs[3]);
    const uint32_t palIndex=stackArgs[4]&0xffffu; // ldrh no original
    auto fallback=[&]() { ++rt->nativeSimpleClipFallbacks_; };
    // Retorno pelo LR, com o write-back do clip quando ele rodou
    // (sx/sy/sh; sw o original nunca escreve de volta).
    auto done=[&](const destinia_simpleclip::Plan *clipped) {
        if (clipped) {
            const uint32_t out[2]={
                static_cast<uint32_t>(clipped->sx),
                static_cast<uint32_t>(clipped->sy)};
            rt->writeBytes(sp,out,sizeof(out));
            const uint32_t outSh=static_cast<uint32_t>(clipped->sh);
            rt->writeBytes(sp+12u,&outSh,sizeof(outSh));
        }
        ++rt->nativeSimpleClipCalls_;
        rt->writeReg(UC_ARM_REG_PC,lr);
    };
    // Valores extremos: a aritmetica i32 do original daria wrap;
    // fallback preserva exato.
    auto extreme=[](int32_t v) { return v<-100000 || v>100000; };
    if (extreme(x) || extreme(y) || extreme(sx) || extreme(sy) ||
        extreme(sw) || extreme(sh)) {
        fallback();
        return;
    }
    uint32_t screenHandle=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_,&screenHandle,4)) {
        fallback();
        return;
    }
    // Tela: o original retorna antes de qualquer chamada/mutacao.
    if (handleRaw==screenHandle) { done(nullptr); return; }
    if (!img || handle<0 || handle>4) { fallback(); return; }
    int32_t fbW=0,fbH=0;
    uint32_t fbPtr=0;
    {
        uint32_t entry=0,w=0,h=0;
        if (!rt->readBytes(rt->drawClipFbTablePtr_+
                           static_cast<uint32_t>(handle)*4u,&entry,4)) {
            fallback();
            return;
        }
        if (handle==0) {
            if (!rt->readBytes(rt->drawClipScreenWidthPtr_,&w,4) ||
                !rt->readBytes(rt->drawClipScreenHeightPtr_,&h,4)) {
                fallback();
                return;
            }
        } else if (entry) {
            if (!rt->readBytes(entry,&w,4) ||
                !rt->readBytes(entry+4u,&h,4)) {
                fallback();
                return;
            }
        }
        if (entry && !rt->readBytes(entry+8u,&fbPtr,4)) {
            fallback();
            return;
        }
        fbW=static_cast<int32_t>(w);
        fbH=static_cast<int32_t>(h);
    }
    if (fbW<=0 || fbH<=0 || fbW>2048 || fbH>2048) {
        fallback();
        return;
    }
    const destinia_simpleclip::Plan p=destinia_simpleclip::plan(
        x,y,sx,sy,sw,sh,fbW,fbH);
    if (!p.draws()) { done(&p); return; }
    uint32_t imgId=0,desc=0;
    uint16_t imgW=0,imgH=0;
    if (!rt->readBytes(img,&imgId,4) ||
        !rt->readBytes(img+4u,&desc,4) || !desc ||
        !rt->readBytes(img+8u,&imgW,2) ||
        !rt->readBytes(img+0xau,&imgH,2)) {
        fallback();
        return;
    }
    auto getDptr=[&](uint32_t id,uint32_t &out) {
        out=0;
        if (id-1u>0x1387u) return true; // MC_GETDPTR devolve 0
        return rt->readBytes(rt->drawClipDptrTablePtr_+(id-1u)*4u,
                             &out,4);
    };
    uint32_t srcBase=0;
    if (!getDptr(imgId,srcBase)) { fallback(); return; }
    if (!srcBase) { done(&p); return; }
    uint32_t bpp=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_+0x48u,&bpp,4)) {
        fallback();
        return;
    }
    if (bpp!=0x10u) { done(&p); return; }
    uint32_t descId=0;
    uint16_t descEntries=0;
    if (!rt->readBytes(desc,&descId,4) ||
        !rt->readBytes(desc+6u,&descEntries,2)) {
        fallback();
        return;
    }
    uint32_t paletteBase=0;
    if (!getDptr(descId,paletteBase)) { fallback(); return; }
    const int64_t paletteAddr=static_cast<int64_t>(paletteBase)+
        static_cast<int64_t>(palIndex)*descEntries*2;
    if (!paletteBase || !fbPtr ||
        paletteAddr<0 || paletteAddr>0xffffffffLL ||
        p.sx<0 || p.sy<0 ||
        static_cast<int64_t>(p.sx)+p.sw>imgW ||
        static_cast<int64_t>(p.sy)+p.sh>imgH) {
        fallback();
        return;
    }
    const uint32_t palette=static_cast<uint32_t>(paletteAddr);
    destinia_drawclip::Context ctx;
    uint32_t dodgeRaw=0;
    if (!rt->readBytes(rt->drawClipGrpCtxPtr_+0x50u,&ctx.key,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x64u,&ctx.drawOp,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x68u,&ctx.alpha,4) ||
        !rt->readBytes(rt->drawClipGrpCtxPtr_+0x70u,&dodgeRaw,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[0],&ctx.maskR,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[1],&ctx.maskB,4) ||
        !rt->readBytes(rt->drawClipMaskPtrs_[2],&ctx.maskG,4)) {
        fallback();
        return;
    }
    ctx.dodgeColor=static_cast<uint16_t>(dodgeRaw);
    const int64_t srcFirst=static_cast<int64_t>(srcBase)+
        static_cast<int64_t>(p.sy)*imgW+p.sx;
    const int64_t srcLast=srcFirst+
        static_cast<int64_t>(p.sh-1)*imgW+p.sw;
    const int64_t dstFirst=static_cast<int64_t>(fbPtr)+
        2*(static_cast<int64_t>(p.y)*fbW+p.x);
    const int64_t dstMin=dstFirst;
    const int64_t dstMax=dstFirst+
        2*(static_cast<int64_t>(p.sh-1)*fbW+p.sw);
    if (srcFirst<0 || srcLast>0xffffffffLL || dstMin<0 ||
        dstMax>0xffffffffLL) {
        fallback();
        return;
    }
    // Sobreposicao destino x fonte/paleta/ctx/globais/pilha/structs:
    // o original le fonte/paleta/chave durante a escrita; sem
    // disjuncao, snapshot mudaria o resultado.
    auto overlaps=[&](int64_t lo,int64_t hi) {
        return dstMin<hi && lo<dstMax;
    };
    if (overlaps(srcFirst,srcLast) ||
        overlaps(palette,static_cast<int64_t>(palette)+512) ||
        overlaps(rt->drawClipGrpCtxPtr_,
                 static_cast<int64_t>(rt->drawClipGrpCtxPtr_)+0x7c) ||
        overlaps(sp,static_cast<int64_t>(sp)+0x14) ||
        overlaps(img,static_cast<int64_t>(img)+0x10) ||
        overlaps(desc,static_cast<int64_t>(desc)+8) ||
        overlaps(rt->drawClipMaskPtrs_[0],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[0])+4) ||
        overlaps(rt->drawClipMaskPtrs_[1],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[1])+4) ||
        overlaps(rt->drawClipMaskPtrs_[2],
                 static_cast<int64_t>(rt->drawClipMaskPtrs_[2])+4) ||
        overlaps(rt->drawClipAlphaWords_[0],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[0])+4) ||
        overlaps(rt->drawClipAlphaWords_[1],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[1])+4) ||
        overlaps(rt->drawClipAlphaWords_[2],
                 static_cast<int64_t>(rt->drawClipAlphaWords_[2])+4)) {
        fallback();
        return;
    }
    rt->simpleClipIndices_.resize(static_cast<size_t>(p.sw)*p.sh);
    for (int32_t row=0;row<p.sh;++row) {
        if (!rt->readBytes(
                static_cast<uint32_t>(srcFirst+
                    static_cast<int64_t>(row)*imgW),
                rt->simpleClipIndices_.data()+
                    static_cast<size_t>(row)*p.sw,
                static_cast<size_t>(p.sw))) {
            fallback();
            return;
        }
    }
    std::array<uint16_t,256> colors{};
    if (!rt->readBytes(palette,colors.data(),512u)) {
        fallback();
        return;
    }
    destinia_drawclip::Scratch scratch;
    auto writeScratch=[&]() {
        if (scratch.hasB)
            rt->writeBytes(rt->drawClipAlphaWords_[1],
                           &scratch.b,sizeof(scratch.b));
        if (scratch.hasMixed)
            rt->writeBytes(rt->drawClipAlphaWords_[2],
                           &scratch.mixed,sizeof(scratch.mixed));
    };
    if (rt->hasDirectHeap_ && dstMin>=kHeapBase &&
        dstMax<=static_cast<int64_t>(kHeapBase)+kHeapSize) {
        uint16_t *dst=reinterpret_cast<uint16_t *>(
            rt->directHeap_.data()+(dstFirst-kHeapBase));
        destinia_simpleclip::draw(dst,fbW,
            rt->simpleClipIndices_.data(),colors.data(),p,ctx,&scratch);
        writeScratch();
        done(&p);
        return;
    }
    if (rt->hasDirectHeap_ && dstMin>=kHeapBase) {
        fallback(); // destino no heap mas regiao fora dele
        return;
    }
    // Fora do heap direto (teste no host): caixa do destino em
    // buffer, desenha e devolve; fora dos pixels os bytes voltam
    // iguais aos lidos (disjuncao ja garantida acima).
    const size_t regionBytes=static_cast<size_t>(dstMax-dstMin);
    rt->simpleClipRegion_.resize(regionBytes/2);
    if (!rt->readBytes(static_cast<uint32_t>(dstMin),
                       rt->simpleClipRegion_.data(),regionBytes)) {
        fallback();
        return;
    }
    destinia_simpleclip::draw(rt->simpleClipRegion_.data(),fbW,
        rt->simpleClipIndices_.data(),colors.data(),p,ctx,&scratch);
    if (!rt->writeBytes(static_cast<uint32_t>(dstMin),
                        rt->simpleClipRegion_.data(),regionBytes)) {
        rt->fail("Grp_drawSimpleClipWImageP: escrita do destino falhou");
        return;
    }
    writeScratch();
    done(&p);
}

// Dodge16: blend a full RGB565 row in C++ rather than interpret its original
// Thumb pixel loop. The source .so remains unchanged; only guest RAM is patched.
// ELF signature and hook offset are pinned to Android 1.0.6 (SHA256 audited).
bool ArmImportRuntime::enableNativeDodge16(
    uint32_t imageBase,std::string &error) {
    const uint32_t loop=imageBase+0x00009590u;
    uint16_t original=0;
    if (!readBytes(loop,&original,sizeof(original)) ||
        original!=0x4645u) {
        error="Dodge16: assinatura Thumb inesperada";
        return false;
    }
    // Thumb B: branch from 0x9590 (PC=0x9594) to 0x95fa.
    // Original row advances (r8 and destination) stay in ARM32.
    const uint16_t skipPixelLoop=0xe033u;
    if (!writeBytes(loop,&skipPixelLoop,sizeof(skipPixelLoop))) {
        error="Dodge16: falha ao substituir loop Thumb";
        return false;
    }
    const uc_err hooked=uc_hook_add(
        uc_,&fastDodgeHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastDodgeRow),this,loop,loop);
    if (hooked!=UC_ERR_OK) {
        writeBytes(loop,&original,sizeof(original));
        error=std::string("Dodge16: hook: ")+uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastDodgeRow(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t dst=0,src=0,width=0,grp=0,got=0,stack=0;
    if (!rt->readReg(UC_ARM_REG_R0,dst) ||
        !rt->readReg(UC_ARM_REG_R8,src) ||
        !rt->readReg(UC_ARM_REG_R9,width) ||
        !rt->readReg(UC_ARM_REG_R10,grp) ||
        !rt->readReg(UC_ARM_REG_R12,got) ||
        !rt->readReg(UC_ARM_REG_SP,stack)) {
        rt->fail("Dodge16: registradores invalidos"); return;
    }
    uint32_t strideRaw=0,palettePtr=0,key=0;
    if (!rt->readBytes(stack+4u,&strideRaw,4) ||
        !rt->readBytes(stack+8u,&palettePtr,4) ||
        !rt->readBytes(grp+0x50u,&key,4)) {
        rt->fail("Dodge16: metadados invalidos"); return;
    }
    const int64_t stride=static_cast<int32_t>(strideRaw);
    if (width<1 || width>1024 || !palettePtr) {
        rt->fail("Dodge16: dimensoes invalidas"); return;
    }
    const int64_t last=static_cast<int64_t>(dst)+
        static_cast<int64_t>(width-1)*stride;
    const int64_t first=std::min<int64_t>(dst,last);
    const int64_t after=std::max<int64_t>(dst,last)+2;
    if (first<1 || after>UINT32_MAX ||
        after-first>1024*1024) {
        rt->fail("Dodge16: destino invalido"); return;
    }
    std::array<uint8_t,1024> indices{};
    std::array<uint16_t,256> colors{};
    if (!rt->readBytes(src,indices.data(),width) ||
        !rt->readBytes(palettePtr,colors.data(),colors.size()*2)) {
        rt->fail("Dodge16: indices/paleta invalidos"); return;
    }
    // The original function loads three channel masks through its GOT.
    // Keep the original guest masks, rather than assuming RGB565 constants.
    std::array<uint32_t,3> masks{};
    constexpr std::array<uint32_t,3> offsets={0x7cu,0x2c8u,0x214u};
    for (size_t i=0;i<offsets.size();++i) {
        uint32_t addr=0;
        if (!rt->readBytes(got+offsets[i],&addr,4) || !addr ||
            !rt->readBytes(addr,&masks[i],4)) {
            rt->fail("Dodge16: mascara RGB565 ausente"); return;
        }
    }
    const bool direct=rt->hasDirectHeap_ &&
        first>=kHeapBase &&
        after<=static_cast<int64_t>(kHeapBase)+kHeapSize;
    std::vector<uint8_t> copy;
    uint8_t *pixels=nullptr;
    if (direct) {
        pixels=rt->directHeap_.data();
    } else {
        copy.resize(static_cast<size_t>(after-first));
        if (!rt->readBytes(
                static_cast<uint32_t>(first),copy.data(),copy.size())) {
            rt->fail("Dodge16: leitura RGB565 invalida"); return;
        }
        pixels=copy.data();
    }
    const int64_t origin=direct?kHeapBase:first;
    bool modified=false;
    for (uint32_t i=0;i<width;++i) {
        const uint16_t color=colors[indices[i]];
        if (color==key) continue;
        const size_t pos=static_cast<size_t>(
            static_cast<int64_t>(dst)+static_cast<int64_t>(i)*stride-origin);
        const uint16_t existing=static_cast<uint16_t>(
            pixels[pos]|(static_cast<uint16_t>(pixels[pos+1])<<8));
        uint32_t merged=0;
        for (const uint32_t mask:masks) {
            merged|=std::min<uint32_t>(
                (existing&mask)+(color&mask),mask);
        }
        pixels[pos]=static_cast<uint8_t>(merged);
        pixels[pos+1]=static_cast<uint8_t>(merged>>8);
        modified=true;
    }
    if (modified && !direct &&
        !rt->writeBytes(
            static_cast<uint32_t>(first),copy.data(),copy.size())) {
        rt->fail("Dodge16: escrita RGB565 invalida"); return;
    }
    // The instruction at 0x95f0 normally loads the byte stride into r7;
    // it is inside the skipped loop, so restore that live register here.
    if (!rt->writeReg(UC_ARM_REG_R7,strideRaw)) {
        rt->fail("Dodge16: nao atualizou passo ARM32"); return;
    }
    ++rt->nativeDodgeRows_;
}

// Exact Thumb alpha row from Gamevil libdestinia_jni.so (SHA256 recorded in
// ios/tools/audit_game_source.py). Leaves row arithmetic/clipping to ARM32;
// replaces only the per-pixel Grp_drawWPNImage loop at ELF +0xb0ee.
// This is opt-in until framebuffer hashes and live game tests pass.
bool ArmImportRuntime::enableNativeAlphaRow(
    uint32_t imageBase, std::string &error) {
    const uint32_t loop=imageBase+0x0000b0ee;
    uint16_t original=0;
    if (!readBytes(loop,&original,sizeof(original)) ||
        original!=0x5d3b) {
        error="Grp_drawWPNImage alpha signature mismatch";
        return false;
    }
    // Thumb B from 0xb0ee to 0xb11c: skip 0x2a bytes after PC +4.
    const uint16_t skipPixelLoop=0xe015;
    if (!writeBytes(loop,&skipPixelLoop,sizeof(skipPixelLoop))) {
        error="Nao foi possivel substituir alpha Thumb";
        return false;
    }
    const uc_err hooked=uc_hook_add(
        uc_,&fastAlphaHook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastAlphaRow),this,loop,loop);
    if (hooked!=UC_ERR_OK) {
        writeBytes(loop,&original,sizeof(original));
        error=std::string("Hook alpha RGB565: ")+uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastAlphaRow(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t src=0,srcPalette=0,dst=0,count=0,col=0;
    uint32_t baseAlpha=0,alphaOffset=0,alphaFlag=0;
    if (!rt->readReg(UC_ARM_REG_R7,src) ||
        !rt->readReg(UC_ARM_REG_R6,srcPalette) ||
        !rt->readReg(UC_ARM_REG_R5,dst) ||
        !rt->readReg(UC_ARM_REG_R8,count) ||
        !rt->readReg(UC_ARM_REG_R4,col) ||
        !rt->readReg(UC_ARM_REG_R9,baseAlpha) ||
        !rt->readReg(UC_ARM_REG_R10,alphaOffset) ||
        !rt->readReg(UC_ARM_REG_R11,alphaFlag)) {
        rt->fail("Alpha row: registradores ARM32 indisponiveis"); return;
    }
    if (col!=0 || count==0 || count>400 ||
        static_cast<uint64_t>(dst)+count*2u>UINT32_MAX ||
        static_cast<uint64_t>(srcPalette)+count*2u>UINT32_MAX ||
        static_cast<uint64_t>(src)+count>UINT32_MAX) {
        rt->fail("Alpha row: dimensoes/endereco invalidos"); return;
    }
    std::array<uint8_t,400> alphaCodes{};
    std::array<uint16_t,400> palette{};
    std::array<uint16_t,400> destination{};
    if (!rt->readBytes(src,alphaCodes.data(),count) ||
        !rt->readBytes(srcPalette,palette.data(),count*2u) ||
        !rt->readBytes(dst,destination.data(),count*2u)) {
        rt->fail("Alpha row: leitura da memoria falhou"); return;
    }
    constexpr uint32_t mask=0x07e0f81f;
    uint32_t lastDst=0,lastSrc=0,lastBlend=0;
    bool hasBlended=false;
    bool modified=false;
    for (uint32_t i=0;i<count;++i) {
        const uint32_t index=alphaCodes[i];
        const uint32_t opacity=index
            ? ((alphaOffset+index+alphaFlag)&0xffffu)
            : (baseAlpha&0xffffu);
        if (opacity>14) continue;
        const uint16_t color=palette[i];
        if (opacity==0) {
            destination[i]=color;
            modified=true;
            continue;
        }
        const uint16_t existing=destination[i];
        const uint32_t packedDst=
            (static_cast<uint32_t>(existing) |
             (static_cast<uint32_t>(existing)<<16))&mask;
        const uint32_t packedSrc=
            (static_cast<uint32_t>(color) |
             (static_cast<uint32_t>(color)<<16))&mask;
        const uint32_t delta=packedDst-packedSrc;
        const uint32_t product=delta*opacity;
        const int32_t scaled=static_cast<int32_t>(product)>>4;
        const uint32_t blended=(packedSrc+static_cast<uint32_t>(scaled))&mask;
        destination[i]=static_cast<uint16_t>(
            blended|(blended>>16));
        modified=true;
        hasBlended=true;
        lastDst=packedDst;
        lastSrc=packedSrc;
        lastBlend=blended;
    }
    if (modified &&
        !rt->writeBytes(dst,destination.data(),count*2u)) {
        rt->fail("Alpha row: escrita RGB565 falhou"); return;
    }
    if (hasBlended) {
        // Preserve final exported ALPHA16 temporaries. PC-relative GOT is
        // fixed for the original, version-pinned binary. No assumptions
        // about host pointers or data layouts.
        const uint32_t gotBase=0x10000000u+0x000440c8u;
        const uint32_t offsets[3]={0x2bcu,0x20cu,0x264u};
        const uint32_t values[3]={lastDst,lastSrc,lastBlend};
        for (int i=0;i<3;++i) {
            uint32_t address=0;
            if (!rt->readBytes(gotBase+offsets[i],&address,4) ||
                !address || !rt->writeBytes(address,&values[i],4)) {
                rt->fail("Alpha row: globais ALPHA16 invalidas");
                return;
            }
        }
    }
    if (!rt->writeReg(UC_ARM_REG_R4,count) ||
        !rt->writeReg(UC_ARM_REG_R6,srcPalette+count*2u) ||
        !rt->writeReg(UC_ARM_REG_R5,dst+count*2u)) {
        rt->fail("Alpha row: falha ao avancar ponteiros");
        return;
    }
    ++rt->nativeAlphaRows_;
}

// ALPHA16 is an original Thumb function at offset 0x8a6c. A single call
// blends RGB565 components and writes three 32-bit temporary words in
// the original ELF globals. Preserve those stores; the unmodified ELF on
// disk remains the source of truth. Enabled only by an explicit test flag.
bool ArmImportRuntime::enableNativeAlpha16(
    uint32_t imageBase,std::string &error) {
    const uint32_t entry=imageBase+0x8a6cu;
    uint16_t op0=0,op1=0;
    uint32_t literal=0;
    if (!readBytes(entry,&op0,sizeof(op0)) ||
        !readBytes(entry+2,&op1,sizeof(op1)) ||
        !readBytes(imageBase+0x8aa8u,&literal,sizeof(literal)) ||
        op0!=0xb530u || op1!=0x4b0eu || literal!=0x0003b650u) {
        error="ALPHA16: assinatura Thumb inesperada";
        return false;
    }
    const uint32_t got=imageBase+0x8a78u+literal;
    constexpr std::array<uint32_t,3> offsets={0x2bcu,0x20cu,0x264u};
    for (size_t i=0;i<offsets.size();++i) {
        uint32_t addr=0,value=0;
        if (!readBytes(got+offsets[i],&addr,sizeof(addr)) ||
            addr==0 || !readBytes(addr,&value,sizeof(value))) {
            error="ALPHA16: ponteiro de estado original invalido";
            return false;
        }
        alphaWords_[i]=addr;
    }
    const uint16_t returnToLR=0x4770u; // Thumb bx lr
    if (!writeBytes(entry,&returnToLR,sizeof(returnToLR))) {
        error="ALPHA16: falha na substituicao de instrucao";
        return false;
    }
    const uc_err e=uc_hook_add(
        uc_,&fastAlpha16Hook_,UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastAlpha16),this,entry,entry);
    if (e!=UC_ERR_OK) {
        writeBytes(entry,&op0,sizeof(op0));
        error=std::string("ALPHA16: falha no hook: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastAlpha16(
    uc_engine *,uint64_t,uint32_t,void *opaque) {
    auto *rt=static_cast<ArmImportRuntime *>(opaque);
    uint32_t colorA=0,colorB=0,alpha=0;
    if (!rt->readReg(UC_ARM_REG_R0,colorA) ||
        !rt->readReg(UC_ARM_REG_R1,colorB) ||
        !rt->readReg(UC_ARM_REG_R2,alpha)) {
        rt->fail("ALPHA16: registradores ARM32 indisponiveis");return;
    }
    constexpr uint32_t mask=0x07e0f81fu;
    const uint32_t a=(colorA|(colorA<<16))&mask;
    const uint32_t b=(colorB|(colorB<<16))&mask;
    const uint32_t product=static_cast<uint32_t>(
        static_cast<uint64_t>(a-b)*alpha);
    int32_t signedProduct=0;
    std::memcpy(&signedProduct,&product,sizeof(product));
    const uint32_t mixed=
        (b+static_cast<uint32_t>(signedProduct>>4))&mask;
    if (!rt->writeBytes(rt->alphaWords_[0],&a,sizeof(a)) ||
        !rt->writeBytes(rt->alphaWords_[1],&b,sizeof(b)) ||
        !rt->writeBytes(rt->alphaWords_[2],&mixed,sizeof(mixed))) {
        rt->fail("ALPHA16: escrita dos globais ARM32 falhou");return;
    }
    const uint32_t returned=(mixed|(mixed>>16))&0xffffu;
    const uint32_t clobberedR1=mixed|(mixed>>16);
    const uint32_t clobberedR2=0x264u;
    const uint32_t clobberedR3=rt->alphaWords_[2];
    if (!rt->writeReg(UC_ARM_REG_R0,returned) ||
        !rt->writeReg(UC_ARM_REG_R1,clobberedR1) ||
        !rt->writeReg(UC_ARM_REG_R2,clobberedR2) ||
        !rt->writeReg(UC_ARM_REG_R3,clobberedR3)) {
        rt->fail("ALPHA16: retorno ARM32 falhou");
    }
}

bool ArmImportRuntime::readReg(int reg, uint32_t &value) {
    return uc_reg_read(uc_, reg, &value) == UC_ERR_OK;
}

bool ArmImportRuntime::writeReg(int reg, uint32_t value) {
    return uc_reg_write(uc_, reg, &value) == UC_ERR_OK;
}

bool ArmImportRuntime::readBytes(uint32_t address, void *data, size_t bytes) {
    const uint64_t offset=static_cast<uint64_t>(address)-kHeapBase;
    if (hasDirectHeap_ && address>=kHeapBase &&
        offset<=kHeapSize && bytes<=kHeapSize-offset) {
        std::memmove(data,directHeap_.data()+offset,bytes);
        return true;
    }
    return uc_mem_read(uc_, address, data, bytes) == UC_ERR_OK;
}

bool ArmImportRuntime::writeBytes(
    uint32_t address, const void *data, size_t bytes) {
    const uint64_t offset=static_cast<uint64_t>(address)-kHeapBase;
    if (hasDirectHeap_ && address>=kHeapBase &&
        offset<=kHeapSize && bytes<=kHeapSize-offset) {
        std::memmove(directHeap_.data()+offset,data,bytes);
        return true;
    }
    return uc_mem_write(uc_, address, data, bytes) == UC_ERR_OK;
}

bool ArmImportRuntime::readCString(
    uint32_t address, std::string &value) {
    value.clear();
    if (!address) return false;
    for (size_t i = 0; i < 4096; ++i) {
        char ch = 0;
        if (!readBytes(address + static_cast<uint32_t>(i), &ch, 1)) return false;
        if (!ch) return true;
        value.push_back(ch);
    }
    return false;
}

bool ArmImportRuntime::writeCString(
    uint32_t address, const std::string &value) {
    return value.size() < 4096 &&
        writeBytes(address, value.c_str(), value.size() + 1);
}

bool ArmImportRuntime::resolvePath(
    const std::string &guest, std::string &path) {
    static const std::string prefix =
        "/data/data/game.destiniaeng/files/";
    std::string relative=guest;
    if (relative.compare(0,prefix.size(),prefix)==0)
        relative=relative.substr(prefix.size());
    else if (!relative.empty() && relative[0]=='/')
        return false;

    if (relative.empty() || relative.find('\\')!=std::string::npos)
        return false;

    const std::filesystem::path sub(relative);
    if (sub.is_absolute()) return false;
    for (const auto &piece:sub) {
        if (piece=="." || piece==".." || piece.empty()) return false;
    }
    const char *home=std::getenv("HOME");
    if (!home || !*home) return false;
    const auto sandbox=std::filesystem::path(home)/"Documents"/"Destinia";
    std::error_code ec;
    std::filesystem::create_directories(sandbox,ec);
    if (ec) return false;
    path=(sandbox/sub).string();
    return true;
}

#if DESTINIA_NATIVE_SAFE_SAVE
// O gerenciador usa a mesma pasta que resolvePath: Documents/Destinia.
// Configura na primeira vez que um save e acessado, nao na inicializacao.
void ArmImportRuntime::ensureSafeSaveConfigured() {
    if (safeSaveConfigured_) return;
    safeSaveConfigured_=true;
    const char *home=std::getenv("HOME");
    if (!home || !*home) return;
    safeSave_.configure(
        std::filesystem::path(home)/"Documents"/"Destinia");
}

std::string ArmImportRuntime::safeSaveStatus() const {
    return safeSave_.statusText();
}

bool ArmImportRuntime::safeSaveTakePendingEvent(std::string &event) {
    return safeSave_.takePendingEvent(event);
}
#else
std::string ArmImportRuntime::safeSaveStatus() const {
    return "Save seguro: desligado na compilacao.";
}

bool ArmImportRuntime::safeSaveTakePendingEvent(std::string &) {
    return false;
}
#endif

void ArmImportRuntime::fail(const std::string &reason) {
    if (lastError_.empty()) lastError_ = reason;
    uc_emu_stop(uc_);
}

bool ArmImportRuntime::install(std::string &error) {
#if defined(DESTINIA_NATIVE_HEAP)
    const bool useDirectHeap=true;
#else
    const bool useDirectHeap=std::getenv("DESTINIA_DIRECT_HEAP")!=nullptr;
#endif
    uc_err mapped=UC_ERR_OK;
    if (useDirectHeap) {
        try {
            directHeap_.resize(kHeapSize,0);
        } catch (const std::bad_alloc &) {
            error="Sem memoria para mapear heap ARM32 diretamente";
            return false;
        }
        mapped=uc_mem_map_ptr(
            uc_,kHeapBase,kHeapSize,UC_PROT_ALL,directHeap_.data());
        if (mapped==UC_ERR_OK) {
            hasDirectHeap_=true;
        } else if (std::getenv("DESTINIA_DIRECT_HEAP")==nullptr) {
            // Production safety: retain the original mapped heap if this
            // iOS runtime cannot borrow host pages. Explicit CI tests fail.
            directHeap_.clear();
            mapped=uc_mem_map(uc_,kHeapBase,kHeapSize,UC_PROT_ALL);
        }
    } else {
        mapped=uc_mem_map(uc_,kHeapBase,kHeapSize,UC_PROT_ALL);
    }
    if (mapped != UC_ERR_OK) {
        error = std::string("Heap ARM32: ") + uc_strerror(mapped);
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &hook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onCode), this,
        0x20000000, 0x20000fff);
    if (hooked != UC_ERR_OK) {
        error = std::string("Hook ARM32: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onCode(
    uc_engine *, uint64_t address, uint32_t, void *user) {
    static_cast<ArmImportRuntime *>(user)->dispatch(
        static_cast<uint32_t>(address));
}

void ArmImportRuntime::dispatch(uint32_t address) {
    const auto it = reverse_.find(address);
    if (it == reverse_.end()) {
        fail("Endereco de stub desconhecido");
        return;
    }
    const std::string &name = it->second;
    uint32_t a=0,b=0,c=0,d=0;
    if (!readReg(UC_ARM_REG_R0,a) || !readReg(UC_ARM_REG_R1,b) ||
        !readReg(UC_ARM_REG_R2,c) || !readReg(UC_ARM_REG_R3,d)) {
        fail("Falha ao ler registradores ARM32");
        return;
    }
    uint32_t result = 0;
    bool setR0 = true;
    auto bytes = [this](uint32_t address, uint32_t size,
                        std::vector<uint8_t> &out) {
        if (size > kMaxTransfer) return false;
        out.resize(size);
        return !size || readBytes(address, out.data(), size);
    };
    auto divSigned = [this](uint32_t dividend, uint32_t divisor,
                            uint32_t &quotient, uint32_t &remainder) {
        const int32_t x = static_cast<int32_t>(dividend);
        const int32_t y = static_cast<int32_t>(divisor);
        if (!y) { fail("Divisao ARM32 por zero"); return false; }
        const int64_t q = static_cast<int64_t>(x) / y;
        const int64_t r = static_cast<int64_t>(x) % y;
        quotient = static_cast<uint32_t>(q);
        remainder = static_cast<uint32_t>(r);
        return true;
    };

    if (name == "__aeabi_idiv" || name == "__aeabi_idivmod") {
        uint32_t rem=0;
        if (!divSigned(a,b,result,rem)) return;
        if (name == "__aeabi_idivmod" && !writeReg(UC_ARM_REG_R1,rem)) {
            fail("R1 indisponivel"); return;
        }
    } else if (name == "__aeabi_uidiv" ||
               name == "__aeabi_uidivmod") {
        if (!b) { fail("Divisao ARM32 por zero"); return; }
        result = a / b;
        if (name == "__aeabi_uidivmod" &&
            !writeReg(UC_ARM_REG_R1,a%b)) {
            fail("R1 indisponivel"); return;
        }
    } else if (name == "__aeabi_lmul") {
        const uint64_t x=(uint64_t(b)<<32)|a;
        const uint64_t y=(uint64_t(d)<<32)|c;
        const uint64_t product=x*y;
        result=static_cast<uint32_t>(product);
        if (!writeReg(UC_ARM_REG_R1,static_cast<uint32_t>(product>>32))) {
            fail("R1 indisponivel"); return;
        }
    } else if (name == "__aeabi_ldivmod") {
        const int64_t x=static_cast<int64_t>((uint64_t(b)<<32)|a);
        const int64_t y=static_cast<int64_t>((uint64_t(d)<<32)|c);
        if (!y) { fail("Divisao longa ARM32 por zero"); return; }
        const __int128 quotient=static_cast<__int128>(x)/y;
        const __int128 remainder=static_cast<__int128>(x)%y;
        const uint64_t q=static_cast<uint64_t>(quotient);
        const uint64_t r=static_cast<uint64_t>(remainder);
        result=static_cast<uint32_t>(q);
        if (!writeReg(UC_ARM_REG_R1,static_cast<uint32_t>(q>>32)) ||
            !writeReg(UC_ARM_REG_R2,static_cast<uint32_t>(r)) ||
            !writeReg(UC_ARM_REG_R3,static_cast<uint32_t>(r>>32))) {
            fail("Registradores de divisao longa indisponiveis"); return;
        }
    } else if (name == "memcpy" || name == "memset") {
        if (c > kMaxTransfer) { fail("Copia de memoria excede limite"); return; }
        std::vector<uint8_t> buffer;
        if (name == "memcpy") {
            if (!bytes(b,c,buffer)) { fail("Origem memcpy invalida"); return; }
        } else {
            buffer.assign(c,static_cast<uint8_t>(b));
        }
        if (c && !writeBytes(a,buffer.data(),c)) {
            fail("Destino de memoria invalido"); return;
        }
        result=a;
    } else if (name == "strlen" || name == "strcpy" ||
               name == "strncmp" || name == "strstr") {
        std::string left,right;
        if (!readCString(a,left)) { fail(name+": string ARM invalida"); return; }
        if (name == "strlen") {
            result=static_cast<uint32_t>(left.size());
        } else if (name == "strcpy") {
            if (!readCString(b,right) || !writeCString(a,right)) {
                fail("strcpy invalido"); return;
            }
            result=a;
        } else {
            if (!readCString(b,right)) { fail(name+": string ARM invalida"); return; }
            if (name == "strncmp") {
                const int cmp=std::strncmp(left.c_str(),right.c_str(),c);
                result=static_cast<uint32_t>(cmp);
            } else {
                const size_t pos=left.find(right);
                result=pos==std::string::npos ? 0 :
                    a+static_cast<uint32_t>(pos);
            }
        }
    } else if (name == "sprintf") {
        std::string format, output;
        if (!readCString(b,format)) {
            fail("sprintf: formato ARM invalido"); return;
        }
        uint32_t argument=2;
        auto nextArgument = [&](uint32_t &value) {
            if (argument==2) value=c;
            else if (argument==3) value=d;
            else {
                uint32_t sp=0;
                if (!readReg(UC_ARM_REG_SP,sp) ||
                    !readBytes(sp+4*(argument-4),&value,4))
                    return false;
            }
            ++argument;
            return true;
        };
        for (size_t i=0;i<format.size();++i) {
            if (format[i]!='%') { output.push_back(format[i]); continue; }
            ++i;
            if (i==format.size()) {
                fail("sprintf: formato incompleto"); return;
            }
            if (format[i]=='%') { output.push_back('%'); continue; }
            std::string flags;
            while (i<format.size() &&
                   std::strchr("-+ #0",format[i])) flags.push_back(format[i++]);
            int width=-1, precision=-1;
            if (i<format.size() && format[i]=='*') {
                uint32_t v=0;
                if (!nextArgument(v)) {
                    fail("sprintf: argumento width invalido"); return;
                }
                width=static_cast<int32_t>(v);
                ++i;
                if (width<0) {
                    flags.push_back('-');
                    if (width==INT_MIN) { fail("sprintf: width invalido"); return; }
                    width=-width;
                }
            } else {
                while (i<format.size() &&
                       std::isdigit(static_cast<unsigned char>(format[i]))) {
                    if (width<0) width=0;
                    width=width*10+(format[i++]-'0');
                    if (width>1024) { fail("sprintf: width excessivo"); return; }
                }
            }
            if (i<format.size() && format[i]=='.') {
                ++i; precision=0;
                if (i<format.size() && format[i]=='*') {
                    uint32_t v=0;
                    if (!nextArgument(v)) {
                        fail("sprintf: argumento precision invalido"); return;
                    }
                    precision=static_cast<int32_t>(v);
                    ++i;
                } else {
                    while (i<format.size() &&
                           std::isdigit(static_cast<unsigned char>(format[i]))) {
                        precision=precision*10+(format[i++]-'0');
                        if (precision>1024) {
                            fail("sprintf: precision excessiva"); return;
                        }
                    }
                }
                if (precision<0) precision=-1;
            }
            while (i<format.size() &&
                   std::strchr("hlLzjt",format[i])) ++i;
            if (i==format.size() || width>1024 || precision>1024) {
                fail("sprintf: especificador invalido"); return;
            }
            const char conv=format[i];
            std::string spec="%"+flags;
            if (width>=0) spec+=std::to_string(width);
            if (precision>=0) spec+="."+std::to_string(precision);
            char buffer[2048]={};
            int written=0;
            uint32_t val=0;
            if (!nextArgument(val)) {
                fail("sprintf: argumento invalido"); return;
            }
            if (conv=='d' || conv=='i') {
                written=std::snprintf(buffer,sizeof(buffer),
                    (spec+"d").c_str(),static_cast<int32_t>(val));
            } else if (std::strchr("uxXo",conv)) {
                written=std::snprintf(buffer,sizeof(buffer),
                    (spec+conv).c_str(),val);
            } else if (conv=='c') {
                written=std::snprintf(buffer,sizeof(buffer),
                    (spec+"c").c_str(),static_cast<int>(val));
            } else if (conv=='s') {
                std::string guest;
                if (val && !readCString(val,guest)) {
                    fail("sprintf: parametro string invalido"); return;
                }
                written=std::snprintf(buffer,sizeof(buffer),
                    (spec+"s").c_str(),val ? guest.c_str() : "(null)");
            } else if (conv=='p') {
                written=std::snprintf(buffer,sizeof(buffer),
                    "0x%x",val);
            } else {
                fail(std::string("sprintf: conversao nao suportada %")+conv);
                return;
            }
            if (written<0 || static_cast<size_t>(written)>=sizeof(buffer)) {
                fail("sprintf: formatacao excedeu limite"); return;
            }
            output.append(buffer,static_cast<size_t>(written));
            if (output.size()>4095) {
                fail("sprintf: texto excede 4095 bytes"); return;
            }
        }
        if (!writeCString(a,output)) {
            fail("sprintf: destino ARM invalido"); return;
        }
        result=static_cast<uint32_t>(output.size());
    } else if (name == "malloc") {
        const uint32_t size=(std::max(a,1u)+15u)&~15u;
        if (size>kHeapSize || heapNext_>kHeapBase+kHeapSize-size) {
            result=0;
        } else {
            result=heapNext_;
            heapNext_+=size;
        }
    } else if (name == "free") {
        setR0=false; // free nao retorna valor; alocador linear temporario
    } else if (name == "clock") {
        static const auto start=std::chrono::steady_clock::now();
        const auto micros=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-start).count();
        result=static_cast<uint32_t>(micros);
    } else if (name == "fopen") {
        std::string guest, mode, path;
        if (!readCString(a,guest) || !readCString(b,mode)) {
            fail("fopen: argumentos invalidos"); return;
        }
        static const char *const allowed[] = {
            "rb", "wb", "ab", "r+b", "w+b", "a+b",
            "r", "w", "a", "rb+", "wb+", "ab+"
        };
        bool safeMode=false;
        for (const auto *candidate : allowed)
            if (mode==candidate) safeMode=true;
        if (!safeMode || !resolvePath(guest,path)) {
            result=0;
        } else {
            // Save seguro (Fase 3): escrita de save vai para um
            // temporario (o vivo so muda no fclose); leitura valida
            // o save antes e restaura o backup se estiver estragado.
            // Arquivo que nao e save segue direto como antes.
            std::string openPath=path;
#if DESTINIA_NATIVE_SAFE_SAVE
            const bool writing=
                mode.find_first_of("wa+")!=std::string::npos;
            ensureSafeSaveConfigured();
            if (safeSave_.isManaged(
                    std::filesystem::path(path).filename().string())) {
                if (writing) {
                    std::string hostPath;
                    if (safeSave_.beginWrite(path,mode,hostPath)) {
                        openPath=hostPath;
                    }
                } else {
                    safeSave_.prepareRead(path);
                }
            }
#endif
            FILE *file=std::fopen(openPath.c_str(),mode.c_str());
            if (!file) result=0;
            else {
                result=nextFile_;
                nextFile_+=16;
                files_[result]=file;
#if DESTINIA_NATIVE_SAFE_SAVE
                if (openPath!=path) safeSaveFiles_[file]=path;
#endif
            }
        }
    } else if (name == "fclose") {
        auto it=files_.find(a);
        result=static_cast<uint32_t>(-1);
        if (it!=files_.end()) {
#if DESTINIA_NATIVE_SAFE_SAVE
            auto managed=safeSaveFiles_.find(it->second);
            if (managed!=safeSaveFiles_.end()) {
                // finishWrite fecha o FILE*, publica por rename
                // atomico e atualiza o registro de integridade.
                const bool ok=safeSave_.finishWrite(
                    it->second,managed->second);
                safeSaveFiles_.erase(managed);
                result=ok ? 0 : static_cast<uint32_t>(-1);
            } else {
                result=static_cast<uint32_t>(std::fclose(it->second));
            }
#else
            result=static_cast<uint32_t>(std::fclose(it->second));
#endif
            files_.erase(it);
        }
    } else if (name == "fread" || name == "fwrite") {
        auto it=files_.find(d);
        const uint64_t length=uint64_t(b)*c;
        if (length>kMaxTransfer) {
            fail(name+": transferencia excede limite"); return;
        }
        if (!b || !c || it==files_.end()) {
            result=0;
        } else {
            std::vector<uint8_t> buffer(static_cast<size_t>(length));
            if (name=="fwrite") {
                if (!readBytes(a,buffer.data(),buffer.size())) {
                    fail("fwrite: origem ARM invalida"); return;
                }
                result=static_cast<uint32_t>(
                    std::fwrite(buffer.data(),b,c,it->second));
            } else {
                result=static_cast<uint32_t>(
                    std::fread(buffer.data(),b,c,it->second));
                if (result && !writeBytes(a,buffer.data(),size_t(result)*b)) {
                    fail("fread: destino ARM invalido"); return;
                }
            }
        }
    } else if (name == "fseek") {
        auto it=files_.find(a);
        result=it==files_.end() ? static_cast<uint32_t>(-1) :
            static_cast<uint32_t>(std::fseek(
                it->second,static_cast<int32_t>(b),static_cast<int>(c)));
    } else if (name == "ftell") {
        auto it=files_.find(a);
        result=it==files_.end() ? static_cast<uint32_t>(-1) :
            static_cast<uint32_t>(std::ftell(it->second));
    } else if (name == "remove") {
        std::string guest,path;
        if (!readCString(a,guest)) {
            fail("remove: string ARM invalida"); return;
        }
        if (!resolvePath(guest,path)) {
            result=static_cast<uint32_t>(-1);
        } else {
#if DESTINIA_NATIVE_SAFE_SAVE
            ensureSafeSaveConfigured();
            if (safeSave_.isManaged(
                    std::filesystem::path(path).filename().string())) {
                // Guarda backup antes de apagar.
                safeSave_.prepareRemove(path);
            }
#endif
            result=static_cast<uint32_t>(std::remove(path.c_str()));
        }
    } else if (name == "__android_log_print") {
        result=0; // logging nativo sera integrado depois
    } else if (name == "__stack_chk_fail") {
        fail("Stack canary ARM32 violado"); return;
    } else {
        fail("Import ARM32 ainda nao implementado: "+name);
        return;
    }

    if (setR0 && !writeReg(UC_ARM_REG_R0,result))
        fail("Falha ao gravar R0");
}

bool ArmImportRuntime::invoke(
    const char *name, uint32_t a0, uint32_t a1,
    uint32_t a2, uint32_t a3, uint32_t &result,
    std::string &error) {
    auto it=names_.find(name);
    if (it==names_.end()) { error=std::string("Import ausente: ")+name; return false; }
    lastError_.clear();
    if (!writeReg(UC_ARM_REG_R0,a0) || !writeReg(UC_ARM_REG_R1,a1) ||
        !writeReg(UC_ARM_REG_R2,a2) || !writeReg(UC_ARM_REG_R3,a3) ||
        !writeReg(UC_ARM_REG_LR,kReturn)) {
        error="Nao foi possivel inicializar registradores";
        return false;
    }
    const uc_err e=uc_emu_start(uc_,it->second,kReturn,0,8);
    if (!lastError_.empty()) { error=lastError_; return false; }
    if (e!=UC_ERR_OK) {
        error=std::string("Emulacao de ")+name+": "+uc_strerror(e);
        return false;
    }
    if (!readReg(UC_ARM_REG_R0,result)) {
        error="Nao foi possivel ler retorno ARM32";
        return false;
    }
    return true;
}

bool ArmImportRuntime::runOriginalExport(
    uint32_t address, uint32_t &result, std::string &error) {
    if (!address) {
        error="Endereco de exportacao ARM32 invalido";
        return false;
    }
    const uint32_t stackBase=0x7f000000;
    const uint32_t stackSize=0x20000;
    const uc_err mapped=uc_mem_map(
        uc_,stackBase,stackSize,UC_PROT_ALL);
    if (mapped!=UC_ERR_OK) {
        error=std::string("Pilha ARM32: ")+uc_strerror(mapped);
        return false;
    }
    lastError_.clear();
    if (!writeReg(UC_ARM_REG_R0,0) ||
        !writeReg(UC_ARM_REG_R1,0) ||
        !writeReg(UC_ARM_REG_R2,0) ||
        !writeReg(UC_ARM_REG_R3,0) ||
        !writeReg(UC_ARM_REG_SP,stackBase+stackSize-16) ||
        !writeReg(UC_ARM_REG_LR,kReturn)) {
        error="Nao inicializou os registradores do jogo";
        return false;
    }
    const uc_err e=uc_emu_start(uc_,address,kReturn,0,20000);
    if (!lastError_.empty()) { error=lastError_; return false; }
    if (e!=UC_ERR_OK) {
        error=std::string("Codigo Destinia: ")+uc_strerror(e);
        return false;
    }
    uint32_t pc=0;
    if (!readReg(UC_ARM_REG_PC,pc) || pc!=kReturn) {
        error="Funcao original nao retornou dentro do limite";
        return false;
    }
    if (!readReg(UC_ARM_REG_R0,result)) {
        error="Nao leu retorno do codigo original";
        return false;
    }
    return true;
}

bool ArmImportRuntime::readAssetName(
    uint32_t handle, std::string &name) {
    const auto it=arrays_.find(handle);
    if (it==arrays_.end()) return false;
    name.assign(it->second.begin(),it->second.end());
    if (name.empty() || name.find('\\')!=std::string::npos)
        return false;
    const std::filesystem::path sub(name);
    if (sub.is_absolute()) return false;
    for (const auto &part:sub) {
        if (part=="." || part==".." || part.empty()) return false;
    }
    return true;
}

bool ArmImportRuntime::installJni(std::string &error) {
    constexpr uint32_t jniBase=0x21000000;
    constexpr uint32_t vmBase=0x21001000;
    constexpr uint32_t envObject=0x40000000;
    constexpr uint32_t envTable=0x40000100;
    constexpr uint32_t vmObject=0x40001000;
    constexpr uint32_t vmTable=0x40001100;
    uc_err e=uc_mem_map(uc_,jniBase,0x2000,UC_PROT_ALL);
    if (e==UC_ERR_OK) e=uc_mem_map(
        uc_,envObject,0x10000,UC_PROT_ALL);
    if (e!=UC_ERR_OK) {
        error=std::string("Mapa JNI: ")+uc_strerror(e);
        return false;
    }
    const uint32_t bxlr=0xe12fff1e;
    std::vector<uint32_t> jniFunctions(235);
    for (unsigned i=0;i<jniFunctions.size();++i) {
        jniFunctions[i]=jniBase+4*i;
        if (!writeBytes(jniFunctions[i],&bxlr,sizeof(bxlr))) {
            error="Falha na tabela de stubs JNI"; return false;
        }
    }
    std::vector<uint32_t> vmFunctions(8);
    for (unsigned i=0;i<vmFunctions.size();++i) {
        vmFunctions[i]=vmBase+4*i;
        if (!writeBytes(vmFunctions[i],&bxlr,sizeof(bxlr))) {
            error="Falha na tabela JavaVM"; return false;
        }
    }
    if (!writeBytes(envObject,&envTable,4) ||
        !writeBytes(envTable,jniFunctions.data(),jniFunctions.size()*4) ||
        !writeBytes(vmObject,&vmTable,4) ||
        !writeBytes(vmTable,vmFunctions.data(),vmFunctions.size()*4)) {
        error="Falha nos ponteiros JNI/JavaVM"; return false;
    }
    e=uc_hook_add(uc_,&jniHook_,UC_HOOK_CODE,
                  reinterpret_cast<void *>(onJniCode),this,
                  jniBase,vmBase+0x100);
    if (e!=UC_ERR_OK) {
        error=std::string("Hook JNI: ")+uc_strerror(e);
        return false;
    }
    return true;
}

void ArmImportRuntime::onJniCode(
    uc_engine *,uint64_t address,uint32_t,void *user) {
    static_cast<ArmImportRuntime *>(user)->dispatchJni(
        static_cast<uint32_t>(address));
}

void ArmImportRuntime::dispatchJni(uint32_t address) {
    const uint32_t jniBase=0x21000000;
    const uint32_t vmBase=0x21001000;
    const bool vm=address>=vmBase;
    const uint32_t index=(address-(vm ? vmBase : jniBase))/4;
    uint32_t a=0,b=0,c=0,d=0;
    if (!readReg(UC_ARM_REG_R0,a) || !readReg(UC_ARM_REG_R1,b) ||
        !readReg(UC_ARM_REG_R2,c) || !readReg(UC_ARM_REG_R3,d)) {
        fail("JNI: registradores indisponiveis"); return;
    }
    uint32_t result=0;
    bool writeResult=true;

    if (vm) {
        if (index==6 || index==4) {
            const uint32_t envObject=0x40000000;
            if (!writeBytes(b,&envObject,4)) {
                fail("JavaVM: ponteiro GetEnv invalido"); return;
            }
        } else {
            fail("JavaVM sem implementacao: "+std::to_string(index));
            return;
        }
    } else if (index==6) { // FindClass
        std::string name;
        if (!readCString(b,name)) {
            fail("JNI FindClass: nome invalido"); return;
        }
        result=nextClass_++;
    } else if (index==21) { // NewGlobalRef
        result=b ? b : 1;
    } else if (index==113) { // GetStaticMethodID
        std::string method;
        if (!readCString(c,method)) {
            fail("JNI GetStaticMethodID: nome invalido"); return;
        }
        const std::map<std::string,uint32_t> known = {
            {"playVib",1},{"gotoURL",2},{"getAssetResSize",3},
            {"getAssetRes",4},{"playSound",5},{"setSoundVolume",6},
            {"close",7},{"buyCash",8},{"logEvent",9}
        };
        const auto found=known.find(method);
        result=found==known.end() ? 0 : found->second;
    } else if (index==171) { // GetArrayLength
        const auto it=arrays_.find(b);
        result=it==arrays_.end() ? 0 :
            static_cast<uint32_t>(it->second.size());
    } else if (index==176) { // NewByteArray
        if (b>kMaxTransfer) {
            fail("JNI NewByteArray excedeu memoria"); return;
        }
        result=nextArray_++;
        arrays_[result].assign(b,0);
    } else if (index==184) { // GetByteArrayElements
        const auto it=arrays_.find(b);
        if (it==arrays_.end()) result=0;
        else {
            const uint32_t size=static_cast<uint32_t>(it->second.size());
            const uint32_t aligned=(std::max(size,1u)+15u)&~15u;
            // JNI_RELEASE libera a copia ARM32 para reuso: anteriormente,
            // cada quadro alocava outra area e esgotava os 64 MiB.
            auto reusable=reusableJniBuffers_.lower_bound(aligned);
            bool recycled=reusable!=reusableJniBuffers_.end();
            uint32_t capacity=aligned;
            if (recycled) {
                capacity=reusable->first;
                result=reusable->second;
                reusableJniBuffers_.erase(reusable);
            } else {
                if (aligned>kHeapSize ||
                    heapNext_>kHeapBase+kHeapSize-aligned) {
                    fail("JNI sem heap para GetByteArrayElements"); return;
                }
                result=heapNext_;
                heapNext_+=aligned;
            }
            if (size && !writeBytes(result,it->second.data(),size)) {
                fail("JNI falhou ao copiar byteArray"); return;
            }
            if (c) {
                const uint32_t copied=1;
                if (!writeBytes(c,&copied,4)) {
                    fail("JNI isCopy invalido"); return;
                }
            }
            arrayPointers_[result]=b;
            arrayBufferCapacities_[result]=capacity;
        }
    } else if (index==192) { // ReleaseByteArrayElements
        const auto ptr=arrayPointers_.find(c);
        const auto it=arrays_.find(b);
        if (ptr==arrayPointers_.end() || ptr->second!=b ||
            it==arrays_.end() || (d!=0 && d!=1 && d!=2)) {
            fail("JNI ReleaseByteArrayElements invalido"); return;
        }
        // JNI_ABORT=2 descarta as alteracoes. JNI_COMMIT=1 copia,
        // mas o ponteiro continua valido ate o release final.
        if (d!=2 && !it->second.empty() &&
            !readBytes(c,it->second.data(),it->second.size())) {
            fail("JNI ReleaseByteArrayElements: copia invalida"); return;
        }
        if (d!=1) {
            const auto capacity=arrayBufferCapacities_.find(c);
            if (capacity==arrayBufferCapacities_.end()) {
                fail("JNI ReleaseByteArrayElements: capacidade ausente");
                return;
            }
            reusableJniBuffers_.emplace(capacity->second,c);
            arrayBufferCapacities_.erase(capacity);
            arrayPointers_.erase(ptr);
        }
        writeResult=false;
    } else if (index==200 || index==208) { // Get/SetByteArrayRegion
        const auto it=arrays_.find(b);
        uint32_t sp=0, guestBuffer=0;
        if (!readReg(UC_ARM_REG_SP,sp) ||
            !readBytes(sp,&guestBuffer,4)) {
            fail("JNI ByteArrayRegion: argumento na pilha invalido");
            return;
        }
        if (it==arrays_.end() || uint64_t(c)+d>it->second.size()) {
            fail("JNI ByteArrayRegion: limites invalidos"); return;
        }
        if (d) {
            uint8_t *data=it->second.data()+c;
            const bool copied=index==200 ?
                writeBytes(guestBuffer,data,d) :
                readBytes(guestBuffer,data,d);
            if (!copied) {
                fail("JNI ByteArrayRegion: ponteiro ARM invalido");
                return;
            }
        }
        writeResult=false;
    } else if (index==219) { // GetJavaVM
        const uint32_t vmObject=0x40001000;
        if (!writeBytes(b,&vmObject,4)) {
            fail("JNI GetJavaVM: endereco invalido"); return;
        }
    } else if (index==129 || index==114) { // Assets
        if (c!=3 && c!=4) {
            fail("JNI: metodo estatico nao suportado "+std::to_string(c));
            return;
        }
        std::string asset;
        if (!readAssetName(d,asset)) {
            fail("JNI: nome do asset invalido"); return;
        }
        const auto source=std::filesystem::path(assetsRoot_)/asset;
        // Build 63: contador do SLOW_LOAD + sem copia dupla do asset
        // (antes getOrLoadAssetData devolvia copia e o chamador
        // copiava de novo p/ arrays_; agora referencia o cache e so
        // a copia final, que o jogo pode alterar, continua).
        ++frameAssetOpens_;
        frameLastAsset_ = asset;
        static const std::vector<uint8_t> kEmptyAsset;
        auto getOrLoadAssetData = [&]() -> const std::vector<uint8_t> & {
            auto it = translatedAssetCache_.find(asset);
            if (it != translatedAssetCache_.end()) return it->second;
            std::ifstream stream(source, std::ios::binary | std::ios::ate);
            if (!stream) return kEmptyAsset;
            const auto length = stream.tellg();
            if (length < 0 || length > static_cast<std::streamoff>(kMaxTransfer)) return kEmptyAsset;
            std::vector<uint8_t> data(static_cast<size_t>(length));
            stream.seekg(0);
            if (!data.empty() && !stream.read(reinterpret_cast<char *>(data.data()), length)) {
                return kEmptyAsset;
            }
            if (portugueseTextEnabled_ && destinia::isPortugueseAsset(asset)) {
                auto logNote = [](const std::string &) {};
                destinia::applyPortugueseText(true, asset, data, logNote);
            }
            return translatedAssetCache_.emplace(asset, std::move(data))
                .first->second;
        };

        if (index==129 && c==3) {
            if (portugueseTextEnabled_ && destinia::isPortugueseAsset(asset)) {
                result = static_cast<uint32_t>(getOrLoadAssetData().size());
            } else {
                std::error_code ec;
                const auto n = std::filesystem::file_size(source, ec);
                result = ec || n > UINT32_MAX ? 0 : static_cast<uint32_t>(n);
            }
        } else if (index==114 && c==4) {
            const std::vector<uint8_t> &cached = getOrLoadAssetData();
            std::vector<uint8_t> data = cached;
            if (data.empty()) {
                std::error_code ec;
                if (std::filesystem::exists(source, ec) && std::filesystem::file_size(source, ec) == 0) {
                    result = nextArray_++;
                    arrays_[result] = std::move(data);
                } else {
                    result = 0;
                }
            } else {
                result = nextArray_++;
                arrays_[result] = std::move(data);
            }
        } else {
            fail("JNI: assinatura de acesso a asset inesperada");
            return;
        }
    } else if (index==141) { // CallStaticVoidMethod
        // Fase 2: som nativo. Os outros metodos (vibracao, anuncios,
        // compras, log) continuam ignorados como antes.
        // Convencao JNI: R0=env, R1=clazz, R2=methodID, R3=1o argumento,
        // resto na pilha. playSound(id) com id em R3.
        // Build 73 (bug do volume, causa provada na desmontagem da .so):
        // setSoundVolume(ch, level, maxLevel) — Sound_setVolume (0xe528)
        // grava o nivel em [sp] e a constante 5 em [sp,#4]. Ate a 72
        // este dispatch (e o host Windows) lia SP+4 como nivel, sempre
        // 5: volume sempre no maximo e o menu do jogo nao mudava nada.
        // O jogo manda na abertura (MMain_create: canal 0 = efeitos,
        // canal 1 = musica) e ao mexer no menu de opcoes.
#if DESTINIA_NATIVE_SOUND
        if (c==5) { // playSound
            SoundManager::shared().playSound(static_cast<int>(d));
        } else if (c==6) { // setSoundVolume(ch, level, maxLevel)
            uint32_t sp=0;
            uint32_t level=3,maxLevel=5;
            if (readReg(UC_ARM_REG_SP,sp)) {
                uint32_t stackValue=0;
                if (readBytes(sp,&stackValue,4)) level=stackValue;
                if (readBytes(sp+4,&stackValue,4)) maxLevel=stackValue;
            }
            SoundManager::shared().setVolume(
                static_cast<int>(d),static_cast<int>(level),
                static_cast<int>(maxLevel));
        }
#endif
        writeResult=false;
    } else {
        fail("JNI ainda nao implementado: "+std::to_string(index));
        return;
    }
    if (writeResult && !writeReg(UC_ARM_REG_R0,result))
        fail("JNI falhou ao retornar R0");
}

bool ArmImportRuntime::selfTestJniBufferReuse(std::string &error) {
    constexpr uint32_t kJniGet=0x21000000+184u*4u;
    constexpr uint32_t kJniRelease=0x21000000+192u*4u;
    const uint32_t kArrayBytes=screenWidth_*240u*2u;
    const uint32_t handle=nextArray_++;
    arrays_[handle].assign(kArrayBytes,0x5a);
    const uint32_t heapBefore=heapNext_;
    uint32_t firstPointer=0;
    auto call=[&](uint32_t address,uint32_t ptr,
                  uint32_t mode,uint32_t &result) {
        lastError_.clear();
        if (!writeReg(UC_ARM_REG_R0,0x40000000) ||
            !writeReg(UC_ARM_REG_R1,handle) ||
            !writeReg(UC_ARM_REG_R2,ptr) ||
            !writeReg(UC_ARM_REG_R3,mode) ||
            !writeReg(UC_ARM_REG_LR,kReturn)) {
            error="JNI stress: registradores invalidos";
            return false;
        }
        const uc_err status=uc_emu_start(uc_,address,kReturn,0,8);
        if (!lastError_.empty()) {
            error="JNI stress: "+lastError_;
            return false;
        }
        if (status!=UC_ERR_OK || !readReg(UC_ARM_REG_R0,result)) {
            error="JNI stress: execucao ARM32 falhou";
            return false;
        }
        return true;
    };
    for (uint32_t i=0; i<450; ++i) {
        uint32_t ptr=0,ignored=0;
        if (!call(kJniGet,0,0,ptr) || !ptr) {
            if (error.empty()) error="JNI stress: GetByteArrayElements nulo";
            return false;
        }
        if (i==0) firstPointer=ptr;
        else if (ptr!=firstPointer) {
            error="JNI stress: buffer nao foi reutilizado";
            return false;
        }
        if (i==0) {
            const uint8_t updated=0xa7;
            if (!writeBytes(ptr,&updated,1)) {
                error="JNI stress: nao foi possivel alterar buffer";
                return false;
            }
        }
        if (!call(kJniRelease,ptr,0,ignored)) return false;
        if (i==0 && arrays_[handle][0]!=0xa7) {
            error="JNI stress: release nao copiou para o array";
            return false;
        }
    }
    const uint32_t allocated=heapNext_-heapBefore;
    arrays_.erase(handle);
    if (allocated>kArrayBytes+16) {
        error="JNI stress: consumo crescente de heap ("+
            std::to_string(allocated)+")";
        return false;
    }
    return true;
}

bool ArmImportRuntime::runGameTouch(
    uint32_t address,uint32_t x,uint32_t y,uint32_t type,
    std::string &error) {
    if (!address || assetsRoot_.empty()) {
        error="jniTouch: jogo ainda nao inicializado";
        return false;
    }
    constexpr uint32_t stack=0x7f01ffc0;
    lastError_.clear();
    if (!writeBytes(stack,&type,sizeof(type)) ||
        !writeReg(UC_ARM_REG_R0,0x40000000) ||
        !writeReg(UC_ARM_REG_R1,0x10) ||
        !writeReg(UC_ARM_REG_R2,x) ||
        !writeReg(UC_ARM_REG_R3,y) ||
        !writeReg(UC_ARM_REG_SP,stack) ||
        !writeReg(UC_ARM_REG_LR,kReturn)) {
        error="jniTouch: nao configurou argumentos ARM32";
        return false;
    }
    const uc_err e=uc_emu_start(
        uc_,address,kReturn,5000000,200000000);
    if (!lastError_.empty()) {
        error="jniTouch: "+lastError_;
        return false;
    }
    if (e!=UC_ERR_OK) {
        error=std::string("jniTouch Unicorn: ")+uc_strerror(e);
        return false;
    }
    uint32_t pc=0;
    if (!readReg(UC_ARM_REG_PC,pc) || pc!=kReturn) {
        error="jniTouch nao retornou dentro do limite";
        return false;
    }
    return true;
}

bool ArmImportRuntime::runGameFrame(
    uint32_t address,uint32_t frameNumber,
    std::vector<uint8_t> &frameBuffer,uint32_t &nextMs,
    std::string &error) {
    const size_t kFrameBytes=static_cast<size_t>(screenWidth_)*240u*2u;
    if (!address || assetsRoot_.empty()) {
        error="jniRun: jogo ainda nao inicializado"; return false;
    }
    if (!screenArray_) {
        screenArray_=nextArray_++;
        arrays_[screenArray_].assign(kFrameBytes,0);
    }
    // Build 63 (SLOW_LOAD): zera a atribuicao de carregamento do
    // quadro (hooks so nas funcoes de carga/save, raras em gameplay).
    resetSlowProfileFrame();
    frameAssetOpens_ = 0;
    frameLastAsset_.clear();
    frameInflateNative0_ = nativeInflateCalls_;
    frameInflateFallback0_ = nativeInflateFallbacks_;
    // Build 67: teleporte pendente antes do quadro (o mapa novo ja
    // entra neste quadro); bloqueio/falha so avisa, nunca derruba.
    updateTeleport();
    // Build 65: auto-pocao antes do quadro (a cura gradual do jogo
    // ja entra neste quadro); fora de gameplay nao gasta nada.
    if (!updateAutoPotion(error)) return false;
    // Build 62: autoloot de ouro antes do quadro, igual ao PC
    // (collect antes do jniRun, um alvo a cada 4 quadros).
    if (!collectAutoGold(frameNumber, error)) return false;
    lastError_.clear();
    if (!writeReg(UC_ARM_REG_R0,0x40000000) ||
        !writeReg(UC_ARM_REG_R1,0x10) ||
        !writeReg(UC_ARM_REG_R2,screenArray_) ||
        !writeReg(UC_ARM_REG_R3,frameNumber) ||
        !writeReg(UC_ARM_REG_SP,0x7f01ffc0) ||
        !writeReg(UC_ARM_REG_LR,kReturn)) {
        error="jniRun: nao inicializou registradores ARM32";
        return false;
    }
    uint32_t profileTarget=48;
    if (const char *target=std::getenv("DESTINIA_PROFILE_FRAME")) {
        const long parsed=std::strtol(target,nullptr,10);
        if (parsed>=0 && parsed<=420)
            profileTarget=static_cast<uint32_t>(parsed);
    }
    const bool profileFrame = profileNextFrame_ ||
        (frameNumber==profileTarget &&
         std::getenv("DESTINIA_PROFILE_BLOCKS")!=nullptr);
    profileNextFrame_=false;
    if (profileFrame) {
        profileBlocks_.clear();
        const uc_err hooked=uc_hook_add(
            uc_,&profileHook_,UC_HOOK_CODE,
            reinterpret_cast<void *>(onProfileBlock),this,
            0x10000000,0x1008ffff);
        if (hooked!=UC_ERR_OK) {
            error=std::string("Profiler ARM32: ")+uc_strerror(hooked);
            return false;
        }
    }
    const uc_err e=uc_emu_start(
        uc_,address,kReturn,60000000,2000000000);
    // Build 50: fecha a janela de atribuicao por regiao do quadro.
    {
        const uint64_t frameEndNs=static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        regionPerf_.onFrameEnd(frameEndNs);
        slowProfile_.onFrameEnd(frameEndNs);
    }
    if (profileHook_) {
        uc_hook_del(uc_,profileHook_);
        profileHook_=0;
    }
    if (!lastError_.empty()) {
        error="jniRun: "+lastError_; return false;
    }
    if (e!=UC_ERR_OK) {
        error=std::string("jniRun Unicorn: ")+uc_strerror(e);
        return false;
    }
    uint32_t pc=0;
    if (!readReg(UC_ARM_REG_PC,pc) || pc!=kReturn) {
        char diagnostic[160];
        std::snprintf(diagnostic,sizeof(diagnostic),
            "jniRun excedeu limite de 60s ou 2B instrucoes (PC=0x%08x)",pc);
        error=diagnostic;
        return false;
    }
    if (!readReg(UC_ARM_REG_R0,nextMs)) {
        error="jniRun: nao foi possivel ler intervalo do proximo quadro";
        return false;
    }
    frameBuffer=arrays_[screenArray_];
    // Build 65: indicador/aviso da auto-pocao sobre o quadro pronto.
    paintAutoPotionHud(frameBuffer);
    // Build 66: caixa da missao sobre o quadro pronto (cache).
    updateQuestTracker(frameNumber);
    paintQuestTrackerHud(frameBuffer);
    // Build 67: aviso do teleporte sobre o quadro pronto.
    paintTeleportHud(frameBuffer);
    if (frameBuffer.size()!=kFrameBytes) {
        error="jniRun: framebuffer RGB565 inesperado";
        return false;
    }
    return true;
}

bool ArmImportRuntime::runGameInit(
    uint32_t address,const std::string &assetsRoot,std::string &error) {
    assetsRoot_=assetsRoot;
    if (!std::filesystem::is_directory(assetsRoot_)) {
        error="Diretorio de assets indisponivel: "+assetsRoot_;
        return false;
    }
    if (!installJni(error)) return false;
    const std::string devId="DESTINIA-IOS-0001";
    const std::string model="iPhone";
    const uint32_t hId=nextArray_++;
    const uint32_t hModel=nextArray_++;
    arrays_[hId].assign(devId.begin(),devId.end());
    arrays_[hModel].assign(model.begin(),model.end());

    const uint32_t stackPtr=0x7f01ffc0;
    const uint32_t extraArgs[5] = {
        hModel,static_cast<uint32_t>(model.size()),screenWidth_,240,0
    };
    if (!writeBytes(stackPtr,extraArgs,sizeof(extraArgs)) ||
        !writeReg(UC_ARM_REG_R0,0x40000000) ||
        !writeReg(UC_ARM_REG_R1,0x10) ||
        !writeReg(UC_ARM_REG_R2,hId) ||
        !writeReg(UC_ARM_REG_R3,static_cast<uint32_t>(devId.size())) ||
        !writeReg(UC_ARM_REG_SP,stackPtr) ||
        !writeReg(UC_ARM_REG_LR,kReturn)) {
        error="Falha ao configurar argumentos do initGame"; return false;
    }
    lastError_.clear();
    const uc_err e=uc_emu_start(uc_,address,kReturn,0,30000000);
    if (!lastError_.empty()) { error=lastError_; return false; }
    if (e!=UC_ERR_OK) {
        error=std::string("initGame ARM32: ")+uc_strerror(e);
        return false;
    }
    uint32_t pc=0;
    if (!readReg(UC_ARM_REG_PC,pc) || pc!=kReturn) {
        char diagnostic[160];
        std::snprintf(diagnostic,sizeof(diagnostic),
            "initGame excedeu 30000000 instrucoes (PC=0x%08x)",pc);
        error=diagnostic;
        return false;
    }
    return true;
}

bool ArmImportRuntime::selfTest(std::string &error) {
    const char hello[]="Destinia";
    const char needle[]="tin";
    if (!writeBytes(kTestBase,hello,sizeof(hello)) ||
        !writeBytes(kTestBase+64,needle,sizeof(needle))) {
        error="Nao foi possivel preparar strings do teste";
        return false;
    }
    uint32_t result=0, r1=0;
    auto call=[&](const char *name,uint32_t a,uint32_t b,
                  uint32_t c,uint32_t d,uint32_t expected) {
        if (!invoke(name,a,b,c,d,result,error)) return false;
        if (result != expected) {
            error=std::string("Retorno incorreto: ")+name;
            return false;
        }
        return true;
    };
    if (!call("strlen",kTestBase,0,0,0,8) ||
        !call("strstr",kTestBase,kTestBase+64,0,0,kTestBase+3) ||
        !call("__aeabi_uidiv",42,5,0,0,8) ||
        !call("__aeabi_idivmod",static_cast<uint32_t>(-43),5,0,0,
              static_cast<uint32_t>(-8))) return false;
    if (!readReg(UC_ARM_REG_R1,r1) ||
        r1!=static_cast<uint32_t>(-3)) {
        error="Resto idivmod incorreto"; return false;
    }
    if (!call("__aeabi_lmul",3,0,7,0,21) ||
        !call("memset",kTestBase+128,0x41,5,0,kTestBase+128) ||
        !call("memcpy",kTestBase+160,kTestBase,9,0,kTestBase+160) ||
        !call("strncmp",kTestBase,kTestBase+160,8,0,0) ||
        !call("malloc",32,0,0,0,kHeapBase)) return false;
    char copied[9]={};
    char filled[5]={};
    if (!readBytes(kTestBase+160,copied,9) ||
        std::strcmp(copied,hello)!=0 ||
        !readBytes(kTestBase+128,filled,5) ||
        std::memcmp(filled,"AAAAA",5)!=0) {
        error="Memoria apos memcpy/memset incorreta";
        return false;
    }
    if (!invoke("free",kHeapBase,0,0,0,result,error)) return false;

    // Teste completo de arquivo ARM32, isolado no Documents/Destinia.
    const char guestPath[]=
        "/data/data/game.destiniaeng/files/arm32-ci-smoke.bin";
    const char writeMode[]="wb";
    const char readMode[]="rb";
    const char fileData[]="ARM32-FILE";
    if (!writeBytes(kTestBase+256,guestPath,sizeof(guestPath)) ||
        !writeBytes(kTestBase+384,writeMode,sizeof(writeMode)) ||
        !writeBytes(kTestBase+400,readMode,sizeof(readMode)) ||
        !writeBytes(kTestBase+448,fileData,sizeof(fileData))) {
        error="Falha ao preparar teste de arquivos"; return false;
    }
    if (!invoke("fopen",kTestBase+256,kTestBase+384,0,0,result,error))
        return false;
    const uint32_t writer=result;
    if (!writer) { error="Nao abriu arquivo para escrita"; return false; }
    if (!call("fwrite",kTestBase+448,1,sizeof(fileData),writer,
              sizeof(fileData)) ||
        !call("fclose",writer,0,0,0,0))
        return false;
    if (!invoke("fopen",kTestBase+256,kTestBase+400,0,0,result,error))
        return false;
    const uint32_t reader=result;
    if (!reader) { error="Nao abriu arquivo para leitura"; return false; }
    if (!call("fseek",reader,0,0,0,0) ||
        !call("fread",kTestBase+512,1,sizeof(fileData),reader,
              sizeof(fileData)) ||
        !call("fclose",reader,0,0,0,0) ||
        !call("remove",kTestBase+256,0,0,0,0))
        return false;
    const char fmt[]="Score:%04d";
    if (!writeBytes(kTestBase+640,fmt,sizeof(fmt))) {
        error="Falha ao preparar sprintf ARM32"; return false;
    }
    if (!call("sprintf",kTestBase+704,kTestBase+640,42,0,10))
        return false;
    const char expected[]="Score:0042";
    char formatted[sizeof(expected)]={};
    if (!readBytes(kTestBase+704,formatted,sizeof(formatted)) ||
        std::memcmp(formatted,expected,sizeof(expected))!=0) {
        error="Formatacao sprintf ARM32 incorreta"; return false;
    }
    char saved[sizeof(fileData)]={};
    if (!readBytes(kTestBase+512,saved,sizeof(saved)) ||
        std::memcmp(saved,fileData,sizeof(saved))!=0) {
        error="Arquivo ARM32 retornou dados incorretos"; return false;
    }
    return true;
}

// Native acceleration for _Grp_drawScreen16 (Android ELF Thumb +0x9868)
// Screen blend mode used during critical hits, flash effects, and overlays.
// Directly executes row-by-row RGB565 screen blending in native C++.
bool ArmImportRuntime::enableNativeDrawScreen16(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0x9868u;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0x99d8u, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x465fu || literal != 0x0003a848u) {
        error = "_Grp_drawScreen16: assinatura Thumb inesperada";
        return false;
    }
    // Grp context pointer is stored in GOT at entry + 0x18 + literal + 0x164:
    // pc at 0x987c is 0x9880. 0x9880 + 0x3a848 = GOT base 0x440c8.
    const uint32_t got = imageBase + 0x9880u + literal;
    const uint32_t grpGotEntry = got + 0x164u;
    if (!readBytes(grpGotEntry, &drawScreenGrpCtxPtr_, sizeof(drawScreenGrpCtxPtr_)) ||
        !drawScreenGrpCtxPtr_) {
        error = "_Grp_drawScreen16: ponteiro de contexto Grp invalido no GOT";
        return false;
    }
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "_Grp_drawScreen16: falha ao escrever instrucao Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastDrawScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastDrawScreen16), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("_Grp_drawScreen16 hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastDrawScreen16(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t dst = 0, src = 0, palettePtr = 0, width = 0, sp = 0;
    if (!rt->readReg(UC_ARM_REG_R0, dst) ||
        !rt->readReg(UC_ARM_REG_R1, src) ||
        !rt->readReg(UC_ARM_REG_R2, palettePtr) ||
        !rt->readReg(UC_ARM_REG_R3, width) ||
        !rt->readReg(UC_ARM_REG_SP, sp)) {
        rt->fail("_Grp_drawScreen16: registradores invalidos");
        return;
    }
    uint32_t height = 0, strideSrc = 0, stepDst = 0, strideDst = 0;
    if (!rt->readBytes(sp, &height, 4) ||
        !rt->readBytes(sp + 4, &strideSrc, 4) ||
        !rt->readBytes(sp + 8, &stepDst, 4) ||
        !rt->readBytes(sp + 12, &strideDst, 4)) {
        rt->fail("_Grp_drawScreen16: leitura da pilha falhou");
        return;
    }
    if (width == 0 || height == 0 || width > 2048 || height > 2048 || !palettePtr) {
        return;
    }
    uint32_t key = 0;
    if (!rt->readBytes(rt->drawScreenGrpCtxPtr_ + 0x50u, &key, 4)) {
        rt->fail("_Grp_drawScreen16: leitura da cor chave (key) falhou");
        return;
    }

    std::array<uint16_t, 256> palette{};
    if (!rt->readBytes(palettePtr, palette.data(), palette.size() * sizeof(uint16_t))) {
        rt->fail("_Grp_drawScreen16: leitura da paleta falhou");
        return;
    }

    const int32_t stepDstBytes = static_cast<int32_t>(stepDst) * 2;
    const int32_t strideDstBytes = static_cast<int32_t>(strideDst) * 2;
    const uint16_t keyColor = static_cast<uint16_t>(key);

    // Build 35 (Fase 0): le a imagem de origem em bloco quando as linhas sao
    // contiguas (strideSrc == 0) e reutiliza o buffer entre chamadas, em vez
    // de uma leitura do Unicorn por linha e uma alocacao por chamada.
    const bool srcContiguous = (strideSrc == 0);
    const size_t srcBytes = srcContiguous
        ? static_cast<size_t>(width) * height : static_cast<size_t>(width);
    if (rt->drawScreenScratch_.size() < srcBytes)
        rt->drawScreenScratch_.resize(srcBytes);
    if (srcContiguous &&
        !rt->readBytes(src, rt->drawScreenScratch_.data(), srcBytes)) {
        rt->fail("_Grp_drawScreen16: leitura da imagem falhou");
        return;
    }
    // Destino contiguo no heap direto: aponta uma vez e indexa por linha,
    // sem checar limites nem recalcular o ponteiro a cada pixel.
    uint16_t *dstFlat = nullptr;
    if (rt->hasDirectHeap_ && stepDstBytes == 2 && strideDstBytes == 0 &&
        dst >= kHeapBase &&
        static_cast<uint64_t>(dst) + static_cast<uint64_t>(width) * height * 2 <=
            static_cast<uint64_t>(kHeapBase) + kHeapSize) {
        dstFlat = reinterpret_cast<uint16_t *>(
            rt->directHeap_.data() + (dst - kHeapBase));
    }
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = nullptr;
        if (srcContiguous) {
            row = rt->drawScreenScratch_.data() + static_cast<size_t>(y) * width;
        } else {
            if (!rt->readBytes(src, rt->drawScreenScratch_.data(), width)) {
                rt->fail("_Grp_drawScreen16: leitura dos indices da linha falhou");
                return;
            }
            row = rt->drawScreenScratch_.data();
        }
        if (dstFlat) {
            uint16_t *dstRow = dstFlat + static_cast<size_t>(y) * width;
            for (uint32_t x = 0; x < width; ++x) {
                const uint16_t color = palette[row[x]];
                if (color == keyColor) continue;
                dstRow[x] = blendScreen16(dstRow[x], color);
            }
        } else {
            uint32_t curDst = dst;
            for (uint32_t x = 0; x < width; ++x) {
                const uint16_t color = palette[row[x]];
                if (color != keyColor) {
                    uint16_t dstPixel = 0;
                    if (rt->hasDirectHeap_ && curDst >= kHeapBase &&
                        (curDst + 2) <= (kHeapBase + kHeapSize)) {
                        uint8_t *p = rt->directHeap_.data() + (curDst - kHeapBase);
                        dstPixel = static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
                        const uint16_t blended = blendScreen16(dstPixel, color);
                        p[0] = static_cast<uint8_t>(blended);
                        p[1] = static_cast<uint8_t>(blended >> 8);
                    } else {
                        if (rt->readBytes(curDst, &dstPixel, 2)) {
                            const uint16_t blended = blendScreen16(dstPixel, color);
                            rt->writeBytes(curDst, &blended, 2);
                        }
                    }
                }
                curDst = static_cast<uint32_t>(static_cast<int32_t>(curDst) + stepDstBytes);
            }
        }
        src = static_cast<uint32_t>(static_cast<int32_t>(src) + static_cast<int32_t>(width) + static_cast<int32_t>(strideSrc));
        dst = static_cast<uint32_t>(static_cast<int32_t>(dst) + static_cast<int32_t>(width) * stepDstBytes + strideDstBytes);
    }
    ++rt->nativeDrawScreen16Calls_;
}

// Native acceleration for _Grp_drawAlpScreen16 (Android ELF Thumb +0x9a00)
// Screen blend mode with secondary alpha layer.
bool ArmImportRuntime::enableNativeDrawAlpScreen16(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0x9a00u;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0x9b8cu, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x465fu || literal != 0x0003a6b0u) {
        error = "_Grp_drawAlpScreen16: assinatura Thumb inesperada";
        return false;
    }
    const uint32_t got = imageBase + 0x9a18u + literal;
    const uint32_t grpGotEntry = got + 0x164u;
    if (!readBytes(grpGotEntry, &drawScreenGrpCtxPtr_, sizeof(drawScreenGrpCtxPtr_)) ||
        !drawScreenGrpCtxPtr_) {
        error = "_Grp_drawAlpScreen16: ponteiro de contexto Grp invalido no GOT";
        return false;
    }
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "_Grp_drawAlpScreen16: falha ao escrever instrucao Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastDrawAlpScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastDrawAlpScreen16), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("_Grp_drawAlpScreen16 hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastDrawAlpScreen16(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t dst = 0, src = 0, palettePtr = 0, width = 0, sp = 0;
    if (!rt->readReg(UC_ARM_REG_R0, dst) ||
        !rt->readReg(UC_ARM_REG_R1, src) ||
        !rt->readReg(UC_ARM_REG_R2, palettePtr) ||
        !rt->readReg(UC_ARM_REG_R3, width) ||
        !rt->readReg(UC_ARM_REG_SP, sp)) {
        rt->fail("_Grp_drawAlpScreen16: registradores invalidos");
        return;
    }
    uint32_t height = 0, strideSrc = 0, stepDst = 0, strideDst = 0;
    if (!rt->readBytes(sp, &height, 4) ||
        !rt->readBytes(sp + 4, &strideSrc, 4) ||
        !rt->readBytes(sp + 8, &stepDst, 4) ||
        !rt->readBytes(sp + 12, &strideDst, 4)) {
        rt->fail("_Grp_drawAlpScreen16: leitura da pilha falhou");
        return;
    }
    if (width == 0 || height == 0 || width > 2048 || height > 2048 || !palettePtr) {
        return;
    }
    uint32_t key = 0, alpha = 0;
    if (!rt->readBytes(rt->drawScreenGrpCtxPtr_ + 0x50u, &key, 4) ||
        !rt->readBytes(rt->drawScreenGrpCtxPtr_ + 0x68u, &alpha, 4)) {
        rt->fail("_Grp_drawAlpScreen16: leitura da cor chave/alpha falhou");
        return;
    }

    std::array<uint16_t, 256> palette{};
    if (!rt->readBytes(palettePtr, palette.data(), palette.size() * sizeof(uint16_t))) {
        rt->fail("_Grp_drawAlpScreen16: leitura da paleta falhou");
        return;
    }

    const int32_t stepDstBytes = static_cast<int32_t>(stepDst) * 2;
    const int32_t strideDstBytes = static_cast<int32_t>(strideDst) * 2;
    const uint16_t keyColor = static_cast<uint16_t>(key);
    constexpr uint32_t alphaMask = 0x07e0f81fu;

    // Build 35 (Fase 0): mesma otimizacao do _Grp_drawScreen16: leitura da
    // origem em bloco quando as linhas sao contiguas e buffer reutilizado.
    const bool srcContiguous = (strideSrc == 0);
    const size_t srcBytes = srcContiguous
        ? static_cast<size_t>(width) * height : static_cast<size_t>(width);
    if (rt->drawScreenScratch_.size() < srcBytes)
        rt->drawScreenScratch_.resize(srcBytes);
    if (srcContiguous &&
        !rt->readBytes(src, rt->drawScreenScratch_.data(), srcBytes)) {
        rt->fail("_Grp_drawAlpScreen16: leitura da imagem falhou");
        return;
    }
    // Destino contiguo no heap direto: aponta uma vez e indexa por linha.
    uint16_t *dstFlat = nullptr;
    if (rt->hasDirectHeap_ && stepDstBytes == 2 && strideDstBytes == 0 &&
        dst >= kHeapBase &&
        static_cast<uint64_t>(dst) + static_cast<uint64_t>(width) * height * 2 <=
            static_cast<uint64_t>(kHeapBase) + kHeapSize) {
        dstFlat = reinterpret_cast<uint16_t *>(
            rt->directHeap_.data() + (dst - kHeapBase));
    }
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = nullptr;
        if (srcContiguous) {
            row = rt->drawScreenScratch_.data() + static_cast<size_t>(y) * width;
        } else {
            if (!rt->readBytes(src, rt->drawScreenScratch_.data(), width)) {
                rt->fail("_Grp_drawAlpScreen16: leitura dos indices da linha falhou");
                return;
            }
            row = rt->drawScreenScratch_.data();
        }
        if (dstFlat) {
            uint16_t *dstRow = dstFlat + static_cast<size_t>(y) * width;
            for (uint32_t x = 0; x < width; ++x) {
                const uint16_t color = palette[row[x]];
                if (color == keyColor) continue;
                const uint16_t dstPixel = dstRow[x];
                const uint16_t blended = blendScreen16(dstPixel, color);
                const uint32_t a = (dstPixel | (dstPixel << 16)) & alphaMask;
                const uint32_t b = (blended | (blended << 16)) & alphaMask;
                const uint32_t prod = static_cast<uint32_t>(static_cast<uint64_t>(a - b) * alpha);
                int32_t signedProd = 0;
                std::memcpy(&signedProd, &prod, sizeof(prod));
                const uint32_t mixed = (b + static_cast<uint32_t>(signedProd >> 4)) & alphaMask;
                dstRow[x] = static_cast<uint16_t>(mixed | (mixed >> 16));
            }
        } else {
            uint32_t curDst = dst;
            for (uint32_t x = 0; x < width; ++x) {
                const uint16_t color = palette[row[x]];
                if (color != keyColor) {
                    uint16_t dstPixel = 0;
                    if (rt->hasDirectHeap_ && curDst >= kHeapBase &&
                        (curDst + 2) <= (kHeapBase + kHeapSize)) {
                        uint8_t *p = rt->directHeap_.data() + (curDst - kHeapBase);
                        dstPixel = static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
                        const uint16_t blended = blendScreen16(dstPixel, color);
                        const uint32_t a = (dstPixel | (dstPixel << 16)) & alphaMask;
                        const uint32_t b = (blended | (blended << 16)) & alphaMask;
                        const uint32_t prod = static_cast<uint32_t>(static_cast<uint64_t>(a - b) * alpha);
                        int32_t signedProd = 0;
                        std::memcpy(&signedProd, &prod, sizeof(prod));
                        const uint32_t mixed = (b + static_cast<uint32_t>(signedProd >> 4)) & alphaMask;
                        const uint16_t finalColor = static_cast<uint16_t>(mixed | (mixed >> 16));
                        p[0] = static_cast<uint8_t>(finalColor);
                        p[1] = static_cast<uint8_t>(finalColor >> 8);
                    } else {
                        if (rt->readBytes(curDst, &dstPixel, 2)) {
                            const uint16_t blended = blendScreen16(dstPixel, color);
                            const uint32_t a = (dstPixel | (dstPixel << 16)) & alphaMask;
                            const uint32_t b = (blended | (blended << 16)) & alphaMask;
                            const uint32_t prod = static_cast<uint32_t>(static_cast<uint64_t>(a - b) * alpha);
                            int32_t signedProd = 0;
                            std::memcpy(&signedProd, &prod, sizeof(prod));
                            const uint32_t mixed = (b + static_cast<uint32_t>(signedProd >> 4)) & alphaMask;
                            const uint16_t finalColor = static_cast<uint16_t>(mixed | (mixed >> 16));
                            rt->writeBytes(curDst, &finalColor, 2);
                        }
                    }
                }
                curDst = static_cast<uint32_t>(static_cast<int32_t>(curDst) + stepDstBytes);
            }
        }
        src = static_cast<uint32_t>(static_cast<int32_t>(src) + static_cast<int32_t>(width) + static_cast<int32_t>(strideSrc));
        dst = static_cast<uint32_t>(static_cast<int32_t>(dst) + static_cast<int32_t>(width) * stepDstBytes + strideDstBytes);
    }
    ++rt->nativeDrawAlpScreen16Calls_;
}

// Fase 4 — efeitos de tela inteira nativos.
//
// O modelo de framebuffer do original, confirmado por desmontagem:
// MC_GRP_GET_FRAME_BUFFER_POINTER(handle) le a tabela de 5 handles em
// GOT+0x258; cada entrada aponta para {largura u32, altura u32, pixels
// u32}. Grp_create guarda em Grp+0 o handle da tela (0) e em Grp+4 o
// handle off-screen; Grp+0x48 e o bpp (16) e Grp+0x54 e a cor de
// preenchimento do brilho (branco). bright/dark/gray nao mexem no
// framebuffer da tela (handle == Grp[0] retorna); blur nao tem a
// guarda e desfoca a tela tambem.
//
// Os hooks seguem o padrao dos outros aceleradores: conferem a
// assinatura Thumb da entrada, remendam a entrada com `bx lr` e
// instalam um UC_HOOK_CODE. A funcao antiga continua na .so (a reserva)
// e volta so de desligar a chave: DESTINIA_FAST_BRIGHT / _DARK /
// _GRAY / _BLUR no teste, ou -DDESTINIA_NATIVE_SCREENFX=1 no build.
// Sem a chave, nada muda no jogo.
bool ArmImportRuntime::resolveScreenFxState(
    uint32_t imageBase, std::string &error) {
    if (screenFxResolved_) return true;
    // A base .got (+0x440c8) foi verificada nas quatro funcoes: cada
    // literal de GOT resolve para ela (bright 0x39bbe, dark 0x39af6,
    // gray 0x399f6, blur 0x39ca6).
    const uint32_t got = imageBase + 0x440c8u;
    auto readSlot = [&](uint32_t offset, uint32_t &out,
                        const char *what) {
        if (!readBytes(got + offset, &out, sizeof(out)) || !out) {
            error = std::string("ScreenFx: ponteiro invalido (") + what +
                    ")";
            return false;
        }
        return true;
    };
    if (!readSlot(0x164u, screenFxGrpCtxPtr_, "Grp")) return false;
    if (!readSlot(0x258u, screenFxFbTablePtr_,
                  "tabela de framebuffers")) return false;
    if (!readSlot(0x20cu, screenFxBrightScratch1Ptr_,
                  "BRIGHT16 temporario 1")) return false;
    if (!readSlot(0x264u, screenFxScratchPtr_, "temporario de pixel"))
        return false;
    if (!readSlot(0x214u, screenFxGrayMaskAPtr_, "mascara de cinza A"))
        return false;
    if (!readSlot(0x2c8u, screenFxGrayMaskBPtr_, "mascara de cinza B"))
        return false;
    screenFxResolved_ = true;
    return true;
}

// Resolve o framebuffer do handle MC e devolve os pixels. Devolve false
// quando o original tambem nao faria nada (handle da tela, bpp diferente
// de 16, handle invalido ou entrada vazia). False nao e erro: e "nao faz
// nada", igual ao retorno antecipado do ARM32. O teste de hash de
// quadros no CI detecta se o hook pular um efeito que deveria rodar.
bool ArmImportRuntime::screenFxAcquire(
    uint32_t handle, bool allowScreen, ScreenFxTarget &target) {
    target = ScreenFxTarget{};
    if (handle > 4) return false;
    uint32_t screenHandle = 0, bpp = 0;
    if (!readBytes(screenFxGrpCtxPtr_, &screenHandle,
                   sizeof(screenHandle)) ||
        !readBytes(screenFxGrpCtxPtr_ + 0x48u, &bpp, sizeof(bpp)))
        return false;
    if ((!allowScreen && handle == screenHandle) || bpp != 0x10u)
        return false;
    uint32_t entry = 0;
    if (!readBytes(screenFxFbTablePtr_ + handle * 4u, &entry,
                   sizeof(entry)) ||
        !entry)
        return false;
    uint32_t width = 0, height = 0, address = 0;
    if (!readBytes(entry, &width, sizeof(width)) ||
        !readBytes(entry + 4u, &height, sizeof(height)) ||
        !readBytes(entry + 8u, &address, sizeof(address)))
        return false;
    if (!width || !height || width > 2048 || height > 2048 || !address)
        return false;
    const size_t count = static_cast<size_t>(width) * height;
    const size_t bytes = count * 2;
    if (bytes > 8u * 1024u * 1024u) return false;
    target.address = address;
    target.width = width;
    target.height = height;
    target.count = count;
    if (hasDirectHeap_ && address >= kHeapBase &&
        static_cast<uint64_t>(address) + bytes <=
            static_cast<uint64_t>(kHeapBase) + kHeapSize) {
        target.pixels = reinterpret_cast<uint16_t *>(
            directHeap_.data() + (address - kHeapBase));
        target.direct = true;
        return true;
    }
    if (screenFxScratch_.size() < bytes) screenFxScratch_.resize(bytes);
    if (!readBytes(address, screenFxScratch_.data(), bytes)) return false;
    target.pixels = reinterpret_cast<uint16_t *>(screenFxScratch_.data());
    return true;
}

void ArmImportRuntime::screenFxFlush(const ScreenFxTarget &target) {
    if (!target.direct && target.pixels && target.count)
        writeBytes(target.address, target.pixels, target.count * 2);
}

bool ArmImportRuntime::enableNativeBrightScreen(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0xa4f8u;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0xa5b4u, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x4657u || literal != 0x00039bbeu) {
        error = "Grp_brightScreen: assinatura Thumb inesperada";
        return false;
    }
    if (!resolveScreenFxState(imageBase, error)) return false;
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "Grp_brightScreen: nao foi possivel instalar codigo Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastBrightScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastBrightScreen), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("Grp_brightScreen: hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

// Fase 7, opcao (a) — Multi Mode desligado, sem remover nada.
// O hook observa o retorno do Comm_flush() do login do Multi (o BL em
// 0x22cc6, dentro de MenuCanvas_mKeyPressed, estado 8). Quando o flush
// acabou de por a espera de rede (MMain.netState = 1), o handler desfaz
// o efeito: netState volta a 0 (o MMain_run nunca ve a espera e nunca
// dispara o erro 15), Comm.pendingSendLen volta a 0 (nada para enviar) e
// Menu.state volta a 1 (menu principal). O pacote de 111 bytes fica
// parado no sendBuf do convidado e ninguem o consome no iPhone. As
// funcoes Comm_* continuam intactas e todos os outros chamadores de
// Comm_flush() passam direto, sem o hook tocar em nada.
// Sem o hook (flag desligada) o jogo volta ao comportamento do build 35.
bool ArmImportRuntime::enableSingleModeMenu(
    uint32_t imageBase, std::string &error) {
    namespace single = destinia::single_mode;
    const uint32_t callSite = imageBase + single::kLoginFlushCallSite;
    uint8_t site[sizeof(single::kLoginSiteBytes)] = {};
    if (!readBytes(callSite, site, sizeof(site)) ||
        !single::validateLoginSite(site, sizeof(site))) {
        error = "Single Mode: assinatura do login Multi inesperada";
        return false;
    }
    singleModeMenuAddress_ = imageBase + single::kMenuOffset;
    singleModeMMainAddress_ = imageBase + single::kMMainOffset;
    singleModeCommAddress_ = imageBase + single::kCommOffset;
    const uint32_t returnSite =
        imageBase + single::kLoginFlushReturnSite;
    const uc_err hooked = uc_hook_add(
        uc_, &singleModeHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onSingleModeLoginReturn), this,
        returnSite, returnSite);
    if (hooked != UC_ERR_OK) {
        error = std::string("Single Mode hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastBrightScreen(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t handle = 0, levelRaw = 0;
    if (!rt->readReg(UC_ARM_REG_R0, handle) ||
        !rt->readReg(UC_ARM_REG_R1, levelRaw)) {
        rt->fail("Grp_brightScreen: registradores invalidos");
        return;
    }
    int32_t level = static_cast<int32_t>(levelRaw);
    if (level <= 0) return;
    if (level > 256) level = 256;
    const int factor = screenFxFactor(level);
    ScreenFxTarget target;
    if (!rt->screenFxAcquire(handle, false, target)) return;
    if (factor == 15) {
        // Fator maximo: o original preenche com Grp+0x54 (branco).
        uint32_t fillColor = 0;
        if (!rt->readBytes(rt->screenFxGrpCtxPtr_ + 0x54u, &fillColor,
                            sizeof(fillColor))) {
            rt->fail("Grp_brightScreen: leitura da cor falhou");
            return;
        }
        const uint16_t fill = static_cast<uint16_t>(fillColor);
        for (size_t i = 0; i < target.count; ++i) target.pixels[i] = fill;
    } else {
        uint32_t scratchMasked = 0, scratchResult = 0;
        for (size_t i = 0; i < target.count; ++i) {
            const Bright16Result done =
                bright16Pixel(target.pixels[i], factor);
            target.pixels[i] = done.pixel;
            scratchMasked = done.scratchMasked;
            scratchResult = done.scratchResult;
        }
        rt->screenFxFlush(target);
        // O original guarda os temporarios a cada pixel; nada le no
        // meio do loop, entao gravar so os do ultimo pixel basta.
        if (target.count &&
            (!rt->writeBytes(rt->screenFxBrightScratch1Ptr_, &scratchMasked,
                              sizeof(scratchMasked)) ||
             !rt->writeBytes(rt->screenFxScratchPtr_, &scratchResult,
                             sizeof(scratchResult)))) {
            rt->fail("Grp_brightScreen: escrita do temporario falhou");
            return;
        }
        ++rt->nativeBrightScreenCalls_;
        return;
    }
    rt->screenFxFlush(target);
    ++rt->nativeBrightScreenCalls_;
}

bool ArmImportRuntime::enableNativeDarkScreen(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0xa5bcu;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0xa6acu, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x465fu || literal != 0x00039af6u) {
        error = "Grp_darkScreen: assinatura Thumb inesperada";
        return false;
    }
    if (!resolveScreenFxState(imageBase, error)) return false;
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "Grp_darkScreen: nao foi possivel instalar codigo Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastDarkScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastDarkScreen), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("Grp_darkScreen: hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastDarkScreen(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t handle = 0, levelRaw = 0;
    if (!rt->readReg(UC_ARM_REG_R0, handle) ||
        !rt->readReg(UC_ARM_REG_R1, levelRaw)) {
        rt->fail("Grp_darkScreen: registradores invalidos");
        return;
    }
    int32_t level = static_cast<int32_t>(levelRaw);
    if (level <= 0) return;
    if (level > 256) level = 256;
    const int factor = screenFxFactor(level);
    if (factor == 0) return;
    ScreenFxTarget target;
    if (!rt->screenFxAcquire(handle, false, target)) return;
    if (factor == 15) {
        // Fator maximo: o original preenche de preto.
        for (size_t i = 0; i < target.count; ++i) target.pixels[i] = 0;
    } else {
        uint32_t scratch = 0;
        for (size_t i = 0; i < target.count; ++i) {
            const Dark16Result done =
                dark16Pixel(target.pixels[i], factor);
            target.pixels[i] = done.pixel;
            scratch = done.scratch;
        }
        rt->screenFxFlush(target);
        if (target.count &&
            !rt->writeBytes(rt->screenFxScratchPtr_, &scratch,
                            sizeof(scratch))) {
            rt->fail("Grp_darkScreen: escrita do temporario falhou");
            return;
        }
        ++rt->nativeDarkScreenCalls_;
        return;
    }
    rt->screenFxFlush(target);
    ++rt->nativeDarkScreenCalls_;
}

bool ArmImportRuntime::enableNativeGrayScreen(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0xa6bcu;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0xa774u, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x465fu || literal != 0x000399f6u) {
        error = "Grp_grayScreen: assinatura Thumb inesperada";
        return false;
    }
    if (!resolveScreenFxState(imageBase, error)) return false;
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "Grp_grayScreen: nao foi possivel instalar codigo Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastGrayScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastGrayScreen), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("Grp_grayScreen: hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastGrayScreen(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t handle = 0;
    if (!rt->readReg(UC_ARM_REG_R0, handle)) {
        rt->fail("Grp_grayScreen: registradores invalidos");
        return;
    }
    // As mascaras vem dos globais do jogo, como no original; nao sao
    // fixas no codigo nativo.
    uint32_t maskBlue = 0, maskGreen = 0;
    if (!rt->readBytes(rt->screenFxGrayMaskAPtr_, &maskBlue,
                       sizeof(maskBlue)) ||
        !rt->readBytes(rt->screenFxGrayMaskBPtr_, &maskGreen,
                       sizeof(maskGreen))) {
        rt->fail("Grp_grayScreen: leitura das mascaras falhou");
        return;
    }
    ScreenFxTarget target;
    if (!rt->screenFxAcquire(handle, false, target)) return;
    uint32_t scratch = 0;
    for (size_t i = 0; i < target.count; ++i) {
        const Gray16Result done =
            gray16Pixel(target.pixels[i], maskBlue, maskGreen);
        target.pixels[i] = done.pixel;
        scratch = done.gray;
    }
    rt->screenFxFlush(target);
    if (target.count &&
        !rt->writeBytes(rt->screenFxScratchPtr_, &scratch,
                        sizeof(scratch))) {
        rt->fail("Grp_grayScreen: escrita do temporario falhou");
        return;
    }
    ++rt->nativeGrayScreenCalls_;
}

bool ArmImportRuntime::enableNativeBlurScreen(
    uint32_t imageBase, std::string &error) {
    const uint32_t entry = imageBase + 0xa3e0u;
    uint16_t op0 = 0, op1 = 0;
    uint32_t literal = 0;
    if (!readBytes(entry, &op0, sizeof(op0)) ||
        !readBytes(entry + 2, &op1, sizeof(op1)) ||
        !readBytes(imageBase + 0xa4ecu, &literal, sizeof(literal)) ||
        op0 != 0xb5f0u || op1 != 0x465fu || literal != 0x00039ca6u) {
        error = "Grp_blurScreen: assinatura Thumb inesperada";
        return false;
    }
    if (!resolveScreenFxState(imageBase, error)) return false;
    const uint16_t returnToLR = 0x4770u; // Thumb bx lr
    if (!writeBytes(entry, &returnToLR, sizeof(returnToLR))) {
        error = "Grp_blurScreen: nao foi possivel instalar codigo Thumb";
        return false;
    }
    const uc_err hooked = uc_hook_add(
        uc_, &fastBlurScreenHook_, UC_HOOK_CODE,
        reinterpret_cast<void *>(onFastBlurScreen), this, entry, entry);
    if (hooked != UC_ERR_OK) {
        writeBytes(entry, &op0, sizeof(op0));
        error = std::string("Grp_blurScreen: hook: ") + uc_strerror(hooked);
        return false;
    }
    return true;
}

void ArmImportRuntime::onFastBlurScreen(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    uint32_t handle = 0;
    if (!rt->readReg(UC_ARM_REG_R0, handle)) {
        rt->fail("Grp_blurScreen: registradores invalidos");
        return;
    }
    // blurScreen nao tem a guarda do handle da tela: desfoca a tela
    // tambem. Por isso allowScreen=true, diferente dos outros tres.
    ScreenFxTarget target;
    if (!rt->screenFxAcquire(handle, true, target)) return;
    blurScreenPixels(target.pixels, target.width, target.height);
    rt->screenFxFlush(target);
    ++rt->nativeBlurScreenCalls_;
}

void ArmImportRuntime::onSingleModeLoginReturn(
    uc_engine *, uint64_t, uint32_t, void *opaque) {
    auto *rt = static_cast<ArmImportRuntime *>(opaque);
    namespace single = destinia::single_mode;
    uint32_t menuState = 0;
    uint16_t netState = 0;
    // Qualquer leitura que falhe nao faz nada: o fluxo original do
    // build 35 segue (espera e erro 15). Nunca parar a emulacao aqui.
    if (!rt->readBytes(
            rt->singleModeMenuAddress_ + single::kMenuStateOffset,
            &menuState, sizeof(menuState)) ||
        !rt->readBytes(
            rt->singleModeMMainAddress_ + single::kMMainNetStateOffset,
            &netState, sizeof(netState)) ||
        !single::shouldUndoLogin(menuState, netState)) {
        return;
    }
    const uint32_t backToMainMenu = single::kMenuStateMainMenu;
    const uint16_t noNetWait = 0;
    const uint32_t nothingPending = 0;
    if (!rt->writeBytes(
            rt->singleModeMMainAddress_ + single::kMMainNetStateOffset,
            &noNetWait, sizeof(noNetWait)) ||
        !rt->writeBytes(
            rt->singleModeCommAddress_ + single::kCommPendingSendLenOffset,
            &nothingPending, sizeof(nothingPending)) ||
        !rt->writeBytes(
            rt->singleModeMenuAddress_ + single::kMenuStateOffset,
            &backToMainMenu, sizeof(backToMainMenu))) {
        return;
    }
    rt->singleModeBlockedCount_.fetch_add(1u, std::memory_order_relaxed);
}

} // namespace destinia

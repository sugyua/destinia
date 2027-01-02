#include "../../common/elf_image.h"
#include "arm_import_runtime.h"
#include "destinia_combat_hook.h"
#include "destinia_combat_hook_u3.h"
#if defined(DESTINIA_BUILD45_LEAF)
#include "destinia_monsters_hook.h"
#endif
#include <unicorn/unicorn.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <memory>
#include <utility>
#include <tuple>
#include <sstream>

namespace {
struct ActiveGame {
    uc_engine *uc=nullptr;
    std::unique_ptr<destinia::ArmImportRuntime> runtime;
    std::unique_ptr<destinia::NativeCombat> nativeCombat;
    std::unique_ptr<destinia::NativeCombatU3> nativeCombatU3;
#if defined(DESTINIA_BUILD45_LEAF)
    std::unique_ptr<destinia::NativeMonsters> nativeMonsters;
#endif
    uint32_t frameAddress=0;
    uint32_t touchAddress=0;
    uint32_t nextFrame=0;
    uint32_t screenWidth=400;
    bool profilePending=false;
    std::vector<std::pair<uint32_t,std::string>> exports;
    ~ActiveGame() {
        runtime.reset();
        if (uc) uc_close(uc);
    }
};
std::unique_ptr<ActiveGame> activeGame;

// Build 63 (SLOW_LOAD): quadros isolados de ~380-400 ms em gameplay
// (build 62, ponte: frames 317/578/927, delay do convidado 1000 ms
// no quadro, RAM subindo) sem causa provada — SLOW_PROFILE da 58
// custava FPS porque observava o caminho quente inteiro. Aqui so
// funcoes de carregamento/save (zero chamadas no quadro normal),
// relogio so na entrada delas: custo ~zero fora do carregamento.
// Quadro >150 ms manda SLOW_PROFILE (mesmo canal da 58) com o topo
// de carga + assets/inflate do quadro p/ a build seguinte corrigir
// o sistema certo, um por vez.
const std::pair<const char *,const char *> kSlowLoadFunctions[]={
    {"IO_loadRes","loadRes"},
    {"Img_loadWPN","loadWPN"},
    {"WImg_loadNewWMBs","loadNewWMBs"},
    {"WImg_loadWMB","loadWMB"},
    {"WImg_loadWMBs","loadWMBs"},
    {"WImg_loadSpWMBs","loadSpWMBs"},
    {"loadAGD","loadAGD"},
    {"Map_loadData","mapLoadData"},
    {"Map_loadTile","mapLoadTile"},
    {"loadQuestData","loadQuest"},
    {"loadNPCData","loadNPC"},
    {"GameCanvas_createNPC","createNPC"},
    {"MMain_SaveData","saveData"},
    {"Zlib_inflate","inflate"},
};
constexpr std::size_t kSlowLoadCount=
    sizeof(kSlowLoadFunctions)/sizeof(kSlowLoadFunctions[0]);
static_assert(kSlowLoadCount<=destinia_slow_profile::kMaxFunctions,
              "lista do SLOW_LOAD estourou o teto");

}

static int destinia_probe_impl(
    const char *path, char *out, size_t capacity,
    uint8_t *frameOut, size_t frameCapacity, bool retainGame,
    uint32_t screenWidth=0) {

    if (!path || !out || capacity == 0) return 0;
    // Build 60: largura da viewport (400 original; >400 = zoom out
    // sem barras pretas, igual ao host_zoom do PC). Sem largura
    // explicita, DESTINIA_SCREEN_W permite o teste no host/CI.
    if (!screenWidth) {
        screenWidth=400;
        if (const char *env=std::getenv("DESTINIA_SCREEN_W")) {
            const long requested=std::strtol(env,nullptr,10);
            if (requested>=400 && requested<=640)
                screenWidth=static_cast<uint32_t>(requested);
        }
    }
    const size_t kFrameBytes=
        static_cast<size_t>(screenWidth)*240u*2u;
    if (frameOut && frameCapacity < kFrameBytes) {
        std::snprintf(out,capacity,"FRAME FALHOU\nBuffer pequeno");
        return 0;
    }

    try {
        if (retainGame) activeGame.reset();
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        if (!input) throw std::runtime_error("Arquivo nao encontrado");

        const std::streamoff length = input.tellg();
        if (length < 52 ||
            length > static_cast<std::streamoff>(
                destinia::ArmElfImage::maxSize)) {
            throw std::runtime_error("Tamanho ELF invalido");
        }

        std::vector<uint8_t> file(static_cast<size_t>(length));
        input.seekg(0);
        if (!input.read(reinterpret_cast<char *>(file.data()),
                        static_cast<std::streamsize>(file.size()))) {
            throw std::runtime_error("Falha ao ler ELF");
        }

        destinia::ArmElfImage image;
        image.parse(file);

        const uint64_t base = 0x10000000;

        size_t applied = 0;
        size_t pending = 0;
        size_t unsupported = 0;
        std::set<std::string> imports;

        const uint32_t stubBase = 0x20000000;
        const uint32_t guardAddress = 0x20001000;
        std::map<std::string, uint32_t> stubAddresses;

        for (const auto &r : image.relocations) {
            uint32_t value = 0;
            std::memcpy(&value, image.bytes.data() + r.offset, 4);

            if (r.type == 23) {
                value += static_cast<uint32_t>(base);
            } else if (r.type == 2 || r.type == 21 || r.type == 22) {
                const auto &sym = image.symbols[r.symbol];

                if (sym.shndx == 0) {
                    const std::string &name = image.names[r.symbol];
                    imports.insert(name);

                    uint32_t address = guardAddress;
                    if (name != "__stack_chk_guard") {
                        auto it = stubAddresses.find(name);
                        if (it == stubAddresses.end()) {
                            address = stubBase +
                                static_cast<uint32_t>(stubAddresses.size()) * 4;
                            stubAddresses[name] = address;
                        } else {
                            address = it->second;
                        }
                    }

                    value = (r.type == 2)
                        ? value + address : address;

                    ++pending;
                    std::memcpy(image.bytes.data() + r.offset, &value, 4);
                    ++applied;
                    continue;
                }

                const uint32_t address =
                    static_cast<uint32_t>(base) + sym.value;

                value = (r.type == 2) ? value + address : address;
            } else {
                ++unsupported;
                continue;
            }

            std::memcpy(image.bytes.data() + r.offset, &value, 4);
            ++applied;
        }

        uc_engine *uc = nullptr;

        uc_err err = uc_open(UC_ARCH_ARM, UC_MODE_ARM, &uc);
        if (err != UC_ERR_OK) {
            throw std::runtime_error(uc_strerror(err));
        }

        err = uc_mem_map(uc, base, image.bytes.size(), UC_PROT_ALL);

        if (err == UC_ERR_OK) {
            err = uc_mem_map(uc, stubBase, 0x2000, UC_PROT_ALL);
        }

        if (err == UC_ERR_OK) {
            std::vector<uint32_t> stubs(
                stubAddresses.size(), 0xE12FFF1E);

            err = uc_mem_write(
                uc, stubBase, stubs.data(),
                stubs.size() * sizeof(uint32_t));
        }

        if (err == UC_ERR_OK) {
            const uint32_t guard = 0xA5C3F00D;
            err = uc_mem_write(
                uc, guardAddress, &guard, sizeof(guard));
        }

        if (err == UC_ERR_OK) {
            err = uc_mem_write(
                uc, base, image.bytes.data(), image.bytes.size());
        }

        uint8_t verify[16] = {};

        if (err == UC_ERR_OK) {
            err = uc_mem_read(uc, base, verify, sizeof(verify));
        }

        if (err != UC_ERR_OK) {
            uc_close(uc);
            throw std::runtime_error(uc_strerror(err));
        }

        if (std::memcmp(verify, image.bytes.data(), sizeof(verify))) {
            uc_close(uc);
            throw std::runtime_error("Verificacao da memoria falhou");
        }

        size_t nonzeroPixels=0;
        size_t uniqueColors=0;
        uint32_t nextFrameMs=0;
        uint32_t framesRendered=0;
        std::vector<uint8_t> lastPixels;
        uint32_t frameAddress=0;
        uint32_t touchAddress=0;
        std::unique_ptr<destinia::ArmImportRuntime> runtime;
        std::unique_ptr<destinia::NativeCombat> nativeCombat;
        std::unique_ptr<destinia::NativeCombatU3> nativeCombatU3;
#if defined(DESTINIA_BUILD45_LEAF)
    std::unique_ptr<destinia::NativeMonsters> nativeMonsters;
#endif
        {
            runtime=std::make_unique<destinia::ArmImportRuntime>(
                uc, stubAddresses);
            std::string runtimeError;
            if (!runtime->install(runtimeError) ||
                !runtime->selfTest(runtimeError)) {
                throw std::runtime_error(
                    "Falha no teste de imports ARM32: " + runtimeError);
            }
            // Build 60: viewport larga. Simbolos conferidos antes de
            // instalar qualquer hook de camera/mapa: layout diferente
            // do APK 1.0.6 verificado no PC recusa com erro claro.
            runtime->setScreenWidth(screenWidth);
            if (runtime->screenWidth()>400) {
                const std::map<std::string,uint32_t> expected={
                    {"Game",0x77ee0u},{"curMapData",0x80b18u},
                    {"Map_drawBuff",0x19309u}};
                std::map<std::string,uint32_t> found;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        expected.count(image.names[i]))
                        found[image.names[i]]=image.symbols[i].value;
                }
                if (found!=expected)
                    throw std::runtime_error(
                        "Viewport larga: layout ARM incompativel "
                        "(Game/curMapData/Map_drawBuff)");
                if (!runtime->enableWideViewport(
                        static_cast<uint32_t>(base),runtimeError))
                    throw std::runtime_error(
                        "Falha na viewport larga: "+runtimeError);
            }
            // Build 62: autoloot de ouro com raio maximo (pedido do
            // Marcio: pegar de qualquer lugar do mapa). Simbolos
            // resolvidos pelo nome; Game conferido no runtime.
            {
                std::map<std::string,uint32_t> lootSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="GameCanvas_mKeyPressed"))
                        lootSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                if (lootSymbols.size()!=3 ||
                    !runtime->enableAutoGold(
                        static_cast<uint32_t>(base),
                        lootSymbols["Game"],lootSymbols["GameCanvas"],
                        lootSymbols["GameCanvas_mKeyPressed"],
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no autoloot de ouro: "+runtimeError);
            }
            // Build 65: auto-pocao inteligente opcional, igual ao PC.
            // Simbolos pelo nome; Game conferido no runtime. A config
            // (ligado/limiares) chega da tela AUTO-POCAO pelo main.mm.
            {
                std::map<std::string,uint32_t> potionSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="_pressedQuickSlot"))
                        potionSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                if (potionSymbols.size()!=3 ||
                    !runtime->enableAutoPotion(
                        static_cast<uint32_t>(base),
                        potionSymbols["Game"],
                        potionSymbols["GameCanvas"],
                        potionSymbols["_pressedQuickSlot"],
                        runtimeError))
                    throw std::runtime_error(
                        "Falha na auto-pocao: "+runtimeError);
            }
            // Build 66: rastreador de missao no HUD (so leitura da
            // missao original ativa). Simbolos pelo nome; Game
            // conferido no runtime. Liga/desliga vem da tela MISSAO.
            {
                std::map<std::string,uint32_t> questSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas"))
                        questSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                if (questSymbols.size()!=2 ||
                    !runtime->enableQuestTracker(
                        static_cast<uint32_t>(base),
                        questSymbols["Game"],
                        questSymbols["GameCanvas"],
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no rastreador de missao: "+runtimeError);
            }
            // Build 67: teleporte (cidades gratis + chefes com o
            // custo do PC) pelo Map_loadData original e ouro via
            // getMyGold/setMyGold. Simbolos pelo nome; os tres do
            // teleporte ausentes desligam so o recurso (a tela
            // avisa), Game/GameCanvas continuam obrigatorios.
            {
                std::map<std::string,uint32_t> teleportSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="Map_loadData" ||
                         image.names[i]=="getMyGold" ||
                         image.names[i]=="setMyGold"))
                        teleportSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                auto symbolOrZero=[&](const char *name)->uint32_t{
                    const auto it=teleportSymbols.find(name);
                    return it==teleportSymbols.end()?0:it->second;
                };
                if (!teleportSymbols.count("Game") ||
                    !teleportSymbols.count("GameCanvas") ||
                    !runtime->enableTeleport(
                        static_cast<uint32_t>(base),
                        teleportSymbols["Game"],
                        teleportSymbols["GameCanvas"],
                        symbolOrZero("Map_loadData"),
                        symbolOrZero("getMyGold"),
                        symbolOrZero("setMyGold"),
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no teleporte: "+runtimeError);
            }
            // Build 69: bau compartilhado entre personagens (48
            // slots, regra do PC). Simbolos pelo nome; GameCanvas_
            // SaveGame ausente desliga so o bau (a tela avisa), sem
            // ele nao ha transacao segura. Game/GameCanvas
            // continuam obrigatorios, igual ao teleporte.
            {
                std::map<std::string,uint32_t> stashSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="GameCanvas_SaveGame"))
                        stashSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                const auto saveIt=stashSymbols.find("GameCanvas_SaveGame");
                if (!stashSymbols.count("Game") ||
                    !stashSymbols.count("GameCanvas") ||
                    !runtime->enableStash(
                        static_cast<uint32_t>(base),
                        stashSymbols["Game"],
                        stashSymbols["GameCanvas"],
                        saveIt==stashSymbols.end()?0:saveIt->second,
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no bau compartilhado: "+runtimeError);
            }
            // Build 70: reset de atributos/habilidades (5.000 G
            // cada, regra do PC, escrita original). Simbolos pelo
            // nome; qualquer um ausente desliga so o reset (a tela
            // avisa). Game/GameCanvas obrigatorios, igual ao bau.
            {
                std::map<std::string,uint32_t> resetSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="GameCanvas_SaveGame" ||
                         image.names[i]=="GameUI_calcHeroStat" ||
                         image.names[i]=="GameUI_setSkillData" ||
                         image.names[i]=="getMyGold" ||
                         image.names[i]=="setMyGold"))
                        resetSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                auto resetSymbolOrZero=[&](const char *name)->uint32_t{
                    const auto it=resetSymbols.find(name);
                    return it==resetSymbols.end()?0:it->second;
                };
                if (!resetSymbols.count("Game") ||
                    !resetSymbols.count("GameCanvas") ||
                    !runtime->enableReset(
                        static_cast<uint32_t>(base),
                        resetSymbols["Game"],
                        resetSymbols["GameCanvas"],
                        resetSymbolOrZero("GameCanvas_SaveGame"),
                        resetSymbolOrZero("GameUI_calcHeroStat"),
                        resetSymbolOrZero("GameUI_setSkillData"),
                        resetSymbolOrZero("getMyGold"),
                        resetSymbolOrZero("setMyGold"),
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no reset: "+runtimeError);
            }
            // Build 71: bounties diarias (MURAL DE CONTRATOS,
            // regra do PC). Simbolos pelo nome; qualquer um ausente
            // desliga so as bounties (a tela avisa). Game/GameCanvas
            // obrigatorios, igual ao reset.
            {
                std::map<std::string,uint32_t> bountySymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="checkQuestMonster" ||
                         image.names[i]=="Mon_initMonster" ||
                         image.names[i]=="Mon_createMonster" ||
                         image.names[i]=="GameCanvas_SaveGame" ||
                         image.names[i]=="getMyGold" ||
                         image.names[i]=="setMyGold"))
                        bountySymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                auto bountySymbolOrZero=[&](const char *name)->uint32_t{
                    const auto it=bountySymbols.find(name);
                    return it==bountySymbols.end()?0:it->second;
                };
                if (!bountySymbols.count("Game") ||
                    !bountySymbols.count("GameCanvas") ||
                    !runtime->enableBounty(
                        static_cast<uint32_t>(base),
                        bountySymbols["Game"],
                        bountySymbols["GameCanvas"],
                        bountySymbolOrZero("checkQuestMonster"),
                        bountySymbolOrZero("Mon_initMonster"),
                        bountySymbolOrZero("Mon_createMonster"),
                        bountySymbolOrZero("GameCanvas_SaveGame"),
                        bountySymbolOrZero("getMyGold"),
                        bountySymbolOrZero("setMyGold"),
                        runtimeError))
                    throw std::runtime_error(
                        "Falha nas bounties: "+runtimeError);
            }
            // Build 72: classe Mago (item 10 de 10), arquetipo no
            // host sobre a classe-base original. Simbolos pelo
            // nome; qualquer um ausente desliga so o Mago (a tela
            // avisa). Game/GameCanvas obrigatorios, igual ao reset.
            {
                std::map<std::string,uint32_t> mageSymbols;
                for (size_t i=0;i<image.symbols.size();++i) {
                    if (image.symbols[i].shndx!=0 &&
                        (image.names[i]=="Game" ||
                         image.names[i]=="GameCanvas" ||
                         image.names[i]=="GameCanvas_SaveGame" ||
                         image.names[i]=="GameUI_calcHeroStat" ||
                         image.names[i]=="GameUI_setSkillData"))
                        mageSymbols[image.names[i]]=
                            static_cast<uint32_t>(base)+
                            image.symbols[i].value;
                }
                auto mageSymbolOrZero=[&](const char *name)->uint32_t{
                    const auto it=mageSymbols.find(name);
                    return it==mageSymbols.end()?0:it->second;
                };
                if (!mageSymbols.count("Game") ||
                    !mageSymbols.count("GameCanvas") ||
                    !runtime->enableMage(
                        static_cast<uint32_t>(base),
                        mageSymbols["Game"],
                        mageSymbols["GameCanvas"],
                        mageSymbolOrZero("GameCanvas_SaveGame"),
                        mageSymbolOrZero("GameUI_calcHeroStat"),
                        mageSymbolOrZero("GameUI_setSkillData"),
                        runtimeError))
                    throw std::runtime_error(
                        "Falha no Mago: "+runtimeError);
            }
#if defined(DESTINIA_NATIVE_GFX)
            const bool nativeFillEnabled=true;
            const bool nativeSpriteEnabled=true;
            const bool nativeDrawClipEnabled=true;
            const bool nativeInflateEnabled=true;
            const bool nativeCloseupEnabled=true;
#else
            const bool nativeFillEnabled=
                std::getenv("DESTINIA_FAST_FILL")!=nullptr;
            const bool nativeSpriteEnabled=
                std::getenv("DESTINIA_FAST_SPRITE")!=nullptr;
            const bool nativeDrawClipEnabled=
                std::getenv("DESTINIA_FAST_DRAWCLIP")!=nullptr;
            const bool nativeInflateEnabled=
                std::getenv("DESTINIA_FAST_INFLATE")!=nullptr;
            const bool nativeCloseupEnabled=
                std::getenv("DESTINIA_FAST_CLOSEUP")!=nullptr;
#endif
            if (nativeFillEnabled &&
                !runtime->enableNativeFillRect(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no fast fill RGB565: "+runtimeError);
            }
            if (nativeSpriteEnabled &&
                !runtime->enableNativeSpriteColumn(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no native sprite RGB565: "+runtimeError);
            }
            if (nativeDrawClipEnabled &&
                !runtime->enableNativeDrawClip(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no Grp_drawClipWImageP nativo: "+runtimeError);
            }
            if (nativeInflateEnabled &&
                !runtime->enableNativeInflate(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no Zlib_inflate nativo: "+runtimeError);
            }
            if (nativeCloseupEnabled &&
                !runtime->enableNativeCloseup(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no Grp_closeupScreen2 nativo: "+runtimeError);
            }
#if defined(DESTINIA_NATIVE_ALPHA)
            // Native alpha is enabled only for iOS builds after the original
            // ARM32 framebuffer hashes match across the tested game scenes.
            const bool nativeAlpha16Enabled=true;
            const bool nativeAlphaRowEnabled=true;
#else
            const bool nativeAlpha16Enabled=
                std::getenv("DESTINIA_FAST_ALPHA16")!=nullptr;
            const bool nativeAlphaRowEnabled=
                std::getenv("DESTINIA_FAST_ALPHA")!=nullptr;
#endif
#if defined(DESTINIA_NATIVE_DODGE)
            const bool nativeDodgeEnabled=true;
#else
            const bool nativeDodgeEnabled=
                std::getenv("DESTINIA_FAST_DODGE")!=nullptr;
#endif
#if defined(DESTINIA_NATIVE_SIMPLECLIP)
            const bool nativeSimpleClipEnabled=true;
#else
            const bool nativeSimpleClipEnabled=
                std::getenv("DESTINIA_FAST_SIMPLECLIP")!=nullptr;
#endif
#if defined(DESTINIA_NATIVE_PXLMULTIPLY)
            const bool nativePxlMultiplyEnabled=true;
#else
            const bool nativePxlMultiplyEnabled=
                std::getenv("DESTINIA_FAST_PXLMULTIPLY")!=nullptr;
#endif
            if (nativePxlMultiplyEnabled &&
                !runtime->enableNativePxlMultiply(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no PxlMultiply nativo: "+runtimeError);
            }
#if defined(DESTINIA_NATIVE_SCREEN)
            const bool nativeScreenEnabled=true;
#else
            const bool nativeScreenEnabled=
                std::getenv("DESTINIA_FAST_SCREEN")!=nullptr;
#endif
            if (nativeScreenEnabled) {
                if (!runtime->enableNativeDrawScreen16(
                        static_cast<uint32_t>(base),runtimeError)) {
                    throw std::runtime_error(
                        "Falha no native drawScreen16: "+runtimeError);
                }
                if (!runtime->enableNativeDrawAlpScreen16(
                        static_cast<uint32_t>(base),runtimeError)) {
                    throw std::runtime_error(
                        "Falha no native drawAlpScreen16: "+runtimeError);
                }
            }
#if defined(DESTINIA_NATIVE_SCREENFX)
            // Fase 4: efeitos de tela nativos (bright/dark/gray/blur).
            // Build 57: LIGADO no build do iPhone (workflow define
            // DESTINIA_NATIVE_SCREENFX=1) apos a medicao na ponte da
            // build 56 mostrar ~566 ms/quadro no golpe critico com
            // os efeitos de tela inteira ainda emulados; prova no CI
            // por hash de quadros (50/50 e 360/360) + teste unitario.
            const bool nativeBrightScreenEnabled=true;
            const bool nativeDarkScreenEnabled=true;
            const bool nativeGrayScreenEnabled=true;
            const bool nativeBlurScreenEnabled=true;
#else
            const bool nativeBrightScreenEnabled=
                std::getenv("DESTINIA_FAST_BRIGHT")!=nullptr;
            const bool nativeDarkScreenEnabled=
                std::getenv("DESTINIA_FAST_DARK")!=nullptr;
            const bool nativeGrayScreenEnabled=
                std::getenv("DESTINIA_FAST_GRAY")!=nullptr;
            const bool nativeBlurScreenEnabled=
                std::getenv("DESTINIA_FAST_BLUR")!=nullptr;
#endif
            if (nativeBrightScreenEnabled &&
                !runtime->enableNativeBrightScreen(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no brightScreen nativo: "+runtimeError);
            }
            if (nativeDarkScreenEnabled &&
                !runtime->enableNativeDarkScreen(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no darkScreen nativo: "+runtimeError);
            }
            if (nativeGrayScreenEnabled &&
                !runtime->enableNativeGrayScreen(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no grayScreen nativo: "+runtimeError);
            }
            if (nativeBlurScreenEnabled &&
                !runtime->enableNativeBlurScreen(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no blurScreen nativo: "+runtimeError);
            }
#if defined(DESTINIA_NATIVE_SINGLE_MODE) && DESTINIA_NATIVE_SINGLE_MODE
            // Fase 7, opcao (a): Multi Mode desligado. Sem a flag (ou com
            // =0) o hook nao instala e o jogo volta ao comportamento do
            // build 35 (espera de rede e erro 15 no menu).
            const bool singleModeEnabled=true;
#else
            const bool singleModeEnabled=
                std::getenv("DESTINIA_SINGLE_MODE")!=nullptr;
#endif
            if (singleModeEnabled &&
                !runtime->enableSingleModeMenu(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no Single Mode (Fase 7): "+runtimeError);
            }
            if (nativeSimpleClipEnabled &&
                !runtime->enableNativeSimpleClipRow(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no SimpleClip nativo: "+runtimeError);
            }
            // Build 59: funcao inteira nativa (o SLOW_PROFILE da 58
            // mediu 908-911 ms/416 chamadas no critico, custo do
            // setup/clipping ARM32 em volta do laco ja nativo).
            if (nativeSimpleClipEnabled &&
                !runtime->enableNativeSimpleClip(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no SimpleClip inteiro nativo: "+runtimeError);
            }
            if (nativeDodgeEnabled &&
                !runtime->enableNativeDodge16(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no Dodge16 nativo: "+runtimeError);
            }
            if (nativeAlpha16Enabled &&
                !runtime->enableNativeAlpha16(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no ALPHA16 nativo: "+runtimeError);
            }
            // Additional alpha renderer must pass full game framebuffer
            // equivalence tests before it can ever become an iOS default.
            if (nativeAlphaRowEnabled &&
                !runtime->enableNativeAlphaRow(
                    static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error(
                    "Falha no native alpha RGB565: "+runtimeError);
            }
#if defined(DESTINIA_NATIVE_COMBAT)
            // Fase 6: combate nativo (heroHitProc, monsterHitProc,
            // monsterHitMonProc). DESLIGADO no build do iPhone ate o
            // teste no iPhone provar igualdade de dano/critico com o
            // original; o workflow do dispositivo ainda NAO define
            // DESTINIA_NATIVE_COMBAT.
            const bool nativeCombatEnabled=true;
#else
            const bool nativeCombatEnabled=
                std::getenv("DESTINIA_FAST_COMBAT")!=nullptr;
#endif
            if (nativeCombatEnabled) {
                nativeCombat=std::make_unique<destinia::NativeCombat>(uc);
                if (!nativeCombat->install(
                        static_cast<uint32_t>(base),runtimeError)) {
                    throw std::runtime_error(
                        "Falha no combate nativo: "+runtimeError);
                }
            }
#if defined(DESTINIA_NATIVE_COMBAT_U3)
            // Update 3: resto do combate — so as 8 folhas puras
            // (getLvUpExp, getHeroSkillNum, getEquipIdx, isInterRect,
            // Monster_isBeatable, setAttackRect, getGainExp,
            // getNItemIdx). Chave PROPRIA, separada da Fase 6: a Fase 6
            // (DESTINIA_NATIVE_COMBAT) continua DESLIGADA. Os
            // compostos (checkMonsterBeaten, procMonster, dropItem,
            // gainExpProc...) NAO sao instalados aqui — travados por
            // DESTINIA_U3_ALLOW_COMPOSITE ate o Update 4.
            const bool nativeCombatU3Enabled=true;
#else
            const bool nativeCombatU3Enabled=
                std::getenv("DESTINIA_FAST_COMBAT_U3")!=nullptr;
#endif
            if (nativeCombatU3Enabled) {
                nativeCombatU3=std::make_unique<destinia::NativeCombatU3>(uc);
                if (!nativeCombatU3->install(
                        static_cast<uint32_t>(base),runtimeError)) {
                    throw std::runtime_error(
                        "Falha no combate U3: "+runtimeError);
                }
            }

#if defined(DESTINIA_BUILD45_LEAF)
            nativeMonsters=std::make_unique<destinia::NativeMonsters>(uc);
            if (!nativeMonsters->install(static_cast<uint32_t>(base),runtimeError)) {
                throw std::runtime_error("Falha U4 leaf: "+runtimeError);
            }
#endif
            uint32_t originalAddress=0;
            for (size_t i=0; i<image.symbols.size(); ++i) {
                if (image.symbols[i].shndx != 0 &&
                    image.names[i] == "getMyCash") {
                    originalAddress = static_cast<uint32_t>(base) +
                        image.symbols[i].value;
                    break;
                }
            }
            if (!originalAddress) {
                throw std::runtime_error(
                    "Exportacao original getMyCash nao encontrada");
            }
            uint32_t gameValue=0;
            if (!runtime->runOriginalExport(
                    originalAddress,gameValue,runtimeError)) {
                throw std::runtime_error(
                    "Falha ao executar getMyCash original: "+runtimeError);
            }

            uint32_t initAddress=0;
            for (size_t i=0; i<image.symbols.size(); ++i) {
                if (image.symbols[i].shndx != 0 &&
                    image.names[i] ==
                    "Java_game_destiniaeng_GameThread_initGame") {
                    initAddress=static_cast<uint32_t>(base) +
                        image.symbols[i].value;
                    break;
                }
            }
            if (!initAddress) {
                throw std::runtime_error("initGame original ausente");
            }
            const std::filesystem::path libraryPath(path);
            auto assets=libraryPath.parent_path()/"assets";
            if (!std::filesystem::is_directory(assets))
                assets=libraryPath.parent_path().parent_path()
                    .parent_path()/"assets";
            if (!runtime->runGameInit(
                    initAddress,assets.string(),runtimeError)) {
                throw std::runtime_error(
                    "Falha no initGame original: "+runtimeError);
            }

            if (!runtime->selfTestJniBufferReuse(runtimeError)) {
                throw std::runtime_error(
                    "Falha no teste de reuso JNI: "+runtimeError);
            }

            for (size_t i=0; i<image.symbols.size(); ++i) {
                if (image.symbols[i].shndx!=0 &&
                    image.names[i]==
                    "Java_game_destiniaeng_GameThread_jniRun") {
                    frameAddress=static_cast<uint32_t>(base) +
                        image.symbols[i].value;
                    break;
                }
            }
            if (!frameAddress)
                throw std::runtime_error("jniRun original ausente");
            for (size_t i=0; i<image.symbols.size(); ++i) {
                if (image.symbols[i].shndx!=0 &&
                    image.names[i]==
                    "Java_game_destiniaeng_GameThread_jniTouch") {
                    touchAddress=static_cast<uint32_t>(base) +
                        image.symbols[i].value;
                    break;
                }
            }
            if (!touchAddress)
                throw std::runtime_error("jniTouch original ausente");
            uint32_t targetFrames=4;
            bool paced=false;
            if (const char *env=std::getenv("DESTINIA_PROBE_FRAMES")) {
                const long requested=std::strtol(env,nullptr,10);
                if (requested>=1 && requested<=420) {
                    targetFrames=static_cast<uint32_t>(requested);
                    paced=true;
                }
            }
            // Host-only exploratory inputs, disabled without env variable.
            std::multimap<uint32_t,std::pair<uint32_t,uint32_t>> scriptedTouches;
            if (const char *script=std::getenv("DESTINIA_AUTOTOUCH")) {
                std::istringstream inputScript(script);
                std::string event;
                while (std::getline(inputScript,event,';')) {
                    unsigned frameId=0,x=0,y=0;
                    if (std::sscanf(event.c_str(),"%u,%u,%u",
                                    &frameId,&x,&y)!=3 ||
                        frameId>=targetFrames || x>=screenWidth || y>=240)
                        throw std::runtime_error("Toque de teste invalido: "+event);
                    scriptedTouches.emplace(
                        frameId,std::make_pair(x,y));
                }
            }
            std::set<uint32_t> captureFrames;
            if (const char *capture=std::getenv("DESTINIA_CAPTURE_FRAMES")) {
                std::istringstream csv(capture);
                std::string token;
                while (std::getline(csv,token,',')) {
                    unsigned index=0;
                    if (std::sscanf(token.c_str(),"%u",&index)==1)
                        captureFrames.insert(index);
                }
            }
            uint32_t profileTarget=48;
            if (const char *target=std::getenv("DESTINIA_PROFILE_FRAME")) {
                const long parsed=std::strtol(target,nullptr,10);
                if (parsed>=0 && parsed<=420)
                    profileTarget=static_cast<uint32_t>(parsed);
            }
            for (uint32_t frame=0; frame<targetFrames; ++frame) {
                for (const auto &event:scriptedTouches) {
                    if (event.first!=frame) continue;
                    if (!runtime->runGameTouch(touchAddress,
                            event.second.first,event.second.second,
                            0,runtimeError))
                        throw std::runtime_error(
                            "Toque ARM32 down quadro "+std::to_string(frame)+
                            ": "+runtimeError);
                    std::fprintf(stderr,
                        "ARM32_TOUCH frame=%u x=%u y=%u down\n",
                        frame,event.second.first,event.second.second);
                }
                std::vector<uint8_t> pixels;
                const auto frameStart=std::chrono::steady_clock::now();
                if (!runtime->runGameFrame(
                        frameAddress,frame,pixels,nextFrameMs,runtimeError)) {
                    throw std::runtime_error(
                        "Falha no jniRun quadro "+std::to_string(frame)+
                        ": "+runtimeError);
                }
                const auto elapsedMs=
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now()-frameStart).count();
                if (paced) {
                    std::fprintf(stderr,
                        "ARM32_FRAME_PERF frame=%u exec_ms=%lld wait_ms=%u\n",
                        frame, static_cast<long long>(elapsedMs),nextFrameMs);
                }
                if (frame==profileTarget &&
                    std::getenv("DESTINIA_PROFILE_BLOCKS")) {
                    std::map<std::string,uint64_t> totals;
                    std::vector<std::pair<uint32_t,std::string>> exports;
                    for (size_t j=0;j<image.symbols.size();++j) {
                        const auto &symbol=image.symbols[j];
                        if (symbol.shndx!=0 && symbol.value!=0 &&
                            !image.names[j].empty()) {
                            exports.emplace_back(
                                static_cast<uint32_t>(base)+
                                    (symbol.value&~1u),
                                image.names[j]);
                        }
                    }
                    std::sort(exports.begin(),exports.end(),
                        [](const auto &x,const auto &y) {
                            return x.first<y.first;
                        });
                    for (const auto &block:runtime->profiledBlocks()) {
                        auto it=std::upper_bound(
                            exports.begin(),exports.end(),block.first,
                            [](uint32_t address,const auto &exportEntry) {
                                return address<exportEntry.first;
                            });
                        std::string name="[unknown]";
                        if (it!=exports.begin()) {
                            --it;
                            name=it->second;
                        }
                        totals[name]+=block.second;
                    }
                    std::vector<std::pair<std::string,uint64_t>> hot(
                        totals.begin(),totals.end());
                    std::sort(hot.begin(),hot.end(),
                        [](const auto &x,const auto &y) {
                            return x.second>y.second;
                        });
                    for (size_t i=0;i<std::min<size_t>(25,hot.size());++i) {
                        std::fprintf(stderr,
                            "ARM32_HOT_FUNCTION rank=%zu blocks=%llu name=%s\n",
                            i+1,
                            static_cast<unsigned long long>(hot[i].second),
                            hot[i].first.c_str());
                    }
                    std::vector<std::pair<uint32_t,uint64_t>> hotPC;
                    for (const auto &block:runtime->profiledBlocks()) {
                        if (block.first>=static_cast<uint32_t>(base)+0xbb90 &&
                            block.first<static_cast<uint32_t>(base)+0xc19c)
                            hotPC.push_back(block);
                    }
                    std::sort(hotPC.begin(),hotPC.end(),
                        [](const auto &x,const auto &y) {
                            return x.second>y.second;
                        });
                    for (size_t i=0;i<std::min<size_t>(25,hotPC.size());++i)
                        std::fprintf(stderr,
                            "ARM32_HOT_PC rank=%zu pc=0x%08x calls=%llu\n",
                            i+1,hotPC[i].first,
                            static_cast<unsigned long long>(hotPC[i].second));
                }
                for (const auto &event:scriptedTouches) {
                    if (event.first!=frame) continue;
                    if (!runtime->runGameTouch(touchAddress,
                            event.second.first,event.second.second,
                            1,runtimeError))
                        throw std::runtime_error(
                            "Toque ARM32 up quadro "+std::to_string(frame)+
                            ": "+runtimeError);
                }
                if (captureFrames.count(frame)) {
                    const std::string destination=
                        "/tmp/destinia-stage-"+std::to_string(frame)+".ppm";
                    std::ofstream capture(destination,std::ios::binary);
                    if (!capture)
                        throw std::runtime_error(
                            "Falha ao criar captura de fase");
                    capture<<"P6\n"<<screenWidth<<" 240\n255\n";
                    for (size_t at=0;at+1<pixels.size();at+=2) {
                        const uint16_t color=uint16_t(pixels[at]) |
                            (uint16_t(pixels[at+1])<<8);
                        const uint8_t rgb[3]={
                            static_cast<uint8_t>(((color>>11)&31)*255/31),
                            static_cast<uint8_t>(((color>>5)&63)*255/63),
                            static_cast<uint8_t>((color&31)*255/31)
                        };
                        capture.write(
                            reinterpret_cast<const char *>(rgb),3);
                    }
                    if (!capture)
                        throw std::runtime_error(
                            "Captura ARM32 incompleta: "+destination);
                }
                ++framesRendered;
                lastPixels=std::move(pixels);
                if (std::getenv("DESTINIA_HASH_FRAMES")) {
                    uint64_t hash=0xcbf29ce484222325ULL;
                    for (const uint8_t pixel:lastPixels) {
                        hash^=pixel;
                        hash*=0x100000001b3ULL;
                    }
                    std::fprintf(stderr,
                        "ARM32_FRAME_HASH frame=%u fnv64=%016llx\n",
                        frame,static_cast<unsigned long long>(hash));
                }
                if (!nextFrameMs) break;
                if (paced) {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(
                            std::min(nextFrameMs,1000u)));
                }
            }
            if (nativePxlMultiplyEnabled) {
                std::fprintf(stderr,"ARM32_NATIVE_PXLMULTIPLY calls=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativePxlMultiplyCalls()));
            }
            if (nativeSimpleClipEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_SIMPLECLIP rows=%llu calls=%llu "
                    "fallbacks=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeSimpleClipRows()),
                    static_cast<unsigned long long>(
                        runtime->nativeSimpleClipCalls()),
                    static_cast<unsigned long long>(
                        runtime->nativeSimpleClipFallbacks()));
            }
            if (nativeDodgeEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_DODGE rows=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeDodgeRows()));
                // The app's first four bootstrap frames may contain no
                // Dodge16 pixels. Presence is enforced in the 420-frame
                // test, not at startup, to avoid false initialization failures.
            }
            if (nativeBrightScreenEnabled) {
                std::fprintf(stderr,"ARM32_NATIVE_BRIGHTSCREEN calls=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeBrightScreenCalls()));
            }
            if (nativeDarkScreenEnabled) {
                std::fprintf(stderr,"ARM32_NATIVE_DARKSCREEN calls=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeDarkScreenCalls()));
            }
            if (nativeGrayScreenEnabled) {
                std::fprintf(stderr,"ARM32_NATIVE_GRAYSCREEN calls=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeGrayScreenCalls()));
            }
            if (nativeBlurScreenEnabled) {
                std::fprintf(stderr,"ARM32_NATIVE_BLURSCREEN calls=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeBlurScreenCalls()));
            }
            if (nativeFillEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_FILLRECT calls=%llu fallbacks=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeFillRectCalls()),
                    static_cast<unsigned long long>(
                        runtime->nativeFillRectFallbacks()));
            }
            if (nativeInflateEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_INFLATE calls=%llu fallbacks=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeInflateCalls()),
                    static_cast<unsigned long long>(
                        runtime->nativeInflateFallbacks()));
            }
            if (nativeCloseupEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_CLOSEUP calls=%llu fallbacks=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeCloseupCalls()),
                    static_cast<unsigned long long>(
                        runtime->nativeCloseupFallbacks()));
            }
            if (nativeDrawClipEnabled) {
                std::fprintf(stderr,
                    "ARM32_NATIVE_DRAWCLIP calls=%llu fallbacks=%llu\n",
                    static_cast<unsigned long long>(
                        runtime->nativeDrawClipCalls()),
                    static_cast<unsigned long long>(
                        runtime->nativeDrawClipFallbacks()));
            }
            if (std::getenv("DESTINIA_DIRECT_HEAP")) {
                const auto counts=runtime->directAccessCounts();
                std::fprintf(stderr,
                    "ARM32_DIRECT_HEAP fill=%llu sprite=%llu\n",
                    static_cast<unsigned long long>(counts.first),
                    static_cast<unsigned long long>(counts.second));
                // Build 53: com o drawClip inteiro nativo, a coluna
                // de sprite antiga nao dispara mais p/ essas
                // chamadas; as chamadas do drawClip sao a prova de
                // aceleracao no heap direto.
                if (nativeSpriteEnabled && counts.second==0 &&
                    !(nativeDrawClipEnabled &&
                      runtime->nativeDrawClipCalls()>0))
                    throw std::runtime_error(
                        "Direct guest heap nao acelerou nenhum sprite");
            }
            std::set<uint16_t> colors;
            for (size_t at=0; at+1<lastPixels.size(); at+=2) {
                const uint16_t color=uint16_t(lastPixels[at]) |
                    (uint16_t(lastPixels[at+1]) << 8);
                if (color) ++nonzeroPixels;
                colors.insert(color);
            }
            uniqueColors=colors.size();
            if (frameOut)
                std::memcpy(frameOut,lastPixels.data(),kFrameBytes);
        }

        if (retainGame) {
            auto game=std::make_unique<ActiveGame>();
            game->uc=uc;
            game->runtime=std::move(runtime);
            game->nativeCombat=std::move(nativeCombat);
            game->nativeCombatU3=std::move(nativeCombatU3);
#if defined(DESTINIA_BUILD45_LEAF)
            game->nativeMonsters=std::move(nativeMonsters);
#endif
            game->frameAddress=frameAddress;
            game->touchAddress=touchAddress;
            game->screenWidth=game->runtime->screenWidth();
            game->nextFrame=framesRendered;
            for (size_t i=0;i<image.symbols.size();++i) {
                if (image.symbols[i].shndx!=0 &&
                    !image.names[i].empty()) {
                    game->exports.emplace_back(
                        static_cast<uint32_t>(base)+
                            (image.symbols[i].value&~1u),
                        image.names[i]);
                }
            }
            std::sort(game->exports.begin(),game->exports.end(),
                      [](const auto &x,const auto &y) {
                          return x.first<y.first;
                      });
#if defined(DESTINIA_STALL_DIAGNOSTICS)
            // Limited entry-only hooks; never touch Unicorn from the UI/watchdog.
            const std::set<std::string> watched={
                "Grp_drawClipWImageP","Grp_drawSimpleClipWImageP",
                "Grp_drawWPNImage2","_drawMiniMap","Grp_fillRect",
                "_Grp_drawScreen16","_Grp_drawAlpScreen16",
                "GameCanvas_mPaint","addEffData","addEffNum",
                "Map_loadData","Map_loadTile","Map_setMapView",
                "Java_game_destiniaeng_GameThread_jniRun"
            };
            std::vector<uint32_t> entryAddresses;
            for (const auto &symbol:game->exports)
                if (watched.count(symbol.second))
                    entryAddresses.push_back(symbol.first);
            std::string stallHookError;
            if (!game->runtime->enableStallFunctionCheckpoints(
                    entryAddresses,stallHookError))
                throw std::runtime_error("Stall checkpoints: "+stallHookError);
#endif
            // Build 50: medicao por regiao do jogo (so entrada, sem
            // mudar gameplay). Simbolos conferidos no ELF original:
            // Monster_procNewAction 0x3f5d9, Monster_procSkill 0x3f105,
            // moveMonster 0x14a91, procMonster 0x18581,
            // GameCanvas_mapCheck 0x15009, GameCanvas_mPaint 0x1959d,
            // Map_drawBuff 0x19309 (enderecos resolvidos pelo nome).
            {
                const std::map<std::string,std::size_t> regions={
                    {"Monster_procNewAction",destinia_region_perf::kProcNewAction},
                    {"Monster_procSkill",destinia_region_perf::kProcSkill},
                    {"moveMonster",destinia_region_perf::kMoveMonster},
                    {"procMonster",destinia_region_perf::kProcMonster},
                    {"GameCanvas_mapCheck",destinia_region_perf::kMapCheck},
                    {"GameCanvas_mPaint",destinia_region_perf::kMPaint},
                    {"Map_drawBuff",destinia_region_perf::kDrawBuff},
                };
                std::vector<std::pair<uint32_t,std::size_t>> regionEntries;
                for (const auto &symbol:game->exports) {
                    const auto it=regions.find(symbol.second);
                    if (it!=regions.end())
                        regionEntries.emplace_back(symbol.first,it->second);
                }
                std::string regionHookError;
                if (regionEntries.size()!=regions.size() ||
                    !game->runtime->enableRegionPerf(regionEntries,regionHookError))
                    throw std::runtime_error(
                        "Region perf: "+regionHookError+" ("+
                        std::to_string(regionEntries.size())+"/"+
                        std::to_string(regions.size())+" simbolos)");
            }
            // Build 59: hooks do SLOW_PROFILE da 58 removidos (o
            // diagnostico cumpriu o papel e custava FPS geral:
            // 12,16 FPS na 58 contra 15,8 na 57).
            // Build 63: SLOW_LOAD leve (so carga/save, ver lista no
            // topo). Simbolo ausente so sai da lista, sem derrubar.
            {
                std::vector<std::pair<uint32_t,std::size_t>> loadEntries;
                for (std::size_t i=0;i<kSlowLoadCount;++i)
                    for (const auto &symbol:game->exports)
                        if (symbol.second==kSlowLoadFunctions[i].first)
                            loadEntries.emplace_back(symbol.first,i);
                std::string loadHookError;
                if (!loadEntries.empty() &&
                    !game->runtime->enableSlowProfile(
                        loadEntries,loadHookError))
                    throw std::runtime_error(
                        "Slow load hooks: "+loadHookError);
            }
            activeGame=std::move(game);
        } else {
            runtime.reset();
            uc_close(uc);
        }

        std::snprintf(
            out, capacity,
            "ELF CARREGADO\n"
            "Destinia ARM32\n"
            "Imagem: %zu KB\n"
            "Simbolos: %zu\n"
            "Relocacoes: %zu\n"
            "Relocacoes aplicadas: %zu\n"
            "Imports externos vinculados: %zu\n"
            "Tipos nao suportados: %zu\n"
            "Imports distintos: %zu\n"
            "Memoria Unicorn: OK\n"
            "Testes ARM32: OK\n"
            "Codigo original: OK\n"
            "InitGame: OK\n"
            "JniRun: OK\n"
            "Quadros: %u\n"
            "Pixels nao zero: %zu\n"
            "Cores distintas: %zu\n"
            "Proximo quadro: %u ms",
            image.bytes.size() / 1024,
            image.symbols.size(),
            image.relocations.size(),
            applied,
            pending,
            unsupported,
            imports.size(),
            framesRendered,
            nonzeroPixels,
            uniqueColors,
            nextFrameMs
        );

        return 1;

    } catch (const std::exception &e) {
        std::snprintf(out, capacity, "ELF FALHOU\n%s", e.what());
        return 0;
    }
}
extern "C" int destinia_probe_elf_frame(
    const char *path, char *out, size_t capacity,
    uint8_t *frameOut, size_t frameCapacity) {
    return destinia_probe_impl(
        path,out,capacity,frameOut,frameCapacity,false);
}

extern "C" int destinia_probe_elf(
    const char *path, char *out, size_t capacity) {
    return destinia_probe_elf_frame(
        path,out,capacity,nullptr,0);
}

extern "C" int destinia_game_open(
    const char *path, char *out, size_t capacity,
    uint8_t *frameOut, size_t frameCapacity) {
    return destinia_probe_impl(
        path,out,capacity,frameOut,frameCapacity,true);
}

// Build 60: abertura com largura de viewport explicita (a tela real
// do iPhone decide no main.mm; 400 = enquadramento original).
extern "C" int destinia_game_open_w(
    const char *path, char *out, size_t capacity,
    uint8_t *frameOut, size_t frameCapacity, uint32_t screenWidth) {
    return destinia_probe_impl(
        path,out,capacity,frameOut,frameCapacity,true,screenWidth);
}

extern "C" uint32_t destinia_game_screen_width(void) {
    return activeGame ? activeGame->screenWidth : 400;
}

// Snapshot the symbol-to-address map from the already loaded ELF. This does not
// touch Unicorn and is called on the game queue once after initialization.
extern "C" int destinia_game_stall_symbol_map(char *out,size_t capacity) {    if (!out || !capacity || !activeGame) return 0;
    const std::set<std::string> watched={
        "Grp_drawClipWImageP","Grp_drawSimpleClipWImageP",
        "Grp_drawWPNImage2","_drawMiniMap","Grp_fillRect",
        "_Grp_drawScreen16","_Grp_drawAlpScreen16",
        "Java_game_destiniaeng_GameThread_jniRun"
    };
    std::string map;
    for (const auto &entry:activeGame->exports) {
        if (!watched.count(entry.second)) continue;
        char line[192];
        std::snprintf(line,sizeof(line),
                      "CHECKPOINT_SYMBOL pc=0x%08x name=%s\n",
                      entry.first,entry.second.c_str());
        map += line;
    }
    if (map.empty() || map.size()>=capacity) return 0;
    std::memcpy(out,map.c_str(),map.size()+1);
    return 1;
}

// Save seguro (Fase 3): resumo de uma linha para o relatorio de
// diagnostico. Nao toca no Unicorn.
extern "C" int destinia_game_safe_save_status(char *out,size_t capacity) {
    if (!out || !capacity || !activeGame) return 0;
    const std::string status=activeGame->runtime->safeSaveStatus();
    if (status.empty() || status.size()>=capacity) return 0;
    std::memcpy(out,status.c_str(),status.size()+1);
    return 1;
}

// Proximo evento pendente do save seguro (restauracao/aviso). Devolve
// 1 e o texto quando ha evento; 0 quando nao ha.
extern "C" int destinia_game_safe_save_event(char *out,size_t capacity) {
    if (!out || !capacity || !activeGame) return 0;
    std::string event;
    if (!activeGame->runtime->safeSaveTakePendingEvent(event)) return 0;
    if (event.empty() || event.size()>=capacity) return 0;
    std::memcpy(out,event.c_str(),event.size()+1);
    return 1;
}

extern "C" int destinia_game_step(
    uint8_t *frameOut, size_t frameCapacity, uint32_t *nextMs,
    char *message, size_t capacity) {
    if (!activeGame || !frameOut || !nextMs ||
        !message || !capacity ||
        frameCapacity<static_cast<size_t>(activeGame->screenWidth)*
                          240u*2u)
        return 0;

    std::vector<uint8_t> pixels;
    std::string error;
    uint32_t delay=0;
    const bool profiling=activeGame->profilePending;
    activeGame->profilePending=false;
    if (profiling) activeGame->runtime->requestGameplayProfile();
    const auto stepStart=std::chrono::steady_clock::now();
    if (!activeGame->runtime->runGameFrame(
            activeGame->frameAddress, activeGame->nextFrame,
            pixels, delay, error)) {
        std::snprintf(message,capacity,"Quadro %u: %s",
                      activeGame->nextFrame,error.c_str());
        return 0;
    }
    const double stepMs=std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now()-stepStart).count();
    ++activeGame->nextFrame;
    *nextMs=delay;
    std::memcpy(frameOut,pixels.data(),
        static_cast<size_t>(activeGame->screenWidth)*240u*2u);
    message[0]=0;
    // Build 63 (SLOW_LOAD): quadro lento ganha a linha de carga p/
    // a ponte (main.mm ja encaminha o prefixo SLOW_PROFILE).
    if (!profiling &&
        stepMs>destinia_slow_profile::kReportThresholdMs) {
        const auto &slow=activeGame->runtime->slowProfile();
        std::string report="SLOW_PROFILE frame="+
            std::to_string(activeGame->nextFrame-1)+
            " step_ms="+std::to_string(static_cast<int>(stepMs))+
            " next_ms="+std::to_string(delay)+" load:";
        bool any=false;
        for (std::size_t idx:slow.top(6)) {
            if (idx>=kSlowLoadCount) continue;
            any=true;
            report+=" "+std::string(kSlowLoadFunctions[idx].second)+
                ":"+std::to_string(static_cast<int>(slow.ms(idx)))+
                "ms/"+std::to_string(slow.calls[idx]);
        }
        if (!any) report+=" nenhum";
        report+=" assets="+
            std::to_string(activeGame->runtime->slowLoadAssetOpens())+
            " last_asset="+
            (activeGame->runtime->slowLoadLastAsset().empty()
                 ? std::string("-")
                 : activeGame->runtime->slowLoadLastAsset())+
            " inflate_native="+
            std::to_string(activeGame->runtime->slowLoadInflateNative())+
            " inflate_fallback="+
            std::to_string(
                activeGame->runtime->slowLoadInflateFallback());
        std::snprintf(message,capacity,"%s",report.c_str());
    }
    if (profiling) {
        std::map<std::string,uint64_t> totals;
        for (const auto &block:activeGame->runtime->profiledBlocks()) {
            const auto it=std::upper_bound(
                activeGame->exports.begin(),activeGame->exports.end(),
                block.first,[](uint32_t address,const auto &item) {
                    return address<item.first;
                });
            if (it==activeGame->exports.begin()) {
                totals["[unknown]"]+=block.second;
            } else {
                totals[std::prev(it)->second]+=block.second;
            }
        }
        std::vector<std::pair<std::string,uint64_t>> hot(
            totals.begin(),totals.end());
        std::sort(hot.begin(),hot.end(),
                  [](const auto &x,const auto &y) {
                      return x.second>y.second;
                  });
        std::string report="TOP ARM32:";
        for(size_t i=0;i<std::min<size_t>(5,hot.size());++i) {
            report+="\n"+std::to_string(i+1)+". "+
                hot[i].first+" ("+std::to_string(hot[i].second)+")";
            std::fprintf(stderr,"IPHONE_ARM32_HOT rank=%zu count=%llu name=%s\n",
                i+1,static_cast<unsigned long long>(hot[i].second),
                hot[i].first.c_str());
        }
        std::snprintf(message,capacity,"%s",report.c_str());
    }
    return 1;
}

extern "C" void destinia_game_profile_next(void) {
    if (activeGame) activeGame->profilePending=true;
}

// Fase 7, opcao (a): quantos logins do Multi foram bloqueados desde a
// ultima leitura (zera ao ler; o main.mm consulta a cada quadro).
extern "C" uint32_t destinia_game_single_mode_blocked(void) {
    if (!activeGame || !activeGame->runtime) return 0;
    return activeGame->runtime->takeSingleModeBlockedCount();
}

// Build 50: janela de medicao por regiao desde a ultima leitura (zera).
// msOut/callsOut na ordem de destinia_region_perf::Region. Chamado na
// fila do jogo, junto da amostra de telemetria (~2 s).
// Build 51 (ponte): interruptor da medicao por regiao em runtime.
extern "C" int destinia_game_set_region_perf(int enabled) {
    if (!activeGame || !activeGame->runtime) return 0;
    activeGame->runtime->setRegionPerfEnabled(enabled!=0);
    return 1;
}
extern "C" int destinia_game_region_perf_enabled(void) {
    if (!activeGame || !activeGame->runtime) return 0;
    return activeGame->runtime->regionPerfEnabled() ? 1 : 0;
}
extern "C" int destinia_game_region_perf_snapshot(
    double *msOut, uint64_t *callsOut, int capacity) {
    if (!activeGame || !activeGame->runtime || !msOut || !callsOut ||
        capacity < static_cast<int>(destinia_region_perf::kRegionCount))
        return 0;
    std::array<uint64_t,destinia_region_perf::kRegionCount> calls{};
    std::array<double,destinia_region_perf::kRegionCount> ms{};
    activeGame->runtime->takeRegionPerfSnapshot(calls,ms);
    for (std::size_t i=0;i<destinia_region_perf::kRegionCount;++i) {
        msOut[i]=ms[i];
        callsOut[i]=calls[i];
    }
    return static_cast<int>(destinia_region_perf::kRegionCount);
}
extern "C" int destinia_game_touch(
    uint32_t x, uint32_t y, uint32_t type,
    char *message, size_t capacity) {
    if (!activeGame || !message || !capacity) return 0;
    std::string error;
    if (!activeGame->runtime->runGameTouch(
            activeGame->touchAddress,x,y,type,error)) {
        std::snprintf(message,capacity,"Toque: %s",error.c_str());
        return 0;
    }
    message[0]=0;
    return 1;
}

// Build 65: config da auto-pocao (tela AUTO-POCAO/NSUserDefaults).
// Chamado na fila do jogo, na abertura e ao fechar a tela.
extern "C" int destinia_game_set_autopotion(
    int enabled, int hpThreshold, int mpThreshold) {
    if (!activeGame || !activeGame->runtime) return 0;
    activeGame->runtime->setAutoPotionConfig(
        enabled != 0, hpThreshold, mpThreshold);
    return 1;
}

// Build 66: liga/desliga do rastreador (tela MISSAO/NSUserDefaults).
// Chamado na fila do jogo, na abertura e ao fechar a tela.
extern "C" int destinia_game_set_questtracker(int enabled) {
    if (!activeGame || !activeGame->runtime) return 0;
    activeGame->runtime->setQuestTrackerEnabled(enabled != 0);
    return 1;
}

// Build 67: estado p/ a tela TELEPORTE (area/mapa atuais e ouro).
// Chamado na fila do jogo antes de apresentar a tela. Devolve 1 se
// o teleporte esta disponivel (simbolos presentes), 0 se nao.
extern "C" int destinia_game_teleport_state(
    int *area, int *map, int *gold) {
    if (!activeGame || !activeGame->runtime || !area || !map ||
        !gold)
        return 0;
    activeGame->runtime->teleportState(*area, *map, *gold);
    return activeGame->runtime->teleportAvailable() ? 1 : 0;
}

// Build 67: pede o teleporte p/ o destino (indice da tabela em
// destinia_teleport.h). Executa entre quadros, com as travas
// conferidas de novo na hora; o aviso no HUD mostra o resultado.
extern "C" int destinia_game_teleport_request(int index) {
    if (!activeGame || !activeGame->runtime) return 0;
    activeGame->runtime->requestTeleport(index);
    return 1;
}

// Build 69: estado do bau p/ a tela BAU (destinia_stash::State via
// void*, lido na fila do jogo entre quadros). Devolve 1 se leu.
extern "C" int destinia_game_stash_state(void *outState) {
    if (!activeGame || !activeGame->runtime || !outState) return 0;
    *static_cast<destinia_stash::State *>(outState) =
        activeGame->runtime->stashState();
    return 1;
}

// Build 69: transfere item (deposit=1: indice na mochila; 0: indice
// no bau) na fila do jogo, com backup antes, sidecar atomico e
// SaveGame original. Mensagem de resultado/erro em message.
extern "C" int destinia_game_stash_transfer(
    int deposit, int index, char *message, size_t capacity) {
    if (!activeGame || !activeGame->runtime || !message || !capacity)
        return 0;
    std::string result;
    const bool ok = activeGame->runtime->stashTransfer(
        deposit != 0, index, result);
    std::snprintf(message, capacity, "%s", result.c_str());
    return ok ? 1 : 0;
}

// Build 70: estado do reset p/ a tela SANTUARIO DO PODER
// (destinia_reset::State via void*, lido na fila do jogo).
extern "C" int destinia_game_reset_state(void *outState) {
    if (!activeGame || !activeGame->runtime || !outState) return 0;
    *static_cast<destinia_reset::State *>(outState) =
        activeGame->runtime->resetState();
    return 1;
}

// Build 70: aplica o reset (kind 0 atributos, 1 habilidades) na
// fila do jogo, com snapshot antes, cobranca conferida e rollback.
extern "C" int destinia_game_reset_apply(
    int kind, char *message, size_t capacity) {
    if (!activeGame || !activeGame->runtime || !message || !capacity)
        return 0;
    std::string result;
    const bool ok = activeGame->runtime->resetApply(kind, result);
    std::snprintf(message, capacity, "%s", result.c_str());
    return ok ? 1 : 0;
}

// Build 71: estado das bounties p/ a tela MURAL DE CONTRATOS
// (destinia_bounty::State via void*, lido na fila do jogo).
extern "C" int destinia_game_bounty_state(void *outState) {
    if (!activeGame || !activeGame->runtime || !outState) return 0;
    *static_cast<destinia_bounty::State *>(outState) =
        activeGame->runtime->bountyState();
    return 1;
}

// Build 71: resgata o contrato (index 0-2) na fila do jogo, com
// snapshot antes, sidecar gravado antes do credito, ouro conferido
// e rollback em falha.
extern "C" int destinia_game_bounty_claim(
    int index, char *message, size_t capacity) {
    if (!activeGame || !activeGame->runtime || !message || !capacity)
        return 0;
    std::string result;
    const bool ok = activeGame->runtime->bountyClaim(index, result);
    std::snprintf(message, capacity, "%s", result.c_str());
    return ok ? 1 : 0;
}

// Build 72: estado do Mago p/ a tela MAGO (destinia_mage::State
// via void*, lido na fila do jogo).
extern "C" int destinia_game_mage_state(void *outState) {
    if (!activeGame || !activeGame->runtime || !outState) return 0;
    *static_cast<destinia_mage::State *>(outState) =
        activeGame->runtime->mageState();
    return 1;
}

// Build 72: consagra (kind 0) ou desfaz (kind 1) o Mago na fila
// do jogo, com snapshot antes, sidecar atomico, escrita original
// e rollback em falha.
extern "C" int destinia_game_mage_apply(
    int kind, char *message, size_t capacity) {
    if (!activeGame || !activeGame->runtime || !message || !capacity)
        return 0;
    std::string result;
    const bool ok = activeGame->runtime->mageApply(kind, result);
    std::snprintf(message, capacity, "%s", result.c_str());
    return ok ? 1 : 0;
}

extern "C" void destinia_game_close(void) {
    activeGame.reset();
}

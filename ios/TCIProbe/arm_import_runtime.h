#pragma once
#include <unicorn/unicorn.h>
#include "destinia_region_perf.h"
#include "destinia_slow_profile.h"
#include "destinia_autogold.h"
#include "destinia_autopotion.h"
#include "destinia_quest_tracker.h"
#include "destinia_teleport.h"
#include "destinia_stash.h"
#include "destinia_reset.h"
#include "destinia_bounty.h"
#include "destinia_mage.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <array>
#include <utility>
#include <vector>
#include <vector>
#include <string>

// Save seguro nativo (Fase 3): sem ele, fopen/fwrite vao direto para
// o arquivo vivo. Com ele (padrao), o runtime desvia escritas de
// msave.dat / saveN.dat para o gerenciador. Compilar com
// DESTINIA_NATIVE_SAFE_SAVE=0 volta ao comportamento antigo.
#ifndef DESTINIA_NATIVE_SAFE_SAVE
#define DESTINIA_NATIVE_SAFE_SAVE 1
#endif
#if DESTINIA_NATIVE_SAFE_SAVE
#include "DestiniaSafeSave.h"
#endif

// Ponte minima entre a ABI ARM32 Android e a memoria isolada do Unicorn.
// Nenhum ponteiro ARM32 e convertido diretamente para ponteiro nativo.
namespace destinia {
class ArmImportRuntime {
public:
    explicit ArmImportRuntime(uc_engine *engine,
                             const std::map<std::string, uint32_t> &addresses);
    ~ArmImportRuntime();
    bool install(std::string &error);
    bool enableNativeFillRect(uint32_t imageBase, std::string &error);
    // Build 53: Grp_drawClipWImageP inteiro (todos os drawOp) + aura.
    bool enableNativeDrawClip(uint32_t imageBase, std::string &error);
    // Build 54: Zlib_inflate inteiro em nativo (recursos ZCP).
    bool enableNativeInflate(uint32_t imageBase, std::string &error);
    // Build 55: Grp_closeupScreen2 inteiro (zoom do golpe critico).
    bool enableNativeCloseup(uint32_t imageBase, std::string &error);
    // Build 60: viewport larga sem barras pretas (zoom out igual ao
    // host_zoom do PC). setScreenWidth antes do initGame: o jogo
    // recebe W x 240 e renderiza mais mundo nas laterais.
    // enableWideViewport instala centralizacao de mapa pequeno,
    // margens cinza e rejeicao de tile fora do mapa (so com W>400).
    void setScreenWidth(uint32_t width);
    uint32_t screenWidth() const { return screenWidth_; }
    bool enableWideViewport(uint32_t imageBase, std::string &error);
    // Build 62: coleta automatica de ouro do chao (autoloot do PC,
    // common/loot_qol_runtime.h) com raio maximo: qualquer ouro
    // carregado no mapa, um alvo a cada 4 quadros pelo caminho
    // original GameCanvas_mKeyPressed(6) com guardas. Enderecos
    // resolvidos pelos simbolos Game/GameCanvas/mKeyPressed.
    bool enableAutoGold(uint32_t imageBase, uint32_t gameAddress,
                        uint32_t canvasAddress, uint32_t pressAddress,
                        std::string &error);
    uint64_t autoGoldCollections() const { return autoGoldCollections_; }
    // Build 65: auto-pocao inteligente opcional, igual ao PC
    // (common/auto_potion*.h): PV abaixo do limiar (35% padrao) usa
    // pocao vermelha, PM abaixo (25%) usa a azul, pelo caminho
    // original _pressedQuickSlot com o atalho temporariamente
    // apontado p/ a pocao e restaurado/conferido depois. Fora de
    // gameplay (pausa/menu/cena) nao gasta; indicador/aviso pixel
    // no framebuffer, sem UI moderna. Config vem da tela AUTO-POCAO
    // (NSUserDefaults) via destinia_game_set_autopotion.
    bool enableAutoPotion(uint32_t imageBase, uint32_t gameAddress,
                          uint32_t canvasAddress,
                          uint32_t quickSlotAddress, std::string &error);
    void setAutoPotionConfig(bool enabled, int hpThreshold,
                             int mpThreshold);
    uint64_t autoPotionUsed(int type) const {
        return autoPotion_.used[type == 1 ? 1 : 0];
    }
    // Build 66: rastreador de missao no HUD (visual Gamevil, igual
    // ao espirito do PC): caixa escura com moldura dourada e
    // pergaminho abaixo das barras PV/PM, titulo laranja da missao
    // original ativa + objetivo/progresso em branco. So leitura da
    // memoria (Game+0x7494 contagem, registros em Game+0x4b54),
    // rele a cada 16 quadros e pinta o texto em cache — o quadro
    // nao paga leitura nem formatacao. Config vem da tela MISSAO
    // (NSUserDefaults) via destinia_game_set_questtracker.
    bool enableQuestTracker(uint32_t imageBase, uint32_t gameAddress,
                            uint32_t canvasAddress, std::string &error);
    void setQuestTrackerEnabled(bool enabled) {
        questTrackerEnabled_ = enabled;
    }
    // Build 67: teleporte no espirito do PC (Mago dos Bosses nas 5
    // cidades seguras, common/boss_rush_ui.h): destinos = 5 cidades
    // gratis + 10 chefes com o custo do PC, pelo caminho original
    // Map_loadData(area, mapa, 1) e ouro via getMyGold/setMyGold.
    // So executa estando numa cidade segura e em gameplay (gate
    // igual autoloot/auto-pocao: canvas, Game+0x4854, Game+0x4866),
    // entre quadros, na fila do jogo; ouro so e cobrado depois do
    // Map_loadData dar certo e conferido. Simbolo ausente desliga
    // so o teleporte (tela avisa), nunca o jogo. A tela TELEPORTE
    // (fileira existente) le o estado e pede o indice; o aviso
    // pixelado no HUD confirma o resultado.
    bool enableTeleport(uint32_t imageBase, uint32_t gameAddress,
                        uint32_t canvasAddress,
                        uint32_t mapLoadDataAddress,
                        uint32_t getGoldAddress,
                        uint32_t setGoldAddress, std::string &error);
    bool teleportAvailable() const {
        return teleportLoad_ && teleportGetGold_ && teleportSetGold_;
    }
    // Estado p/ a tela (fila do jogo, entre quadros): area/mapa
    // atuais (Game+0x4870/0x4872, igual ao boss_mage_runtime do PC)
    // e ouro via getMyGold (-1 se nao deu p/ ler).
    void teleportState(int &area, int &map, int &gold);
    void requestTeleport(int index) { teleportPending_ = index; }
    uint64_t teleportCount() const { return teleportCount_; }
    // Build 69: bau compartilhado entre personagens (48 slots, regra
    // do PC: common/shared_stash*.h), visual Gamevil na tela BAU.
    // Sidecar shared-stash-v1.txt na pasta do save, escrita atomica
    // com checksum + .bak, snapshot da build 64 antes da 1a
    // transferencia da sessao e GameCanvas_SaveGame original depois
    // de cada transferencia: deposito grava o bau antes de tirar da
    // bolsa, retirada grava o save antes de tirar do bau — no pior
    // caso (app morre no meio) duplica, nunca perde item. Simbolo
    // SaveGame ausente desliga so o bau (tela avisa), nunca o jogo.
    // Estado/transferencia rodam na fila do jogo, entre quadros,
    // com a tela aberta e o jogo pausado; nada novo no quadro.
    bool enableStash(uint32_t imageBase, uint32_t gameAddress,
                     uint32_t canvasAddress,
                     uint32_t saveGameAddress, std::string &error);
    bool stashAvailable() const { return stashSaveGame_ != 0; }
    destinia_stash::State stashState();
    // deposit=true: indice na mochila; false: indice no bau.
    // Devolve true e a mensagem de sucesso, ou false e o motivo
    // (nada muda quando devolve false: rollback completo).
    bool stashTransfer(bool deposit, int index, std::string &message);
    uint64_t stashTransfers() const { return stashTransfers_; }
    // Build 70: reset de atributos/habilidades (SANTUARIO DO
    // PODER, 5.000 G cada, regra do PC) com a escrita original do
    // jogo provada no binario: atributos = pergaminho original
    // (bonus zerado, FOR/DES/VIT/INT=nivel+10, 0x48c2=nivel-1,
    // calcHeroStat), habilidades = 28 bytes zerados com a soma
    // devolvida aos pontos livres (0x48ee), setSkillData +
    // calcHeroStat. Transacao na fila do jogo: snapshot da build
    // 64 antes do 1o reset da sessao, ouro cobrado so depois de
    // aplicar e conferir, SaveGame original com assinatura
    // conferida; falha = rollback de memoria e ouro. Simbolo
    // ausente desliga so o reset (a tela avisa), nunca o jogo.
    bool enableReset(uint32_t imageBase, uint32_t gameAddress,
                     uint32_t canvasAddress, uint32_t saveGameAddress,
                     uint32_t calcHeroStatAddress,
                     uint32_t setSkillDataAddress,
                     uint32_t getGoldAddress, uint32_t setGoldAddress,
                     std::string &error);
    bool resetAvailable() const {
        return resetSaveGame_ && resetCalc_ && resetSetSkill_ &&
               resetGetGold_ && resetSetGold_;
    }
    destinia_reset::State resetState();
    // kind 0 = atributos, 1 = habilidades.
    bool resetApply(int kind, std::string &message);
    uint64_t resetCount() const { return resetCount_; }
    // Build 71: bounties diarias (MURAL DE CONTRATOS, regra do PC
    // common/bounties*.h): 3 contratos por personagem girando pela
    // data local (caca comum 61-63, chefe do dia 100-109, caca
    // epica), recompensa em ouro proporcional ao nivel ancorada
    // nos valores do PC. Abates contados no hook de entrada do
    // checkQuestMonster original (R0=monstro, especie +8, HP
    // +0x20<=0, dedup de cadaver igual ao codex do PC; respawn e
    // troca de mapa limpam o dedup). Persistencia em sidecar
    // bounties-v1.txt atomico com checksum (igual ao bau da 69),
    // snapshot da build 64 antes do 1o resgate da sessao, estado
    // "resgatado" gravado ANTES de creditar o ouro (sem resgate
    // duplo), credito via setMyGold conferido e SaveGame original
    // com assinatura conferida; falha devolve o ouro e o contrato
    // volta a resgatavel. Simbolo ausente desliga so as bounties
    // (a tela avisa), nunca o jogo. O hook so mexe em memoria; a
    // gravacao do progresso sai entre quadros (1x/s se mudou).
    bool enableBounty(uint32_t imageBase, uint32_t gameAddress,
                      uint32_t canvasAddress,
                      uint32_t checkQuestMonsterAddress,
                      uint32_t initMonsterAddress,
                      uint32_t createMonsterAddress,
                      uint32_t saveGameAddress,
                      uint32_t getGoldAddress,
                      uint32_t setGoldAddress, std::string &error);
    bool bountyAvailable() const {
        return bountyCheckQuest_ && bountySaveGame_ &&
               bountyGetGold_ && bountySetGold_;
    }
    // Build 72: classe Mago (item 10 de 10). Arquetipo no host
    // sobre a classe-base original (tabelas ARM fixas p/ 3
    // classes; nunca gravar 4o indice em Game+0x4888, save
    // continua original): identidade no sidecar mage-v1.txt,
    // perfil de atributos FOR-4 DES+0 VIT-3 INT+7 sobre nivel+10
    // pela escrita original do pergaminho (build 70), pontos de
    // habilidade devolvidos na consagracao p/ build de magia,
    // cajados/robes no catalogo (aba MAGO). Snapshot da build 64
    // antes, sidecar atomico com checksum, SaveGame original com
    // assinatura conferida, rollback completo; desfazer restaura
    // o perfil base. Simbolo ausente desliga so o Mago.
    bool enableMage(uint32_t imageBase, uint32_t gameAddress,
                    uint32_t canvasAddress,
                    uint32_t saveGameAddress,
                    uint32_t calcHeroStatAddress,
                    uint32_t setSkillDataAddress, std::string &error);
    bool mageAvailable() const {
        return mageSaveGame_ && mageCalc_ && mageSetSkill_;
    }
    destinia_mage::State mageState();
    // kind 0 = consagrar, 1 = desfazer.
    bool mageApply(int kind, std::string &message);
    uint64_t mageCount() const { return mageCount_; }
    destinia_bounty::State bountyState();
    // index 0-2 = contrato do dia.
    bool bountyClaim(int index, std::string &message);
    uint64_t bountyClaims() const { return bountyClaims_; }
    uint64_t wideViewportRejects() const { return wideRejects_; }
    bool enableNativeSpriteColumn(uint32_t imageBase, std::string &error);
    bool enableNativeDodge16(uint32_t imageBase, std::string &error);
    bool enableNativeSimpleClipRow(uint32_t imageBase, std::string &error);
    // Build 59: Grp_drawSimpleClipWImageP inteiro (clip + modos
    // 6/7/10 + copia opaca); a linha antiga segue como fallback
    // interno quando o hook inteiro nao cobre a chamada.
    bool enableNativeSimpleClip(uint32_t imageBase, std::string &error);
    bool enableNativePxlMultiply(uint32_t imageBase, std::string &error);
    bool enableNativeAlpha16(uint32_t imageBase, std::string &error);
    bool enableNativeAlphaRow(uint32_t imageBase, std::string &error);
    bool enableNativeDrawScreen16(uint32_t imageBase, std::string &error);
    bool enableNativeDrawAlpScreen16(uint32_t imageBase, std::string &error);
    // Fase 4: efeitos de tela inteira (Grp_brightScreen, Grp_darkScreen,
    // Grp_grayScreen, Grp_blurScreen). Desligados por padrao; ligam com
    // DESTINIA_FAST_BRIGHT / _DARK / _GRAY / _BLUR no teste, ou com
    // -DDESTINIA_NATIVE_SCREENFX=1 (ainda nao definido no workflow do
    // iPhone — so depois do teste de hash de quadros no CI).
    bool enableNativeBrightScreen(uint32_t imageBase, std::string &error);
    bool enableNativeDarkScreen(uint32_t imageBase, std::string &error);
    bool enableNativeGrayScreen(uint32_t imageBase, std::string &error);
    bool enableNativeBlurScreen(uint32_t imageBase, std::string &error);
    // Fase 7, opcao (a): desliga o Multi Mode no menu. Instala um hook no
    // retorno do Comm_flush() do login do Multi que desfaz a espera de
    // rede e devolve o jogador ao menu principal. Nenhuma funcao Comm_* e
    // removida; sem a flag o jogo volta ao comportamento do build 35.
    bool enableSingleModeMenu(uint32_t imageBase, std::string &error);
    // Quantos logins do Multi foram bloqueados desde a ultima leitura
    // (zera o contador ao ler; chamado a cada quadro pelo main.mm).
    uint32_t takeSingleModeBlockedCount() {
        return singleModeBlockedCount_.exchange(0u, std::memory_order_relaxed);
    }
    bool enableStallFunctionCheckpoints(const std::vector<uint32_t> &entries,
                                        std::string &error);
    // Build 50: medicao por regiao do jogo. So hooks de ENTRADA nas
    // funcoes-regiao (mesmo mecanismo dos checkpoints); nao altera
    // gameplay, RNG nem ordem. entries = (endereco, indice da regiao).
    bool enableRegionPerf(
        const std::vector<std::pair<uint32_t, std::size_t>> &entries,
        std::string &error);
    void takeRegionPerfSnapshot(
        std::array<uint64_t, destinia_region_perf::kRegionCount> &calls,
        std::array<double, destinia_region_perf::kRegionCount> &ms) {
        regionPerf_.takeSnapshot(calls, ms);
    }
    // Build 51 (ponte): liga/desliga a atribuicao por regiao em runtime
    // p/ A/B do custo da propria medicao. Hook de entrada continua (so
    // o relogio/contador param); checkpoint de travamento nao muda.
    void setRegionPerfEnabled(bool enabled);
    // Build 58 (diagnostico): atribuicao por entrada das funcoes do
    // caminho do critico, zerada a cada quadro; o elf_probe le o topo
    // quando o quadro passa do limiar e manda SLOW_PROFILE p/ a ponte.
    // entries = (endereco, indice na lista do elf_probe).
    bool enableSlowProfile(
        const std::vector<std::pair<uint32_t, std::size_t>> &entries,
        std::string &error);
    void resetSlowProfileFrame();
    const destinia_slow_profile::SlowProfile &slowProfile() const {
        return slowProfile_;
    }
    // Build 63 (SLOW_LOAD): deltas do quadro p/ a linha do quadro
    // lento — assets abertos (nome do ultimo), inflate nativo x
    // fallback emulado. Contador so mexe em abertura de asset/hook
    // de carregamento: custo zero no quadro normal de gameplay.
    uint64_t slowLoadAssetOpens() const { return frameAssetOpens_; }
    const std::string &slowLoadLastAsset() const { return frameLastAsset_; }
    uint64_t slowLoadInflateNative() const {
        return nativeInflateCalls_ - frameInflateNative0_;
    }
    uint64_t slowLoadInflateFallback() const {
        return nativeInflateFallbacks_ - frameInflateFallback0_;
    }
    bool regionPerfEnabled() const {
        return regionPerfEnabled_.load(std::memory_order_relaxed);
    }
    bool selfTest(std::string &error);
    bool selfTestJniBufferReuse(std::string &error);
    bool runOriginalExport(uint32_t address, uint32_t &result,
                           std::string &error);
    void setPortugueseText(bool enabled) { portugueseTextEnabled_ = enabled; }
    bool runGameInit(uint32_t address, const std::string &assetsRoot,
                     std::string &error);
    bool runGameFrame(uint32_t address, uint32_t frameNumber,
                      std::vector<uint8_t> &frameBuffer, uint32_t &nextMs,
                      std::string &error);
    bool runGameTouch(uint32_t address, uint32_t x, uint32_t y,
                      uint32_t type, std::string &error);
    unsigned implementedCount() const;
    const std::map<uint32_t,uint64_t> &profiledBlocks() const;
    void requestGameplayProfile() { profileNextFrame_ = true; }
    // Save seguro (Fase 3): resumo de uma linha e proximo evento
    // pendente (restauracao/aviso). Sem o gerenciador, devolvem texto
    // de desligado / false.
    std::string safeSaveStatus() const;
    bool safeSaveTakePendingEvent(std::string &event);
    std::pair<uint64_t,uint64_t> directAccessCounts() const;
    uint64_t nativeFillRectCalls() const { return nativeFillRectCalls_; }
    uint64_t nativeFillRectFallbacks() const {
        return nativeFillRectFallbacks_;
    }
    uint64_t nativeDrawClipCalls() const { return nativeDrawClipCalls_; }
    uint64_t nativeDrawClipFallbacks() const {
        return nativeDrawClipFallbacks_;
    }
    uint64_t nativeInflateCalls() const { return nativeInflateCalls_; }
    uint64_t nativeInflateFallbacks() const {
        return nativeInflateFallbacks_;
    }
    uint64_t nativeCloseupCalls() const { return nativeCloseupCalls_; }
    uint64_t nativeCloseupFallbacks() const {
        return nativeCloseupFallbacks_;
    }
    uint64_t nativeDodgeRows() const { return nativeDodgeRows_; }
    uint64_t nativeSimpleClipRows() const { return nativeSimpleClipRows_; }
    uint64_t nativeSimpleClipCalls() const { return nativeSimpleClipCalls_; }
    uint64_t nativeSimpleClipFallbacks() const {
        return nativeSimpleClipFallbacks_;
    }
    uint64_t nativePxlMultiplyCalls() const { return nativePxlMultiplyCalls_; }
    uint64_t nativeBrightScreenCalls() const { return nativeBrightScreenCalls_; }
    uint64_t nativeDarkScreenCalls() const { return nativeDarkScreenCalls_; }
    uint64_t nativeGrayScreenCalls() const { return nativeGrayScreenCalls_; }
    uint64_t nativeBlurScreenCalls() const { return nativeBlurScreenCalls_; }
private:
    static void onCode(uc_engine *, uint64_t, uint32_t, void *);
    static void onProfileBlock(uc_engine *, uint64_t, uint32_t, void *);
    static void onStallFunctionEntry(uc_engine *, uint64_t, uint32_t, void *);
    static void onRegionEntry(uc_engine *, uint64_t, uint32_t, void *);
    static void onSlowProfileEntry(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastFillRow(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastFillRect(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastDrawClip(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastInflate(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastCloseup(uc_engine *, uint64_t, uint32_t, void *);
    static void onAutoGoldGuard(uc_engine *, uint64_t, uint32_t, void *);
    bool collectAutoGold(uint32_t frameNumber, std::string &error);
    bool updateAutoPotion(std::string &error);
    // 0 = usou, 1 = sem pocao/recusado, 2 = erro de acesso (desliga),
    // 3 = restauracao do atalho nao conferida (fatal, igual ao PC).
    int useNativePotion(int type);
    bool loadPotionTable();
    void paintAutoPotionHud(std::vector<uint8_t> &frameBuffer);
    void updateQuestTracker(uint32_t frameNumber);
    void paintQuestTrackerHud(std::vector<uint8_t> &frameBuffer);
    // Build 67: executa o teleporte pendente antes do quadro e
    // pinta o aviso sobre o quadro pronto (poucos pixels).
    void updateTeleport();
    void paintTeleportHud(std::vector<uint8_t> &frameBuffer);
    // Build 69: leitura/transacao do bau (fila do jogo).
    bool stashGate(std::string &reason, uint16_t &slot);
    bool stashReadBags(destinia_stash::State &state,
                       std::string &error);
    bool stashLoadFile(std::vector<destinia_stash::Item> &items,
                       std::string &error);
    bool stashWriteFile(const std::vector<destinia_stash::Item> &items,
                        std::string &error);
    bool stashSnapshotBefore(std::string &error);
    std::filesystem::path stashSaveDir() const;
    // Build 70: gate/estado/snapshot do reset (fila do jogo).
    bool resetGate(std::string &reason, uint16_t &slot);
    bool resetSnapshotBefore(std::string &error);
    // Build 71: gate/livro/snapshot/hook das bounties.
    bool bountyGate(std::string &reason, uint16_t &slot);
    // Build 72: gate/livro/snapshot do Mago.
    bool mageGate(std::string &reason, uint16_t &slot);
    bool mageLoadBook(std::string &error);
    bool mageWriteBook(std::string &error);
    bool mageSnapshotBefore(std::string &error);
    bool bountyLoadBook(std::string &error);
    bool bountyWriteBook(std::string &error);
    bool bountySnapshotBefore(std::string &error);
    // Garante os contratos de hoje do slot (gera e grava se o dia
    // virou ou o slot e novo). level fixa a recompensa do dia.
    bool bountyEnsureDay(uint16_t slot, int level, std::string &error);
    void bountyFlushDirty();
    static void onBountyHook(uc_engine *, uint64_t, uint32_t, void *);
    bool invokeArm(uint32_t address, uint32_t a0, uint32_t a1,
                   uint32_t a2, uint32_t &result);
    static void onWideCameraWrite(uc_engine *, uint64_t, uint32_t, void *);
    static void onWideMapEdge(uc_engine *, uint64_t, uint32_t, void *);
    static void onWideMapClear(uc_engine *, uint64_t, uint32_t, void *);
    void centerSmallMapCamera();
    bool readCameraMap(int32_t &camX, int32_t &camY, int32_t &mapTilesW,
                       int32_t &mapTilesH);
    static void onFastSpriteColumn(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastDodgeRow(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastSimpleClipRow(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastSimpleClip(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastPxlMultiply(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastAlpha16(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastAlphaRow(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastDrawScreen16(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastDrawAlpScreen16(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastBrightScreen(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastDarkScreen(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastGrayScreen(uc_engine *, uint64_t, uint32_t, void *);
    static void onFastBlurScreen(uc_engine *, uint64_t, uint32_t, void *);
    // Alvo de um efeito de tela: pixels em memoria do host (heap direto
    // do convidado ou copia de trabalho) e como devolve-los.
    struct ScreenFxTarget {
        uint16_t *pixels = nullptr;
        uint32_t address = 0;
        uint32_t width = 0;
        uint32_t height = 0;
        size_t count = 0;
        bool direct = false;
    };
    bool resolveScreenFxState(uint32_t imageBase, std::string &error);
    bool screenFxAcquire(uint32_t handle, bool allowScreen,
                         ScreenFxTarget &target);
    void screenFxFlush(const ScreenFxTarget &target);
    static void onSingleModeLoginReturn(uc_engine *, uint64_t, uint32_t, void *);
    static void onJniCode(uc_engine *, uint64_t, uint32_t, void *);
    void dispatchJni(uint32_t address);
    bool installJni(std::string &error);
    bool readAssetName(uint32_t handle, std::string &name);
    void dispatch(uint32_t address);
    bool readCString(uint32_t address, std::string &value);
    bool writeCString(uint32_t address, const std::string &value);
    bool resolvePath(const std::string &guest, std::string &path);
#if DESTINIA_NATIVE_SAFE_SAVE
    void ensureSafeSaveConfigured();
#endif
    bool readReg(int reg, uint32_t &value);
    bool writeReg(int reg, uint32_t value);
    bool readBytes(uint32_t address, void *data, size_t bytes);
    bool writeBytes(uint32_t address, const void *data, size_t bytes);
    void fail(const std::string &reason);
    bool invoke(const char *name, uint32_t a0, uint32_t a1,
                uint32_t a2, uint32_t a3, uint32_t &result,
                std::string &error);
    uc_engine *uc_;
    uc_hook hook_ = 0;
    uc_hook jniHook_ = 0;
    uc_hook profileHook_ = 0;
    std::vector<uc_hook> stallEntryHooks_;
    std::vector<uc_hook> regionEntryHooks_;
    std::map<uint32_t, std::size_t> regionByPc_;
    destinia_region_perf::RegionPerf regionPerf_;
    std::vector<uc_hook> slowProfileEntryHooks_;
    std::map<uint32_t, std::size_t> slowProfileByPc_;
    destinia_slow_profile::SlowProfile slowProfile_;
    uint64_t frameAssetOpens_ = 0;
    std::string frameLastAsset_;
    uint64_t frameInflateNative0_ = 0;
    uint64_t frameInflateFallback0_ = 0;
    std::atomic<bool> regionPerfEnabled_{true};
    uc_hook fastFillHook_ = 0;
    uc_hook fastFillRectHook_ = 0;
    // Build 52: Grp_fillRect inteiro. Ponteiros resolvidos da GOT
    // (+0x440c8): +0x164 struct Grp, +0x258 tabela de framebuffers,
    // +0x24c/+0x2e0 dimensoes especiais do handle 0 e os globais de
    // rascunho do ALPHA16 (+0x2bc/+0x20c/+0x264).
    uint32_t fillRectGrpCtxPtr_ = 0;
    uint32_t fillRectFbTablePtr_ = 0;
    uint32_t fillRectScreenWidthPtr_ = 0;
    uint32_t fillRectScreenHeightPtr_ = 0;
    std::array<uint32_t,3> fillRectAlphaWords_{};
    uint64_t nativeFillRectCalls_ = 0;
    uint64_t nativeFillRectFallbacks_ = 0;
    std::vector<uint16_t> fillRectScratch_;
    // Build 53: Grp_drawClipWImageP inteiro. Ponteiros da mesma GOT
    // (+0x440c8): +0x164 Grp, +0x258 tabela FB, +0x24c/+0x2e0
    // dimensoes do handle 0, +0xcc tabela DPTR, mascaras de canal
    // (+0x7c/+0x214/+0x2c8) e scratch ALPHA16 (+0x2bc/+0x20c/+0x264).
    uc_hook fastDrawClipHook_ = 0;
    uint32_t drawClipGrpCtxPtr_ = 0;
    uint32_t drawClipFbTablePtr_ = 0;
    uint32_t drawClipScreenWidthPtr_ = 0;
    uint32_t drawClipScreenHeightPtr_ = 0;
    uint32_t drawClipDptrTablePtr_ = 0;
    std::array<uint32_t,3> drawClipMaskPtrs_{};
    std::array<uint32_t,3> drawClipAlphaWords_{};
    uint64_t nativeDrawClipCalls_ = 0;
    uint64_t nativeDrawClipFallbacks_ = 0;
    std::vector<uint8_t> drawClipIndices_;
    std::vector<uint16_t> drawClipRegion_;
    // Build 54: Zlib_inflate (+0xd904). Struct Mem do convidado:
    // [0]=handle, [4]=tamanho, [8]=ponteiro de dados, [12]=cursor.
    uc_hook fastInflateHook_ = 0;
    uint64_t nativeInflateCalls_ = 0;
    uint64_t nativeInflateFallbacks_ = 0;
    std::vector<uint8_t> inflateSrc_;
    std::vector<uint8_t> inflateOut_;
    // Build 55: Grp_closeupScreen2 (+0xa788), zoom de tela cheia do
    // golpe critico. Ponteiros da mesma GOT (+0x440c8): +0x164 Grp,
    // +0x258 tabela FB, +0x24c/+0x2e0 dimensoes do handle 0.
    uc_hook fastCloseupHook_ = 0;
    uint32_t closeupGrpCtxPtr_ = 0;
    uint32_t closeupFbTablePtr_ = 0;
    uint32_t closeupScreenWidthPtr_ = 0;
    uint32_t closeupScreenHeightPtr_ = 0;
    uint64_t nativeCloseupCalls_ = 0;
    uint64_t nativeCloseupFallbacks_ = 0;
    std::vector<uint16_t> closeupScratch_;
    uc_hook fastSpriteHook_ = 0;
    uc_hook fastDodgeHook_ = 0;
    uc_hook fastSimpleClipHook_ = 0;
    uc_hook fastSimpleClipWholeHook_ = 0;
    uint64_t nativeSimpleClipCalls_ = 0;
    uint64_t nativeSimpleClipFallbacks_ = 0;
    std::vector<uint8_t> simpleClipIndices_;
    std::vector<uint16_t> simpleClipRegion_;
    uc_hook fastPxlMultiplyHook_ = 0;
    uc_hook fastAlphaHook_ = 0;
    uc_hook fastAlpha16Hook_ = 0;
    uc_hook fastDrawScreenHook_ = 0;
    uc_hook fastDrawAlpScreenHook_ = 0;
    uc_hook fastBrightScreenHook_ = 0;
    uc_hook fastDarkScreenHook_ = 0;
    uc_hook fastGrayScreenHook_ = 0;
    uc_hook fastBlurScreenHook_ = 0;
    // Fase 4: estado compartilhado dos efeitos de tela, resolvido uma
    // vez em resolveScreenFxState a partir da GOT (.got em +0x440c8):
    // +0x164 = endereco da struct Grp global, +0x258 = tabela de
    // framebuffers MC (5 handles), +0x20c/+0x264 = globais de rascunho
    // de pixel, +0x214/+0x2c8 = mascaras do cinza. Todos sao enderecos
    // ARM32 lidos do convidado, nunca ponteiros nativos.
    uint32_t screenFxGrpCtxPtr_ = 0;
    uint32_t screenFxFbTablePtr_ = 0;
    uint32_t screenFxBrightScratch1Ptr_ = 0;
    uint32_t screenFxScratchPtr_ = 0;
    uint32_t screenFxGrayMaskAPtr_ = 0;
    uint32_t screenFxGrayMaskBPtr_ = 0;
    bool screenFxResolved_ = false;
    // Copia de trabalho do framebuffer do efeito (quando nao esta no
    // heap direto); reutilizada entre chamadas, como drawScreenScratch_.
    std::vector<uint8_t> screenFxScratch_;
    uint64_t nativeBrightScreenCalls_ = 0;
    uint64_t nativeDarkScreenCalls_ = 0;
    uint64_t nativeGrayScreenCalls_ = 0;
    uint64_t nativeBlurScreenCalls_ = 0;
    // Fase 7, opcao (a): hook do retorno do login do Multi + enderecos
    // das structs do convidado (Menu, MMain, Comm) e contador de bloqueios.
    uc_hook singleModeHook_ = 0;
    uint32_t singleModeMenuAddress_ = 0;
    uint32_t singleModeMMainAddress_ = 0;
    uint32_t singleModeCommAddress_ = 0;
    std::atomic<uint32_t> singleModeBlockedCount_{0};
    uint32_t drawScreenGrpCtxPtr_ = 0;
    // Buffer reutilizavel do flash do golpe critico (build 35, Fase 0):
    // guarda os indices de origem lidos do convidado, sem alocar por chamada.
    std::vector<uint8_t> drawScreenScratch_;
    std::array<uint32_t,3> alphaWords_{};
    std::map<uint32_t,uint64_t> profileBlocks_;
    bool profileNextFrame_ = false;
    std::map<std::string, uint32_t> names_;
    std::map<uint32_t, std::string> reverse_;
    std::vector<uint8_t> directHeap_;
    bool hasDirectHeap_ = false;
    uint64_t directSpriteColumns_ = 0;
    uint32_t lastSpritePalettePtr_ = 0;
    std::array<uint16_t, 256> cachedSpriteColors_{};
    uint64_t nativeAlphaRows_ = 0;
    uint64_t nativeDodgeRows_ = 0;
    uint64_t nativeSimpleClipRows_ = 0;
    uint64_t nativePxlMultiplyCalls_ = 0;
    uint64_t nativeDrawScreen16Calls_ = 0;
    uint64_t nativeDrawAlpScreen16Calls_ = 0;
    uint32_t pxlMultiplyGotBase_ = 0;
    std::array<uint32_t,8> pxlMultiplyConfig_{};
    bool pxlMultiplyConfigReady_ = false;
    uint64_t directFillRows_ = 0;
    uint32_t heapNext_ = 0x30000000;
    uint32_t nextFile_ = 0x5000;
    uint32_t nextArray_ = 0x1000;
    uint32_t screenArray_ = 0;
    // Build 60: largura da viewport (400 = original). Enderecos do
    // convidado resolvidos em enableWideViewport a partir dos
    // simbolos conferidos no elf_probe (Game 0x77ee0, curMapData
    // 0x80b18, Map_drawBuff 0x19308, frameBuffer 0x4ef5c).
    uint32_t screenWidth_ = 400;
    // Build 62: autoloot de ouro. autoGoldTarget_ >= 0 so durante a
    // chamada sintetica de coleta; as guardas leem esse estado.
    uint32_t autoGoldBase_ = 0;
    uint32_t autoGoldGame_ = 0;
    uint32_t autoGoldCanvas_ = 0;
    uint32_t autoGoldPress_ = 0;
    int autoGoldTarget_ = -1;
    int autoGoldLastTarget_ = -1;
    std::array<uint64_t, 20> autoGoldRetryAfter_{};
    std::vector<uc_hook> autoGoldHooks_;
    uint64_t autoGoldCollections_ = 0;
    // Build 65: auto-pocao. autoPotionGameplay_ vale so p/ o quadro
    // em que a regra rodou (indicador nao aparece em menu/pausa).
    uint32_t autoPotionBase_ = 0;
    uint32_t autoPotionGame_ = 0;
    uint32_t autoPotionCanvas_ = 0;
    uint32_t autoPotionQuickSlot_ = 0;
    destinia_autopotion::Controller autoPotion_;
    bool autoPotionGameplay_ = false;
    // Build 66: rastreador de missao. questLines_ e o cache pintado
    // todo quadro; questGameplay_ vale so p/ o quadro atual.
    uint32_t questBase_ = 0;
    uint32_t questGame_ = 0;
    uint32_t questCanvas_ = 0;
    bool questTrackerEnabled_ = true;
    bool questGameplay_ = false;
    destinia_quest::Lines questLines_;
    uint32_t questLastRefresh_ = 0xffffffffu;
    // Build 67: teleporte. teleportPending_ >= 0 so entre o
    // CONFIRMAR da tela e o proximo quadro; o aviso fica 90 quadros.
    uint32_t teleportBase_ = 0;
    uint32_t teleportGame_ = 0;
    uint32_t teleportCanvas_ = 0;
    uint32_t teleportLoad_ = 0;
    uint32_t teleportGetGold_ = 0;
    uint32_t teleportSetGold_ = 0;
    int teleportPending_ = -1;
    bool teleportGameplay_ = false;
    destinia_teleport::Notice teleportNotice_;
    uint64_t teleportCount_ = 0;
    // Build 69: bau compartilhado. stashSnapshotDone_ = snapshot da
    // build 64 ja guardado nesta sessao (antes da 1a transferencia).
    uint32_t stashBase_ = 0;
    uint32_t stashGame_ = 0;
    uint32_t stashCanvas_ = 0;
    uint32_t stashSaveGame_ = 0;
    bool stashSnapshotDone_ = false;
    uint64_t stashTransfers_ = 0;
    // Build 70: reset atributos/habilidades.
    uint32_t resetBase_ = 0;
    uint32_t resetGame_ = 0;
    uint32_t resetCanvas_ = 0;
    uint32_t resetSaveGame_ = 0;
    uint32_t resetCalc_ = 0;
    uint32_t resetSetSkill_ = 0;
    uint32_t resetGetGold_ = 0;
    uint32_t resetSetGold_ = 0;
    bool resetSnapshotDone_ = false;
    uint64_t resetCount_ = 0;
    // Build 71: bounties diarias. bountyBook_ e o espelho em
    // memoria do sidecar; bountyDirty_ = progresso contado no hook
    // ainda nao gravado (sai entre quadros). bountyCounted_ e o
    // dedup de cadaver (ponteiro do monstro), limpo no respawn
    // (Mon_initMonster) e na troca de mapa (Mon_createMonster).
    uint32_t bountyBase_ = 0;
    uint32_t bountyGame_ = 0;
    uint32_t bountyCanvas_ = 0;
    uint32_t bountyCheckQuest_ = 0;
    uint32_t bountyInitMonster_ = 0;
    uint32_t bountyCreateMonster_ = 0;
    uint32_t bountySaveGame_ = 0;
    uint32_t bountyGetGold_ = 0;
    uint32_t bountySetGold_ = 0;
    std::vector<uc_hook> bountyHooks_;
    destinia_bounty::Book bountyBook_;
    bool bountyBookLoaded_ = false;
    bool bountyBookBroken_ = false;
    bool bountyDirty_ = false;
    bool bountySnapshotDone_ = false;
    uint64_t bountyClaims_ = 0;
    // Build 72: classe Mago. mageBook_ e o espelho em memoria do
    // sidecar mage-v1.txt (identidade por slot).
    uint32_t mageBase_ = 0;
    uint32_t mageGame_ = 0;
    uint32_t mageCanvas_ = 0;
    uint32_t mageSaveGame_ = 0;
    uint32_t mageCalc_ = 0;
    uint32_t mageSetSkill_ = 0;
    destinia_mage::Book mageBook_;
    bool mageBookLoaded_ = false;
    bool mageBookBroken_ = false;
    bool mageSnapshotDone_ = false;
    uint64_t mageCount_ = 0;
    std::set<uint32_t> bountyCounted_;
    std::vector<uint8_t> potionTable_;
    bool potionTableTried_ = false;
    uint32_t wideImageBase_ = 0;
    std::vector<uc_hook> wideHooks_;
    uint64_t wideRejects_ = 0;
    std::vector<uint16_t> wideMarginRow_;
    uint32_t nextClass_ = 0x100;
    std::map<uint32_t,std::vector<uint8_t>> arrays_;
    std::map<uint32_t,uint32_t> arrayPointers_;
    std::map<uint32_t,uint32_t> arrayBufferCapacities_;
    // Buffers JNI desalocados podem ser reutilizados por outras arrays.
    // A chave e a capacidade e o valor e o endereco ARM32.
    std::multimap<uint32_t,uint32_t> reusableJniBuffers_;
    std::string assetsRoot_;
    bool portugueseTextEnabled_ = true;
    std::map<std::string, std::vector<uint8_t>> translatedAssetCache_;
    std::map<uint32_t, FILE *> files_;
    // Save seguro (Fase 3): FILE* de escrita gerenciada -> caminho do
    // arquivo vivo correspondente. O FILE* aponta para o temporario;
    // o vivo so e tocado no fclose (publicacao atomica).
    std::map<FILE *, std::filesystem::path> safeSaveFiles_;
#if DESTINIA_NATIVE_SAFE_SAVE
    SafeSaveManager safeSave_;
#endif
    bool safeSaveConfigured_ = false;
    std::string lastError_;
    unsigned implemented_ = 0;
};
}

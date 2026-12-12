// Update 3 — hook das funcoes puras do resto do combate.
//
// DESLIGADO por padrao: so liga com -DDESTINIA_NATIVE_COMBAT_U3=1
// (chave PROPRIA do Update 3 — separada da Fase 6 de proposito: a
// Fase 6 usa DESTINIA_NATIVE_COMBAT e continua DESLIGADA, porque o
// hook dela crashou nos builds 40/41. Definir DESTINIA_NATIVE_COMBAT
// NAO liga este hook.) Quem decide se chama install() e o
// elf_probe.cpp — este arquivo nao liga nada sozinho. O caminho antigo
// fica intacto na .so: a entrada de cada funcao original e verificada
// por assinatura Thumb (4 halfwords + literal, quando a funcao tem um)
// antes de ser remendada com `bx lr`, e o hook devolve o controle ao
// chamador com o mesmo contrato de retorno do original.
//
// FOLHAS INSTALAVEIS (puras, sem chamar nada do Update 4 nem do
// convidado — por isso podem ser nativas ja):
//   GameUI_getLvUpExp    0x24428  (r0=nivel -> r0=XP p/ subir)
//   getHeroSkillNum      0x11b14  (r0=nivel -> r0=nº de skills)
//   GameUI_getEquipIdx   0x23c40  (r0..r3 -> r0=indice de equipamento)
//   isInterRect          0x11e40  (r0=&a, r1=&b -> r0=0/1)
//   Monster_isBeatable   0x3d868  (r0=mon -> r0=0/1)
//   setAttackRect        0x119dc  (r0=&out, r1=&in, r2=x, r3=y,
//                                  [sp]=flip, [sp+4]=widen -> void)
//   GameCanvas_getGainExp 0x123f0 (r0=mon -> r0=XP; le o nivel do heroi
//                                  em Game+0x48fa via GOT 0x44278)
//   GameUI_getNItemIdx   0x23ee8  (r0=a0, r1=a1 -> r0=indice; le a tabela
//                                  itemInfoData via GOT 0x44224 — 158
//                                  registros de 0xa6 bytes a partir de
//                                  itemInfoData+4; carregada uma vez e
//                                  guardada em cache)
//
// COMPOSTOS TRAVADOS (NAO instalados aqui): checkMonsterBeaten 0x17470,
// procMonster 0x18580, GameCanvas_dropItem 0x16b7c,
// GameCanvas_gainExpProc 0x17adc, checkQuestMonster 0x178a0,
// Mon_initMonster 0x1740c, addInfoMsg 0x17844 e addGetNickMsg 0x17a98.
// Eles chamam funcoes do Update 4 (Monster_setAction 0x3d78c,
// Monster_setTarget 0x3d8ec, Monster_procNewAction 0x3f5d8,
// Monster_procSkill 0x3f105) e/ou funcoes de string do convidado
// (getEquipName, formatEquipDropName, ...). Instalar um composto antes
// do Update 4 mudaria o jogo (o monstro nao agiria / o drop nao teria
// nome). Por isso o bloco deles esta dentro de
// #ifdef DESTINIA_U3_ALLOW_COMPOSITE — que NUNCA e definida aqui — e
// contem um #error explicito. Ver elf_probe-u3-NOTAS.md.
//
// mapCheck 0x15008 tambem e folha pura, mas NAO esta instalado nesta
// versao: ele le o mapa vivo via GOT 0x44344 e o layout do struct do
// mapa (largura em +0x60, altura e ponteiro dos tiles) ainda nao foi
// verificado contra o jogo rodando. O C++ (u3MapCheck) ja esta pronto
// e testado; falta so a ligacao do hook. Ver MAPA-U3.md §9.
//
// Ponteiros resolvidos em runtime via GOT (imageBase + offset):
//   Game      *(imageBase+0x44278)  (nivel do heroi em +0x48fa)
//   itemInfo  *(imageBase+0x44224)  (tabela de itens, +4 = 1º registro)
#pragma once

#include <cstdint>
#include <string>
#include <unicorn/unicorn.h>
#include <vector>

#include "destinia_combat_u3.h"

namespace destinia {

class NativeCombatU3 {
public:
    explicit NativeCombatU3(uc_engine *uc) : uc_(uc) {}

    // Instala as folhas. Devolve false (e nao remenda nada que nao
    // tenha passado na assinatura) se a .so nao for a esperada.
    // Os compostos NAO sao instalados aqui (ver o comentario no topo).
    bool install(uint32_t imageBase, std::string &error);

    uint64_t lvUpExpCalls() const { return lvUpExpCalls_; }
    uint64_t heroSkillNumCalls() const { return heroSkillNumCalls_; }
    uint64_t equipIdxCalls() const { return equipIdxCalls_; }
    uint64_t interRectCalls() const { return interRectCalls_; }
    uint64_t beatableCalls() const { return beatableCalls_; }
    uint64_t attackRectCalls() const { return attackRectCalls_; }
    uint64_t gainExpCalls() const { return gainExpCalls_; }
    uint64_t nItemIdxCalls() const { return nItemIdxCalls_; }

    // Falhas dos callbacks (padrao fail-safe do build 41): todo erro
    // de callback escreve R0=0 (ver failReturnZero) em vez de voltar
    // sem escrever — o chamador nunca le lixo como resultado. O
    // contador e a ultima mensagem permitem plugar no relatorio do app.
    uint64_t failCount() const { return failCount_; }
    const char *lastFailure() const { return lastFail_; }

private:
    static constexpr uint32_t kGotGame = 0x44278u;
    static constexpr uint32_t kGotItemInfo = 0x44224u;
    static constexpr uint32_t kItemInfoRecords = 158;
    static constexpr uint32_t kItemInfoRecordSize = 0xa6u;

    bool readBytes(uint32_t addr, void *data, size_t bytes);
    bool writeBytes(uint32_t addr, const void *data, size_t bytes);
    bool readReg(int reg, uint32_t &value);
    bool writeReg(int reg, uint32_t value);
    void fail(const char *what);
    // Registra a falha E escreve R0=0 (valor seguro: sem dano / sem
    // XP / indice 0) antes de voltar. Todo retorno de erro dos
    // callbacks que devolvem em R0 passa por aqui — nunca voltar sem
    // escrever R0 (defeito do build 40, corrigido no build 41).
    // setAttackRect e void e nao usa R0: la, so fail().
    void failReturnZero(const char *what);

    // Resolve Game e o ponteiro da tabela de itens na primeira chamada.
    bool resolvePointers();
    // Carrega a tabela itemInfoData uma vez (cache; dado estatico).
    bool loadItemInfo();

    static void onGetLvUpExp(uc_engine *uc, uint64_t address,
                             uint32_t size, void *opaque);
    static void onGetHeroSkillNum(uc_engine *uc, uint64_t address,
                                  uint32_t size, void *opaque);
    static void onGetEquipIdx(uc_engine *uc, uint64_t address,
                              uint32_t size, void *opaque);
    static void onIsInterRect(uc_engine *uc, uint64_t address,
                              uint32_t size, void *opaque);
    static void onMonsterIsBeatable(uc_engine *uc, uint64_t address,
                                    uint32_t size, void *opaque);
    static void onSetAttackRect(uc_engine *uc, uint64_t address,
                                uint32_t size, void *opaque);
    static void onGetGainExp(uc_engine *uc, uint64_t address,
                             uint32_t size, void *opaque);
    static void onGetNItemIdx(uc_engine *uc, uint64_t address,
                              uint32_t size, void *opaque);

    uc_engine *uc_ = nullptr;
    uint32_t imageBase_ = 0;
    uint32_t gamePtr_ = 0;
    uint32_t itemInfoPtr_ = 0;
    bool pointersResolved_ = false;
    bool itemInfoLoaded_ = false;
    std::vector<CombatItemInfo> itemInfo_;
    uc_hook lvUpExpHook_ = 0;
    uc_hook heroSkillNumHook_ = 0;
    uc_hook equipIdxHook_ = 0;
    uc_hook interRectHook_ = 0;
    uc_hook beatableHook_ = 0;
    uc_hook attackRectHook_ = 0;
    uc_hook gainExpHook_ = 0;
    uc_hook nItemIdxHook_ = 0;
    uint64_t lvUpExpCalls_ = 0;
    uint64_t heroSkillNumCalls_ = 0;
    uint64_t equipIdxCalls_ = 0;
    uint64_t interRectCalls_ = 0;
    uint64_t beatableCalls_ = 0;
    uint64_t attackRectCalls_ = 0;
    uint64_t gainExpCalls_ = 0;
    uint64_t nItemIdxCalls_ = 0;
    uint64_t failCount_ = 0;
    char lastFail_[128] = {};
};

}  // namespace destinia

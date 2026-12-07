// Update 5 — hook do mapa nativo (GameCanvas_mapCheck, Map_setMapView).
//
// DESLIGADO por padrao: so liga com DESTINIA_FAST_MAP no teste, ou com
// -DDESTINIA_NATIVE_MAP=1 (o workflow do iPhone ainda NAO define).
// O caminho antigo fica intacto na .so: a entrada de cada funcao original
// e verificada por assinatura Thumb antes de ser remendada com `bx lr`, e
// o hook devolve o controle ao chamador com o mesmo contrato de retorno
// (mapCheck: 1 andavel / 0 bloqueado; setMapView: void, escreve a camera
// em Game+0x4878/0x487a).
//
// SO ESTAS DUAS funcoes tem hook. As outras funcoes do update 5 NAO tem,
// e o motivo esta registrado em destinia_map.h:
//   - Map_loadData / Map_loadTile / Map_freeTile / Map_freeData /
//     Map_drawBuff: IO (IO_loadRes), graficos (Grp_*, WImg_*) e
//     alocacao (Mem_alloc/arena) vivem so no tradutor; o parse puro
//     existe no nucleo, mas nao ha ponto fino de ligacao no estilo
//     Fase 6 (o IO esta entrelacado com o parse; um hook no meio da
//     funcao exigiria desviar o PC, fora do padrao).
//   - loadQuestData / loadNPCData: dependem do IO_loadRes (e do
//     deslocamento do cabecalho ZCP, nao determinado).
//   - checkQuestComplete: o tipo 3 chama searchBag, do update 6
//     (inventario), que ainda nao existe nativo.
//   - checkQuestMonster / checkQuestItem / endupQuest: dependem de
//     GameUI_* (setQuestTaskStr, addInfoMsg, searchBag, addItemReal,
//     removeNQItem, gainExpProc, ouro, removeQuest) dos updates 6/7.
//   - createNPC / createOneNPC: dependem de loadNPCData (IO), de
//     loadAGD/WImg_* e do auxiliar 0x12010 (ramo por def+0x18, valor
//     nao definido neste escopo).
//
// Ponteiros resolvidos em runtime via GOT (imageBase + offset):
//   Game          *(imageBase+0x44278)  (0x77ee0)
//   Grp           *(imageBase+0x4422c)  (0x4f790; tela em +0x5c/+0x5e)
//   curMapData    *(imageBase+0x44344)  (0x80b18; lido a cada chamada)
//   WIPIMEM       *(imageBase+0x44194)  (tabela de handles Mem_alloc)
// A camada de colisao (slot Map+0x60) e resolvida como o original faz
// via MC_GETDPTR (0x7f0c): handle 1-based, indice handle-1, limite
// 4999; handle 0 ou fora da faixa devolve ponteiro nulo.
#pragma once

#include <cstdint>
#include <string>
#include <unicorn/unicorn.h>

#include "destinia_map.h"

namespace destinia {

class NativeMap {
public:
    explicit NativeMap(uc_engine *uc) : uc_(uc) {}

    // Instala os dois hooks. Devolve false (e nao remenda nada que nao
    // tenha passado na assinatura) se a .so nao for a esperada.
    bool install(uint32_t imageBase, std::string &error);

    uint64_t mapCheckCalls() const { return mapCheckCalls_; }
    uint64_t setMapViewCalls() const { return setMapViewCalls_; }

private:
    static constexpr uint32_t kGetDptrLimit = 4999;

    bool readBytes(uint32_t addr, void *data, size_t bytes);
    bool writeBytes(uint32_t addr, const void *data, size_t bytes);
    bool readReg(int reg, uint32_t &value);
    bool writeReg(int reg, uint32_t value);
    void fail(const char *what);

    // Resolve os ponteiros estaveis da GOT na primeira chamada.
    // curMapData e lido fresco a cada chamada (o ponteiro pode mudar
    // de mapa para mapa).
    bool resolvePointers();
    bool readCurMapData(uint32_t &mapPtr);
    bool getDptr(uint32_t handle, uint32_t &ptr);

    static void onMapCheck(uc_engine *uc, uint64_t address, uint32_t size,
                           void *opaque);
    static void onSetMapView(uc_engine *uc, uint64_t address, uint32_t size,
                             void *opaque);

    uc_engine *uc_ = nullptr;
    uint32_t imageBase_ = 0;
    uint32_t gamePtr_ = 0;
    uint32_t grpPtr_ = 0;
    uint32_t wipimemPtr_ = 0;
    bool pointersResolved_ = false;
    uc_hook mapCheckHook_ = 0;
    uc_hook setMapViewHook_ = 0;
    uint64_t mapCheckCalls_ = 0;
    uint64_t setMapViewCalls_ = 0;
};

}  // namespace destinia

// Update 5 — mapa, NPCs e missoes nativos do Destinia iOS.
//
// Reimplementacao em C++ puro (sem Unicorn, sem UIKit) da LOGICA PURA que
// hoje roda traduzida dentro de libdestinia_jni.so:
//
//   Map_loadData     0x1d364   (só o parse dos bytes do .mpd; o IO fica fora)
//   GameCanvas_mapCheck 0x15008 (colisao 2x2 na camada 3)
//   Map_setMapView   0x11b44   (camera com clamp)
//   Map_loadTile     0x1b20c   (só o preenchimento das tabelas por tile-id)
//   loadQuestData    0x1b93c   (só a copia do registro de 172 bytes)
//   GameCanvas_checkQuestComplete 0x14004 (decisao por tipo 0..5, >5)
//   checkQuestMonster 0x178a0  (só o passo por missao; a mensagem fica fora)
//   checkQuestItem   0x1799c   (só o passo por missao; a mensagem fica fora)
//   endupQuest       0x17d48   (só os limiares dos titulos 8..14)
//   GameCanvas_createNPC   0x1d2bc (só o flag def+0x78)
//   loadNPCData      0x1b7d0   (só o parse do registro de 84 bytes do npc.gdt)
//   GameCanvas_createOneNPC 0x1d1ac (só a ligacao dos slots + direcao)
//
// O que ficou NO TRADUTOR (e por que):
//   - IO_loadRes / MC_knlGetResource (ler .mpd/.gdt do pacote), WImg_*
//     (carregar .wmb/.agd), Grp_* (desenhar), Mem_alloc/arena (alocar
//     slots): o nucleo recebe os bytes JA carregados e devolve structs.
//   - loadQuestData/loadNPCData precisam do deslocamento do cabecalho ZCP
//     (out[3] do IO_loadRes), que NAO FOI DETERMINADO: quem chama passa
//     headerOff.
//   - checkQuestMonster/checkQuestItem/endupQuest chamam GameUI_*
//     (setQuestTaskStr, addInfoMsg, searchBag, addItemReal, removeNQItem,
//     gainExpProc, getMyGold/setMyGold, removeQuest): inventario, XP e UI
//     sao dos updates 6/7 e de outros sistemas. O nucleo expoe o passo
//     puro por missao (o que muda no registro + se mostra mensagem); a
//     formatacao da mensagem (sprintf com formatos em runtime) fica fora.
//   - createOneNPC chama loadAGD/WImg_loadNewWMBs/getEffectTotalImages e
//     o auxiliar 0x12010 (que escreve def+0x10/+0x14/+0x78 por um ramo que
//     depende de def+0x18, valor que loadNPCData/Map_loadData nao definem
//     aqui): sem hook para createOneNPC/createNPC.
//   - Map_loadData (r2=1) chama Monster_loadMonster/Monster_loadBoss,
//     Mon_createMonster/Mon_createBoss, setHeroPos e GameCanvas_createNPC:
//     monstros/chefes sao de outro update; o parse devolve os spawns crus.
//   - Map_drawBuff/Map_freeTile/Map_freeData: desenho e liberacao de WMB,
//     fora do escopo puro.
//
// CORRECOES aos mapas (conferidas na desmontagem, com os literais lidos
// do .so — o MAPA-U5-MAP.md dizia diferente):
//   - Bloco 19 (.mpd): def+0x0c = byte[0]*16+8 (o mapa dizia byte[1]);
//     def+0x0e = byte[2]*16+8; def+0x08 = byte[3]; def+0x72 = byte[4].
//     A validacao usa byte[5] e o byte SEGUINTE ao registro (byte[6] da
//     janela = primeiro byte do proximo registro, ou do bloco 20 no
//     ultimo): (byte[4]-10) u8 <= 9 E byte[5] < limite <= byte[6].
//     Entrada invalida NAO ocupa slot: countF e decrementado e o indice
//     nao avanca (o proximo registro sobrescreve o mesmo slot).
//   - O limite da validacao vem de Game+0x145e (u16), nao de Map+0x145e.
//   - Bloco 22: a 1a coordenada e +0x16 (o mapa dizia +0x10) e a 2a e
//     +0x18; +0x10 recebe Map[0x2dc+b2] + 49*Game+0x4884, com ajuste de
//     getRandom(100) e clamp final a [1,99]; +0x08 = Map[0x2d8+b2];
//     +0x0a = (Map[0x2d8+b2]-1)/3; +0x0e = 0; cada registro consome
//     4 bytes do arquivo (3 usados + 1 ignorado).
//   - Map[0x2d8+b2] / Map[0x2dc+b2] leem o byte do struct Map nesse
//     deslocamento: b2 < 12 cai nas 3 linhas SoA do bloco 20 (dados
//     frescos); b2 >= 12 cai nas tabelas de tile, que nessa hora ainda
//     tem o conteudo do mapa ANTERIOR (o original le dado velho).
//     O parse recebe esses bytes pelo parametro priorMapBytes
//     (256 bytes a partir de Map+0x2d8; nulo = zeros, como no 1o load).
//
// Regras: 16 FPS / 62,5 ms por quadro; mesmo mapa, mesmos NPCs, mesmas
// missoes. O caminho antigo continua intacto na .so e volta com a chave
// DESTINIA_NATIVE_MAP=0 (ver destinia_map_hook.cpp).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace destinia {

// ------------------------------------------------------------ util ARM
// Multiplicacao int32 com wrap e divisao que trunca para zero
// (__aeabi_idiv), como no ARM do original.
inline int32_t armMul(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) *
                                static_cast<uint32_t>(b));
}
inline int32_t armDiv(int32_t a, int32_t b) {
    // O divisor nunca e 0 nos caminhos usados aqui.
    return a / b;  // C++ trunca para zero, igual ao __aeabi_idiv.
}
inline int16_t toI16(int32_t v) {
    return static_cast<int16_t>(static_cast<uint16_t>(v & 0xFFFF));
}
inline uint16_t toU16(int32_t v) {
    return static_cast<uint16_t>(v & 0xFFFF);
}

// ------------------------------------------------------------- .mpd
// Um spawn de NPC (bloco 19, 132 bytes em memoria, 6 bytes no arquivo).
// Os campos +0x0c/+0x0e sao o centro do tile em pixels (byte*16+8).
struct NpcSpawn {
    uint16_t gdtIndex = 0;  // def+0x08: indice no npc.gdt (byte[3])
    uint16_t posX = 0;      // def+0x0c: byte[0]*16+8
    uint16_t posY = 0;      // def+0x0e: byte[2]*16+8
    uint8_t typeByte = 0;   // def+0x72: byte[4]
};

// Um spawn de monstro (bloco 22, 136 bytes em memoria, 4 bytes no
// arquivo — 3 usados + 1 ignorado). Os demais 128 bytes sao zero
// (memset) no original.
struct MonsterSpawn {
    uint16_t field8 = 0;   // +0x08: Map[0x2d8+b2]
    uint16_t fieldA = 0;   // +0x0a: (Map[0x2d8+b2]-1)/3
    uint16_t field10 = 0;  // +0x10: Map[0x2dc+b2]+49*Game4884, +/-1, [1,99]
    uint16_t fieldE = 0;   // +0x0e: 0
    uint16_t posX = 0;     // +0x16: byte[0]*16+8
    uint16_t posY = 0;     // +0x18: byte[1]*16+8
};

// Uma entrada de 8 bytes do bloco 14 (countD). O byte [3] nunca e
// escrito pelo original (o mapa o chama de reservado/0): aqui e zero.
// INFERENCIA: o original depende do alocador para esse byte; zero e o
// valor documentado no mapa.
struct MapEntryD {
    uint8_t b0 = 0;
    uint8_t b1 = 0;
    uint8_t b2 = 0;
    uint8_t b3 = 0;  // nunca escrito pelo original; zero aqui
    uint16_t v45 = 0;
    uint8_t b6 = 0;
    uint8_t b7 = 0;
};

// Resultado do parse do .mpd (Map_loadData, 0x1d364). Os vetores tem
// exatamente o tamanho que o original aloca; os slots {handle,size,
// ptr,pos} do original nao existem aqui (o nucleo nao aloca no guest).
struct MapData {
    int16_t width = 0;   // +0x00: largura em tiles (byte do arquivo)
    int16_t height = 0;  // +0x02: altura em tiles
    int16_t total = 0;   // +0x04: largura*altura (i16, com wrap)
    int16_t countA = 0;  // +0x06: nº de tilesets de chao
    int16_t countB = 0;  // +0x08: nº de tilesets superiores
    std::vector<uint8_t> listA;  // +0x10: indices dos tilesets de chao
    std::vector<uint8_t> listB;  // +0x20: indices dos tilesets superiores
    // Camadas 0..3 (cada uma com width*height bytes, sem sinal):
    // 0 chao, 1, 2, 3 = colisao (usada por mapCheck).
    std::array<std::vector<uint8_t>, 4> layers{};
    uint16_t warpCount = 0;         // +0x2c8: N do bloco 11
    std::vector<uint8_t> warpBytes; // +0x70: N*3 bytes crus (INFERENCIA:
                                    // warps; o sentido nao foi provado)
    uint8_t byte2ca = 0;  // +0x2ca: byte solto
    uint8_t byte2cb = 0;  // +0x2cb: byte solto
    // --- so com fullLoad != 0 ---
    uint16_t countD = 0;  // +0x2cc
    std::vector<MapEntryD> entriesD;  // +0x2d0
    uint16_t countE = 0;  // +0x2ce
    std::vector<std::array<uint8_t, 5>> entriesE;  // +0x2d4
    uint32_t npcCount = 0;  // Game+0x29f0: nº de NPCs VALIDOS (apos o
                            // descarte dos invalidos do bloco 19)
    std::vector<NpcSpawn> npcSpawns;  // bloco 19, compactados
    // Bloco 20, layout SoA: soa[0] = Map+0x2d8, soa[1] = Map+0x2dc,
    // soa[2] = Map+0x2e0 (4 bytes cada).
    std::array<std::array<uint8_t, 4>, 3> soa{};
    uint32_t monsterCount = 0;  // Game+0x1f9c: nº de spawns do bloco 22
    std::vector<MonsterSpawn> monsterSpawns;  // bloco 22

    // Nº de bytes de uma camada (width*height sem sinal).
    uint32_t layerSize() const {
        return static_cast<uint32_t>(static_cast<uint16_t>(total));
    }
};

// Parse dos bytes do .mpd para MapData (Map_loadData, parte pura).
//   fullLoad: r2 do original (0 = so geometria; != 0 = le tambem os
//     blocos de NPCs/monstros/warps).
//   game145eLimit: o u16 lido de Game+0x145e (limite da validacao do
//     bloco 19). O valor vem do Game, nao do arquivo.
//   game4884: o u16 lido de Game+0x4884 (fator x49 do bloco 22).
//   rand100Values/rand100Count: um resultado de getRandom(100) por
//     spawn de monstro, na ordem (o original chama getRandom(100) uma
//     vez por registro do bloco 22); faltando, vale 50 (sem ajuste).
//   priorMapBytes: 260 bytes do struct Map a partir de +0x2d8, como
//     estavam ANTES deste load (só usados quando o byte b2 do bloco 22
//     e >= 12); nulo = zeros (1o load, struct zerado). O tamanho cobre
//     ate Map+0x2dc+255 (0x2d8+259).
// Devolve false se o arquivo for curto demais para qualquer leitura
// (o original nao confere tamanho e leria alem do buffer; aqui o parse
// falha limpo em vez de estourar).
bool parseMpd(const uint8_t *data, size_t size, bool fullLoad,
              uint16_t game145eLimit, uint16_t game4884,
              const uint16_t *rand100Values, size_t rand100Count,
              const uint8_t *priorMapBytes, MapData &out);

// ------------------------------------------------------- lookup de tile
// Byte da camada `layer` (0..3) no tile (tx, ty); -1 fora dos limites.
int32_t mapTileAt(const MapData &m, int layer, int32_t tx, int32_t ty);

// ------------------------------------------------------------ mapCheck
// GameCanvas_mapCheck (0x15008): 1 se andavel, 0 se bloqueado. Testa os
// 4 tiles do bloco 2x2 em (x, y) na camada de colisao: todos os 4 bytes
// tem que ser 0. Fora dos limites (o bloco 2x2 tem que caber inteiro)
// retorna 0. Os indices usam o deslocamento com wrap do original
// ((x<<12)>>16 logico), igual a x>>4 para as coordenadas reais.
int mapCheck(const MapData &m, int32_t x, int32_t y);

// ----------------------------------------------------------- setMapView
// Map_setMapView (0x11b44): centraliza a camera no ponto (x, y) em
// pixels, com clamp: cam = clamp(x - largTela/2, 0, largMapa*16 -
// largTela). largTela/largMapa sao os valores lidos de Grp/Map pelo
// chamador (o nucleo nao le memoria do guest). Se o mapa for menor que
// a tela, o maximo fica negativo e a camera fica negativa (o original
// guarda o i16 com strh do mesmo jeito).
void setMapView(int32_t x, int32_t y, int32_t screenW, int32_t screenH,
                int32_t mapW, int32_t mapH, int32_t &camX, int32_t &camY);

// -------------------------------------------------------- tabelas de tile
// Dimensao de um tileset carregado (largura/altura em pixels do WMB:
// [wmb+8] e [wmb+0xa]).
struct TileSetDim {
    uint16_t widthPx = 0;
    uint16_t heightPx = 0;
};

// Preenchimento das tabelas por tile-id (Map_loadTile, 0x1b20c, parte
// pura). Para cada tileset j (na ordem da lista), com cols = larg/16 e
// rows = alt/16 e n = cols*rows: chip[total+k] = j, srcY[total+k] =
// k/cols, srcX[total+k] = k%cols (k de 0 a n-1). Devolve o total
// acumulado (Map+0xa para a camada A, Map+0xc para B/C). As tabelas
// tem 256 bytes: indices >= 256 nao sao escritos (o original escreveria
// alem da tabela; aqui o excesso e descartado e o total continua igual).
// Chamadas tipicas:
//   fillTileTables(dimsA, countA, chipA, srcYA, srcXA);  // +0x2e4/+0x3e4/+0x4e4
//   fillTileTables(dimsB, countB, chipB, srcYB, srcXB);  // +0x5e4/+0x6e4/+0x7e4
int32_t fillTileTables(const TileSetDim *dims, size_t count,
                       uint8_t chip[256], uint8_t srcY[256],
                       uint8_t srcX[256]);

// -------------------------------------------------------------- missoes
// Um registro de missao: 172 bytes do arquivo + o contador de progresso
// (runtime, zerado no load). Offsets certos (base Game+0x4b54):
// +0x00 uid, +0x04 kind, +0x06 required, +0x08 targetId, +0x0a (nunca
// lido aqui), +0x0c expReward, +0x10 goldBonus, +0x12 rewardItemIdx,
// +0x14 name, +0x38 desc, +0x88 task, +0xac progress. Os tamanhos dos
// textos sao INFERENCIA (só os inicios sao certos): o nucleo guarda os
// 172 bytes crus e expoe os campos por offset.
struct QuestRecord {
    std::array<uint8_t, 172> raw{};
    uint32_t progress = 0;  // +0xac

    uint32_t uid() const;
    uint16_t kind() const;         // +0x04: 0..5 (>5 = completa)
    uint16_t required() const;     // +0x06
    uint16_t targetId() const;     // +0x08
    uint32_t expReward() const;    // +0x0c
    uint16_t goldBonus() const;    // +0x10
    uint16_t rewardItemIdx() const;  // +0x12
    const char *name() const;      // +0x14 (texto inline, terminado
                                   // em 0 nos arquivos reais)
};

// Nome do arquivo de missoes (loadQuestData, 0x1b93c): modo dificil
// (Game+0x4884 != 0) e idioma (isKorean) escolhem entre quest.gdt,
// quest_en.gdt, quest_hard.gdt e quest_hard_en.gdt.
const char *questFileName(bool hardMode, bool korean);

// Copia de um registro de missao (loadQuestData, parte pura): copia
// 172 bytes de fileBytes[headerOff + questId*172] e zera o progresso.
// headerOff e o deslocamento do cabecalho ZCP (out[3] do IO_loadRes),
// NAO DETERMINADO na desmontagem: quem chama passa o valor. Devolve
// false se o registro nao couber no arquivo.
bool parseQuestRecord(const uint8_t *fileBytes, size_t fileSize,
                      uint32_t headerOff, uint16_t questId,
                      QuestRecord &out);

// GameCanvas_checkQuestComplete (0x14004): 1 se a missao esta completa.
//   kind 0 -> 0; 1 -> 1; 2 e 5 -> progress >= required; 3 -> conta a
//     bolsa (bagCount = searchBag(2, targetId)): grava min(bagCount,
//     required) no progresso e devolve 1 se bagCount >= required;
//   4 -> 1 se 0 <= petActive < petCount (pet ativo valido);
//   >5 -> 1.
// NOTA: o original chama searchBag DUAS vezes quando a bolsa nao basta
// (uma para o teste, outra para gravar o progresso); o valor e o mesmo
// nas duas, por isso o nucleo recebe a contagem uma vez so.
int checkQuestComplete(QuestRecord &q, int32_t petActive, int32_t petCount,
                       uint32_t bagCount);

// Resultado do passo puro de progresso de uma missao: o que o nucleo
// mudou no registro e quais mensagens o chamador deve mostrar (o texto
// e o sprintf ficam com GameUI/addInfoMsg, fora do nucleo).
struct QuestStepOutcome {
    bool matched = false;       // esta missao e do tipo/alvo certo
    bool showTaskMsg = false;   // mostrar "%s %d/%d" (task, progr, exig.)
    bool showCompleteMsg = false;  // mostrar a msg. de conclusao
};

// checkQuestMonster (0x178a0), passo por missao: tipo 2, targetId ==
// campo +8 (s16) do monstro morto, e progress < required: progress++.
// Devolve matched=true nesse caso; showCompleteMsg quando o progresso
// atinge o exigido.
QuestStepOutcome checkQuestMonsterStep(QuestRecord &q, int16_t monsterField8);

// checkQuestItem (0x1799c), passo por missao: tipo 3, targetId ==
// itemId usado/consumido: progress = searchBag(2, itemId) (= bagCount).
// showTaskMsg quando progress <= required; showCompleteMsg quando
// progress == required; se progress > required o progresso e gravado
// mas nenhuma mensagem e mostrada.
QuestStepOutcome checkQuestItemStep(QuestRecord &q, uint16_t itemId,
                                    uint32_t bagCount);

// endupQuest (0x17d48), só os titulos: quando o total de missoes
// concluidas (Game+0x7820, JA incrementado) atinge os limiares,
// os titulos 8..14 sao entregues. Devolve, para cada titulo, se ele
// e entregue AGORA (limiar atingido e flag ainda 0). O resto do
// endupQuest (addItemReal, removeNQItem, gainExpProc, ouro, removeQuest)
// depende dos updates 6/7 e fica no tradutor.
inline constexpr std::array<uint32_t, 7> kQuestTitleThresholds = {
    5, 10, 20, 30, 40, 50, 60};
std::array<bool, 7> endupQuestTitleAwards(
    uint32_t completedTotal, const std::array<uint32_t, 7> &titleFlags);

// ------------------------------------------------------------------ NPCs
// Definicao do NPC no mapa (NpcDef, base Game+0x1fa0, passo 132).
// Campos preenchidos por Map_loadData: gdtIndex (+0x08), posX (+0x0c),
// posY (+0x0e), typeByte (+0x72). Campos preenchidos por loadNPCData:
// npcId (+0x0a), dialogCount (+0x20), dialog (+0x22). Campos escritos
// por createOneNPC: agdSlot (+0x00), stateSlot (+0x04), direction
// (+0x16), field74 (+0x74). flag78 (+0x78) e escrito por createNPC.
struct NpcDef {
    uint32_t agdSlot = 0;    // +0x00: Game+0xe0 + id*8
    uint32_t stateSlot = 0;  // +0x04: Game+0x3a0 + id*12
    uint16_t gdtIndex = 0;   // +0x08: indice no npc.gdt
    uint16_t npcId = 0;      // +0x0a
    uint16_t posX = 0;       // +0x0c: centro do tile, em pixels
    uint16_t posY = 0;       // +0x0e
    uint16_t direction = 0;  // +0x16: getRandom(4)
    uint16_t dialogCount = 0;  // +0x20: nº de entradas de dialogo
    // Entradas de dialogo, 10 bytes cada, a partir de +0x22. O struct
    // tem espaco para 8 (0x22..0x71); acima disso o original escreveria
    // alem (em +0x72); aqui o excedente e descartado.
    std::array<std::array<uint8_t, 10>, 8> dialog{};
    uint8_t typeByte = 0;  // +0x72
    uint32_t field74 = 0;  // +0x74: 1 depois de createOneNPC
    uint32_t flag78 = 0;   // +0x78: 1 se (typeByte % 10) == 1
};

// NpcDef a partir do spawn do .mpd (bloco 19).
NpcDef npcDefFromSpawn(const NpcSpawn &spawn);

// Parse de um registro do npc.gdt (loadNPCData, 0x1b7d0, parte pura):
// registro de 84 bytes em npcGdt[headerOff + gdtIndex*84]: bytes 0-1
// (LE) -> npcId, bytes 2-3 (LE) -> dialogCount, depois dialogCount
// entradas de 10 bytes para dialog. headerOff (ZCP) e passado por quem
// chama, como em parseQuestRecord. Devolve false se o registro nao
// couber no arquivo. Os campos JA preenchidos por npcDefFromSpawn
// (gdtIndex, posX, posY, typeByte) sao preservados.
bool loadNpcData(const uint8_t *npcGdt, size_t size, uint32_t headerOff,
                 NpcDef &def);

// GameCanvas_createOneNPC (0x1d1ac), parte pura: liga o NPC aos slots
// de runtime (enderecos resolvidos pelo hook/chamador), sorteia a
// direcao inicial (direction = getRandom(4), passado por quem chama)
// e marca field74 = 1. Os campos +0x18/+0x1c/+0x1e sao zerados no
// original (nao existem neste struct: sao sempre 0 depois daqui).
// NAO inclui: o carregamento de npc%d_head.wmb / npc%d.agd (WImg_*/
// loadAGD, no tradutor) nem a chamada ao auxiliar 0x12010 (que
// escreve def+0x10/+0x14/+0x78 por um ramo que depende de def+0x18,
// valor nao definido neste escopo).
void createOneNpcLink(NpcDef &def, uint32_t agdSlotAddr,
                      uint32_t stateSlotAddr, uint16_t direction);

// GameCanvas_createNPC (0x1d2bc), parte pura: o flag de interacao.
// def+0x78 = 1 se (typeByte % 10) == 1, senao 0 (divisao sem sinal do
// byte, __aeabi_uidivmod).
uint32_t npcInteractionFlag(uint8_t typeByte);

}  // namespace destinia

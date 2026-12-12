// Update 3 — resto do combate nativo do Destinia iOS.
//
// Reimplementacao em C++ puro (sem Unicorn, sem UIKit) do que falta do
// combate depois da Fase 6:
//
//   checkMonsterBeaten  0x17470   (heroi acerta monstros no retangulo)
//   procMonster         0x18580   (loop de retangulos + maquina de estados)
//   GameCanvas_dropItem 0x16b7c   (morte: o que cai no chao, RNG, item, pos)
//   GameCanvas_gainExpProc 0x17adc (XP, level-up, pet)
//   GameCanvas_getGainExp   0x123f0 (quanto XP vale o monstro)
//   GameUI_getLvUpExp   0x24428   (XP p/ subir de nivel)
//   getHeroSkillNum     0x11b14   (nº de skills por nivel)
//   isInterRect         0x11e40   (ponto dentro do retangulo)
//   setAttackRect       0x119dc   (monta o retangulo de ataque)
//   Monster_isBeatable  0x3d868   (portao antes do dano)
//   GameUI_getEquipIdx  0x23c40   (indice de equipamento do drop)
//   GameUI_getNItemIdx  0x23ee8   (indice de item normal do drop)
//   GameUI_getEquipName 0x299ac / getNItemName 0x26014 / getMakeName 0x29d7c
//   addInfoMsg          0x17844   (anel de 3 mensagens)
//   addGetNickMsg       0x17a98   (mensagem de titulo/nick)
//   checkQuestMonster   0x178a0   (credito de abate p/ missao)
//   Mon_initMonster     0x1740c   (renascer: volta p/ posicao inicial)
//   GameCanvas_mapCheck 0x15008   (bloco 2x2 de tiles andavel)
//
// As funcoes operam sobre copias simples dos campos usados
// (CombatGameU3 / CombatMonsterU3), estendendo os structs da Fase 6
// (CombatGame / CombatMonster / CombatRng de destinia_combat.h, incluido
// aqui — os structs NAO foram copiados). Quem fala com a memoria do
// convidado e o hook em destinia_combat_hook_u3.cpp.
//
// FRONTEIRA (Update 4, nao implementado aqui): Monster_setAction
// 0x3d78c, Monster_setTarget 0x3d8ec, Monster_procNewAction 0x3f5d8,
// Monster_procSkill 0x3f105, GameUI_calcHeroStat 0x24fb0,
// setHeroAction 0x182e8, Sound_setPlay 0xe464 e os ramos de boss
// (mon+0x34 em 0x4ba/0x5e3/0x710/0x771). Essas chamadas passam por
// U3GuestCalls: no teste, um stub registra a chamada e devolve um valor
// fixo; no hook, o original e chamado de volta (ver
// elf_probe-u3-NOTAS.md). Nomes e formatos de string que vivem em
// dados do convidado (tabelas GameUI/MMain) tambem passam por
// U3GuestCalls — nunca sao inventados aqui.
//
// Regras: 16 FPS / 62,5 ms por quadro; mesmo dano, mesmo drop, mesmo XP.
// Cada formula foi transcrita da desmontagem Thumb e conferida contra um
// modelo Python independente (ref_model_u3.py) com vetores aleatorios.
// O teste de comparacao (destinia_combat_u3_test.cpp) exige 0 falhas.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "destinia_combat.h"

namespace destinia {

// ------------------------------------------------- tabelas de dados vivos
// Valores lidos de libdestinia_jni.so (ver MAPA-U3.md §1.5). O hook le
// essas tabelas da memoria do convidado; o teste usa estes valores.
inline constexpr std::array<uint32_t, 40> kNickConAcquire = {
    0, 5, 10, 20, 40, 60, 80, 99, 5, 10, 20, 30, 40, 50, 60,
    50, 100, 200, 500, 1000, 2000, 50000, 100, 200, 500, 1000, 2000,
    5000, 10000, 5, 10, 20, 50, 100, 200, 500, 5, 10, 20, 50};
// EQUIP_DROP_GRADE_RATIO (5 x u16): pesos do sorteio de grau do drop.
inline constexpr std::array<uint16_t, 5> kEquipDropGradeRatio = {800, 150, 40, 9, 1};
// EQUIP_DROP_TYPE_RATIO (8 x u8): pesos do sorteio de tipo do drop.
inline constexpr std::array<uint8_t, 8> kEquipDropTypeRatio = {20, 20, 20, 8, 8, 8, 8, 8};

// ------------------------------------------------------- estado do jogo
// Retangulo {x, y, w, h} (u32 no original; as comparacoes sao com sinal).
struct CombatRect {
    int32_t x = 0;
    int32_t y = 0;
    int32_t w = 0;
    int32_t h = 0;
};

// Entrada da tabela de retangulos de ataque (0x18 bytes em
// Game+0x2c84, 4 entradas processadas por quadro; o scan de criacao
// cobre 8). Campos +0x08/+0x0a/+0x0c/+0x0e/+0x10 sao posicao/contadores
// do retangulo em movimento; ownerIdx e o indice do monstro dono
// (ponteiro +0x14 no original; -1 = nenhum).
struct CombatAtkRect {
    uint16_t timer00 = 0;   // +0x00: <=0 inativo; 1 = ataca; 2 = expirou
    uint16_t type02 = 0;    // +0x02: 0 movel, 1 perseguidor, 2 deslocar
    int16_t field04 = 0;    // +0x04: indice p/ tabela de contagem
    uint16_t counter06 = 0; // +0x06: contador que cicla
    uint16_t field08 = 0;   // +0x08: passo em x (ret movel)
    uint16_t field0a = 0;   // +0x0a: passo em y (ret movel)
    uint16_t field0c = 0;   // +0x0c: contador de passos (perseguidor)
    uint16_t field0e = 0;   // +0x0e: posicao x atual
    uint16_t field10 = 0;   // +0x10: posicao y atual
    uint16_t field12 = 0;   // +0x12: nao usado nos ramos mapeados
    int32_t ownerIdx = -1;  // +0x14: indice do monstro dono
};

// Slot de drop no chao (20 slots). Registro em Game+0x3eb8+i*60:
// +0x00 x, +0x02 y, +0x04 tipo, +0x06 0, +0x08 flag, +0x0a itemId.
// Nome em Game+0x3e90+i*60 (60 bytes); carimbo em
// Game+0x3e8c+i*60 (u32 = Game+0x7cd4); ativo em Game+0x3e76+i (u8).
struct CombatDropSlot {
    uint16_t x = 0;       // +0x00
    uint16_t y = 0;       // +0x02
    uint16_t type = 0;    // +0x04: 0 dinheiro, 1 equip, 2 item, 3 nItem,
                          //   4/5/6/7/8 criado (ver dropItem)
    uint16_t field06 = 0; // +0x06: sempre 0 na criacao
    uint16_t flag = 0;    // +0x08: subtipo (0,1,2,3,5)
    uint16_t itemId = 0;  // +0x0a: id do item ou quantidade de ouro
    std::array<char, 60> name{};  // Game+0x3e90+i*60
    uint32_t frame = 0;   // Game+0x3e8c+i*60: quadro da criacao
    uint8_t active = 0;   // Game+0x3e76+i
};

// Mensagem do anel de 3 em Game+0x4790 (64 bytes cada):
// +0x00 u32 = Game+0x7cd4 no momento, +0x04 texto.
struct CombatInfoMsg {
    uint32_t frame = 0;
    std::array<char, 60> text{};
};

// Registro de quest (Game+0x4b50+i*0xb0, i < Game+0x7494).
struct CombatQuestDef {
    uint16_t matchId = 0;  // +0x04: id de drop do monstro (vs monInfo+6)
    uint16_t type = 0;     // +0x08: 2 = matar (checkQuestMonster)
    uint16_t target = 0;   // +0x0a: alvo (quantidade)
    uint16_t monKind = 0;  // +0x0c: tipo do monstro (mon+0x08) / divisor
                           //   do sorteio de drop de quest
    std::string name;      // +0x18: nome (string p/ msg de conclusao)
    std::string title;     // +0x8c: titulo (string p/ msg de progresso)
};

// Registro de monInfoData (32 bytes; so o campo +6 e usado aqui).
struct CombatMonInfo {
    int16_t questMatchId = -1;  // +0x06: <0 = sem drop de quest
};

// Registro de itemInfoData (0xa6 bytes; campos usados pelo getNItemIdx
// e pelo getNItemName).
struct CombatItemInfo {
    uint16_t key0 = 0;  // +0x00: primeira chave do getNItemIdx
    uint16_t key2 = 0;  // +0x02: segunda chave do getNItemIdx
    std::string name;   // +0x0e: nome (strcpy no getNItemName)
};

// Pet (24 bytes em Game+0x75a8+idx*24).
struct CombatPet {
    uint16_t type = 0;   // +0x00: 2/3 mudam os limiares do dropItem
    uint16_t level = 0;  // +0x06
    uint32_t exp = 0;    // +0x08
};

// Registro por monstro em Game+0x1530+idx*0x90 (usado pelo procMonster).
// REMOVIDO: nao existe array separado. Game+0x1530+i*0x88 = mon[i]+0x34,
// logo +8 = mon+0x3c, +0x0a = mon+0x3e, +0x3c = mon+0x70 (ver MAPA §3).
// (O struct foi apagado para ninguem usar por engano.)

// Monstro: estende CombatMonster (Fase 6) com os campos deste update.
// Offsets sao relativos ao inicio do monstro (0x88 bytes).
// ATENCAO: +0x1a/+0x1c ja sao base.field1a/base.field1c (posicao "pixel"
// p/ efeitos) e +0x52/+0x56/+0x58/+0x60/+0x62/+0x66/+0x68 ja sao
// campos de CombatMonster — os slots de DoT que caem nesses offsets sao
// os MESMOS campos; os acessores u3DotValue/u3DotTimer (abaixo) roteiam
// p/ o armazenamento certo, nunca duplicando.
struct CombatMonsterU3 {
    CombatMonster base;  // +0x0a atkField, +0x10 level, +0x12 state,
                         // +0x1a/+0x1c pos pixel, +0x20 hp, +0x28 atk,
                         // +0x2a def, +0x34, +0x52/+0x56/+0x58 (DoT),
                         // +0x60/+0x62/+0x66/+0x68 (timers de DoT).
    int16_t kind08 = 0;      // +0x08: tipo (indice em monInfoData)
    int16_t field0e = 0;     // +0x0e: 1 = ignorado por checkMonsterBeaten
    uint16_t timer14 = 0;    // +0x14: estado 1 sobe (morte), estado 3 desce
    int16_t posTileX16 = 0;  // +0x16: pos "tile" x (teste de retangulo)
    int16_t posTileY18 = 0;  // +0x18: pos "tile" y
    uint16_t timer1e = 0;    // +0x1e: contador que cicla 0..5
    uint32_t maxHp24 = 0;    // +0x24: HP restaurado pelo initMonster
    uint16_t field3c = 0;    // +0x3c: indice na tabela de acao
    uint16_t actionCount3e = 0;  // +0x3e: contador de acao
    int16_t targetX42 = 0;   // +0x42: alvo x (Monster_setTarget)
    int16_t targetY44 = 0;   // +0x44: alvo y
    uint32_t field48 = 0;    // +0x48: flag p/ setAttackRect (flip)
    uint32_t field4c = 0;    // +0x4c: !=0 -> dropItem vai p/ raro
    // Slots de DoT que NAO estao em CombatMonster (Fase 6):
    uint16_t dotV50 = 0;     // +0x50: valor do slot 0
    uint16_t dotV54 = 0;     // +0x54: valor do slot 2
    uint16_t dotV5a = 0;     // +0x5a: valor do slot 5
    uint16_t dotV5c = 0;     // +0x5c: valor do slot 6
    uint16_t dotV5e = 0;     // +0x5e: valor do slot 7
    uint16_t dotT64 = 0;     // +0x64: timer do slot 2
    uint16_t dotT6a = 0;     // +0x6a: timer do slot 5
    uint16_t dotT6c = 0;     // +0x6c: timer do slot 6
    uint16_t dotT6e = 0;     // +0x6e: timer do slot 7
    uint32_t lastHitFrame70 = 0;  // +0x70: quadro do ultimo ataque
                                  // ao heroi (Game+0x7cd4)
    uint32_t field74 = 0;    // +0x74: contador do ramo 0x187ea
    uint32_t deathFrame84 = 0;  // +0x84: quadro da morte (Game+0x7cd4)
    // +0x00 (ponteiro p/ struct do tipo) e resolvido pelo GuestCalls
    // (actionTableEntry); nao e modelado aqui.
};

// Acessores dos 8 slots de DoT do monstro (valores +0x50..+0x5e,
// timers +0x60..+0x6e). Roteiam p/ o campo de CombatMonster quando o
// slot ja existe la (Fase 6), e p/ os campos dotV*/dotT* acima quando
// nao. O loop de DoT do procMonster usa estes acessores.
uint16_t u3DotValue(const CombatMonsterU3 &mon, int32_t i);
void u3SetDotValue(CombatMonsterU3 &mon, int32_t i, uint16_t v);
uint16_t u3DotTimer(const CombatMonsterU3 &mon, int32_t i);
void u3SetDotTimer(CombatMonsterU3 &mon, int32_t i, uint16_t v);

// Game: estende CombatGame (Fase 6) com os campos deste update.
// CombatGame ja tem: mode4854, atkKind4886, field4890/4892, skillIdx4894,
// field4896, heroAtk48c8, field48fa (nivel), total48f4 (= HP atual),
// totalCap48f8 (= HP max), effNum/effData, skillData, attrUp,
// monsterSkillTable. (Ver MAPA-U3.md §8: +0x48f4 e HP, nao "acumulado".)
struct CombatGameU3 {
    CombatGame base;
    // Posicao / direcao do heroi. (+0x4890/+0x4892 ja sao
    // base.field4890/base.field4892, pos x/y do heroi p/ efeitos.)
    int16_t heroTileX4878 = 0;  // +0x4878
    int16_t heroTileY487a = 0;  // +0x487a
    uint16_t flash4862 = 0;     // +0x4862: 4 = flash de critico
    uint16_t heroDir4898 = 0;   // +0x4898: 0/1
    // Atributos e XP.
    uint16_t attr48ee = 0;      // +0x48ee: +1 a cada nivel par
    uint16_t mp48f2 = 0;        // +0x48f2: MP atual
    uint16_t mpMax48f6 = 0;     // +0x48f6: MP max
    uint32_t heroExp48fc = 0;   // +0x48fc: XP acumulado (u32)
    uint16_t skillCount4900 = 0;  // +0x4900: getHeroSkillNum(nivel)
    std::array<uint16_t, 5> stats48ba{};  // +0x48ba..+0x48c2: +1 por nivel
    // Alvo travado.
    int32_t lockedTarget4998 = -1;  // +0x4998: indice do monstro (-1 = nenhum)
    uint16_t lockTimer499c = 0;     // +0x499c: 30 quadros
    // Quadro e flags globais.
    uint32_t frame7cd4 = 0;     // +0x7cd4: contador de quadros
    uint32_t heroExists7d30 = 0;  // +0x7d30: !=0 p/ setHeroAction(5,dir)
    uint16_t infoMsgIdx4850 = 0;  // +0x4850: proximo slot do anel
    std::array<CombatInfoMsg, 3> infoMsgs{};  // +0x4790: anel de 3
    // Retangulos de ataque (loop 1 do procMonster).
    std::array<CombatAtkRect, 4> atkRects{};  // Game+0x2c84, 4 entradas
    uint16_t rectPre = 0;      // Game+0x2c6c: escrito pelo ramo 0x18b34
    std::array<uint16_t, 2> rectSpill{};  // Game+0x2cf2/+0x2cf4: lido
                                          // pelo deslocamento tipo 2 no slot 3
    // Drops, monstros, quests, pets. (Nao ha array "monRec" separado:
    // os enderecos Game+0x1530+i*0x88 caem DENTRO do monstro i
    // (mon+0x34...): +8 = mon+0x3c, +0x0a = mon+0x3e, +0x3c = mon+0x70.)
    std::array<CombatDropSlot, 20> drops{};
    std::vector<CombatMonsterU3> monsters;  // Game+0x14fc+i*0x88
    std::vector<CombatQuestDef> quests;     // Game+0x4b50+i*0xb0
    std::vector<uint32_t> questProgress;    // Game+0x4c00+i*0xb0
    uint16_t questCount7494 = 0;            // +0x7494
    uint16_t petCount7572 = 0;              // +0x7572
    int16_t petIdx7574 = -1;                // +0x7574
    std::vector<CombatPet> pets;            // Game+0x75a8+idx*24
    uint32_t killCount7824 = 0;             // +0x7824: total de abates
    std::array<uint32_t, 7> killTitleFlags{};  // +0x7794+i*4 (7 titulos:
                                               // NICK[15..21])
    std::array<uint32_t, 7> skillLearned{};     // +0x775c+i*4
    int16_t grpW5c = 0;     // Grp+0x5c: largura do retangulo inline
    int16_t grpH5e = 0;     // Grp+0x5e: altura do retangulo inline
    // Mapa (p/ mapCheck): tiles 0 = andavel. O hook resolve a base com
    // 0x7f0c; o teste passa o mapa direto.
    std::vector<uint8_t> mapTiles;  // linha = mapW tiles
    int32_t mapW = 0;
    int32_t mapH = 0;
    // Tabelas de dados (entradas; o hook le do convidado).
    std::array<uint32_t, 40> nickTable = kNickConAcquire;
    std::array<uint16_t, 5> gradeWeights = kEquipDropGradeRatio;
    std::array<uint8_t, 8> typeWeights = kEquipDropTypeRatio;
    // Tabelas de teste p/ os convidados rectVal/typeTableVal/
    // actionTableEntry (o hook le do convidado; o teste passa direto).
    std::array<uint16_t, 8> rectTable{};
    std::array<uint16_t, 16> typeTable{};
    std::array<uint8_t, 112> actionTable{};
    std::vector<CombatMonInfo> monInfo;    // monInfoData
    std::vector<CombatItemInfo> itemInfo;  // itemInfoData
    // Limites do retangulo movel (tabela [GOT+0x27c], 2 x u16).
    uint16_t rectBound0 = 0;
    uint16_t rectBound1 = 0;
    // Teste: o convidado monsterSpecialAction devolve true quando != 0.
    int32_t specialHandled = 0;
};

// ------------------------------------------- chamadas de fronteira (U4)
// Cada metodo registra a chamada (no teste) ou chama o original (no
// hook). Nenhum deles e implementado aqui: sao a fronteira do update 4.
struct U3GuestCalls {
    // Update 4 (monstros/IA) — ver MAPA-U3.md §10.
    std::function<void(CombatMonsterU3 &mon, int32_t action, int32_t param)>
        monsterSetAction;  // Monster_setAction 0x3d78c (mon, action, param)
    std::function<void(CombatMonsterU3 &mon)> monsterSetTarget;  // 0x3d8ec
    std::function<void(CombatMonsterU3 &mon, int32_t dx, int32_t dy)>
        monsterProcNewAction;  // Monster_procNewAction 0x3f5d8
    std::function<void(CombatMonsterU3 &mon)> monsterProcSkill;  // 0x3f105
    std::function<void()> calcHeroStat;  // GameUI_calcHeroStat 0x24fb0
    std::function<void(int32_t action, int32_t dir)> setHeroAction;  // 0x182e8
    std::function<void(int32_t a, int32_t b, int32_t c)> soundSetPlay;  // 0xe464
    // Boss / acao especial do procMonster (0x771/0x4ba/0x5e3/0x710):
    // criacao de retangulos na tabela Game+0x2c84 (Update 4).
    // Devolve true se a acao tratou o monstro (pula a tabela de acao),
    // false para cair na tabela de acao (nenhum slot livre).
    std::function<bool(CombatMonsterU3 &mon, int32_t monIdx, int32_t action)>
        monsterSpecialAction;
    // Nomes e formatos vindos de dados vivos do convidado.
    std::function<std::string(int32_t equipIdx)> getEquipName;  // 0x299ac
    std::function<std::string(int32_t nItemIdx)> getNItemName;  // 0x26014
    std::function<std::string(int32_t equipIdx)> getMakeName;   // 0x29d7c
    // Nome do item de quest (tabela GameUI+0xab4+itemId*4).
    std::function<std::string(int32_t itemId)> getQuestItemName;
    // Nomes formatados dos drops (sprintf com formatos do convidado).
    std::function<std::string(int32_t equipIdx, const std::string &equipName)>
        formatEquipDropName;  // fmt GOT+0x29b6c / 0x2985a
    std::function<std::string(int32_t amount)> formatMoneyName;  // "%d Gold"
    std::function<std::string(int32_t questIdx)> formatQuestProgress;  // 0x29534
    std::function<std::string(int32_t questIdx)> formatQuestComplete;  // MMain+0x264
    std::function<std::string()> formatSkillNewMsg;  // *(MMain+0x178+0x268)
    std::function<std::string(int32_t nickIdx)> formatGetNickMsg;  // MMain+0x25c
    // Leituras de tabelas do convidado.
    // Loop 1: u16 lido via [dono] -> [+4] -> [field04] (0x185ca).
    //   val = *(u16*)(*([owner]+4) + field04*8).
    std::function<uint16_t(int32_t ownerIdx, int16_t field04)> rectVal;
    // Loop 2 (vivo): u16 lido via [mon] -> [+4] -> [field3c] (0x186d8).
    //   val = *(u16*)(*([mon]+4) + field3c*8).
    std::function<uint16_t(int32_t monIdx, int16_t field3c)> typeTableVal;
    // Ramo 0x187ea e setAttackRect (0x189d6): entrada de 7 bytes da
    // tabela de acao do monstro:
    //   entry = *([tipo]+field3c*8+4) + tableIdx*16   (tableIdx = mon+0x3e)
    // O byte [entry+5] decide o ramo; [entry+3..6] montam o retangulo.
    std::function<std::array<uint8_t, 7>(int32_t monIdx, int16_t field3c,
                                         int16_t tableIdx)>
        actionTableEntry;
    // Log das chamadas (o teste confere a sequencia exata).
    std::vector<std::string> log;
};

// ------------------------------------------------------- funcoes puras
// GameUI_getLvUpExp (0x24428): (nivel+2 + nivel^2/10)^2 + 20 (idiv).
int32_t u3GetLvUpExp(int32_t level);
// getHeroSkillNum (0x11b14): <=4->1, <=9->2, <=14->4, <=19->6, <=24->8,
// <=29->10, <=39->11, senao 13.
int32_t u3GetHeroSkillNum(int32_t level);
// isInterRect (0x11e40): 1 se a.x<=b.x<a.x+a.w e a.y<=b.y<a.y+a.h
// (comparacoes com sinal, 32 bits).
int32_t u3IsInterRect(const CombatRect &a, const CombatRect &b);
// setAttackRect (0x119dc): out.x=(s8)in[3], out.y=(s8)in[4],
// out.w=in[5], out.h=in[6]; se widen!=0 e w>99: w=3w/2, x=3x/2 (piso);
// idem h>99 (y=3y/2); se flip==0: x+=argX, y+=argY;
// senao x=argX-x-w, y+=argY. Ordem dos args (ARM): o 5o e flip,
// o 6o e widen.
void u3SetAttackRect(CombatRect &out, const uint8_t in[7], int32_t argX,
                     int32_t argY, int32_t flip, int32_t widen);
// Monster_isBeatable (0x3d868): 1 = pode levar dano.
int32_t u3MonsterIsBeatable(const CombatMonsterU3 &mon);
// GameUI_getEquipIdx (0x23c40): ((r3<<8)|(a0<<5)|tier) & 0xFFFF.
// a3 (r3 de entrada) so importa quando a2>79.
uint16_t u3GetEquipIdx(uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3);
// GameUI_getNItemIdx (0x23ee8): primeiro registro com [rec]==a0 e
// [rec+2]==a1; senao ultimo com [rec]==a0; senao 0.
uint16_t u3GetNItemIdx(uint16_t a0, uint16_t a1,
                       const std::vector<CombatItemInfo> &itemInfo);
// GameCanvas_getGainExp (0x123f0).
int32_t u3GetGainExp(uint16_t monLevel, int16_t heroLevel);
// GameCanvas_mapCheck (0x15008): 1 se o bloco 2x2 de tiles em
// (x/16,y/16) e todo zero (andavel), 0 fora dos limites ou bloqueado.
int32_t u3MapCheck(const CombatGameU3 &g, int32_t x, int32_t y);

// ------------------------------------------------------- com estado
// addInfoMsg (0x17844): anel de 3 mensagens em Game+0x4790.
void u3AddInfoMsg(CombatGameU3 &g, const std::string &msg);
// addGetNickMsg (0x17a98): formata (GuestCalls) e addInfoMsg.
void u3AddGetNickMsg(CombatGameU3 &g, int32_t nickIdx, U3GuestCalls &guest);
// checkQuestMonster (0x178a0): credito de abate p/ missao.
void u3CheckQuestMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
                         U3GuestCalls &guest);
// Mon_initMonster (0x1740c): renascer (setAction vai p/ GuestCalls).
void u3MonInitMonster(CombatGameU3 &g, CombatMonsterU3 &mon,
                      U3GuestCalls &guest);
// GameCanvas_gainExpProc (0x17adc): XP, level-up, pet.
void u3GainExpProc(CombatGameU3 &g, uint32_t exp, uint32_t flag,
                   U3GuestCalls &guest);
// GameCanvas_dropItem (0x16b7c): morte com drop.
void u3DropItem(CombatGameU3 &g, int32_t x, int32_t y, CombatMonsterU3 &mon,
                U3GuestCalls &guest, CombatRng &rng);
// checkMonsterBeaten (0x17470): retorna o ultimo retorno de heroHitProc.
int32_t u3CheckMonsterBeaten(CombatGameU3 &g, const uint8_t desc[7],
                             int32_t a1, int32_t a2, uint32_t a3,
                             U3GuestCalls &guest, CombatRng &rng);
// procMonster (0x18580): loop de retangulos + maquina de estados.
// Esqueleto fiel: fluxo completo, chamadas U4 via GuestCalls.
void u3ProcMonster(CombatGameU3 &g, U3GuestCalls &guest, CombatRng &rng);

}  // namespace destinia

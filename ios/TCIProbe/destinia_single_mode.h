#pragma once
// Fase 7, opcao (a) — Multi Mode desligado.
//
// O que este arquivo guarda (so constantes e funcoes puras, sem Unicorn,
// sem UIKit, para poder ser testado com g++):
//
// - Onde o login do Multi Mode vive no convidado: MenuCanvas_mKeyPressed
//   (0x227d9) entra em Menu.state == 8 (selecao de personagem do Multi) e,
//   ao confirmar um personagem com nivel != 0, chama Comm_setConType(0) +
//   Comm_init(0), escreve 58 bytes de payload e chama Comm_flush()
//   (0x0edd9) a partir de 0x22cc6. O Comm_flush() poe MMain.netState = 1 e
//   publica 111 bytes em Comm.pendingSendLen. No iPhone nada consome esse
//   pacote (nao existe CommManager Java nem socket: o host nunca chama
//   commCheck/procCommRead/procCommMsg e nao ha endereco nem timeout de
//   rede). Depois de 150 quadros (~9,4 s a 16 FPS) o MMain_run (0x1040c)
//   chama Menu_netProc(15, 0) e aparece o "Codigo de Erro = 15".
// - O que o host faz em vez disso: um hook de codigo no retorno daquele
//   BL (0x22cca, o `b 0x2280e` logo depois) desfaz o efeito do flush —
//   netState volta a 0, pendingSendLen volta a 0 — e devolve o jogador ao
//   menu principal (Menu.state = 1). Nenhuma funcao Comm_* e removida e
//   nenhum byte do codigo convidado e alterado: o caminho do menu so nao
//   chega a esperar rede. O jogo individual continua exatamente igual.
//
// Enderecos conferidos por readelf na libdestinia_jni.so (SHA256
// f12f1d20ab42646ef81df27516851acccb9fffe7be07a054db83890d992df7e9):
// Menu 0x83ac0 (532 bytes), MMain 0x73dc0, Comm 0x70b9c.
// Menu.state em Menu+0x9c (u32): 1 = menu principal, 8 = selecao Multi.
// MMain.netState em MMain+0x3920 (u16): 1 = aguardando rede.
// Comm.pendingSendLen em Comm+0x2f90 (u32).
//
// Chave de reserva: compilar com -DDESTINIA_NATIVE_SINGLE_MODE=0 (ou sem
// a flag e sem DESTINIA_SINGLE_MODE no ambiente) nao instala o hook e o
// jogo volta ao comportamento do build 35 (espera 150 quadros e erro 15).
#include <cstddef>
#include <cstdint>

namespace destinia {
namespace single_mode {

// Deslocamentos dentro da .so (somar a base da imagem, 0x10000000).
inline constexpr uint32_t kMenuOffset = 0x83ac0u;
inline constexpr uint32_t kMMainOffset = 0x73dc0u;
inline constexpr uint32_t kCommOffset = 0x70b9cu;

// Menu.state (u32) em Menu+0x9c.
inline constexpr uint32_t kMenuStateOffset = 0x9cu;
inline constexpr uint32_t kMenuStateMainMenu = 1u;
inline constexpr uint32_t kMenuStateMultiSelect = 8u;

// MMain.netState (u16) em MMain+0x3920.
inline constexpr uint32_t kMMainNetStateOffset = 0x3920u;

// Comm.pendingSendLen (u32) em Comm+0x2f90.
inline constexpr uint32_t kCommPendingSendLenOffset = 0x2f90u;

// O login do Multi chama Comm_flush() a partir de 0x22cc6 e volta para
// 0x22cca. Nenhum outro desvio do binario aponta para 0x22cca (so o
// retorno desse BL chega la).
inline constexpr uint32_t kLoginFlushCallSite = 0x22cc6u;
inline constexpr uint32_t kLoginFlushReturnSite = 0x22ccau;

// 6 bytes a partir de 0x22cc6: BL Comm_flush + B de saida da funcao.
// Lidos da .so; se a biblioteca mudar, o hook nao instala (falha alta).
inline constexpr uint8_t kLoginSiteBytes[6] = {
    0xec, 0xf7, 0x87, 0xf8, 0xa0, 0xe5};

inline bool validateLoginSite(const uint8_t *bytes, std::size_t size) {
    if (!bytes || size < sizeof(kLoginSiteBytes)) return false;
    for (std::size_t i = 0; i < sizeof(kLoginSiteBytes); ++i) {
        if (bytes[i] != kLoginSiteBytes[i]) return false;
    }
    return true;
}

// So desfaz o login quando o jogo esta na selecao do Multi (estado 8) e
// o flush acabou de por a espera de rede (netState 1). Qualquer outro
// estado passa direto, sem tocar na memoria do convidado.
inline bool shouldUndoLogin(uint32_t menuState, uint16_t netState) {
    return menuState == kMenuStateMultiSelect && netState == 1u;
}

}  // namespace single_mode
}  // namespace destinia

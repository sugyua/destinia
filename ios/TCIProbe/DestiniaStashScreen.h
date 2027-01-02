#pragma once
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

#include "destinia_stash.h"

// Build 69: tela BAU COMPARTILHADO (48 slots, regra do PC), visual
// Gamevil igual as telas 64-68. A tela nao toca arquivo nem memoria
// ARM: recebe o estado pronto do runtime (applyState, na thread
// principal) e pede a transferencia pelo transferHandler com
// confirmacao em 2 toques; quem executa a transacao segura (backup
// antes, sidecar atomico, SaveGame original) e o runtime, na fila
// do jogo, e devolve o estado relido + mensagem. A tela fica aberta
// p/ varias transferencias; VOLTAR fecha (jogo pausado enquanto
// aberta, igual as outras telas).
@interface DestiniaStashScreen : UIViewController <DestiniaNativeScreen>
// Estado novo + mensagem do resultado (vazia = sem mensagem).
// Chamar na thread principal; tambem destrava a transferencia.
- (void)applyState:(const destinia_stash::State &)state
           message:(NSString *)message
                ok:(BOOL)ok;
// deposit=YES: indice na mochila; deposit=NO: indice no bau.
@property(nonatomic, copy, nullable) void (^transferHandler)(BOOL deposit,
                                                             int index);
@end

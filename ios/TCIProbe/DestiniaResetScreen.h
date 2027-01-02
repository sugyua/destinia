#pragma once
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

#include "destinia_reset.h"

// Build 70: tela SANTUARIO DO PODER (reset de atributos e
// habilidades, 5.000 G cada, regra do PC), visual Gamevil igual
// as telas 64-69. A tela nao toca memoria ARM nem ouro: recebe o
// estado pronto do runtime (applyState, thread principal) e pede
// o reset pelo resetHandler com confirmacao em 2 toques mostrando
// custo e o que volta; quem executa a transacao segura (snapshot
// da build 64 antes, escrita original, cobranca conferida,
// rollback em falha) e o runtime, na fila do jogo.
@interface DestiniaResetScreen : UIViewController <DestiniaNativeScreen>
- (void)applyState:(const destinia_reset::State &)state
           message:(NSString *)message
                ok:(BOOL)ok;
// kind 0 = atributos, 1 = habilidades.
@property(nonatomic, copy, nullable) void (^resetHandler)(int kind);
@end

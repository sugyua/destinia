#pragma once
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

#include "destinia_bounty.h"

// Build 71: tela MURAL DE CONTRATOS (bounties diarias, regra do
// PC), visual Gamevil igual as telas 64-70. A tela nao toca
// memoria ARM nem ouro: recebe o estado pronto do runtime
// (applyState, thread principal) e pede o resgate pelo
// claimHandler com confirmacao em 2 toques mostrando a
// recompensa; quem executa a transacao segura (sidecar gravado
// antes de creditar, setMyGold conferido, SaveGame original,
// rollback em falha) e o runtime, na fila do jogo.
@interface DestiniaBountyScreen : UIViewController <DestiniaNativeScreen>
- (void)applyState:(const destinia_bounty::State &)state
           message:(NSString *)message
                ok:(BOOL)ok;
// index 0-2 = contrato do dia.
@property(nonatomic, copy, nullable) void (^claimHandler)(int index);
@end

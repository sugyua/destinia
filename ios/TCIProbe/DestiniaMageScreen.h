#pragma once
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

#include "destinia_mage.h"

// Build 72: tela MAGO (classe nova, item 10 de 10), visual
// Gamevil igual as telas 64-71. A tela nao toca memoria ARM:
// recebe o estado pronto do runtime (applyState, thread
// principal) e pede consagrar/desfazer pelo actionHandler com
// confirmacao em 2 toques mostrando o que muda; quem executa a
// transacao segura (snapshot da build 64, sidecar atomico,
// escrita original de atributos/habilidades, SaveGame original,
// rollback em falha) e o runtime, na fila do jogo.
@interface DestiniaMageScreen : UIViewController <DestiniaNativeScreen>
- (void)applyState:(const destinia_mage::State &)state
           message:(NSString *)message
                ok:(BOOL)ok;
// kind 0 = consagrar Mago, 1 = desfazer (volta ao perfil base).
@property(nonatomic, copy, nullable) void (^actionHandler)(int kind);
@end

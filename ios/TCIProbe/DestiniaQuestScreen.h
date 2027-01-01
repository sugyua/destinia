#pragma once
// Tela do rastreador de missao (build 66), no visual de atualizacao
// oficial da Gamevil (diretriz do Marcio, 01/01/2027): fonte
// pixelada, caixa escura com moldura dourada, titulo laranja,
// pergaminho pixel — mesmo padrao das telas BACKUP DO SAVE (64) e
// AUTO-POCAO (65), via DestiniaPixelUI. Mora na mesma fileira de
// botoes que ja existia (botao MISSAO ao lado de POCAO) e pausa o
// jogo igual as outras telas nativas.
//
// So liga/desliga (persistido em NSUserDefaults, chave em
// destinia_quest_tracker.h; padrao ligado). A caixa no HUD mostra
// a missao original ativa (titulo + objetivo/progresso) lida da
// memoria do jogo pelo runtime, so leitura, sem tocar no save.
// changedHandler avisa o app p/ aplicar na hora.
#import <UIKit/UIKit.h>

#import "DestiniaScreens.h"

@interface DestiniaQuestScreen : UIViewController <DestiniaNativeScreen>
@property (nonatomic, copy, nullable) void (^changedHandler)(void);
@end

// Config atual (padrao: ligado). Usado pelo app na abertura e ao
// fechar a tela p/ aplicar no runtime.
BOOL DestiniaQuestTrackerLoadEnabled(void);

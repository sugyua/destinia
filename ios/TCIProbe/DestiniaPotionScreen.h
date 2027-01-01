#pragma once
// Tela da auto-pocao (build 65), no visual de atualizacao oficial da
// Gamevil (diretriz do Marcio, 01/01/2027): fonte pixelada, caixa
// escura com moldura dourada, titulo laranja, texto branco/cinza e
// frascos pixel vermelho/azul na paleta original — mesmo padrao da
// tela BACKUP DO SAVE (build 64), via DestiniaPixelUI. Nada de UI
// moderna de celular: a tela mora na mesma fileira de botoes que ja
// existia (botao POCAO ao lado de DADOS/PERFIL/RELATORIO/AJUSTES/
// SAVE) e pausa o jogo igual as outras telas nativas.
//
// O que ajusta (persistido em NSUserDefaults, chaves em
// destinia_autopotion.h): ligado/desligado e os limiares de PV
// (padrao abaixo de 35%) e PM (padrao abaixo de 25%), de 5 em 5.
// O uso em si e o caminho original do jogo (runtime); aqui so a
// configuracao. changedHandler avisa o app p/ aplicar na hora.
#import <UIKit/UIKit.h>

#import "DestiniaScreens.h"

@interface DestiniaPotionScreen : UIViewController <DestiniaNativeScreen>
@property (nonatomic, copy, nullable) void (^changedHandler)(void);
@end

// Config atual (padroes: ligado, PV 35, PM 25). Usado pelo app na
// abertura e ao fechar a tela p/ aplicar no runtime.
void DestiniaAutoPotionLoadConfig(BOOL *enabled, NSInteger *hpThreshold,
                                  NSInteger *mpThreshold);

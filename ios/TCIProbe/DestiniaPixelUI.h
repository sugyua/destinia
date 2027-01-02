#pragma once
// Visual de atualizacao oficial da Gamevil (diretriz do Marcio,
// 01/01/2027), compartilhado pelas telas novas a partir da build 64
// (BACKUP DO SAVE) e 65 (AUTO-POCAO): fonte pixelada 5x7 desenhada em
// codigo (destinia_pixel_font.h, a mesma do aviso no framebuffer),
// caixas escuras com moldura dourada dupla e cantos marcados, titulo
// laranja, texto branco/cinza e icones pixel na paleta original.
// Nada de fonte do sistema, canto arredondado ou controle moderno.
#import <UIKit/UIKit.h>

UIColor *DestiniaGold(void);
UIColor *DestiniaOrange(void);
UIColor *DestiniaPanelFill(void);
UIColor *DestiniaBoxFill(void);
UIColor *DestiniaBoxFillHot(void);
UIColor *DestiniaInnerLine(void);
UIColor *DestiniaTextWhite(void);
UIColor *DestiniaTextGray(void);
UIColor *DestiniaPotionRed(void);
UIColor *DestiniaPotionBlue(void);

// Texto pixelado com sombra, escala inteira (pixel sempre quadrado).
UIImage *DestiniaPixelTextImage(NSString *text, UIColor *color,
                                NSInteger scale);
UIImageView *DestiniaPixelLabel(NSString *text, UIColor *color,
                                NSInteger scale);
CGFloat DestiniaPixelTextWidth(NSString *text, NSInteger scale);

// Icones pixel 14x14 na paleta original.
UIImage *DestiniaPixelIcon(NSArray<NSString *> *rows, NSInteger scale);
NSArray<NSString *> *DestiniaIconFloppy(void);
NSArray<NSString *> *DestiniaIconExport(void);
NSArray<NSString *> *DestiniaIconImport(void);
NSArray<NSString *> *DestiniaIconRestore(void);
NSArray<NSString *> *DestiniaIconClose(void);
// Frasco de pocao (build 65): vermelho = PV, azul = PM.
NSArray<NSString *> *DestiniaIconPotionRed(void);
NSArray<NSString *> *DestiniaIconPotionBlue(void);
// Pergaminho de missao (build 66): rolo dourado, folha clara, tinta.
NSArray<NSString *> *DestiniaIconScroll(void);
// Portal de teleporte (build 67): anel dourado, vortice roxo/azul.
NSArray<NSString *> *DestiniaIconPortal(void);
// Livro do catalogo/codex (build 68): capa dourada, marcador vermelho.
NSArray<NSString *> *DestiniaIconBook(void);
// Bau compartilhado (build 69): madeira, ferragens douradas, fechadura.
NSArray<NSString *> *DestiniaIconChest(void);
// Pergaminho de reset (build 70): folha creme, seta circular laranja.
NSArray<NSString *> *DestiniaIconReset(void);
// Mural de contratos (build 71): quadro de madeira, pergaminho
// pregado e moeda de ouro da recompensa.
NSArray<NSString *> *DestiniaIconBounty(void);
// Retrato do Mago (build 72): chapeu pontudo roxo, barba branca,
// cajado com orbe azul — pixel no estilo dos retratos originais.
NSArray<NSString *> *DestiniaIconMage(void);

// Caixa escura com moldura dourada dupla e cantos marcados, como as
// janelas de menu do jogo. Sem canto arredondado.
@interface DestiniaGameBox : UIView
@property (nonatomic, assign) BOOL hot; // destaque (toque/confirmacao)
@end

// Botao-caixa: fundo escuro, borda dourada, icone pixel + texto pixel.
// Toque acende a borda em laranja, como o cursor do menu do jogo.
@interface DestiniaGameButton : UIControl
@property (nonatomic, strong) UIImageView *iconView;
@property (nonatomic, strong) UIImageView *textView;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, assign) NSInteger textScale;
- (instancetype)initWithTitle:(NSString *)title
                         icon:(NSArray<NSString *> *)icon
                    textScale:(NSInteger)scale;
- (void)setTitle:(NSString *)title color:(UIColor *)color;
@end

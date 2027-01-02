#import "DestiniaPixelUI.h"

#include "destinia_pixel_font.h"

#import <QuartzCore/QuartzCore.h>

// Implementacao do visual Gamevil compartilhado (builds 64/65): tudo
// desenhado em pixel, sem fonte do sistema e sem canto arredondado.

#pragma mark - Paleta e fonte pixelada

UIColor *DestiniaGold(void) {
    return [UIColor colorWithRed:0.85 green:0.62 blue:0.18 alpha:1];
}
UIColor *DestiniaOrange(void) {
    return [UIColor colorWithRed:0.98 green:0.55 blue:0.12 alpha:1];
}
UIColor *DestiniaPanelFill(void) {
    return [UIColor colorWithRed:0.09 green:0.07 blue:0.04 alpha:1];
}
UIColor *DestiniaBoxFill(void) {
    return [UIColor colorWithRed:0.13 green:0.10 blue:0.05 alpha:1];
}
UIColor *DestiniaBoxFillHot(void) {
    return [UIColor colorWithRed:0.23 green:0.16 blue:0.07 alpha:1];
}
UIColor *DestiniaInnerLine(void) {
    return [UIColor colorWithRed:0.35 green:0.26 blue:0.10 alpha:1];
}
UIColor *DestiniaTextWhite(void) {
    return [UIColor colorWithRed:0.96 green:0.94 blue:0.88 alpha:1];
}
UIColor *DestiniaTextGray(void) {
    return [UIColor colorWithRed:0.62 green:0.60 blue:0.55 alpha:1];
}

// Desenha o texto na fonte pixelada, com sombra escura de 1 pixel (como
// o texto do jogo sobre o mundo). Escala inteira: pixel sempre quadrado.
UIImage *DestiniaPixelTextImage(NSString *text, UIColor *color,
                                       NSInteger scale) {
    NSString *upper = [text uppercaseString];
    const NSInteger charW = 6; // 5 de glifo + 1 de respiro
    const NSInteger width =
        MAX(1, (NSInteger)upper.length * charW - 1) * scale;
    const NSInteger height = 7 * scale;
    UIGraphicsBeginImageContextWithOptions(
        CGSizeMake(width + scale, height + scale), NO, 1.0);
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
    for (int pass = 0; pass < 2; ++pass) {
        UIColor *fill = pass == 0
            ? [UIColor colorWithRed:0 green:0 blue:0 alpha:0.85]
            : color;
        [fill setFill];
        const NSInteger offset = pass == 0 ? scale : 0;
        for (NSUInteger i = 0; i < upper.length; ++i) {
            unichar c = [upper characterAtIndex:i];
            const destinia_pixel::Glyph *glyph =
                destinia_pixel::glyphFor(c < 128 ? (char)c : ' ');
            if (!glyph) continue;
            for (int row = 0; row < 7; ++row) {
                const char *line = glyph->rows[static_cast<size_t>(row)];
                for (int col = 0; col < 5; ++col) {
                    if (line[col] != '#') continue;
                    CGContextFillRect(ctx, CGRectMake(
                        ((NSInteger)i * charW + col) * scale + offset,
                        row * scale + offset, scale, scale));
                }
            }
        }
    }
    UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return image;
}

UIImageView *DestiniaPixelLabel(NSString *text, UIColor *color,
                                       NSInteger scale) {
    UIImageView *view =
        [[UIImageView alloc] initWithImage:DestiniaPixelTextImage(text, color, scale)];
    view.layer.magnificationFilter = kCAFilterNearest;
    view.contentMode = UIViewContentModeTopLeft;
    view.isAccessibilityElement = YES;
    view.accessibilityLabel = text;
    return view;
}

// Largura em pontos de um texto pixelado na escala dada.
CGFloat DestiniaPixelTextWidth(NSString *text, NSInteger scale) {
    return (MAX(1, (NSInteger)text.length * 6 - 1) + 1) * scale;
}


UIColor *DestiniaPotionRed(void) {
    return [UIColor colorWithRed:0.85 green:0.25 blue:0.18 alpha:1];
}
UIColor *DestiniaPotionBlue(void) {
    return [UIColor colorWithRed:0.20 green:0.45 blue:0.95 alpha:1];
}

#pragma mark - Icones pixel (paleta original)

UIImage *DestiniaPixelIcon(NSArray<NSString *> *rows, NSInteger scale) {
    const NSUInteger h = rows.count;
    const NSUInteger w = h ? rows[0].length : 0;
    UIGraphicsBeginImageContextWithOptions(
        CGSizeMake(w * scale, h * scale), NO, 1.0);
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
    NSDictionary<NSString *, UIColor *> *palette = @{
        @"G": DestiniaGold(),
        @"O": DestiniaOrange(),
        @"W": DestiniaTextWhite(),
        @"g": DestiniaTextGray(),
        @"D": [UIColor colorWithRed:0.16 green:0.12 blue:0.06 alpha:1],
        @"R": DestiniaPotionRed(),
        @"r": [UIColor colorWithRed:0.55 green:0.13 blue:0.10 alpha:1],
        @"B": DestiniaPotionBlue(),
        @"b": [UIColor colorWithRed:0.10 green:0.25 blue:0.55 alpha:1],
        @"Y": [UIColor colorWithRed:0.98 green:0.85 blue:0.35 alpha:1],
        @"P": [UIColor colorWithRed:0.56 green:0.28 blue:0.78 alpha:1],
        @"p": [UIColor colorWithRed:0.32 green:0.16 blue:0.50 alpha:1],
        @"S": [UIColor colorWithRed:0.92 green:0.72 blue:0.52 alpha:1],
    };
    for (NSUInteger y = 0; y < h; ++y) {
        for (NSUInteger x = 0; x < rows[y].length; ++x) {
            NSString *key = [rows[y] substringWithRange:NSMakeRange(x, 1)];
            UIColor *color = palette[key];
            if (!color) continue;
            [color setFill];
            CGContextFillRect(ctx, CGRectMake(x * scale, y * scale,
                                              scale, scale));
        }
    }
    UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    return image;
}

// Disquete (guardar), caixa com seta p/ cima (exportar), caixa com seta
// p/ baixo (importar), relogio com seta (restaurar), X (fechar).
NSArray<NSString *> *DestiniaIconFloppy(void) {
    return @[
        @"GGGGGGGGGGGG..",
        @"GWWWWWWWWGGG..",
        @"GWDDDDDDWG.G..",
        @"GWDDDDDDWGG...",
        @"GWDDDDDDWG....",
        @"GWWWWWWWWG....",
        @"GGGGGGGGGGG...",
        @"GGWWWWWWWG....",
        @"GGWgggggWG....",
        @"GGWgggggWG....",
        @"GGWgggggWG....",
        @"GGWWWWWWWG....",
        @"GGGGGGGGGG....",
        @"..............",
    ];
}
NSArray<NSString *> *DestiniaIconExport(void) {
    return @[
        @".....OO.......",
        @"....OOOO......",
        @"...OOOOOO.....",
        @"..OO.OO.OO....",
        @".....OO.......",
        @".....OO.......",
        @".....OO.......",
        @"GGGGGGGGGGGG..",
        @"G..........G..",
        @"G..WWWWWW..G..",
        @"G..........G..",
        @"GGGGGGGGGGGG..",
        @"..............",
        @"..............",
    ];
}
NSArray<NSString *> *DestiniaIconImport(void) {
    return @[
        @".....OO.......",
        @".....OO.......",
        @".....OO.......",
        @".....OO.......",
        @"..OO.OO.OO....",
        @"...OOOOOO.....",
        @"....OOOO......",
        @".....OO.......",
        @"GGGGGGGGGGGG..",
        @"G..........G..",
        @"G..WWWWWW..G..",
        @"G..........G..",
        @"GGGGGGGGGGGG..",
        @"..............",
    ];
}
NSArray<NSString *> *DestiniaIconRestore(void) {
    return @[
        @"....GGGGG.....",
        @"..GG.....GG...",
        @".G....O....G..",
        @".G....O.....O.",
        @"G.....O......O",
        @"G.....OOOO...O",
        @"G............O",
        @".G..........G.",
        @".G.........G..",
        @"..GG.....GG...",
        @"....GGGGG.....",
        @"..............",
        @"..............",
        @"..............",
    ];
}
NSArray<NSString *> *DestiniaIconClose(void) {
    return @[
        @"GGGGGGGGGGGG..",
        @"G..........G..",
        @"G.RR....RR.G..",
        @"G..RR..RR..G..",
        @"G...RRRR...G..",
        @"G....RR....G..",
        @"G...RRRR...G..",
        @"G..RR..RR..G..",
        @"G.RR....RR.G..",
        @"G..........G..",
        @"GGGGGGGGGGGG..",
        @"..............",
        @"..............",
        @"..............",
    ];
}


// Frasco de pocao: gargalo dourado, corpo redondo com brilho branco e
// liquido vermelho (PV) ou azul (PM), como os icones de pocao do jogo.
static NSArray<NSString *> *DestiniaIconPotion(NSString *body,
                                               NSString *dark) {
    NSArray<NSString *> *rows = @[
        @".....GGGG.....",
        @".....GDDG.....",
        @"......GG......",
        @".....GWWG.....",
        @"....GXXXXG....",
        @"...GXXWXXXG...",
        @"..GXXWXXXXXG..",
        @"..GXXXXXXXXG..",
        @"..GXXXXXXXXG..",
        @"..GxxxxxxxxG..",
        @"...GxxxxxxG...",
        @"....GGGGGG....",
        @"..............",
        @"..............",
    ];
    NSMutableArray<NSString *> *out = [NSMutableArray array];
    for (NSString *row in rows) {
        NSString *r = [row stringByReplacingOccurrencesOfString:@"X"
                                                     withString:body];
        r = [r stringByReplacingOccurrencesOfString:@"x" withString:dark];
        [out addObject:r];
    }
    return out;
}
NSArray<NSString *> *DestiniaIconPotionRed(void) {
    return DestiniaIconPotion(@"R", @"r");
}
NSArray<NSString *> *DestiniaIconPotionBlue(void) {
    return DestiniaIconPotion(@"B", @"b");
}

// Pergaminho de missao: rolos dourados em cima/baixo, folha clara
// com linhas de tinta e selo laranja, como o icone de quest do jogo.
NSArray<NSString *> *DestiniaIconScroll(void) {
    return @[
        @".GGGGGGGGGGG..",
        @"GYYYYYYYYYYYG.",
        @".YDDDDDDD.Y...",
        @".Y.......Y....",
        @".YDDDDD..Y....",
        @".Y.......Y....",
        @".YDDDDDD.Y....",
        @".Y.......Y....",
        @".YDDDD...YOO..",
        @".Y.......YOO..",
        @"GYYYYYYYYYYYG.",
        @".GGGGGGGGGGG..",
        @"..............",
        @"..............",
    ];
}

// Portal (build 67, desenho do Codex pelo Maestro): anel dourado com
// vortice roxo/azul e brilho branco, paleta original.
NSArray<NSString *> *DestiniaIconPortal(void) {
    return @[
        @"......W.......",
        @"....GGYWGG....",
        @"...GYPPPPYG...",
        @"..GYPPbbPPYG..",
        @"..GPPbBWbPPG..",
        @".OGPbBPbbPbGO.",
        @".OGPbbPPbPbGO.",
        @".OGPbPbbBPbGO.",
        @".OGPbbBWbPbGO.",
        @"..GPPbbbPPYG..",
        @"..OGYPPPPYG...",
        @"...OGYYYYG....",
        @"....DGGGGD....",
        @"..DGGGDDGGGD.."
    ];
}

// Bau compartilhado (build 69): tampa abaulada de madeira com
// ferragens douradas e fechadura, na paleta original.
NSArray<NSString *> *DestiniaIconChest(void) {
    return @[
        @"..............",
        @"...DDDDDDDD...",
        @"..DrrrrrrrrD..",
        @".DrrOrrrrOrrD.",
        @".DrrrrrrrrrrD.",
        @"DGGGGGGGGGGGGD",
        @"DrrrrrGGrrrrrD",
        @"DrrrrrGYYGrrrD",
        @"DrrrrrGDDGrrrD",
        @"DrrrrrGGrrrrrD",
        @"DrrOrrrrrrOrrD",
        @"DrrrrrrrrrrrrD",
        @".DDDDDDDDDDDD.",
        @"..............",
    ];
}

NSArray<NSString *> *DestiniaIconReset(void) {
    return @[
        @".GGGGGGGGGGG..",
        @"GYYYYYYYYYYYG.",
        @".Y...OOO..Y...",
        @".Y..O...O.Y...",
        @".Y.O.....OY...",
        @".Y.O..OO..Y...",
        @".Y.O.O....Y...",
        @".Y..O...O.Y...",
        @".Y...OOO..Y...",
        @".Y........Y...",
        @"GYYYYYYYYYYYG.",
        @".GGGGGGGGGGG..",
        @"..............",
        @"..............",
    ];
}

// Mural de contratos (build 71): quadro de madeira escura com
// moldura dourada, pergaminho creme pregado (pino vermelho),
// linhas de tinta e moeda de ouro no canto da recompensa.
NSArray<NSString *> *DestiniaIconBounty(void) {
    return @[
        @"DDDDDDDDDDDDDD",
        @"DGGGGGGGGGGGGD",
        @"DG..........GD",
        @"DG..RYYYY...GD",
        @"DG..YYYYYY..GD",
        @"DG..YDDDDY..GD",
        @"DG..YYYYYY..GD",
        @"DG..YDDDYY..GD",
        @"DG..YYYYYY..GD",
        @"DG...YYYY.GGGD",
        @"DG.......GYYGD",
        @"DG.......GYOGD",
        @"DGGGGGGGGGGGGD",
        @"DDDDDDDDDDDDDD",
    ];
}

// Retrato do Mago (build 72): chapeu pontudo roxo com faixa
// dourada, rosto, barba branca longa e cajado com orbe azul.
NSArray<NSString *> *DestiniaIconMage(void) {
    return @[
        @".....pp....B..",
        @"....pppp..BBB.",
        @"....pPPp.BYBB.",
        @"...pPPPPp.BBB.",
        @"..pPPPPPPp.B..",
        @".ppppppppppGD.",
        @"..SSSSSS...GD.",
        @"..SDSSDS...GD.",
        @"..SSSSSS...GD.",
        @".WWWWWWWW..GD.",
        @".WWWWWWWW..GD.",
        @"..WWWWWW...GD.",
        @"..pWWWWp...GD.",
        @".pp....pp..GD.",
    ];
}

#pragma mark - Caixa com moldura e botao do jogo

// Caixa escura com moldura dourada dupla e cantos marcados, como as
// janelas de menu do jogo. Sem canto arredondado.
@implementation DestiniaGameBox
- (void)setHot:(BOOL)hot {
    _hot = hot;
    [self setNeedsDisplay];
}
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    [DestiniaPanelFill() setFill];
    CGContextFillRect(ctx, rect);
    UIColor *border = self.hot ? DestiniaOrange() : DestiniaGold();
    [border setStroke];
    CGContextSetLineWidth(ctx, 2);
    CGContextStrokeRect(ctx, CGRectInset(rect, 1, 1));
    [DestiniaInnerLine() setStroke];
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokeRect(ctx, CGRectInset(rect, 4.5, 4.5));
    // Cantos: quadradinhos dourados, marca das molduras do jogo.
    [border setFill];
    const CGFloat s = 5;
    CGContextFillRect(ctx, CGRectMake(0, 0, s, s));
    CGContextFillRect(ctx, CGRectMake(rect.size.width - s, 0, s, s));
    CGContextFillRect(ctx, CGRectMake(0, rect.size.height - s, s, s));
    CGContextFillRect(ctx, CGRectMake(rect.size.width - s,
                                      rect.size.height - s, s, s));
}
@end

// Botao-caixa: fundo escuro, borda dourada, icone pixel + texto pixel.
// Toque acende a borda em laranja, como o cursor do menu do jogo.
@implementation DestiniaGameButton {
    NSArray<NSString *> *_iconRows;
    UIColor *_titleColor;
}
- (instancetype)initWithTitle:(NSString *)title
                         icon:(NSArray<NSString *> *)icon
                    textScale:(NSInteger)scale {
    if ((self = [super initWithFrame:CGRectZero])) {
        _iconRows = icon;
        _textScale = scale;
        _titleColor = DestiniaTextWhite();
        self.backgroundColor = [UIColor clearColor];
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitButton;
        if (icon) {
            _iconView = [[UIImageView alloc]
                initWithImage:DestiniaPixelIcon(icon, 2)];
            _iconView.layer.magnificationFilter = kCAFilterNearest;
            _iconView.contentMode = UIViewContentModeTopLeft;
            [self addSubview:_iconView];
        }
        [self setTitle:title color:_titleColor];
    }
    return self;
}
- (void)setTitle:(NSString *)title color:(UIColor *)color {
    _title = [title copy];
    _titleColor = color;
    [_textView removeFromSuperview];
    _textView = DestiniaPixelLabel(title, color, _textScale);
    [self addSubview:_textView];
    self.accessibilityLabel = title;
    [self setNeedsLayout];
}
- (void)setHighlighted:(BOOL)highlighted {
    [super setHighlighted:highlighted];
    [self setNeedsDisplay];
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    self.alpha = enabled ? 1.0 : 0.45;
    [self setNeedsDisplay];
}
- (void)layoutSubviews {
    [super layoutSubviews];
    const CGFloat iconW = _iconView ? 30 : 0;
    const CGFloat textW = DestiniaPixelTextWidth(_title, _textScale);
    const CGFloat totalW = iconW + (iconW ? 8 : 0) + textW;
    CGFloat x = MAX(8, (self.bounds.size.width - totalW) / 2);
    if (_iconView) {
        _iconView.frame = CGRectMake(x, (self.bounds.size.height - 28) / 2,
                                     28, 28);
        x += iconW + 8;
    }
    _textView.frame = CGRectMake(
        x, (self.bounds.size.height - 8 * _textScale) / 2, textW,
        8 * _textScale);
}
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    [(self.highlighted ? DestiniaBoxFillHot() : DestiniaBoxFill()) setFill];
    CGContextFillRect(ctx, rect);
    [(self.highlighted ? DestiniaOrange() : DestiniaGold()) setStroke];
    CGContextSetLineWidth(ctx, 2);
    CGContextStrokeRect(ctx, CGRectInset(rect, 1, 1));
    [DestiniaInnerLine() setStroke];
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokeRect(ctx, CGRectInset(rect, 4.5, 4.5));
}
@end

// Livro do catalogo/codex (build 68).
NSArray<NSString *> *DestiniaIconBook(void) {
    return @[@"..............",
             @"...DDDDDDDDD..",
             @"..DGGGGGGGGGD.",
             @".DGWWWWWWWWGD.",
             @".DGggggggggGD.",
             @".DGGGGGGGGGGD.",
             @".DGDYYYYYYDGD.",
             @".DGDYDDDDYDGD.",
             @".DGDYDGGDYDGD.",
             @".DGDYDDDDYDGD.",
             @".DGDYYYYYYDGD.",
             @".DGGGGGRRGGGD.",
             @"..DDDDDRRDDDD.",
             @".......R......"];
}

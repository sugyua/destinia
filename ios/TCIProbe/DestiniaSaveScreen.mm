#import "DestiniaSaveScreen.h"
#import "DestiniaBuildInfo.h"
#import "DestiniaCrashLog.h"

#include "destinia_save_backup.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

// Implementacao da tela de backup do save (build 64). Visual Gamevil:
// tudo desenhado em pixel (fonte 5x7 propria, icones 14x14, molduras
// retas douradas sobre caixa escura), sem fonte do sistema, sem canto
// arredondado e sem controle moderno. A unica folha do sistema e a de
// compartilhar/escolher arquivo do iOS, que e o caminho oficial para
// exportar/importar arquivo.

#pragma mark - Paleta e fonte pixelada

static UIColor *DestiniaGold(void) {
    return [UIColor colorWithRed:0.85 green:0.62 blue:0.18 alpha:1];
}
static UIColor *DestiniaOrange(void) {
    return [UIColor colorWithRed:0.98 green:0.55 blue:0.12 alpha:1];
}
static UIColor *DestiniaPanelFill(void) {
    return [UIColor colorWithRed:0.09 green:0.07 blue:0.04 alpha:1];
}
static UIColor *DestiniaBoxFill(void) {
    return [UIColor colorWithRed:0.13 green:0.10 blue:0.05 alpha:1];
}
static UIColor *DestiniaBoxFillHot(void) {
    return [UIColor colorWithRed:0.23 green:0.16 blue:0.07 alpha:1];
}
static UIColor *DestiniaInnerLine(void) {
    return [UIColor colorWithRed:0.35 green:0.26 blue:0.10 alpha:1];
}
static UIColor *DestiniaTextWhite(void) {
    return [UIColor colorWithRed:0.96 green:0.94 blue:0.88 alpha:1];
}
static UIColor *DestiniaTextGray(void) {
    return [UIColor colorWithRed:0.62 green:0.60 blue:0.55 alpha:1];
}

// Fonte pixelada 5x7 (maiusculas, numeros e pontuacao). Cada glifo sao
// 7 linhas de 5 colunas; '#' e pixel aceso. Texto sempre em maiusculas
// sem acento, como nas telas do jogo.
static const std::map<char, std::vector<const char *>> &DestiniaPixelFont() {
    static const std::map<char, std::vector<const char *>> font = {
        {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
        {'C', {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
        {'D', {"###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."}},
        {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
        {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
        {'G', {".####", "#....", "#....", "#.###", "#...#", "#...#", ".###."}},
        {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
        {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
        {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
        {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
        {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
        {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
        {'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
        {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
        {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
        {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
        {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
        {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
        {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
        {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
        {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
        {'X', {"#...#", ".#.#.", "..#..", "..#..", "..#..", ".#.#.", "#...#"}},
        {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
        {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
        {'0', {".###.", "#..##", "#.#.#", "##..#", "#...#", "#...#", ".###."}},
        {'1', {"..#..", ".##..", "#.#..", "..#..", "..#..", "..#..", ".###."}},
        {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
        {'3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
        {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
        {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
        {'6', {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."}},
        {'7', {"#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#.."}},
        {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
        {'9', {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."}},
        {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
        {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
        {',', {".....", ".....", ".....", ".....", ".##..", ".##..", ".#..."}},
        {':', {".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."}},
        {';', {".....", ".##..", ".##..", ".....", ".##..", ".##..", ".#..."}},
        {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
        {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
        {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
        {'/', {"....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."}},
        {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
        {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
        {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
        {'%', {"##..#", "##.#.", "....#", "...#.", "..#..", ".#.##", "#..##"}},
        {'\'', {"..#..", "..#..", ".#...", ".....", ".....", ".....", "....."}},
        {'"', {".#.#.", ".#.#.", ".#.#.", ".....", ".....", ".....", "....."}},
        {'<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
        {'>', {".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."}},
        {'=', {".....", ".....", "#####", ".....", "#####", ".....", "....."}},
        {'*', {".....", "#.#.#", ".###.", "#####", ".###.", "#.#.#", "....."}},
        {'#', {".#.#.", ".#.#.", "#####", ".#.#.", "#####", ".#.#.", ".#.#."}},
        {'_', {".....", ".....", ".....", ".....", ".....", ".....", "#####"}},
    };
    return font;
}

// Desenha o texto na fonte pixelada, com sombra escura de 1 pixel (como
// o texto do jogo sobre o mundo). Escala inteira: pixel sempre quadrado.
static UIImage *DestiniaPixelTextImage(NSString *text, UIColor *color,
                                       NSInteger scale) {
    NSString *upper = [text uppercaseString];
    const auto &font = DestiniaPixelFont();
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
            auto it = font.find(c < 128 ? (char)c : ' ');
            if (it == font.end()) it = font.find(' ');
            for (int row = 0; row < 7; ++row) {
                const char *line = it->second[row];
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

static UIImageView *DestiniaPixelLabel(NSString *text, UIColor *color,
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
static CGFloat DestiniaPixelTextWidth(NSString *text, NSInteger scale) {
    return (MAX(1, (NSInteger)text.length * 6 - 1) + 1) * scale;
}

#pragma mark - Icones pixel (paleta original)

static UIImage *DestiniaPixelIcon(NSArray<NSString *> *rows, NSInteger scale) {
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
        @"R": [UIColor colorWithRed:0.85 green:0.25 blue:0.18 alpha:1],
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
static NSArray<NSString *> *DestiniaIconFloppy(void) {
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
static NSArray<NSString *> *DestiniaIconExport(void) {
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
static NSArray<NSString *> *DestiniaIconImport(void) {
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
static NSArray<NSString *> *DestiniaIconRestore(void) {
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
static NSArray<NSString *> *DestiniaIconClose(void) {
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

#pragma mark - Caixa com moldura e botao do jogo

// Caixa escura com moldura dourada dupla e cantos marcados, como as
// janelas de menu do jogo. Sem canto arredondado.
@interface DestiniaGameBox : UIView
@property (nonatomic, assign) BOOL hot; // destaque (toque/confirmacao)
@end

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

#pragma mark - Pasta do save e carimbos

static std::filesystem::path DestiniaSaveDirectory(void) {
    NSString *home = NSHomeDirectory();
    return std::filesystem::path([home fileSystemRepresentation]) /
           "Documents" / "Destinia";
}

static NSString *DestiniaStampNow(void) {
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    formatter.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    formatter.dateFormat = @"yyyyMMdd-HHmmss";
    return [formatter stringFromDate:[NSDate date]];
}

// "20270101-195943" -> "01/01/2027 19:59"
static NSString *DestiniaDisplayStamp(NSString *filename) {
    if (filename.length < 15) return filename;
    NSString *date = [filename substringToIndex:8];
    NSString *time = [filename substringWithRange:NSMakeRange(9, 6)];
    return [NSString stringWithFormat:@"%@/%@/%@ %@:%@",
        [date substringWithRange:NSMakeRange(6, 2)],
        [date substringWithRange:NSMakeRange(4, 2)],
        [date substringToIndex:4],
        [time substringToIndex:2],
        [time substringWithRange:NSMakeRange(2, 2)]];
}

static NSString *DestiniaLabelText(NSString *filename) {
    if ([filename containsString:@"-antes-de-restaurar."])
        return @"PRE-TROCA";
    if ([filename containsString:@"-auto."]) return @"AUTOMATICO";
    return @"MANUAL";
}

// "20270101-195943" -> "01/01 19:59" (linha da lista, curta)
static NSString *DestiniaShortStamp(NSString *filename) {
    if (filename.length < 15) return filename;
    return [NSString stringWithFormat:@"%@/%@ %@:%@",
        [filename substringWithRange:NSMakeRange(6, 2)],
        [filename substringWithRange:NSMakeRange(4, 2)],
        [filename substringWithRange:NSMakeRange(9, 2)],
        [filename substringWithRange:NSMakeRange(11, 2)]];
}

void DestiniaSaveAutoSnapshotOnLaunch(void) {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        const auto saveDir = DestiniaSaveDirectory();
        bool created = false;
        std::string error;
        const int64_t now =
            (int64_t)[[NSDate date] timeIntervalSince1970];
        if (!destinia::savebackup::autoSnapshotIfDue(
                saveDir, [DestiniaStampNow() UTF8String], now,
                (int)DestiniaBuildNumber(), created, error)) {
            // Sem save ainda ou pasta nao criada: normal na primeira
            // abertura. Nunca bloqueia o jogo.
            NSLog(@"Destinia save backup auto: %s", error.c_str());
        } else if (created) {
            NSLog(@"Destinia save backup auto: snapshot guardado");
        }
    });
}

#pragma mark - Tela

@interface DestiniaSaveScreen () <UIDocumentPickerDelegate>
@end

@implementation DestiniaSaveScreen {
    DestiniaGameBox *_panel;
    UIImageView *_titleView;
    UIImageView *_statusView;
    DestiniaGameButton *_backupButton;
    DestiniaGameButton *_exportButton;
    DestiniaGameButton *_importButton;
    DestiniaGameButton *_closeButton;
    NSMutableArray<UIView *> *_snapshotRows;
    std::vector<destinia::savebackup::SnapshotInfo> _snapshots;
    // Confirmacao (restaurar/importar) por cima do painel.
    UIView *_confirmShade;
    DestiniaGameBox *_confirmBox;
    destinia::savebackup::ParsedArchive _pendingArchive;
    BOOL _hasPendingArchive;
    BOOL _busy;
}

@synthesize closeHandler = _closeHandler;

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    _snapshotRows = [NSMutableArray array];

    _panel = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    [self.view addSubview:_panel];

    _titleView = DestiniaPixelLabel(@"BACKUP DO SAVE", DestiniaOrange(), 3);
    [_panel addSubview:_titleView];

    _backupButton = [[DestiniaGameButton alloc]
        initWithTitle:@"GUARDAR AGORA" icon:DestiniaIconFloppy() textScale:2];
    [_backupButton addTarget:self action:@selector(backupTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_backupButton];

    _exportButton = [[DestiniaGameButton alloc]
        initWithTitle:@"EXPORTAR" icon:DestiniaIconExport() textScale:2];
    [_exportButton addTarget:self action:@selector(exportTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_exportButton];

    _importButton = [[DestiniaGameButton alloc]
        initWithTitle:@"IMPORTAR" icon:DestiniaIconImport() textScale:2];
    [_importButton addTarget:self action:@selector(importTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_importButton];

    _closeButton = [[DestiniaGameButton alloc]
        initWithTitle:@"VOLTAR" icon:DestiniaIconClose() textScale:2];
    [_closeButton addTarget:self action:@selector(closeTapped)
           forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_closeButton];

    [self setStatus:@"BACKUP AUTOMATICO NA ABERTURA - ULTIMOS 5 GUARDADOS"
              color:DestiniaTextGray()];
    [self refreshSnapshots];
}

- (void)setStatus:(NSString *)text color:(UIColor *)color {
    if (text.length > 54) text = [text substringToIndex:54];
    [_statusView removeFromSuperview];
    _statusView = DestiniaPixelLabel(text, color, 2);
    [_panel addSubview:_statusView];
    [self.view setNeedsLayout];
}

- (void)refreshSnapshots {
    for (UIView *row in _snapshotRows) [row removeFromSuperview];
    [_snapshotRows removeAllObjects];
    _snapshots = destinia::savebackup::listSnapshots(DestiniaSaveDirectory());
    if (_snapshots.empty()) {
        UIImageView *empty = DestiniaPixelLabel(
            @"NENHUM BACKUP GUARDADO AINDA", DestiniaTextGray(), 2);
        [_panel addSubview:empty];
        [_snapshotRows addObject:empty];
    }
    for (size_t i = 0; i < _snapshots.size(); ++i) {
        const auto &snap = _snapshots[i];
        NSString *filename =
            [NSString stringWithUTF8String:snap.filename.c_str()];
        NSString *line = [NSString stringWithFormat:@"%@ %@",
            DestiniaShortStamp(filename), DestiniaLabelText(filename)];
        UIView *row = [[UIView alloc] initWithFrame:CGRectZero];
        UIImageView *label =
            DestiniaPixelLabel(line, DestiniaTextWhite(), 2);
        label.tag = 1;
        [row addSubview:label];
        DestiniaGameButton *restore = [[DestiniaGameButton alloc]
            initWithTitle:@"RESTAURAR" icon:DestiniaIconRestore()
                textScale:2];
        restore.tag = (NSInteger)i;
        [restore addTarget:self action:@selector(restoreTapped:)
          forControlEvents:UIControlEventTouchUpInside];
        [row addSubview:restore];
        [_panel addSubview:row];
        [_snapshotRows addObject:row];
    }
    [self.view setNeedsLayout];
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    const CGRect safe = self.view.safeAreaLayoutGuide.layoutFrame;
    const CGFloat panelW = MIN(720, safe.size.width - 16);
    const CGFloat panelH = MIN(360, safe.size.height - 12);
    _panel.frame = CGRectMake(CGRectGetMidX(safe) - panelW / 2,
                              CGRectGetMidY(safe) - panelH / 2,
                              panelW, panelH);
    const CGFloat titleW = DestiniaPixelTextWidth(@"BACKUP DO SAVE", 3);
    _titleView.frame = CGRectMake((panelW - titleW) / 2, 14, titleW, 24);

    // Coluna esquerda: acoes. Coluna direita: backups guardados.
    const CGFloat leftX = 18;
    const CGFloat leftW = MIN(220, panelW * 0.34);
    const CGFloat buttonH = 46;
    const CGFloat gap = 10;
    CGFloat y = 56;
    for (DestiniaGameButton *button in
         @[_backupButton, _exportButton, _importButton, _closeButton]) {
        button.frame = CGRectMake(leftX, y, leftW, buttonH);
        y += buttonH + gap;
    }
    const CGFloat rightX = leftX + leftW + 18;
    const CGFloat rightW = panelW - rightX - 18;
    UIImageView *listTitle =
        DestiniaPixelLabel(@"BACKUPS GUARDADOS", DestiniaGold(), 2);
    // Titulo da lista entra uma vez (tag 99); recriar a cada layout
    // vazaria views, entao reaproveita.
    UIView *existing = [_panel viewWithTag:99];
    if (!existing) {
        listTitle.tag = 99;
        [_panel addSubview:listTitle];
        existing = listTitle;
    }
    existing.frame = CGRectMake(rightX, 56,
                                DestiniaPixelTextWidth(@"BACKUPS GUARDADOS", 2),
                                16);
    CGFloat rowY = 82;
    for (UIView *row in _snapshotRows) {
        if ([row isKindOfClass:[UIImageView class]]) {
            row.frame = CGRectMake(rightX, rowY, rightW, 16);
            rowY += 24;
            continue;
        }
        row.frame = CGRectMake(rightX, rowY, rightW, 40);
        UIView *label = [row viewWithTag:1];
        label.frame = CGRectMake(0, 12, rightW - 184, 16);
        for (UIView *sub in row.subviews) {
            if ([sub isKindOfClass:[DestiniaGameButton class]]) {
                sub.frame = CGRectMake(rightW - 176, 0, 176, 40);
            }
        }
        rowY += 46;
    }
    const CGFloat statusW = DestiniaPixelTextWidth(
        _statusView.accessibilityLabel ?: @"", 2);
    _statusView.frame = CGRectMake(MAX(18, (panelW - statusW) / 2),
                                   panelH - 34, statusW, 16);

    if (_confirmShade) {
        _confirmShade.frame = self.view.bounds;
        const CGFloat boxW = MIN(560, safe.size.width - 32);
        const CGFloat boxH = 218;
        _confirmBox.frame = CGRectMake(
            CGRectGetMidX(safe) - boxW / 2,
            CGRectGetMidY(safe) - boxH / 2, boxW, boxH);
    }
}

#pragma mark - Acoes

- (void)setBusy:(BOOL)busy {
    _busy = busy;
    for (DestiniaGameButton *button in
         @[_backupButton, _exportButton, _importButton, _closeButton]) {
        button.enabled = !busy;
    }
}

- (void)closeTapped {
    if (_busy) return;
    if (self.closeHandler) {
        self.closeHandler();
    } else {
        [self dismissViewControllerAnimated:YES completion:nil];
    }
}

- (void)backupTapped {
    if (_busy) return;
    [self setBusy:YES];
    __weak DestiniaSaveScreen *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        std::filesystem::path outPath;
        std::string error;
        const bool ok = destinia::savebackup::createSnapshot(
            DestiniaSaveDirectory(), [DestiniaStampNow() UTF8String],
            "manual", (int64_t)[[NSDate date] timeIntervalSince1970],
            (int)DestiniaBuildNumber(), outPath, error);
        dispatch_async(dispatch_get_main_queue(), ^{
            DestiniaSaveScreen *strongSelf = weakSelf;
            if (!strongSelf) return;
            [strongSelf setBusy:NO];
            if (ok) {
                [strongSelf refreshSnapshots];
                [strongSelf setStatus:@"BACKUP GUARDADO"
                                color:DestiniaGold()];
            } else {
                [strongSelf setStatus:
                    [NSString stringWithFormat:@"NAO GUARDOU: %@",
                        [[NSString stringWithUTF8String:error.c_str()]
                            uppercaseString]]
                                color:DestiniaOrange()];
            }
        });
    });
}

- (void)exportTapped {
    if (_busy) return;
    [self setBusy:YES];
    __weak DestiniaSaveScreen *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
        formatter.locale =
            [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
        formatter.dateFormat = @"yyyyMMdd-HHmm";
        NSString *name = [NSString stringWithFormat:@"Destinia-save-%@.destinia-save",
            [formatter stringFromDate:[NSDate date]]];
        NSURL *url = [NSURL fileURLWithPath:
            [NSTemporaryDirectory() stringByAppendingPathComponent:name]];
        std::string error;
        const bool ok = destinia::savebackup::exportArchive(
            DestiniaSaveDirectory(),
            std::filesystem::path([url.path fileSystemRepresentation]),
            (int64_t)[[NSDate date] timeIntervalSince1970],
            (int)DestiniaBuildNumber(), error);
        dispatch_async(dispatch_get_main_queue(), ^{
            DestiniaSaveScreen *strongSelf = weakSelf;
            if (!strongSelf) return;
            [strongSelf setBusy:NO];
            if (!ok) {
                [strongSelf setStatus:
                    [NSString stringWithFormat:@"NAO EXPORTOU: %@",
                        [[NSString stringWithUTF8String:error.c_str()]
                            uppercaseString]]
                                color:DestiniaOrange()];
                return;
            }
            UIActivityViewController *sheet =
                [[UIActivityViewController alloc]
                    initWithActivityItems:@[url]
                    applicationActivities:nil];
            sheet.popoverPresentationController.sourceView =
                strongSelf->_exportButton;
            sheet.popoverPresentationController.sourceRect =
                strongSelf->_exportButton.bounds;
            [strongSelf presentViewController:sheet animated:YES
                                   completion:nil];
        });
    });
}

- (void)importTapped {
    if (_busy) return;
    UIDocumentPickerViewController *picker =
        [[UIDocumentPickerViewController alloc]
            initForOpeningContentTypes:@[UTTypeData] asCopy:YES];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *url = urls.firstObject;
    if (!url) return;
    NSData *data = [NSData dataWithContentsOfURL:url];
    if (!data.length) {
        [self setStatus:@"NAO CONSEGUI LER O ARQUIVO" color:DestiniaOrange()];
        return;
    }
    std::vector<uint8_t> bytes((const uint8_t *)data.bytes,
                               (const uint8_t *)data.bytes + data.length);
    destinia::savebackup::ParsedArchive parsed;
    std::string error;
    if (!destinia::savebackup::parseArchive(bytes, parsed, error)) {
        // Arquivo invalido: nada foi tocado.
        [self setStatus:[NSString stringWithFormat:@"ARQUIVO INVALIDO: %@",
            [[NSString stringWithUTF8String:error.c_str()] uppercaseString]]
                  color:DestiniaOrange()];
        return;
    }
    NSDate *created =
        [NSDate dateWithTimeIntervalSince1970:(NSTimeInterval)parsed.createdUnix];
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    formatter.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    formatter.dateFormat = @"dd/MM/yyyy HH:mm";
    NSString *info = [NSString stringWithFormat:
        @"BACKUP DE %@ - %lu ARQUIVOS",
        [formatter stringFromDate:created],
        (unsigned long)parsed.files.size()];
    [self showConfirmationForArchive:parsed info:info];
}

- (void)restoreTapped:(DestiniaGameButton *)sender {
    if (_busy) return;
    const NSInteger index = sender.tag;
    if (index < 0 || index >= (NSInteger)_snapshots.size()) return;
    const auto snap = _snapshots[(size_t)index];
    NSData *data = [NSData dataWithContentsOfFile:
        [NSString stringWithUTF8String:snap.path.string().c_str()]];
    if (!data.length) {
        [self setStatus:@"NAO CONSEGUI LER O BACKUP" color:DestiniaOrange()];
        return;
    }
    std::vector<uint8_t> bytes((const uint8_t *)data.bytes,
                               (const uint8_t *)data.bytes + data.length);
    destinia::savebackup::ParsedArchive parsed;
    std::string error;
    if (!destinia::savebackup::parseArchive(bytes, parsed, error)) {
        [self setStatus:[NSString stringWithFormat:@"BACKUP INVALIDO: %@",
            [[NSString stringWithUTF8String:error.c_str()] uppercaseString]]
                  color:DestiniaOrange()];
        return;
    }
    NSString *filename =
        [NSString stringWithUTF8String:snap.filename.c_str()];
    NSString *info = [NSString stringWithFormat:@"BACKUP DE %@ (%@)",
        DestiniaDisplayStamp(filename), DestiniaLabelText(filename)];
    [self showConfirmationForArchive:parsed info:info];
}

#pragma mark - Confirmacao e restauracao

// Confirmacao na linguagem do jogo: caixa escura com moldura, titulo
// laranja, texto branco/cinza. So o botao RESTAURAR aplica; cancelar
// nao toca em nada.
- (void)showConfirmationForArchive:
            (const destinia::savebackup::ParsedArchive &)archive
                              info:(NSString *)info {
    _pendingArchive = archive;
    _hasPendingArchive = YES;
    [_confirmShade removeFromSuperview];

    _confirmShade = [[UIView alloc] initWithFrame:self.view.bounds];
    _confirmShade.backgroundColor =
        [[UIColor blackColor] colorWithAlphaComponent:0.78];
    [self.view addSubview:_confirmShade];

    _confirmBox = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    _confirmBox.hot = YES;
    [_confirmShade addSubview:_confirmBox];

    UIImageView *title =
        DestiniaPixelLabel(@"RESTAURAR SAVE?", DestiniaOrange(), 3);
    title.tag = 1;
    [_confirmBox addSubview:title];

    NSArray<NSString *> *lines = @[
        info,
        @"O SAVE ATUAL FICA GUARDADO COMO BACKUP",
        @"ANTES DE TROCAR. DEPOIS DE RESTAURAR,",
        @"O JOGO FECHA PARA CARREGAR O SAVE",
        @"RESTAURADO. ABRA O JOGO DE NOVO.",
    ];
    NSInteger tag = 2;
    for (NSString *line in lines) {
        UIImageView *label = DestiniaPixelLabel(
            line, tag == 2 ? DestiniaGold() : DestiniaTextWhite(), 2);
        label.tag = tag++;
        [_confirmBox addSubview:label];
    }

    DestiniaGameButton *confirm = [[DestiniaGameButton alloc]
        initWithTitle:@"RESTAURAR E FECHAR" icon:DestiniaIconRestore()
            textScale:2];
    [confirm setTitle:@"RESTAURAR E FECHAR" color:DestiniaOrange()];
    confirm.tag = 10;
    [confirm addTarget:self action:@selector(confirmRestoreTapped)
      forControlEvents:UIControlEventTouchUpInside];
    [_confirmBox addSubview:confirm];

    DestiniaGameButton *cancel = [[DestiniaGameButton alloc]
        initWithTitle:@"CANCELAR" icon:DestiniaIconClose() textScale:2];
    cancel.tag = 11;
    [cancel addTarget:self action:@selector(cancelRestoreTapped)
     forControlEvents:UIControlEventTouchUpInside];
    [_confirmBox addSubview:cancel];

    [self.view setNeedsLayout];
    [self.view layoutIfNeeded];
    // Posiciona o conteudo da caixa de confirmacao.
    const CGFloat boxW = _confirmBox.bounds.size.width;
    UIImageView *titleView = [_confirmBox viewWithTag:1];
    const CGFloat titleW = DestiniaPixelTextWidth(@"RESTAURAR SAVE?", 3);
    titleView.frame = CGRectMake((boxW - titleW) / 2, 16, titleW, 24);
    CGFloat y = 54;
    for (NSInteger t = 2; t <= 6; ++t) {
        UIImageView *label = [_confirmBox viewWithTag:t];
        const CGFloat w =
            DestiniaPixelTextWidth(label.accessibilityLabel ?: @"", 2);
        label.frame = CGRectMake(MAX(16, (boxW - w) / 2), y, w, 16);
        y += 22;
    }
    const CGFloat buttonW = MIN(250, (boxW - 48) / 2);
    UIView *confirmButton = [_confirmBox viewWithTag:10];
    UIView *cancelButton = [_confirmBox viewWithTag:11];
    confirmButton.frame =
        CGRectMake(boxW / 2 - buttonW - 8, 218 - 62, buttonW, 46);
    cancelButton.frame =
        CGRectMake(boxW / 2 + 8, 218 - 62, buttonW, 46);
}

- (void)cancelRestoreTapped {
    _hasPendingArchive = NO;
    [_confirmShade removeFromSuperview];
    _confirmShade = nil;
    _confirmBox = nil;
    [self setStatus:@"RESTAURACAO CANCELADA - NADA MUDOU"
              color:DestiniaTextGray()];
}

- (void)confirmRestoreTapped {
    if (_busy || !_hasPendingArchive) return;
    [self setBusy:YES];
    const destinia::savebackup::ParsedArchive archive = _pendingArchive;
    __weak DestiniaSaveScreen *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        std::string error;
        const bool ok = destinia::savebackup::applyArchive(
            DestiniaSaveDirectory(), archive,
            [DestiniaStampNow() UTF8String],
            (int64_t)[[NSDate date] timeIntervalSince1970],
            (int)DestiniaBuildNumber(), error);
        dispatch_async(dispatch_get_main_queue(), ^{
            DestiniaSaveScreen *strongSelf = weakSelf;
            if (!strongSelf) return;
            if (!ok) {
                [strongSelf setBusy:NO];
                [strongSelf->_confirmShade removeFromSuperview];
                strongSelf->_confirmShade = nil;
                strongSelf->_confirmBox = nil;
                strongSelf->_hasPendingArchive = NO;
                [strongSelf refreshSnapshots];
                [strongSelf setStatus:
                    [NSString stringWithFormat:@"NAO RESTAUROU: %@",
                        [[NSString stringWithUTF8String:error.c_str()]
                            uppercaseString]]
                                color:DestiniaOrange()];
                return;
            }
            // Save restaurado e conferido. Fecha limpo (sem tela de
            // crash na proxima abertura) para o jogo carregar o save
            // restaurado do zero.
            destinia::crashClearSessionMarker(
                [DestiniaCrashLogDirectory() UTF8String]);
            NSLog(@"Destinia save backup: restaurado, fechando p/ recarregar");
            exit(0);
        });
    });
}

@end

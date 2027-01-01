#import "DestiniaPotionScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

#include "destinia_autopotion.h"

// Implementacao da tela da auto-pocao (build 65). Visual Gamevil
// compartilhado em DestiniaPixelUI: caixa escura com moldura dourada,
// titulo laranja, botoes-caixa com icone e texto pixelados, frascos
// vermelho (PV) e azul (PM). Sem fonte do sistema nem controle
// moderno. Cada toque grava em NSUserDefaults e avisa o app.

void DestiniaAutoPotionLoadConfig(BOOL *enabled, NSInteger *hpThreshold,
                                  NSInteger *mpThreshold) {
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    NSNumber *storedEnabled =
        [defaults objectForKey:@(destinia_autopotion::kEnabledKey)];
    NSNumber *storedHp =
        [defaults objectForKey:@(destinia_autopotion::kHpThresholdKey)];
    NSNumber *storedMp =
        [defaults objectForKey:@(destinia_autopotion::kMpThresholdKey)];
    if (enabled) *enabled = storedEnabled ? storedEnabled.boolValue : YES;
    if (hpThreshold)
        *hpThreshold = destinia_autopotion::clampThreshold(
            storedHp ? (int)storedHp.integerValue : 35);
    if (mpThreshold)
        *mpThreshold = destinia_autopotion::clampThreshold(
            storedMp ? (int)storedMp.integerValue : 25);
}

@interface DestiniaPotionScreen ()
@end

@implementation DestiniaPotionScreen {
    DestiniaGameBox *_panel;
    UIImageView *_titleView;
    UIImageView *_titleFlaskRed;
    UIImageView *_titleFlaskBlue;
    DestiniaGameButton *_toggleButton;
    DestiniaGameButton *_closeButton;
    UIImageView *_hpLabel;
    UIImageView *_mpLabel;
    UIImageView *_hpFlask;
    UIImageView *_mpFlask;
    DestiniaGameButton *_hpMinus;
    DestiniaGameButton *_hpPlus;
    DestiniaGameButton *_mpMinus;
    DestiniaGameButton *_mpPlus;
    UIImageView *_hpValue;
    UIImageView *_mpValue;
    NSMutableArray<UIImageView *> *_notes;
    UIImageView *_statusView;
    BOOL _enabled;
    NSInteger _hpThreshold;
    NSInteger _mpThreshold;
}

@synthesize closeHandler = _closeHandler;

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    DestiniaAutoPotionLoadConfig(&_enabled, &_hpThreshold, &_mpThreshold);
    _notes = [NSMutableArray array];

    _panel = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    [self.view addSubview:_panel];

    _titleView = DestiniaPixelLabel(@"AUTO-POCAO", DestiniaOrange(), 3);
    [_panel addSubview:_titleView];
    _titleFlaskRed = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconPotionRed(), 3)];
    _titleFlaskRed.layer.magnificationFilter = kCAFilterNearest;
    _titleFlaskRed.contentMode = UIViewContentModeTopLeft;
    [_panel addSubview:_titleFlaskRed];
    _titleFlaskBlue = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconPotionBlue(), 3)];
    _titleFlaskBlue.layer.magnificationFilter = kCAFilterNearest;
    _titleFlaskBlue.contentMode = UIViewContentModeTopLeft;
    [_panel addSubview:_titleFlaskBlue];

    _toggleButton = [[DestiniaGameButton alloc]
        initWithTitle:@"LIGADO" icon:DestiniaIconPotionRed() textScale:2];
    [_toggleButton addTarget:self action:@selector(toggleTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_toggleButton];

    _closeButton = [[DestiniaGameButton alloc]
        initWithTitle:@"VOLTAR" icon:DestiniaIconClose() textScale:2];
    [_closeButton addTarget:self action:@selector(closeTapped)
           forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_closeButton];

    _hpFlask = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconPotionRed(), 2)];
    _hpFlask.layer.magnificationFilter = kCAFilterNearest;
    _hpFlask.contentMode = UIViewContentModeTopLeft;
    [_panel addSubview:_hpFlask];
    _hpLabel = DestiniaPixelLabel(@"PV ABAIXO DE", DestiniaTextWhite(), 2);
    [_panel addSubview:_hpLabel];
    _hpMinus = [[DestiniaGameButton alloc] initWithTitle:@"-"
                                                    icon:nil
                                               textScale:2];
    [_hpMinus addTarget:self action:@selector(hpMinusTapped)
       forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_hpMinus];
    _hpPlus = [[DestiniaGameButton alloc] initWithTitle:@"+"
                                                   icon:nil
                                              textScale:2];
    [_hpPlus addTarget:self action:@selector(hpPlusTapped)
      forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_hpPlus];

    _mpFlask = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconPotionBlue(), 2)];
    _mpFlask.layer.magnificationFilter = kCAFilterNearest;
    _mpFlask.contentMode = UIViewContentModeTopLeft;
    [_panel addSubview:_mpFlask];
    _mpLabel = DestiniaPixelLabel(@"PM ABAIXO DE", DestiniaTextWhite(), 2);
    [_panel addSubview:_mpLabel];
    _mpMinus = [[DestiniaGameButton alloc] initWithTitle:@"-"
                                                    icon:nil
                                               textScale:2];
    [_mpMinus addTarget:self action:@selector(mpMinusTapped)
       forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_mpMinus];
    _mpPlus = [[DestiniaGameButton alloc] initWithTitle:@"+"
                                                   icon:nil
                                              textScale:2];
    [_mpPlus addTarget:self action:@selector(mpPlusTapped)
      forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_mpPlus];

    for (NSString *note in @[
             @"USA A POCAO DA BOLSA SOZINHO, PELO USO NORMAL DO JOGO",
             @"NAO USA EM PAUSA, MENU OU CENA. MORTO NAO USA",
             @"USA O MENOR FRASCO PRIMEIRO E ESPERA ENTRE USOS",
             @"FRASQUINHO NO CANTO DO PV/PM = LIGADO",
         ]) {
        UIImageView *view = DestiniaPixelLabel(note, DestiniaTextGray(), 2);
        [_panel addSubview:view];
        [_notes addObject:view];
    }
    [self refresh];
}

- (void)refresh {
    [_toggleButton setTitle:_enabled ? @"LIGADO" : @"DESLIGADO"
                      color:_enabled ? DestiniaGold()
                                     : DestiniaTextGray()];
    [_hpValue removeFromSuperview];
    _hpValue = DestiniaPixelLabel(
        [NSString stringWithFormat:@"%ld%%", (long)_hpThreshold],
        DestiniaPotionRed(), 2);
    [_panel addSubview:_hpValue];
    [_mpValue removeFromSuperview];
    _mpValue = DestiniaPixelLabel(
        [NSString stringWithFormat:@"%ld%%", (long)_mpThreshold],
        DestiniaPotionBlue(), 2);
    [_panel addSubview:_mpValue];
    [_statusView removeFromSuperview];
    NSString *status = _enabled
        ? [NSString stringWithFormat:@"LIGADO - PV < %ld%% - PM < %ld%%",
                                     (long)_hpThreshold,
                                     (long)_mpThreshold]
        : @"DESLIGADO - NENHUMA POCAO AUTOMATICA";
    _statusView = DestiniaPixelLabel(
        status, _enabled ? DestiniaGold() : DestiniaTextGray(), 2);
    [_panel addSubview:_statusView];
    [self.view setNeedsLayout];
}

- (void)save {
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    [defaults setBool:_enabled
               forKey:@(destinia_autopotion::kEnabledKey)];
    [defaults setInteger:_hpThreshold
                  forKey:@(destinia_autopotion::kHpThresholdKey)];
    [defaults setInteger:_mpThreshold
                  forKey:@(destinia_autopotion::kMpThresholdKey)];
    [self refresh];
    if (self.changedHandler) self.changedHandler();
}

- (void)toggleTapped {
    _enabled = !_enabled;
    [self save];
}
- (void)hpMinusTapped {
    _hpThreshold = destinia_autopotion::clampThreshold(
        (int)_hpThreshold - destinia_autopotion::kThresholdStep);
    [self save];
}
- (void)hpPlusTapped {
    _hpThreshold = destinia_autopotion::clampThreshold(
        (int)_hpThreshold + destinia_autopotion::kThresholdStep);
    [self save];
}
- (void)mpMinusTapped {
    _mpThreshold = destinia_autopotion::clampThreshold(
        (int)_mpThreshold - destinia_autopotion::kThresholdStep);
    [self save];
}
- (void)mpPlusTapped {
    _mpThreshold = destinia_autopotion::clampThreshold(
        (int)_mpThreshold + destinia_autopotion::kThresholdStep);
    [self save];
}
- (void)closeTapped {
    if (self.closeHandler) self.closeHandler();
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    const CGRect safe = self.view.safeAreaLayoutGuide.layoutFrame;
    const CGFloat panelW = MIN(720, safe.size.width - 16);
    const CGFloat panelH = MIN(360, safe.size.height - 12);
    _panel.frame = CGRectMake(CGRectGetMidX(safe) - panelW / 2,
                              CGRectGetMidY(safe) - panelH / 2,
                              panelW, panelH);
    const CGFloat titleW = DestiniaPixelTextWidth(@"AUTO-POCAO", 3);
    _titleView.frame = CGRectMake((panelW - titleW) / 2, 14, titleW, 24);
    _titleFlaskRed.frame =
        CGRectMake((panelW - titleW) / 2 - 52, 6, 42, 42);
    _titleFlaskBlue.frame =
        CGRectMake((panelW + titleW) / 2 + 10, 6, 42, 42);

    // Coluna esquerda: liga/desliga e voltar. Direita: limiares.
    const CGFloat leftX = 18;
    const CGFloat leftW = MIN(220, panelW * 0.34);
    const CGFloat buttonH = 46;
    const CGFloat gap = 10;
    CGFloat y = 64;
    for (DestiniaGameButton *button in @[_toggleButton, _closeButton]) {
        button.frame = CGRectMake(leftX, y, leftW, buttonH);
        y += buttonH + gap;
    }
    const CGFloat rightX = leftX + leftW + 24;
    const CGFloat rightW = panelW - rightX - 18;
    const CGFloat rowH = 46;
    // Linha PV
    CGFloat rowY = 64;
    _hpFlask.frame = CGRectMake(rightX, rowY + 9, 28, 28);
    _hpLabel.frame = CGRectMake(
        rightX + 36, rowY + 15,
        DestiniaPixelTextWidth(@"PV ABAIXO DE", 2), 16);
    _hpMinus.frame =
        CGRectMake(rightX + rightW - 176, rowY, 52, rowH);
    _hpValue.frame = CGRectMake(
        rightX + rightW - 176 + 52 +
            (72 - DestiniaPixelTextWidth(
                      [NSString stringWithFormat:@"%ld%%",
                                                 (long)_hpThreshold],
                      2)) / 2,
        rowY + 15, 72, 16);
    _hpPlus.frame = CGRectMake(rightX + rightW - 52, rowY, 52, rowH);
    // Linha PM
    rowY += rowH + gap;
    _mpFlask.frame = CGRectMake(rightX, rowY + 9, 28, 28);
    _mpLabel.frame = CGRectMake(
        rightX + 36, rowY + 15,
        DestiniaPixelTextWidth(@"PM ABAIXO DE", 2), 16);
    _mpMinus.frame =
        CGRectMake(rightX + rightW - 176, rowY, 52, rowH);
    _mpValue.frame = CGRectMake(
        rightX + rightW - 176 + 52 +
            (72 - DestiniaPixelTextWidth(
                      [NSString stringWithFormat:@"%ld%%",
                                                 (long)_mpThreshold],
                      2)) / 2,
        rowY + 15, 72, 16);
    _mpPlus.frame = CGRectMake(rightX + rightW - 52, rowY, 52, rowH);

    CGFloat noteY = 64 + 2 * (rowH + gap) + 18;
    for (UIImageView *note in _notes) {
        const CGFloat w =
            DestiniaPixelTextWidth(note.accessibilityLabel ?: @"", 2);
        note.frame = CGRectMake(MAX(18, (panelW - w) / 2), noteY, w, 16);
        noteY += 24;
    }
    const CGFloat statusW = DestiniaPixelTextWidth(
        _statusView.accessibilityLabel ?: @"", 2);
    _statusView.frame = CGRectMake(MAX(18, (panelW - statusW) / 2),
                                   panelH - 34, statusW, 16);
}

@end

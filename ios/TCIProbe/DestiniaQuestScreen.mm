#import "DestiniaQuestScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

#include "destinia_quest_tracker.h"

// Implementacao da tela do rastreador de missao (build 66). Visual
// Gamevil compartilhado em DestiniaPixelUI: caixa escura com moldura
// dourada, titulo laranja, botoes-caixa com icone e texto pixelados,
// pergaminho pixel. Sem fonte do sistema nem controle moderno.
// Cada toque grava em NSUserDefaults e avisa o app.

BOOL DestiniaQuestTrackerLoadEnabled(void) {
    NSNumber *stored = [NSUserDefaults.standardUserDefaults
        objectForKey:@(destinia_quest::kEnabledKey)];
    return stored ? stored.boolValue : YES;
}

@interface DestiniaQuestScreen ()
@end

@implementation DestiniaQuestScreen {
    DestiniaGameBox *_panel;
    UIImageView *_titleView;
    UIImageView *_titleScrollLeft;
    UIImageView *_titleScrollRight;
    DestiniaGameButton *_toggleButton;
    DestiniaGameButton *_closeButton;
    NSMutableArray<UIImageView *> *_notes;
    UIImageView *_statusView;
    BOOL _enabled;
}

@synthesize closeHandler = _closeHandler;

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    _enabled = DestiniaQuestTrackerLoadEnabled();
    _notes = [NSMutableArray array];

    _panel = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    [self.view addSubview:_panel];

    _titleView = DestiniaPixelLabel(@"MISSAO", DestiniaOrange(), 3);
    [_panel addSubview:_titleView];
    _titleScrollLeft = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconScroll(), 3)];
    _titleScrollRight = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconScroll(), 3)];
    for (UIImageView *scroll in @[_titleScrollLeft, _titleScrollRight]) {
        scroll.layer.magnificationFilter = kCAFilterNearest;
        scroll.contentMode = UIViewContentModeTopLeft;
        [_panel addSubview:scroll];
    }

    _toggleButton = [[DestiniaGameButton alloc]
        initWithTitle:@"LIGADO" icon:DestiniaIconScroll() textScale:2];
    [_toggleButton addTarget:self action:@selector(toggleTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_toggleButton];

    _closeButton = [[DestiniaGameButton alloc]
        initWithTitle:@"VOLTAR" icon:DestiniaIconClose() textScale:2];
    [_closeButton addTarget:self action:@selector(closeTapped)
           forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_closeButton];

    for (NSString *note in @[
             @"A MISSAO ATUAL FICA VISIVEL NO CANTO DO PV/PM",
             @"TITULO LARANJA E OBJETIVO COM PROGRESSO EMBAIXO",
             @"SO APARECE JOGANDO. EM MENU E PAUSA, SOME",
             @"SEM MISSAO ATIVA, NENHUMA CAIXA APARECE",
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
    [_statusView removeFromSuperview];
    _statusView = DestiniaPixelLabel(
        _enabled ? @"LIGADO - OBJETIVO SEMPRE NA TELA"
                 : @"DESLIGADO - SEM CAIXA DE MISSAO",
        _enabled ? DestiniaGold() : DestiniaTextGray(), 2);
    [_panel addSubview:_statusView];
    [self.view setNeedsLayout];
}

- (void)toggleTapped {
    _enabled = !_enabled;
    [NSUserDefaults.standardUserDefaults
        setBool:_enabled forKey:@(destinia_quest::kEnabledKey)];
    [self refresh];
    if (self.changedHandler) self.changedHandler();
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
    const CGFloat titleW = DestiniaPixelTextWidth(@"MISSAO", 3);
    _titleView.frame = CGRectMake((panelW - titleW) / 2, 14, titleW, 24);
    _titleScrollLeft.frame =
        CGRectMake((panelW - titleW) / 2 - 52, 6, 42, 42);
    _titleScrollRight.frame =
        CGRectMake((panelW + titleW) / 2 + 10, 6, 42, 42);

    const CGFloat buttonW = MIN(260, panelW * 0.4);
    const CGFloat buttonH = 46;
    const CGFloat gap = 10;
    CGFloat y = 64;
    for (DestiniaGameButton *button in @[_toggleButton, _closeButton]) {
        button.frame =
            CGRectMake((panelW - buttonW) / 2, y, buttonW, buttonH);
        y += buttonH + gap;
    }
    CGFloat noteY = y + 18;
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

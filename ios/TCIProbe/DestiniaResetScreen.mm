#import "DestiniaResetScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

namespace rs = destinia_reset;

// Tela SANTUARIO DO PODER (build 70), visual de atualizacao
// oficial da Gamevil: caixa escura com moldura dourada, titulo
// laranja, fonte pixelada 5x7, pergaminhos pixel dos dois lados,
// nada de UI moderna. Dois cartoes (ATRIBUTOS / HABILIDADES) com
// estado atual, custo 5.000 G e o que volta; primeiro toque arma
// a confirmacao mostrando o resumo, segundo executa pelo runtime
// e a tela fica aberta aguardando o estado relido.

static UIImageView *Label(UIView *parent, NSString *text,
                          UIColor *color, int scale) {
    UIImageView *label = DestiniaPixelLabel(text, color, scale);
    [parent addSubview:label];
    return label;
}
static void Center(UIImageView *label, CGFloat x, CGFloat y) {
    CGSize s = label.image.size;
    label.frame = CGRectMake(floor(x - s.width / 2), y, s.width,
                             s.height);
}
static NSString *Fit(NSString *text, CGFloat width, int scale) {
    if (DestiniaPixelTextWidth(text, scale) <= width) return text;
    while (text.length > 1 &&
           DestiniaPixelTextWidth([text stringByAppendingString:@".."],
                                  scale) > width)
        text = [text substringToIndex:text.length - 1];
    return [text stringByAppendingString:@".."];
}

@implementation DestiniaResetScreen {
    DestiniaGameBox *_panel;
    UIView *_content;
    DestiniaGameButton *_back;
    rs::State _state;
    NSString *_message;
    BOOL _messageOk;
    int _armed; // -1 nenhum, 0 atributos, 1 habilidades
    BOOL _busy;
    BOOL _finished;
    BOOL _dirty;
    CGFloat _lastWidth, _lastHeight;
}
@synthesize closeHandler = _closeHandler;

- (void)applyState:(const rs::State &)state
           message:(NSString *)message
                ok:(BOOL)ok {
    _state = state;
    _message = [message copy];
    _messageOk = ok;
    _busy = NO;
    _armed = -1;
    _dirty = YES;
    [self.viewIfLoaded setNeedsLayout];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    _armed = -1;
    _dirty = YES;
    self.view.backgroundColor = UIColor.blackColor;
    _panel = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    [self.view addSubview:_panel];
    _content = [[UIView alloc] initWithFrame:CGRectZero];
    [_panel addSubview:_content];
    _back = [[DestiniaGameButton alloc] initWithTitle:@"VOLTAR"
                                                 icon:nil
                                            textScale:2];
    [_back addTarget:self
                  action:@selector(backTapped)
        forControlEvents:UIControlEventTouchUpInside];
    [_panel addSubview:_back];
}

- (void)backTapped {
    if (_finished || _busy) return;
    if (_armed >= 0) {
        _armed = -1;
        _dirty = YES;
        [self.view setNeedsLayout];
        return;
    }
    if (self.closeHandler) {
        _finished = YES;
        self.closeHandler();
    }
}

- (void)resetTapped:(UIControl *)sender {
    if (_busy || _finished || !self.resetHandler) return;
    const int kind = static_cast<int>(sender.tag);
    if (rs::canReset(_state, kind) != nullptr) return;
    if (_armed != kind) {
        _armed = kind;
        _dirty = YES;
        [self.view setNeedsLayout];
        return;
    }
    _armed = -1;
    _busy = YES;
    _dirty = YES;
    [self.view setNeedsLayout];
    self.resetHandler(kind);
}

- (DestiniaGameButton *)button:(NSString *)title
                        inView:(UIView *)parent
                           tag:(int)tag {
    DestiniaGameButton *b =
        [[DestiniaGameButton alloc] initWithTitle:title
                                             icon:nil
                                        textScale:2];
    b.tag = tag;
    [b addTarget:self
                  action:@selector(resetTapped:)
        forControlEvents:UIControlEventTouchUpInside];
    b.accessibilityLabel = title;
    [parent addSubview:b];
    return b;
}

// Um cartao de reset: titulo, estado atual, o que volta, botao.
- (void)card:(int)kind
           x:(CGFloat)x
           y:(CGFloat)y
           w:(CGFloat)w
           h:(CGFloat)h {
    DestiniaGameBox *box =
        [[DestiniaGameBox alloc] initWithFrame:CGRectMake(x, y, w, h)];
    box.hot = _armed == kind;
    [_content addSubview:box];
    NSString *title = kind == 0 ? @"ATRIBUTOS" : @"HABILIDADES";
    UIImageView *t = Label(box, title, DestiniaOrange(), 2);
    Center(t, w / 2, 8);
    NSString *now = nil;
    NSString *back = nil;
    if (kind == 0) {
        now = @(rs::attrLine(_state).c_str());
        back = [NSString stringWithFormat:@"TODOS VIRAM %d",
                                          _state.attrTarget];
    } else {
        now = [NSString
            stringWithFormat:@"PONTOS LIVRES %d", _state.skillPoints];
        back = [NSString stringWithFormat:@"VOLTAM %d PONTOS",
                                          _state.skillSpent];
    }
    UIImageView *nowLabel =
        Label(box, Fit(now, w - 16, 1), DestiniaTextWhite(), 1);
    Center(nowLabel, w / 2, 34);
    UIImageView *backLabel =
        Label(box, Fit(back, w - 16, 1), DestiniaTextGray(), 1);
    Center(backLabel, w / 2, 48);
    const char *blocked = rs::canReset(_state, kind);
    NSString *actionTitle = _busy ? @"AGUARDE..."
                                  : (_armed == kind ? @"CONFIRMAR?"
                                                    : @"RESETAR 5.000 G");
    DestiniaGameButton *action = [self button:actionTitle
                                       inView:box
                                          tag:kind];
    action.frame = CGRectMake(10, h - 48, w - 20, 38);
    action.enabled = !_busy && blocked == nullptr;
    [action setTitle:actionTitle
               color:_armed == kind ? DestiniaOrange()
                                    : DestiniaTextWhite()];
    if (blocked && _state.available) {
        UIImageView *note =
            Label(box, Fit(@(blocked), w - 16, 1),
                  DestiniaPotionRed(), 1);
        Center(note, w / 2, 62);
    }
}

- (void)rebuild:(CGFloat)w height:(CGFloat)h {
    for (UIView *v in _content.subviews) [v removeFromSuperview];
    _content.frame = CGRectMake(0, 0, w, h);

    UIImageView *title =
        Label(_content, @"SANTUARIO DO PODER", DestiniaOrange(), 3);
    Center(title, w / 2, 10);
    UIImage *scroll = DestiniaPixelIcon(DestiniaIconReset(), 2);
    for (int side = 0; side < 2; ++side) {
        UIImageView *icon = [[UIImageView alloc] initWithImage:scroll];
        icon.layer.magnificationFilter = kCAFilterNearest;
        const CGFloat x = side == 0
                              ? CGRectGetMinX(title.frame) - 38
                              : CGRectGetMaxX(title.frame) + 10;
        icon.frame = CGRectMake(x, 7, 28, 28);
        [_content addSubview:icon];
    }
    NSString *head = _state.available
        ? [NSString stringWithFormat:@"NV %d   OURO %d G",
                                     _state.level, _state.gold]
        : @"";
    UIImageView *headLabel = Label(_content, head, DestiniaGold(), 2);
    Center(headLabel, w / 2, 40);

    const CGFloat cardY = 66;
    const CGFloat cardH = h - cardY - 86;
    const CGFloat cardW = floor((w - 36) / 2);
    if (_state.available) {
        [self card:0 x:12 y:cardY w:cardW h:cardH];
        [self card:1 x:24 + cardW y:cardY w:cardW h:cardH];
    } else {
        NSString *reason = _state.reason.empty()
            ? @"RESET INDISPONIVEL"
            : @(_state.reason.c_str());
        UIImageView *r = Label(_content, Fit(reason, w - 24, 2),
                               DestiniaPotionRed(), 2);
        Center(r, w / 2, cardY + 30);
    }

    if (_armed >= 0) {
        NSString *confirm = _armed == 0
            ? [NSString stringWithFormat:
                  @"CONFIRMAR? -5.000 G, FOR/DES/VIT/INT VIRAM %d",
                  _state.attrTarget]
            : [NSString stringWithFormat:
                  @"CONFIRMAR? -5.000 G, VOLTAM %d PONTOS",
                  _state.skillSpent];
        UIImageView *c = Label(_content, Fit(confirm, w - 24, 1),
                               DestiniaOrange(), 1);
        Center(c, w / 2, h - 76);
    } else if (_message.length) {
        UIImageView *m = Label(_content, Fit(_message, w - 24, 1),
                               _messageOk ? DestiniaGold()
                                          : DestiniaPotionRed(),
                               1);
        Center(m, w / 2, h - 76);
    }
    UIImageView *hint = Label(
        _content,
        @"BACKUP DO SAVE ANTES - NIVEL E ITENS NAO MUDAM",
        DestiniaTextGray(), 1);
    hint.frame = CGRectMake(14, h - 24, hint.image.size.width, 8);
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGRect safe = self.view.safeAreaLayoutGuide.layoutFrame;
    const CGFloat w = MIN(760, safe.size.width - 16);
    const CGFloat h = MIN(380, safe.size.height - 12);
    if (w <= 0 || h <= 200) return;
    _panel.frame = CGRectMake(floor(CGRectGetMidX(safe) - w / 2),
                              floor(CGRectGetMidY(safe) - h / 2), w, h);
    _back.frame = CGRectMake(w - 118, h - 46, 106, 36);
    if (!_dirty && w == _lastWidth && h == _lastHeight) return;
    _lastWidth = w;
    _lastHeight = h;
    _dirty = NO;
    [self rebuild:w height:h];
}
@end

#import "DestiniaBountyScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

namespace bn = destinia_bounty;

// Tela MURAL DE CONTRATOS (build 71), visual de atualizacao
// oficial da Gamevil: caixa escura com moldura dourada, titulo
// laranja, fonte pixelada 5x7, icones do mural dos dois lados,
// nada de UI moderna. Tres cartoes (caca comum / chefe do dia /
// caca epica) com objetivo, progresso com barra dourada,
// recompensa em ouro e botao de resgate; primeiro toque arma a
// confirmacao mostrando a recompensa, segundo executa pelo
// runtime e a tela fica aberta aguardando o estado relido.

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
static NSString *GoldText(int gold) {
    // 15000 -> "15.000 G" (separador de milhar igual as outras telas)
    NSString *raw = [NSString stringWithFormat:@"%d", gold];
    NSMutableString *out = [NSMutableString string];
    const NSInteger n = raw.length;
    for (NSInteger i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) [out appendString:@"."];
        [out appendString:[raw substringWithRange:NSMakeRange(i, 1)]];
    }
    [out appendString:@" G"];
    return out;
}

@implementation DestiniaBountyScreen {
    DestiniaGameBox *_panel;
    UIView *_content;
    DestiniaGameButton *_back;
    bn::State _state;
    NSString *_message;
    BOOL _messageOk;
    int _armed; // -1 nenhum, 0-2 contrato
    BOOL _busy;
    BOOL _finished;
    BOOL _dirty;
    CGFloat _lastWidth, _lastHeight;
}
@synthesize closeHandler = _closeHandler;

- (void)applyState:(const bn::State &)state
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

- (void)claimTapped:(UIControl *)sender {
    if (_busy || _finished || !self.claimHandler) return;
    const int index = static_cast<int>(sender.tag);
    if (bn::canClaim(_state, index) != nullptr) return;
    if (_armed != index) {
        _armed = index;
        _dirty = YES;
        [self.view setNeedsLayout];
        return;
    }
    _armed = -1;
    _busy = YES;
    _dirty = YES;
    [self.view setNeedsLayout];
    self.claimHandler(index);
}

// Um cartao de contrato: titulo, objetivo, progresso + barra,
// recompensa e botao de resgate/estado.
- (void)card:(int)index
           x:(CGFloat)x
           y:(CGFloat)y
           w:(CGFloat)w
           h:(CGFloat)h {
    const bn::Contract &c = _state.contracts[index];
    DestiniaGameBox *box =
        [[DestiniaGameBox alloc] initWithFrame:CGRectMake(x, y, w, h)];
    box.hot = _armed == index;
    [_content addSubview:box];
    UIImageView *t = Label(
        box, Fit(@(bn::titleOf(c).c_str()), w - 16, 1),
        DestiniaOrange(), 1);
    Center(t, w / 2, 10);
    UIImageView *obj = Label(
        box, Fit(@(bn::objectiveOf(c).c_str()), w - 16, 1),
        DestiniaTextWhite(), 1);
    Center(obj, w / 2, 26);
    NSString *progress = [NSString stringWithFormat:@"%d/%d",
                                                    c.progress,
                                                    c.target];
    UIImageView *p = Label(box, progress,
                           c.complete() ? DestiniaGold()
                                        : DestiniaTextWhite(),
                           2);
    Center(p, w / 2, 44);
    // Barra de progresso pixel: trilho escuro, preenchimento
    // dourado proporcional (sem canto arredondado).
    const CGFloat barX = 12, barW = w - 24, barY = 68, barH = 8;
    UIView *track = [[UIView alloc]
        initWithFrame:CGRectMake(barX, barY, barW, barH)];
    track.backgroundColor = DestiniaPanelFill();
    track.layer.borderColor = DestiniaGold().CGColor;
    track.layer.borderWidth = 1;
    [box addSubview:track];
    if (c.target > 0 && c.progress > 0) {
        const CGFloat fillW =
            floor((barW - 2) * c.progress / c.target);
        UIView *fill = [[UIView alloc]
            initWithFrame:CGRectMake(1, 1, MAX(1, fillW), barH - 2)];
        fill.backgroundColor =
            c.complete() ? DestiniaOrange() : DestiniaGold();
        [track addSubview:fill];
    }
    NSString *reward =
        [NSString stringWithFormat:@"RECOMPENSA %@",
                                   GoldText(c.rewardGold)];
    UIImageView *r = Label(box, Fit(reward, w - 16, 1),
                           DestiniaGold(), 1);
    Center(r, w / 2, 84);
    const char *blocked = bn::canClaim(_state, index);
    NSString *actionTitle;
    if (_busy) {
        actionTitle = @"AGUARDE...";
    } else if (c.claimed) {
        actionTitle = @"RESGATADO";
    } else if (_armed == index) {
        actionTitle = @"CONFIRMAR?";
    } else if (c.complete()) {
        actionTitle = [NSString
            stringWithFormat:@"RESGATAR %@", GoldText(c.rewardGold)];
    } else {
        actionTitle = @"EM ANDAMENTO";
    }
    DestiniaGameButton *action =
        [[DestiniaGameButton alloc] initWithTitle:actionTitle
                                             icon:nil
                                        textScale:1];
    action.tag = index;
    [action addTarget:self
                  action:@selector(claimTapped:)
        forControlEvents:UIControlEventTouchUpInside];
    action.accessibilityLabel = actionTitle;
    action.frame = CGRectMake(10, h - 48, w - 20, 38);
    action.enabled = !_busy && blocked == nullptr;
    [action setTitle:actionTitle
               color:_armed == index ? DestiniaOrange()
                                     : DestiniaTextWhite()];
    [box addSubview:action];
}

- (void)rebuild:(CGFloat)w height:(CGFloat)h {
    for (UIView *v in _content.subviews) [v removeFromSuperview];
    _content.frame = CGRectMake(0, 0, w, h);

    UIImageView *title =
        Label(_content, @"MURAL DE CONTRATOS", DestiniaOrange(), 3);
    Center(title, w / 2, 10);
    UIImage *board = DestiniaPixelIcon(DestiniaIconBounty(), 2);
    for (int side = 0; side < 2; ++side) {
        UIImageView *icon = [[UIImageView alloc] initWithImage:board];
        icon.layer.magnificationFilter = kCAFilterNearest;
        const CGFloat x = side == 0
                              ? CGRectGetMinX(title.frame) - 38
                              : CGRectGetMaxX(title.frame) + 10;
        icon.frame = CGRectMake(x, 7, 28, 28);
        [_content addSubview:icon];
    }
    NSString *head = @"";
    if (_state.available && _state.dateKey > 0) {
        head = [NSString
            stringWithFormat:@"NV %d   OURO %@   %02d/%02d/%04d",
                             _state.level, GoldText(_state.gold),
                             _state.dateKey % 100,
                             (_state.dateKey / 100) % 100,
                             _state.dateKey / 10000];
    }
    UIImageView *headLabel = Label(_content, head, DestiniaGold(), 2);
    Center(headLabel, w / 2, 40);

    const CGFloat cardY = 66;
    const CGFloat cardH = h - cardY - 86;
    const CGFloat cardW = floor((w - 48) / 3);
    if (_state.available) {
        for (int i = 0; i < bn::kContracts; ++i)
            [self card:i
                     x:12 + i * (cardW + 12)
                     y:cardY
                     w:cardW
                     h:cardH];
    } else {
        NSString *reason = _state.reason.empty()
            ? @"CONTRATOS INDISPONIVEIS"
            : @(_state.reason.c_str());
        UIImageView *r = Label(_content, Fit(reason, w - 24, 2),
                               DestiniaPotionRed(), 2);
        Center(r, w / 2, cardY + 30);
    }

    if (_armed >= 0) {
        const bn::Contract &c = _state.contracts[_armed];
        NSString *confirm = [NSString
            stringWithFormat:@"CONFIRMAR RESGATE DE %@?",
                             GoldText(c.rewardGold)];
        UIImageView *cLabel = Label(_content, Fit(confirm, w - 24, 1),
                                    DestiniaOrange(), 1);
        Center(cLabel, w / 2, h - 76);
    } else if (_message.length) {
        UIImageView *m = Label(_content, Fit(_message, w - 24, 1),
                               _messageOk ? DestiniaGold()
                                          : DestiniaPotionRed(),
                               1);
        Center(m, w / 2, h - 76);
    }
    UIImageView *hint = Label(
        _content,
        @"CONTRATOS NOVOS TODO DIA - PROGRESSO NO RASTREADOR MISSAO",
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

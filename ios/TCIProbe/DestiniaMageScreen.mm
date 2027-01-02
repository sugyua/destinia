#import "DestiniaMageScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

namespace mg = destinia_mage;

// Tela MAGO (build 72), visual de atualizacao oficial da Gamevil:
// caixa escura com moldura dourada, titulo laranja, fonte
// pixelada 5x7, retrato pixel do Mago (chapeu pontudo, barba,
// cajado com orbe) como os retratos da tela original de
// personagens, nada de UI moderna. Mostra o personagem atual,
// o perfil de atributos do Mago, as habilidades de magia
// recomendadas e o equipamento (cajados/robes do catalogo);
// consagrar/desfazer com confirmacao em 2 toques.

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

@implementation DestiniaMageScreen {
    DestiniaGameBox *_panel;
    UIView *_content;
    DestiniaGameButton *_back;
    mg::State _state;
    NSString *_message;
    BOOL _messageOk;
    BOOL _armed;
    BOOL _busy;
    BOOL _finished;
    BOOL _dirty;
    CGFloat _lastWidth, _lastHeight;
}
@synthesize closeHandler = _closeHandler;

- (void)applyState:(const mg::State &)state
           message:(NSString *)message
                ok:(BOOL)ok {
    _state = state;
    _message = [message copy];
    _messageOk = ok;
    _busy = NO;
    _armed = NO;
    _dirty = YES;
    [self.viewIfLoaded setNeedsLayout];
}

- (void)viewDidLoad {
    [super viewDidLoad];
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
    if (_armed) {
        _armed = NO;
        _dirty = YES;
        [self.view setNeedsLayout];
        return;
    }
    if (self.closeHandler) {
        _finished = YES;
        self.closeHandler();
    }
}

- (void)actionTapped {
    if (_busy || _finished || !self.actionHandler) return;
    const int kind = _state.isMage ? 1 : 0;
    const char *blocked =
        kind == 0 ? mg::canConsecrate(_state) : mg::canRevert(_state);
    if (blocked) return;
    if (!_armed) {
        _armed = YES;
        _dirty = YES;
        [self.view setNeedsLayout];
        return;
    }
    _armed = NO;
    _busy = YES;
    _dirty = YES;
    [self.view setNeedsLayout];
    self.actionHandler(kind);
}

- (void)rebuild:(CGFloat)w height:(CGFloat)h {
    for (UIView *v in _content.subviews) [v removeFromSuperview];
    _content.frame = CGRectMake(0, 0, w, h);

    UIImageView *title = Label(_content, @"MAGO", DestiniaOrange(), 3);
    Center(title, w / 2, 10);
    UIImage *staff = DestiniaPixelIcon(DestiniaIconMage(), 2);
    for (int side = 0; side < 2; ++side) {
        UIImageView *icon = [[UIImageView alloc] initWithImage:staff];
        icon.layer.magnificationFilter = kCAFilterNearest;
        const CGFloat x = side == 0
                              ? CGRectGetMinX(title.frame) - 38
                              : CGRectGetMaxX(title.frame) + 10;
        icon.frame = CGRectMake(x, 7, 28, 28);
        [_content addSubview:icon];
    }

    if (!_state.available) {
        NSString *reason = _state.reason.empty()
            ? @"MAGO INDISPONIVEL"
            : @(_state.reason.c_str());
        UIImageView *r = Label(_content, Fit(reason, w - 24, 2),
                               DestiniaPotionRed(), 2);
        Center(r, w / 2, 70);
        UIImageView *hint = Label(
            _content,
            Fit(@"CRIE UM PERSONAGEM NOVO NA TELA ORIGINAL, ENTRE "
                @"NO JOGO E ABRA O MAGO AQUI",
                w - 24, 1),
            DestiniaTextGray(), 1);
        Center(hint, w / 2, 110);
        return;
    }

    // Retrato grande a esquerda, caixa dourada como na selecao
    // original de personagens.
    const CGFloat portraitBox = 124;
    DestiniaGameBox *portrait = [[DestiniaGameBox alloc]
        initWithFrame:CGRectMake(14, 52, portraitBox, portraitBox + 34)];
    portrait.hot = _state.isMage;
    [_content addSubview:portrait];
    UIImageView *face = [[UIImageView alloc]
        initWithImage:DestiniaPixelIcon(DestiniaIconMage(), 7)];
    face.layer.magnificationFilter = kCAFilterNearest;
    face.frame = CGRectMake((portraitBox - 98) / 2, 10, 98, 98);
    [portrait addSubview:face];
    UIImageView *className = Label(
        portrait, _state.isMage ? @"MAGO" : @"MAGO?", DestiniaOrange(), 2);
    Center(className, portraitBox / 2, portraitBox + 6);

    const CGFloat x = 14 + portraitBox + 16;
    const CGFloat textW = w - x - 14;
    CGFloat y = 52;
    NSString *head = [NSString
        stringWithFormat:@"PERSONAGEM %d   NV %d%@",
                         _state.slot + 1, _state.level,
                         _state.isMage ? @"   CLASSE: MAGO" : @""];
    UIImageView *headLabel =
        Label(_content, Fit(head, textW, 2), DestiniaGold(), 2);
    headLabel.frame = CGRectMake(x, y, headLabel.image.size.width, 16);
    y += 24;
    NSString *attrsNow = [NSString
        stringWithFormat:@"ATUAL: %@",
                         @(mg::attrLine(_state.attrs).c_str())];
    UIImageView *now =
        Label(_content, Fit(attrsNow, textW, 1), DestiniaTextWhite(), 1);
    now.frame = CGRectMake(x, y, now.image.size.width, 8);
    y += 14;
    NSString *attrsMage = [NSString
        stringWithFormat:@"MAGO:  %@  (INT+7 FOR-4 VIT-3)",
                         @(mg::attrLine(_state.target).c_str())];
    UIImageView *mage =
        Label(_content, Fit(attrsMage, textW, 1), DestiniaOrange(), 1);
    mage.frame = CGRectMake(x, y, mage.image.size.width, 8);
    y += 20;
    UIImageView *skillsTitle =
        Label(_content, @"MAGIAS RECOMENDADAS:", DestiniaGold(), 1);
    skillsTitle.frame =
        CGRectMake(x, y, skillsTitle.image.size.width, 8);
    y += 13;
    for (const auto &tip : mg::kSkillTips) {
        NSString *line = [NSString
            stringWithFormat:@"- %s: %s", tip.nome, tip.efeito];
        UIImageView *l = Label(_content, Fit(line, textW, 1),
                               DestiniaTextWhite(), 1);
        l.frame = CGRectMake(x, y, l.image.size.width, 8);
        y += 12;
    }
    y += 4;
    UIImageView *equip = Label(
        _content,
        Fit(@"EQUIPAMENTO: CAJADOS E ROBES NA ABA MAGO DO CODEX",
            textW, 1),
        DestiniaTextGray(), 1);
    equip.frame = CGRectMake(x, y, equip.image.size.width, 8);
    y += 14;
    NSString *points = [NSString
        stringWithFormat:@"PONTOS DE HABILIDADE: %d LIVRES, %d "
                         @"GASTOS (VOLTAM AO CONSAGRAR)",
                         _state.skillPoints, _state.skillSpent];
    UIImageView *pts = Label(_content, Fit(points, textW, 1),
                             DestiniaTextGray(), 1);
    pts.frame = CGRectMake(x, y, pts.image.size.width, 8);

    // Acao principal + confirmacao/mensagem + dica de criacao.
    const int kind = _state.isMage ? 1 : 0;
    const char *blocked =
        kind == 0 ? mg::canConsecrate(_state) : mg::canRevert(_state);
    NSString *actionTitle;
    if (_busy) {
        actionTitle = @"AGUARDE...";
    } else if (_armed) {
        actionTitle = kind == 0 ? @"CONFIRMAR MAGO?" : @"CONFIRMAR?";
    } else if (kind == 0) {
        actionTitle = @"CONSAGRAR MAGO";
    } else {
        actionTitle = @"DESFAZER MAGO";
    }
    DestiniaGameButton *action =
        [[DestiniaGameButton alloc] initWithTitle:actionTitle
                                             icon:DestiniaIconMage()
                                        textScale:2];
    [action addTarget:self
                  action:@selector(actionTapped)
        forControlEvents:UIControlEventTouchUpInside];
    action.accessibilityLabel = actionTitle;
    action.frame = CGRectMake(14, h - 92, 250, 40);
    action.enabled = !_busy && blocked == nullptr;
    [action setTitle:actionTitle
               color:_armed ? DestiniaOrange() : DestiniaTextWhite()];
    [_content addSubview:action];

    if (_armed) {
        NSString *confirm = kind == 0
            ? @"CONFIRMAR? ATRIBUTOS VIRAM PERFIL MAGO E OS PONTOS "
              @"DE HABILIDADE VOLTAM. BACKUP ANTES, DESFAZER DEPOIS."
            : @"CONFIRMAR? ATRIBUTOS VOLTAM AO PERFIL BASE. "
              @"HABILIDADES NAO MUDAM.";
        UIImageView *c = Label(_content, Fit(confirm, w - 24, 1),
                               DestiniaOrange(), 1);
        c.frame = CGRectMake(14, h - 44, c.image.size.width, 8);
    } else if (_message.length) {
        UIImageView *m = Label(_content, Fit(_message, w - 24, 1),
                               _messageOk ? DestiniaGold()
                                          : DestiniaPotionRed(),
                               1);
        m.frame = CGRectMake(14, h - 44, m.image.size.width, 8);
    }
    UIImageView *hint = Label(
        _content,
        Fit(@"NOVO MAGO: CRIE GUERREIRO EM SLOT LIVRE NA TELA "
            @"ORIGINAL, ENTRE NO JOGO E CONSAGRE AQUI",
            w - 24, 1),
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

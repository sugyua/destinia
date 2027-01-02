#import "DestiniaStashScreen.h"
#import "DestiniaPixelUI.h"

#import <QuartzCore/QuartzCore.h>

namespace st = destinia_stash;

// Tela do bau compartilhado (build 69), visual de atualizacao
// oficial da Gamevil: caixa escura com moldura dourada, titulo
// laranja, fonte pixelada 5x7, grade de slots no estilo do
// inventario original (caixinha escura, moldura na cor da
// raridade), nada de UI moderna. Abas BAU (2 paginas de 24) e
// MOCHILA (itens do personagem, paginados de 24); tocar num slot
// seleciona e mostra o detalhe; GUARDAR/RETIRAR pede confirmacao
// no proprio botao (2 toques) e a tela fica aberta aguardando o
// estado relido do runtime.

static UIColor *RarityUIColor(int rank) {
    switch (rank) {
        case 1: return [UIColor colorWithRed:0.25 green:0.95 blue:0.35 alpha:1];
        case 2: return [UIColor colorWithRed:0.30 green:0.55 blue:1.00 alpha:1];
        case 3: return [UIColor colorWithRed:0.75 green:0.45 blue:1.00 alpha:1];
        case 4: return DestiniaOrange();
        default: return DestiniaTextWhite();
    }
}

// Slot da grade: caixinha do inventario original. Desenha a propria
// moldura (cor da raridade, laranja quando selecionado), icone
// pixel por tipo e selos (xN, E de equipado).
@interface DestiniaStashSlot : UIControl
@property(nonatomic, strong) UIImageView *iconView;
@property(nonatomic, strong) UIImageView *badgeView;
@property(nonatomic, strong) UIColor *frameColor;
@property(nonatomic, assign) BOOL selectedSlot;
@property(nonatomic, assign) BOOL emptySlot;
@end

@implementation DestiniaStashSlot
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = [UIColor clearColor];
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitButton;
        _frameColor = DestiniaInnerLine();
        _iconView = [[UIImageView alloc] initWithFrame:CGRectZero];
        _iconView.layer.magnificationFilter = kCAFilterNearest;
        _iconView.contentMode = UIViewContentModeTopLeft;
        [self addSubview:_iconView];
        _badgeView = [[UIImageView alloc] initWithFrame:CGRectZero];
        _badgeView.layer.magnificationFilter = kCAFilterNearest;
        _badgeView.contentMode = UIViewContentModeTopLeft;
        [self addSubview:_badgeView];
    }
    return self;
}
- (void)setSelectedSlot:(BOOL)selected {
    _selectedSlot = selected;
    [self setNeedsDisplay];
}
- (void)layoutSubviews {
    [super layoutSubviews];
    const CGFloat w = self.bounds.size.width;
    const CGFloat h = self.bounds.size.height;
    _iconView.frame = CGRectMake(floor((w - 28) / 2), 3, 28, 28);
    CGSize badge = _badgeView.image.size;
    _badgeView.frame = CGRectMake(w - badge.width - 3,
                                  h - badge.height - 2,
                                  badge.width, badge.height);
}
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    [(self.selectedSlot ? DestiniaBoxFillHot() : DestiniaBoxFill())
        setFill];
    CGContextFillRect(ctx, rect);
    UIColor *border = self.selectedSlot ? DestiniaOrange()
                                        : self.frameColor;
    [border setStroke];
    CGContextSetLineWidth(ctx, self.selectedSlot ? 3 : 2);
    CGContextStrokeRect(ctx, CGRectInset(rect, 1, 1));
    [DestiniaInnerLine() setStroke];
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokeRect(ctx, CGRectInset(rect, 4.5, 4.5));
    if (self.emptySlot) {
        // Slot vazio: pontinho central, como vaga livre do inventario.
        [DestiniaInnerLine() setFill];
        CGContextFillRect(ctx, CGRectMake(rect.size.width / 2 - 2,
                                          rect.size.height / 2 - 2,
                                          4, 4));
    }
}
@end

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
// Corta o texto p/ caber na largura, com largura medida da fonte.
static NSString *Fit(NSString *text, CGFloat width, int scale) {
    if (DestiniaPixelTextWidth(text, scale) <= width) return text;
    while (text.length > 1 &&
           DestiniaPixelTextWidth([text stringByAppendingString:@".."],
                                  scale) > width)
        text = [text substringToIndex:text.length - 1];
    return [text stringByAppendingString:@".."];
}

@implementation DestiniaStashScreen {
    DestiniaGameBox *_panel;
    UIView *_content;
    DestiniaGameButton *_back;
    st::State _state;
    NSString *_message;
    BOOL _messageOk;
    int _tab;      // 0 = BAU, 1 = MOCHILA
    int _page;     // pagina de 24 dentro da aba
    int _selected; // indice global na aba, -1 = nenhum
    BOOL _armed;   // confirmacao armada (2o toque executa)
    BOOL _busy;    // transferencia em andamento
    BOOL _finished;
    BOOL _dirty;
    CGFloat _lastWidth, _lastHeight;
}
@synthesize closeHandler = _closeHandler;

- (void)applyState:(const st::State &)state
           message:(NSString *)message
                ok:(BOOL)ok {
    _state = state;
    _message = [message copy];
    _messageOk = ok;
    _busy = NO;
    _armed = NO;
    // Selecao fora do intervalo (item saiu da lista) limpa sozinha.
    const int total = [self totalInTab];
    if (_selected >= total) _selected = -1;
    [self clampPage];
    _dirty = YES;
    [self.viewIfLoaded setNeedsLayout];
}

- (int)totalInTab {
    return static_cast<int>(_tab == 0 ? _state.stashItems.size()
                                      : _state.bagItems.size());
}
- (int)pageCount {
    const int total = _tab == 0 ? st::kCapacity : [self totalInTab];
    return MAX(1, (MAX(total, 1) + st::kPageSize - 1) / st::kPageSize);
}
- (void)clampPage {
    _page = MIN(MAX(_page, 0), [self pageCount] - 1);
}
- (const st::Item *)selectedItem {
    const auto &items = _tab == 0 ? _state.stashItems : _state.bagItems;
    if (_selected < 0 || _selected >= static_cast<int>(items.size()))
        return nullptr;
    return &items[static_cast<size_t>(_selected)];
}
- (const char *)selectedBlocked {
    if (_selected < 0) return "ESCOLHA UM ITEM";
    return _tab == 1 ? st::canDeposit(_state, _selected)
                     : st::canWithdraw(_state, _selected);
}

- (void)viewDidLoad {
    [super viewDidLoad];
    _tab = 0;
    _page = 0;
    _selected = -1;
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
- (void)tabTapped:(UIControl *)sender {
    if (_busy) return;
    _tab = static_cast<int>(sender.tag);
    _page = 0;
    _selected = -1;
    _armed = NO;
    _dirty = YES;
    [self.view setNeedsLayout];
}
- (void)pageTapped:(UIControl *)sender {
    if (_busy) return;
    _page += sender.tag == 1 ? 1 : -1;
    [self clampPage];
    _armed = NO;
    _dirty = YES;
    [self.view setNeedsLayout];
}
- (void)slotTapped:(UIControl *)sender {
    if (_busy) return;
    const int index = static_cast<int>(sender.tag);
    if (index >= [self totalInTab]) return; // slot vazio nao seleciona
    if (_selected != index) _armed = NO;
    _selected = index;
    _dirty = YES;
    [self.view setNeedsLayout];
}
- (void)actionTapped {
    if (_busy || _finished || !self.transferHandler) return;
    if ([self selectedBlocked] != nullptr) return;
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
    self.transferHandler(_tab == 1, _selected);
}

- (DestiniaGameButton *)button:(NSString *)title
                        inView:(UIView *)parent
                        action:(SEL)action
                           tag:(int)tag {
    DestiniaGameButton *b =
        [[DestiniaGameButton alloc] initWithTitle:title
                                             icon:nil
                                        textScale:2];
    b.tag = tag;
    [b addTarget:self
                  action:action
        forControlEvents:UIControlEventTouchUpInside];
    [parent addSubview:b];
    return b;
}

- (void)rebuild:(CGFloat)w height:(CGFloat)h {
    for (UIView *v in _content.subviews) [v removeFromSuperview];
    _content.frame = CGRectMake(0, 0, w, h);

    // Titulo com baus dos dois lados + contador N/48.
    UIImageView *title =
        Label(_content, @"BAU COMPARTILHADO", DestiniaOrange(), 3);
    Center(title, w / 2, 10);
    UIImage *chest = DestiniaPixelIcon(DestiniaIconChest(), 2);
    for (int side = 0; side < 2; ++side) {
        UIImageView *icon = [[UIImageView alloc] initWithImage:chest];
        icon.layer.magnificationFilter = kCAFilterNearest;
        const CGFloat x = side == 0
                              ? CGRectGetMinX(title.frame) - 38
                              : CGRectGetMaxX(title.frame) + 10;
        icon.frame = CGRectMake(x, 7, 28, 28);
        [_content addSubview:icon];
    }
    NSString *counter = [NSString
        stringWithFormat:@"%d/%d",
                         static_cast<int>(_state.stashItems.size()),
                         st::kCapacity];
    UIImageView *count = Label(_content, counter, DestiniaGold(), 2);
    count.frame = CGRectMake(w - count.image.size.width - 14, 14,
                             count.image.size.width, 16);

    // Abas BAU / MOCHILA + paginas.
    const CGFloat tabY = 42;
    DestiniaGameButton *tabStash = [self button:@"BAU"
                                         inView:_content
                                         action:@selector(tabTapped:)
                                            tag:0];
    tabStash.frame = CGRectMake(12, tabY, 110, 34);
    [tabStash setTitle:@"BAU"
                 color:_tab == 0 ? DestiniaOrange()
                                 : DestiniaTextGray()];
    DestiniaGameButton *tabBag = [self button:@"MOCHILA"
                                       inView:_content
                                       action:@selector(tabTapped:)
                                          tag:1];
    tabBag.frame = CGRectMake(128, tabY, 150, 34);
    [tabBag setTitle:@"MOCHILA"
               color:_tab == 1 ? DestiniaOrange() : DestiniaTextGray()];
    if ([self pageCount] > 1) {
        DestiniaGameButton *prev = [self button:@"<"
                                         inView:_content
                                         action:@selector(pageTapped:)
                                            tag:0];
        prev.frame = CGRectMake(w - 150, tabY, 40, 34);
        prev.enabled = _page > 0;
        NSString *pageText = [NSString
            stringWithFormat:@"PAG %d/%d", _page + 1, [self pageCount]];
        UIImageView *pageLabel =
            Label(_content, pageText, DestiniaGold(), 2);
        pageLabel.frame = CGRectMake(w - 104, tabY + 9,
                                     pageLabel.image.size.width, 16);
        DestiniaGameButton *next = [self button:@">"
                                         inView:_content
                                         action:@selector(pageTapped:)
                                            tag:1];
        next.frame = CGRectMake(w - 52, tabY, 40, 34);
        next.enabled = _page + 1 < [self pageCount];
    }

    // Grade 6x4 de slots (24 por pagina, estilo inventario).
    const CGFloat gridX = 12, gridY = 84;
    const CGFloat gridW = w - 24;
    const CGFloat slotW = floor((gridW - 5 * 6) / 6);
    const CGFloat detailH = 74;
    const CGFloat gridH = h - gridY - detailH - 58;
    const CGFloat slotH = floor((gridH - 3 * 6) / 4);
    const auto &items = _tab == 0 ? _state.stashItems : _state.bagItems;
    for (int at = 0; at < st::kPageSize; ++at) {
        const int index = _page * st::kPageSize + at;
        const int col = at % 6, row = at / 6;
        DestiniaStashSlot *slot = [[DestiniaStashSlot alloc]
            initWithFrame:CGRectMake(gridX + col * (slotW + 6),
                                     gridY + row * (slotH + 6),
                                     slotW, slotH)];
        slot.tag = index;
        const bool hasItem = index < static_cast<int>(items.size());
        slot.emptySlot = !hasItem;
        slot.selectedSlot = hasItem && index == _selected;
        if (hasItem) {
            const st::Item &item = items[static_cast<size_t>(index)];
            slot.frameColor = item.kind == 0
                                  ? RarityUIColor(item.rank)
                                  : DestiniaGold();
            NSArray<NSString *> *icon =
                item.kind == 0 ? DestiniaIconChest()
                : item.id < 5  ? DestiniaIconPotionRed()
                : item.id < 10 ? DestiniaIconPotionBlue()
                               : DestiniaIconImport();
            slot.iconView.image = DestiniaPixelIcon(icon, 2);
            NSString *badge = item.equipped
                                  ? @"E"
                                  : (item.qty > 1
                                         ? [NSString stringWithFormat:
                                               @"x%d", item.qty]
                                         : nil);
            if (badge)
                slot.badgeView.image = DestiniaPixelTextImage(
                    badge,
                    item.equipped ? DestiniaOrange()
                                  : DestiniaTextWhite(),
                    1);
            slot.accessibilityLabel = @(
                st::displayLine(item).c_str());
            [slot addTarget:self
                          action:@selector(slotTapped:)
                forControlEvents:UIControlEventTouchUpInside];
        } else {
            slot.accessibilityLabel = @"Slot vazio";
        }
        [_content addSubview:slot];
    }

    // Detalhe + mensagem + acao.
    const CGFloat detailY = h - detailH - 52;
    NSString *detail = @"";
    UIColor *detailColor = DestiniaTextGray();
    if (!_state.available) {
        detail = @(_state.reason.empty() ? "BAU INDISPONIVEL"
                                         : _state.reason.c_str());
        detailColor = DestiniaPotionRed();
    } else if (const st::Item *item = [self selectedItem]) {
        detail = @(st::displayLine(*item).c_str());
        detailColor = item->kind == 0 ? RarityUIColor(item->rank)
                                      : DestiniaTextWhite();
        NSString *sub = nil;
        if (item->kind == 0) {
            sub = [NSString
                stringWithFormat:@"%s %s NV%d",
                                 st::typeName(item->type),
                                 st::rarityName(item->rank),
                                 item->level];
        } else {
            sub = [NSString stringWithFormat:@"ITEM x%d", item->qty];
        }
        if (item->equipped) sub = [sub stringByAppendingString:@" - EQUIPADO"];
        UIImageView *subLabel = Label(_content, Fit(sub, w - 220, 1),
                                      DestiniaTextGray(), 1);
        subLabel.frame = CGRectMake(14, detailY + 22,
                                    subLabel.image.size.width, 8);
    } else {
        detail = _tab == 0
                     ? (_state.stashItems.empty()
                            ? @"BAU VAZIO - GUARDE ITENS DA MOCHILA"
                            : @"ESCOLHA UM ITEM DO BAU")
                     : @"ESCOLHA UM ITEM DA MOCHILA";
    }
    UIImageView *detailLabel =
        Label(_content, Fit(detail, w - 220, 2), detailColor, 2);
    detailLabel.frame = CGRectMake(14, detailY,
                                   detailLabel.image.size.width, 16);

    if (_message.length) {
        UIImageView *message = Label(
            _content, Fit(_message, w - 24, 1),
            _messageOk ? DestiniaGold() : DestiniaPotionRed(), 1);
        message.frame = CGRectMake(14, detailY + 36,
                                   message.image.size.width, 8);
    } else if (const char *blocked = [self selectedBlocked];
               blocked && _selected >= 0 && _state.available) {
        UIImageView *note = Label(_content, @(blocked),
                                  DestiniaPotionRed(), 1);
        note.frame = CGRectMake(14, detailY + 36,
                                note.image.size.width, 8);
    }

    NSString *actionTitle = _busy ? @"AGUARDE..."
                                  : (_armed ? @"CONFIRMAR?"
                                            : (_tab == 1 ? @"GUARDAR"
                                                         : @"RETIRAR"));
    DestiniaGameButton *action = [self button:actionTitle
                                       inView:_content
                                       action:@selector(actionTapped)
                                          tag:0];
    action.frame = CGRectMake(w - 196, detailY - 2, 184, 40);
    action.enabled = !_busy && [self selectedBlocked] == nullptr;
    [action setTitle:actionTitle
               color:_armed ? DestiniaOrange() : DestiniaTextWhite()];

    UIImageView *hint = Label(
        _content,
        @"COMPARTILHADO ENTRE TODOS OS PERSONAGENS",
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

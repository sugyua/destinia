#import "DestiniaTeleportScreen.h"
#import "DestiniaPixelUI.h"
#include "destinia_teleport.h"

namespace tp = destinia_teleport;

// Mantem nome e preco alinhados mesmo quando o botao muda de largura.
@interface DestiniaTeleportRow : DestiniaGameButton
@property(nonatomic,strong) UIImageView *price;
@end
@implementation DestiniaTeleportRow
- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize s = self.price.image.size;
    self.price.frame = CGRectMake(self.bounds.size.width-s.width-10,
                                  floor((self.bounds.size.height-s.height)/2),s.width,s.height);
    CGRect f = self.textView.frame;
    f.origin.x = 10;
    self.textView.frame = f;
}
@end

@interface DestiniaTeleportList : UIScrollView
@end
@implementation DestiniaTeleportList
- (BOOL)touchesShouldCancelInContentView:(UIView *)view {
    if ([view isKindOfClass:DestiniaTeleportRow.class]) return YES;
    return [super touchesShouldCancelInContentView:view];
}
@end

static UIImageView *Label(UIView *parent, NSString *s, UIColor *color, int scale) {
    UIImageView *label = DestiniaPixelLabel(s,color,scale);
    [parent addSubview:label];
    return label;
}
static void Center(UIImageView *label, CGFloat x, CGFloat y) {
    CGSize s = label.image.size;
    label.frame = CGRectMake(floor(x-s.width/2),y,s.width,s.height);
}
@implementation DestiniaTeleportScreen {
    DestiniaGameBox *_panel;
    UIScrollView *_list;
    UIView *_rows;
    UIView *_footer, *_dialog;
    UIImageView *_title, *_left, *_right;
    DestiniaGameButton *_back;
    int _selected;
    BOOL _finished, _dirty;
    CGFloat _lastWidth;
}
@synthesize closeHandler = _closeHandler;

- (tp::State)state {
    return {_currentArea,_currentMap,_gold,static_cast<bool>(_available && self.teleportHandler)};
}
- (void)invalidateContents {
    _dirty = YES;
    [self.viewIfLoaded setNeedsLayout];
}
- (void)setCurrentArea:(int)v { _currentArea = v; [self invalidateContents]; }
- (void)setCurrentMap:(int)v { _currentMap = v; [self invalidateContents]; }
- (void)setGold:(int64_t)v { _gold = v; [self invalidateContents]; }
- (void)setAvailable:(BOOL)v { _available = v; [self invalidateContents]; }
- (void)setTeleportHandler:(void (^)(int))v {
    _teleportHandler = [v copy];
    [self invalidateContents];
}
- (DestiniaGameButton *)button:(NSString *)name inView:(UIView *)parent action:(SEL)action {
    DestiniaGameButton *b = [[DestiniaGameButton alloc] initWithTitle:name icon:nil textScale:2];
    [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    [parent addSubview:b];
    return b;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    _selected = -1;
    _dirty = YES;
    self.view.backgroundColor = UIColor.blackColor;
    _panel = [[DestiniaGameBox alloc] initWithFrame:CGRectZero];
    [self.view addSubview:_panel];
    _title = Label(_panel,@"TELEPORTE",DestiniaOrange(),3);
    UIImage *portal = DestiniaPixelIcon(DestiniaIconPortal(),2);
    _left = [[UIImageView alloc] initWithImage:portal];
    _right = [[UIImageView alloc] initWithImage:portal];
    [_panel addSubview:_left];
    [_panel addSubview:_right];
    _list = [DestiniaTeleportList new];
    _list.showsVerticalScrollIndicator = NO;
    _list.bounces = NO;
    _list.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    [_panel addSubview:_list];
    _rows = [UIView new];
    [_list addSubview:_rows];
    _footer = [UIView new];
    _dialog = [UIView new];
    [_panel addSubview:_footer];
    [_panel addSubview:_dialog];
    _back = [self button:@"VOLTAR" inView:_panel action:@selector(backTapped)];
}
- (void)pick:(UIControl *)sender {
    int i = (int)sender.tag;
    if (_finished || _selected >= 0 || tp::canTeleport([self state],i) != tp::Reason::ok) return;
    _selected = i;
    [self invalidateContents];
}
- (void)confirmTapped {
    int i = _selected;
    if (_finished || tp::canTeleport([self state],i) != tp::Reason::ok) {
        [self invalidateContents];
        return;
    }
    _finished = YES;
    void (^close)(void) = self.closeHandler;
    self.teleportHandler(i);
    if (close) close();
}
- (void)backTapped {
    if (_finished) return;
    if (_selected >= 0) {
        _selected = -1;
        [self invalidateContents];
    } else if (self.closeHandler) {
        _finished = YES;
        self.closeHandler();
    }
}
- (void)buildList:(tp::State)s {
    CGFloat width = _list.bounds.size.width;
    CGFloat y = 0;
    for (int i=0; i<tp::count; ++i) {
        const auto &d = tp::destinations[i];
        if (!i || tp::destinations[i-1].kind != d.kind) {
            UIImageView *section = Label(_rows,d.kind == tp::Kind::city ? @"CIDADES" : @"CHEFES",DestiniaGold(),2);
            section.frame = CGRectMake(6,y+3,100,16);
            y += 23;
        }
        auto reason = tp::canTeleport(s,i);
        BOOL here = s.area == d.area && s.map == d.map;
        BOOL poor = s.gold < d.cost;
        NSString *name = @(d.name);
        NSString *cost = @(tp::formatCost(d).c_str());
        NSString *detail = here ? [@"VOCE ESTA AQUI - " stringByAppendingString:cost] : cost;
        int scale = DestiniaPixelTextWidth(name,2)+DestiniaPixelTextWidth(detail,2)+32 <= width ? 2 : 1;
        DestiniaTeleportRow *row = [[DestiniaTeleportRow alloc] initWithTitle:name icon:nil textScale:scale];
        row.tag = i;
        row.enabled = reason == tp::Reason::ok;
        [row setTitle:name color:row.enabled ? DestiniaTextWhite() : DestiniaTextGray()];
        row.price = Label(row,detail,poor ? DestiniaPotionRed() : DestiniaGold(),scale);
        row.accessibilityLabel = [NSString stringWithFormat:@"%@, %@",name,detail];
        row.frame = CGRectMake(0,y,width,38);
        [row addTarget:self action:@selector(pick:) forControlEvents:UIControlEventTouchUpInside];
        [_rows addSubview:row];
        y += 42;
    }
    _list.contentSize = CGSizeMake(width,y);
    _rows.frame = CGRectMake(0,0,width,y);
}
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGRect safe = self.view.safeAreaLayoutGuide.layoutFrame;
    CGFloat w = MIN(720,safe.size.width-16), h = MIN(360,safe.size.height-12);
    if (w <= 0 || h <= 100) return;
    _panel.frame = CGRectMake(floor(CGRectGetMidX(safe)-w/2),floor(CGRectGetMidY(safe)-h/2),w,h);
    Center(_title,w/2,12);
    Center(_left,CGRectGetMinX(_title.frame)-22,9);
    Center(_right,CGRectGetMaxX(_title.frame)+22,9);
    _list.frame = CGRectMake(12,44,w-24,h-104);
    _dialog.frame = _list.frame;
    _footer.frame = CGRectMake(12,h-57,w-24,50);
    _back.frame = CGRectMake(w-118,h-46,106,36);
    if (!_dirty && w == _lastWidth) return;
    _lastWidth = w;
    _dirty = NO;
    tp::State s = [self state];
    if (tp::canTeleport(s,_selected) != tp::Reason::ok) _selected = -1;
    for (UIView *container in @[_footer,_dialog,_rows])
        for (UIView *v in container.subviews) [v removeFromSuperview];
    [self buildList:s];
    _list.hidden = _selected >= 0;
    _dialog.hidden = !_list.hidden;
    NSString *warn = !s.available || s.gold < 0 ? @"TELEPORTE INDISPONIVEL" :
        (!tp::isSafeCity(s.area,s.map) ? @"SO EM CIDADE SEGURA - PROCURE UMA CIDADE" : @"");
    UIImageView *money = Label(_footer,s.gold >= 0 ? [NSString stringWithFormat:@"OURO: %lld G",(long long)s.gold] : @"OURO: ? G",DestiniaGold(),2);
    money.frame = CGRectMake(0,9,money.image.size.width,16);
    if (warn.length) {
        UIImageView *note = Label(_footer,warn,DestiniaPotionRed(),1);
        note.frame = CGRectMake(0,33,note.image.size.width,8);
    }
    if (_selected >= 0) {
        auto d = tp::destinationAt(_selected);
        CGFloat mid = _dialog.bounds.size.width/2;
        Center(Label(_dialog,@(d->name),DestiniaTextWhite(),2),mid,4);
        Center(Label(_dialog,@(tp::formatCost(*d).c_str()),DestiniaGold(),2),mid,28);
        [self button:@"CONFIRMAR" inView:_dialog action:@selector(confirmTapped)].frame =
            CGRectMake(floor(mid-80),53,160,40);
    }
}
@end

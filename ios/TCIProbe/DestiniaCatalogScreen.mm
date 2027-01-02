#import "DestiniaCatalogScreen.h"
#import "DestiniaPixelUI.h"
#include "destinia_codex.h"

namespace cat = destinia_catalog;
namespace cod = destinia_codex;

static UIColor *RGB(uint16_t value) {
  return [UIColor colorWithRed:((value >> 11) & 31) / 31.0
                         green:((value >> 5) & 63) / 63.0
                          blue:(value & 31) / 31.0
                         alpha:1];
}
static NSString *PixelString(const std::string &text) {
  NSString *s = [NSString stringWithUTF8String:text.c_str()].uppercaseString;
  // A fonte tem parenteses, mas nao tem colchetes.
  return [[s stringByReplacingOccurrencesOfString:@"[" withString:@"("]
      stringByReplacingOccurrencesOfString:@"]"
                                withString:@")"];
}
static NSString *Fit(NSString *s, CGFloat width, NSInteger scale) {
  NSUInteger limit = (NSUInteger)MAX(0, floor((width - 2) / (6 * scale)));
  if (s.length <= limit)
    return s;
  if (limit < 4)
    return @"";
  return [[s substringToIndex:limit - 3] stringByAppendingString:@"..."];
}
static void Caption(UIView *parent, NSString *s, UIColor *color,
                    NSInteger scale, CGFloat cx, CGFloat cy) {
  UIImageView *v = DestiniaPixelLabel(s, color, scale);
  v.frame = (CGRect){CGPointZero, v.image.size};
  v.center = CGPointMake(floor(cx), floor(cy));
  [parent addSubview:v];
}
@interface DestiniaCatalogTable : UITableView
@end
@implementation DestiniaCatalogTable
- (BOOL)touchesShouldCancelInContentView:(UIView *)view {
  if ([view isKindOfClass:DestiniaGameButton.class])
    return YES;
  return [super touchesShouldCancelInContentView:view];
}
@end

struct CatalogRow {
  std::string title;
  uint16_t color;
  int key;
};
@interface DestiniaCatalogScreen () <UITableViewDataSource>
@end
@implementation DestiniaCatalogScreen {
  DestiniaGameBox *_panel;
  DestiniaCatalogTable *_table;
  std::vector<CatalogRow> _rows;
  cod::CodexMetadata _db;
  cod::CodexInfoView _detail;
  int _tab, _classe, _category, _filter, _page, _key;
  BOOL _attempted, _loaded, _closed, _dirty;
  CGRect _lastFrame;
  NSString *_heading;
  CFTimeInterval _lastBack;
}
@synthesize closeHandler = _closeHandler;

- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.blackColor;
  _panel = [DestiniaGameBox new];
  [self.view addSubview:_panel];
  _classe = 1;
  _key = -1;
  _dirty = YES;
}
- (void)invalidate {
  _dirty = YES;
  [self.view setNeedsLayout];
}
- (void)back {
  CFTimeInterval now = CACurrentMediaTime();
  if (_closed || now - _lastBack < 0.35)
    return;
  _lastBack = now;
  if (_key >= 0) {
    _key = -1;
    _detail = {};
    [self invalidate];
    return;
  }
  _closed = YES;
  if (self.closeHandler)
    self.closeHandler();
}
- (void)choose:(DestiniaGameButton *)button {
  if (_closed || _dirty)
    return;
  NSInteger tag = button.tag;
  if (tag < 2) {
    _tab = (int)tag;
    _key = -1;
    _detail = {};
    if (_tab && !_attempted) {
      _attempted = YES;
      const char *path = self.assetsPath.fileSystemRepresentation;
      try {
        _loaded = path && *path && _db.load(path);
      } catch (...) {
        _loaded = NO;
      }
    }
  } else if (tag < 13)
    _classe = (int)tag - 9;
  else if (tag < 22)
    _category = (int)tag - 20;
  else if (tag < 33)
    _filter = (int)tag - 30;
  else
    _page = (int)tag - 40;
  [self invalidate];
}
- (void)openRow:(DestiniaGameButton *)sender {
  if (_key >= 0 || _dirty || _closed || sender.tag < 0 ||
      (size_t)sender.tag >= _rows.size())
    return;
  auto &row = _rows[(size_t)sender.tag];
  _heading = PixelString(row.title);
  _key = row.key;
  _page = 0;
  if (_tab)
    _detail = _db.view(_key);
  [self invalidate];
}
- (void)controls:(NSArray<NSString *> *)titles
           first:(int)first
          active:(int)active
               y:(CGFloat)y {
  CGFloat gap = 3, x = 8,
          width =
              floor((_panel.bounds.size.width - 16 - gap * (titles.count - 1)) /
                    titles.count);
  for (NSUInteger i = 0; i < titles.count; ++i) {
    NSInteger scale =
        DestiniaPixelTextWidth(titles[i], 2) + 12 <= width ? 2 : 1;
    DestiniaGameButton *b = [[DestiniaGameButton alloc] initWithTitle:titles[i]
                                                                 icon:nil
                                                            textScale:scale];
    b.tag = first + i;
    if ((int)i == active)
      [b setTitle:titles[i] color:DestiniaOrange()];
    [b addTarget:self
                  action:@selector(choose:)
        forControlEvents:UIControlEventTouchUpInside];
    b.frame = CGRectMake(x, y, width, 28);
    [_panel addSubview:b];
    x += width + gap;
  }
}
- (void)viewDidLayoutSubviews {
  [super viewDidLayoutSubviews];
  CGRect safe = self.view.safeAreaLayoutGuide.layoutFrame;
  CGFloat w = MIN(720, safe.size.width - 16), h = MIN(360, safe.size.height - 12);
  if (w <= 0 || h <= 0)
    return;
  CGRect frame = CGRectMake(floor(CGRectGetMidX(safe) - w / 2),
                            floor(CGRectGetMidY(safe) - h / 2), w, h);
  if (!_dirty && CGRectEqualToRect(frame, _lastFrame))
    return;
  _dirty = NO;
  _lastFrame = frame;
  _panel.frame = frame;
  for (UIView *v in _panel.subviews)
    [v removeFromSuperview];
  _rows.clear();
  // Build 74: titulo acompanha a aba (antes era sempre CATALOGO,
  // mesmo no CODEX — parte do "ainda nao tava bom" do PC).
  Caption(_panel, _tab ? @"CODEX" : @"CATALOGO", DestiniaOrange(), 3,
          w / 2, 18);
  UIImage *book = DestiniaPixelIcon(DestiniaIconBook(), 2);
  const CGFloat titleHalf =
      DestiniaPixelTextWidth(_tab ? @"CODEX" : @"CATALOGO", 3) / 2 + 22;
  for (int sign : {-1, 1}) {
    UIImageView *v = [[UIImageView alloc] initWithImage:book];
    v.center = CGPointMake(w / 2 + sign * titleHalf, 18);
    [_panel addSubview:v];
  }
  DestiniaGameButton *back = [[DestiniaGameButton alloc] initWithTitle:@"VOLTAR"
                                                                  icon:nil
                                                             textScale:2];
  back.frame = CGRectMake(w - 92, 4, 84, 30);
  [back addTarget:self
                action:@selector(back)
      forControlEvents:UIControlEventTouchUpInside];
  [_panel addSubview:back];
  [self controls:@[ @"CATALOGO", @"CODEX" ] first:0 active:_tab y:38];
  CGFloat y = 70;
  NSString *footer = nil;
  if (_key >= 0) {
    Caption(_panel, Fit(_heading, w - 24, 2), DestiniaGold(), 2, w / 2, y + 8);
    y += 20;
    if (_tab) {
      [self controls:@[ @"DROPS", @"APARICOES", @"VARIANTES" ]
               first:40
              active:_page
                   y:y];
      y += 31;
      if (_page < 0 || (size_t)_page >= _detail.sections.size()) _page = 0;
      if (!_detail.sections.empty())
      for (auto &group : _detail.sections.at(_page).groups) {
        _rows.push_back({group.title, 0xfc08, -1});
        for (auto &line : group.rows)
          _rows.push_back({line.text, line.color, -1});
      }
    } else
      for (auto &line : cat::detail(_key))
        _rows.push_back({line.text, line.color, -1});
  } else if (!_tab) {
    [self controls:@[ @"GUERREIRO", @"ATIRADOR", @"LADINO", @"MAGO" ]
             first:10
            active:_classe - 1
                 y:y];
    y += 31;
    [self controls:@[ @"ARMAS", @"ARMADURAS" ] first:20 active:_category y:y];
    y += 31;
    for (int key : cat::filter(_classe, _category)) {
      auto item = cat::itemAt(key);
      _rows.push_back(
          {std::string(item->nome) + " / NV " + std::to_string(item->level),
           0xffff, key});
    }
    footer = @"320 ENTRADAS - 64 EQUIPAMENTOS X 5 RARIDADES";
  } else {
    [self controls:@[ @"TODOS", @"COMUNS", @"CHEFES" ]
             first:30
            active:_filter
                 y:y];
    y += 31;
    if (_loaded) {
      for (auto &s : _db.filter(static_cast<cod::CodexCategoryFilter>(_filter)))
        _rows.push_back({s.name + (s.boss ? " / CHEFE" : ""),
                         uint16_t(s.boss ? 0xfc08 : 0xffff), s.id});
      footer = [NSString
          stringWithFormat:@"%zu ESPECIES - DADOS DO JOGO ORIGINAL",
                           _db.filter(cod::CodexCategoryFilter::All).size()];
    } else
      footer = @"CODEX INDISPONIVEL - DADOS NAO LIDOS";
  }
  if (footer)
    Caption(_panel, Fit(footer, w - 12, 1), DestiniaTextGray(), 1, w / 2,
            h - 12);
  CGRect list = CGRectMake(8, y, w - 16, MAX(0, h - y - (footer ? 23 : 8)));
  _table = [[DestiniaCatalogTable alloc] initWithFrame:list
                                                 style:UITableViewStylePlain];
  _table.backgroundColor = UIColor.clearColor;
  _table.separatorStyle = UITableViewCellSeparatorStyleNone;
  _table.contentInsetAdjustmentBehavior =
      UIScrollViewContentInsetAdjustmentNever;
  _table.allowsSelection = NO;
  _table.rowHeight = _key >= 0 ? 21 : 32;
  _table.dataSource = self;
  _table.delaysContentTouches = YES;
  _table.canCancelContentTouches = YES;
  [_panel addSubview:_table];
}
- (NSInteger)tableView:(UITableView *)table
    numberOfRowsInSection:(NSInteger)section {
  return table == _table && section == 0 ? (NSInteger)_rows.size() : 0;
}
- (UITableViewCell *)tableView:(UITableView *)table
         cellForRowAtIndexPath:(NSIndexPath *)path {
  UITableViewCell *cell = [table dequeueReusableCellWithIdentifier:@"linha"];
  if (!cell)
    cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault
                                  reuseIdentifier:@"linha"];
  for (UIView *v in cell.contentView.subviews)
    [v removeFromSuperview];
  cell.backgroundColor = UIColor.clearColor;
  const auto &row = _rows.at((size_t)path.row);
  CGFloat w = table.bounds.size.width;
  NSString *full = PixelString(row.title);
  BOOL dots = row.key >= 0 && !_tab;
  CGFloat available = w - (dots ? 94 : 20);
  int scale = DestiniaPixelTextWidth(full, 2) <= available ? 2 : 1;
  NSString *title = Fit(full, available, scale);
  if (row.key < 0) {
    Caption(cell.contentView, title, RGB(row.color), scale, w / 2, 10);
    cell.isAccessibilityElement = YES;
    cell.accessibilityLabel = full;
  } else {
    cell.isAccessibilityElement = NO;
    DestiniaGameButton *b = [[DestiniaGameButton alloc] initWithTitle:title
                                                                 icon:nil
                                                            textScale:scale];
    [b setTitle:title color:RGB(row.color)];
    b.accessibilityLabel = full;
    b.tag = path.row;
    b.frame = CGRectMake(0, 1, w, 30);
    [b addTarget:self
                  action:@selector(openRow:)
        forControlEvents:UIControlEventTouchUpInside];
    [cell.contentView addSubview:b];
    if (dots)
      for (int g = 0; g < 5; ++g) {
        UIView *v =
            [[UIView alloc] initWithFrame:CGRectMake(w - 44 + g * 7, 13, 5, 5)];
        v.userInteractionEnabled = NO;
        v.backgroundColor = RGB(cat::raridades[g].cor);
        [b addSubview:v];
      }
  }
  return cell;
}
@end

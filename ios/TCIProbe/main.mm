#import <UIKit/UIKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import "DestiniaDiagnosticHUD.h"
#import "DestiniaCloudTelemetry.h"
#import "DestiniaBridge.h"
#import "DestiniaBuildInfo.h"
#import "DestiniaControllerBridge.h"
#include "DestiniaSound.h"
#import "DestiniaScreens.h"
#import "DestiniaSaveScreen.h"
#import "DestiniaPotionScreen.h"
#import "DestiniaQuestScreen.h"
#import "DestiniaTeleportScreen.h"
#import "DestiniaCatalogScreen.h"
#import "DestiniaStashScreen.h"
#import "DestiniaResetScreen.h"
#import "DestiniaBountyScreen.h"
#import "DestiniaMageScreen.h"
#import "DestiniaCrashLog.h"
#include "frame_pacing.h"
#include "diagnostic_log.h"
#include "stall_watchdog.h"
#include "deep_telemetry.h"
#include "destinia_viewport.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" int destinia_game_open_w(
    const char *path, char *out, size_t capacity,
    uint8_t *frameOut, size_t frameCapacity, uint32_t screenWidth);
extern "C" int destinia_game_step(
    uint8_t *frameOut, size_t frameCapacity, uint32_t *nextMs,
    char *message, size_t capacity);
extern "C" int destinia_game_touch(
    uint32_t x, uint32_t y, uint32_t type,
    char *message, size_t capacity);
extern "C" void destinia_game_close(void);
extern "C" void destinia_game_profile_next(void);
extern "C" uint32_t destinia_game_single_mode_blocked(void);
extern "C" int destinia_game_region_perf_snapshot(
    double *msOut, uint64_t *callsOut, int capacity);
extern "C" int destinia_game_set_region_perf(int enabled);
extern "C" int destinia_game_region_perf_enabled(void);
extern "C" int destinia_game_stall_symbol_map(char *out,size_t capacity);
extern "C" int destinia_game_safe_save_status(char *out,size_t capacity);
extern "C" int destinia_game_safe_save_event(char *out,size_t capacity);
extern "C" int destinia_game_set_autopotion(
    int enabled, int hpThreshold, int mpThreshold);
extern "C" int destinia_game_set_questtracker(int enabled);
extern "C" int destinia_game_teleport_state(
    int *area, int *map, int *gold);
extern "C" int destinia_game_teleport_request(int index);
extern "C" int destinia_game_stash_state(void *outState);
extern "C" int destinia_game_stash_transfer(
    int deposit, int index, char *message, size_t capacity);
extern "C" int destinia_game_reset_state(void *outState);
extern "C" int destinia_game_reset_apply(
    int kind, char *message, size_t capacity);
extern "C" int destinia_game_bounty_state(void *outState);
extern "C" int destinia_game_bounty_claim(
    int index, char *message, size_t capacity);
extern "C" int destinia_game_mage_state(void *outState);
extern "C" int destinia_game_mage_apply(
    int kind, char *message, size_t capacity);

static constexpr size_t kHeight=240;
// Build 60: largura do jogo na proporcao da tela real (altura 240,
// ~520 num iPhone 2,17:1), igual ao zoom out do PC: mais mundo nas
// laterais, sem barras pretas, sem esticar/cortar.
// Build 61: a proporcao e a da SAFE AREA em landscape, nao a da
// tela inteira, e a imagem e apresentada encaixada na safe area —
// na 60 a Dynamic Island cobria o canto esquerdo do HUD (LV/HP).
// Mundo/HUD/menus/hitboxes ficam todos dentro da area segura, com
// margem so a dos insets reais do aparelho em runtime (sem assumir
// modelo); aparelho sem Dynamic Island/notch nao muda. Os insets
// sao capturados uma vez, com a view ja na janela, antes de abrir
// o jogo; a apresentacao/toque usam os insets vivos a cada layout.
static BOOL DestiniaSafeAreaCaptured=NO;
static CGSize DestiniaCapturedBounds=CGSizeZero;
static UIEdgeInsets DestiniaCapturedInsets=UIEdgeInsetsZero;
static void DestiniaCaptureSafeArea(UIView *view) {
    if (DestiniaSafeAreaCaptured || !view.window) return;
    DestiniaCapturedBounds=view.bounds.size;
    DestiniaCapturedInsets=view.safeAreaInsets;
    DestiniaSafeAreaCaptured=YES;
}
static destinia_viewport::Insets DestiniaInsets(UIEdgeInsets insets) {
    return {insets.left,insets.top,insets.right,insets.bottom};
}
static size_t DestiniaGameWidth(void) {
    static size_t width=0;
    if (!width) {
        double safeW=0,safeH=0;
        if (DestiniaSafeAreaCaptured) {
            destinia_viewport::safeSizeForLandscape(
                DestiniaCapturedBounds.width,DestiniaCapturedBounds.height,
                DestiniaInsets(DestiniaCapturedInsets),safeW,safeH);
        } else { // reserva: sem captura, proporcao da tela (build 60)
            const CGSize screen=[UIScreen mainScreen].bounds.size;
            safeW=screen.width;
            safeH=screen.height;
        }
        width=static_cast<size_t>(destinia_viewport::widthForSafeArea(
            safeW,safeH));
    }
    return width;
}
// Retangulo onde o framebuffer aparece na tela: encaixado na safe
// area (build 61). Layout e toque usam o mesmo retangulo.
static CGRect DestiniaPictureRect(CGRect bounds,UIEdgeInsets insets) {
    const auto fit=destinia_viewport::fitInSafeArea(
        bounds.size.width,bounds.size.height,DestiniaInsets(insets),
        static_cast<double>(DestiniaGameWidth()),
        static_cast<double>(kHeight));
    return CGRectMake(bounds.origin.x+fit.x,bounds.origin.y+fit.y,
                      fit.w,fit.h);
}
static size_t DestiniaFrameBytes(void) {
    return DestiniaGameWidth()*kHeight*2;
}

// Build 35 (Fase 0): 3 buffers RGBA reutilizados em rotacao, em vez de
// alocar 384 KB a cada quadro. Com 3 buffers, o buffer sendo preenchido
// nunca e o que esta na tela no momento.
static NSMutableData *DestiniaRGBABuffers[3];
static size_t DestiniaRGBABufferIndex=0;

static UIImage *DestiniaImageFromRGB565(const uint8_t *pixels) {
    if (!pixels) return nil;
    // Fill the provider-owned storage directly; avoid a second full RGBA copy.
    NSMutableData *bytes=DestiniaRGBABuffers[DestiniaRGBABufferIndex];
    if (!bytes) {
        bytes=[NSMutableData dataWithLength:DestiniaGameWidth()*kHeight*4];
        DestiniaRGBABuffers[DestiniaRGBABufferIndex]=bytes;
    }
    DestiniaRGBABufferIndex=(DestiniaRGBABufferIndex+1)%3;
    uint8_t *rgba=static_cast<uint8_t *>(bytes.mutableBytes);
    for (size_t i=0;i<DestiniaGameWidth()*kHeight;++i) {
        const uint16_t p=uint16_t(pixels[i*2]) |
            (uint16_t(pixels[i*2+1])<<8);
        rgba[4*i+0]=static_cast<uint8_t>(((p>>11)&31)*255/31);
        rgba[4*i+1]=static_cast<uint8_t>(((p>>5)&63)*255/63);
        rgba[4*i+2]=static_cast<uint8_t>((p&31)*255/31);
        rgba[4*i+3]=255;
    }
    CGDataProviderRef provider=CGDataProviderCreateWithCFData(
        (__bridge CFDataRef)bytes);
    if (!provider) return nil;
    CGColorSpaceRef colors=CGColorSpaceCreateDeviceRGB();
    if (!colors) {
        CGDataProviderRelease(provider);
        return nil;
    }
    CGImageRef bitmap=CGImageCreate(
        DestiniaGameWidth(),kHeight,8,32,DestiniaGameWidth()*4,
        colors,kCGBitmapByteOrder32Big|kCGImageAlphaPremultipliedLast,
        provider,nullptr,false,kCGRenderingIntentDefault);
    CGColorSpaceRelease(colors);
    CGDataProviderRelease(provider);
    if (!bitmap) return nil;
    UIImage *image=[UIImage imageWithCGImage:bitmap];
    CGImageRelease(bitmap);
    return image;
}

@interface DestiniaViewController : UIViewController
@property (nonatomic,strong) UIImageView *gameView;
@property (nonatomic,strong) UILabel *statusLabel;
@property (nonatomic,strong) UILabel *fpsLabel;
@property (nonatomic,strong) DestiniaDiagnosticHUD *debugHUD;
@property (nonatomic,copy) void (^touchCallback)(CGPoint point, int type);
@property (nonatomic,copy) void (^metricsCallback)(void);
@property (nonatomic,copy) void (^profileCallback)(void);
@property (nonatomic,copy) void (^reportCallback)(void);
@property (nonatomic,copy) void (^settingsCallback)(void);
// Build 64: abre a tela de backup do save (visual Gamevil). Entra na
// mesma fileira de diagnostico, sem botao flutuante novo.
@property (nonatomic,copy) void (^saveCallback)(void);
// Build 65: abre a tela da auto-pocao (visual Gamevil). Mesma fileira.
@property (nonatomic,copy) void (^potionCallback)(void);
// Build 66: abre a tela do rastreador de missao. Mesma fileira.
@property (nonatomic,copy) void (^questCallback)(void);
// Build 67: abre a tela de teleporte. Mesma fileira.
@property (nonatomic,copy) void (^teleportCallback)(void);
// Build 68: abre catalogo de equipamentos + codex de drops. Mesma fileira.
@property (nonatomic,copy) void (^catalogCallback)(void);
// Build 69: abre o bau compartilhado (48 slots). Mesma fileira.
@property (nonatomic,copy) void (^stashCallback)(void);
// Build 70: abre o santuario do poder (reset 5.000 G). Mesma fileira.
@property (nonatomic,copy) void (^resetCallback)(void);
// Build 71: abre o mural de contratos (bounties diarias). Mesma fileira.
@property (nonatomic,copy) void (^bountyCallback)(void);
// Build 72: abre a tela da classe Mago. Mesma fileira.
@property (nonatomic,copy) void (^mageCallback)(void);
// Fase 5: toques ativos por dedo, para multi-toque (segurar um botao
// virtual e tocar outro ao mesmo tempo), como o controle fisico ja faz.
@property (nonatomic,strong) NSMutableDictionary<NSValue *, NSValue *> *activeTouches;
@property (nonatomic,strong) UIButton *metricsButton;
@property (nonatomic,strong) UIButton *profileButton;
@property (nonatomic,strong) UIButton *reportButton;
// Fase 5: abre a tela de ajustes. Entra na mesma fileira de diagnostico
// (so aparece quando o diagnostico local esta ligado) e tambem e alcancado
// pela tela de telemetria — nenhum botao novo sempre visivel foi criado.
@property (nonatomic,strong) UIButton *settingsButton;
@property (nonatomic,strong) UIButton *saveButton;
@property (nonatomic,strong) UIButton *potionButton;
@property (nonatomic,strong) UIButton *questButton;
@property (nonatomic,strong) UIButton *teleportButton;
@property (nonatomic,strong) UIButton *catalogButton;
@property (nonatomic,strong) UIButton *stashButton;
@property (nonatomic,strong) UIButton *resetButton;
@property (nonatomic,strong) UIButton *bountyButton;
@property (nonatomic,strong) UIButton *mageButton;
@property (nonatomic,strong) UILabel *cloudLabel;
@property (nonatomic,strong) UIButton *cloudButton;
@property (nonatomic,copy) void (^cloudButtonCallback)(void);
@property (nonatomic,assign) BOOL profileExpanded;
@property (nonatomic,copy) void (^cloudSettingsCallback)(void);
@end

@implementation DestiniaViewController

- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }

- (void)loadView {
    self.view=[[UIView alloc] initWithFrame:[UIScreen mainScreen].bounds];
    self.view.backgroundColor=[UIColor blackColor];
    self.view.multipleTouchEnabled=YES;
    self.activeTouches=[NSMutableDictionary dictionary];

    self.gameView=[[UIImageView alloc] initWithFrame:self.view.bounds];
    // Build 61: o frame e o retangulo da safe area, posto a cada
    // viewDidLayoutSubviews (sem autoresizing p/ nao brigar com ele).
    self.gameView.autoresizingMask=UIViewAutoresizingNone;
    self.gameView.contentMode=UIViewContentModeScaleAspectFit;
    self.gameView.userInteractionEnabled=NO;
    [self.view addSubview:self.gameView];
    self.fpsLabel=[[UILabel alloc] initWithFrame:CGRectZero];
    self.fpsLabel.text=@"-- FPS";
    self.fpsLabel.font=[UIFont monospacedDigitSystemFontOfSize:13 weight:UIFontWeightMedium];
    self.fpsLabel.textColor=[UIColor colorWithWhite:0.9 alpha:1];
    self.fpsLabel.textAlignment=NSTextAlignmentCenter;
    self.fpsLabel.adjustsFontSizeToFitWidth=YES;
    self.fpsLabel.minimumScaleFactor=0.65;
    self.fpsLabel.userInteractionEnabled=NO;
    self.fpsLabel.hidden=YES;
    [self.view addSubview:self.fpsLabel];

    self.statusLabel=[[UILabel alloc] initWithFrame:CGRectZero];
    self.statusLabel.font=[UIFont monospacedSystemFontOfSize:12
                                                  weight:UIFontWeightMedium];
    self.statusLabel.textColor=[UIColor whiteColor];
    self.statusLabel.backgroundColor=
        [[UIColor blackColor] colorWithAlphaComponent:0.65];
    self.statusLabel.textAlignment=NSTextAlignmentCenter;
    self.statusLabel.numberOfLines=2;
    self.statusLabel.text=@"Inicializando Destinia ARM32...";
    self.statusLabel.userInteractionEnabled=NO;
    self.statusLabel.layer.cornerRadius=7;
    self.statusLabel.layer.masksToBounds=YES;
    [self.view addSubview:self.statusLabel];
    self.metricsButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.metricsButton setTitle:@"DADOS" forState:UIControlStateNormal];
    [self.metricsButton addTarget:self action:@selector(toggleMetrics) forControlEvents:UIControlEventTouchUpInside];
    self.profileButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.profileButton setTitle:@"PERFIL" forState:UIControlStateNormal];
    [self.profileButton addTarget:self action:@selector(requestProfile) forControlEvents:UIControlEventTouchUpInside];
    self.reportButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.reportButton setTitle:@"RELATORIO" forState:UIControlStateNormal];
    [self.reportButton addTarget:self action:@selector(requestReport) forControlEvents:UIControlEventTouchUpInside];
    self.settingsButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.settingsButton setTitle:@"AJUSTES" forState:UIControlStateNormal];
    [self.settingsButton addTarget:self action:@selector(requestSettings) forControlEvents:UIControlEventTouchUpInside];
    self.saveButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.saveButton setTitle:@"SAVE" forState:UIControlStateNormal];
    [self.saveButton addTarget:self action:@selector(requestSave) forControlEvents:UIControlEventTouchUpInside];
    self.potionButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.potionButton setTitle:@"POCAO" forState:UIControlStateNormal];
    [self.potionButton addTarget:self action:@selector(requestPotion) forControlEvents:UIControlEventTouchUpInside];
    self.questButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.questButton setTitle:@"MISSAO" forState:UIControlStateNormal];
    [self.questButton addTarget:self action:@selector(requestQuest) forControlEvents:UIControlEventTouchUpInside];
    self.teleportButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.teleportButton setTitle:@"VIAGEM" forState:UIControlStateNormal];
    [self.teleportButton addTarget:self action:@selector(requestTeleport) forControlEvents:UIControlEventTouchUpInside];
    self.catalogButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.catalogButton setTitle:@"CODEX" forState:UIControlStateNormal];
    [self.catalogButton addTarget:self action:@selector(requestCatalog) forControlEvents:UIControlEventTouchUpInside];
    self.stashButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.stashButton setTitle:@"BAU" forState:UIControlStateNormal];
    [self.stashButton addTarget:self action:@selector(requestStash) forControlEvents:UIControlEventTouchUpInside];
    self.resetButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.resetButton setTitle:@"RESET" forState:UIControlStateNormal];
    [self.resetButton addTarget:self action:@selector(requestReset) forControlEvents:UIControlEventTouchUpInside];
    self.bountyButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.bountyButton setTitle:@"MURAL" forState:UIControlStateNormal];
    [self.bountyButton addTarget:self action:@selector(requestBounty) forControlEvents:UIControlEventTouchUpInside];
    self.mageButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.mageButton setTitle:@"MAGO" forState:UIControlStateNormal];
    [self.mageButton addTarget:self action:@selector(requestMage) forControlEvents:UIControlEventTouchUpInside];
    // Build 74: a fileira nasce VISIVEL. Antes nascia escondida atras do
    // toggle de diagnostico (tela de telemetria) e no celular o CODEX
    // (e o resto) simplesmente nao aparecia p/ o Marcio. Quem esconder
    // pelo toggle tem a escolha salva e respeitada nas proximas aberturas.
    NSUserDefaults *defaults=[NSUserDefaults standardUserDefaults];
    const BOOL rowVisible=[defaults objectForKey:@"destinia.hostRow.visible"]
        ? [defaults boolForKey:@"destinia.hostRow.visible"] : YES;
    for (UIButton *button in @[self.metricsButton,self.profileButton,self.reportButton,self.settingsButton,self.saveButton,self.potionButton,self.questButton,self.teleportButton,self.catalogButton,self.stashButton,self.resetButton,self.bountyButton,self.mageButton]) {
        button.titleLabel.font=[UIFont boldSystemFontOfSize:10];
        button.titleLabel.adjustsFontSizeToFitWidth=YES;
        button.titleLabel.minimumScaleFactor=0.65;
        [button setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
        button.backgroundColor=[[UIColor blackColor] colorWithAlphaComponent:0.8];
        button.layer.cornerRadius=5;
        button.hidden=!rowVisible;
        [self.view addSubview:button];
    }
    // Build 35 (Fase 0): status da telemetria sempre visivel na tela, com
    // botao para abrir a configuracao sem precisar do gesto escondido.
    self.cloudButton=[UIButton buttonWithType:UIButtonTypeSystem];
    [self.cloudButton setTitle:@"NUVEM" forState:UIControlStateNormal];
    [self.cloudButton addTarget:self action:@selector(openCloudSettingsButton) forControlEvents:UIControlEventTouchUpInside];
    self.cloudButton.titleLabel.font=[UIFont boldSystemFontOfSize:11];
    [self.cloudButton setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    self.cloudButton.backgroundColor=[[UIColor blackColor] colorWithAlphaComponent:0.8];
    self.cloudButton.layer.cornerRadius=5;
    [self.view addSubview:self.cloudButton];
    self.cloudLabel=[[UILabel alloc] initWithFrame:CGRectZero];
    self.cloudLabel.text=@"Nuvem: nao configurada";
    self.cloudLabel.font=[UIFont monospacedSystemFontOfSize:10 weight:UIFontWeightMedium];
    self.cloudLabel.textColor=[UIColor colorWithWhite:0.9 alpha:1];
    self.cloudLabel.backgroundColor=[[UIColor blackColor] colorWithAlphaComponent:0.65];
    self.cloudLabel.textAlignment=NSTextAlignmentLeft;
    self.cloudLabel.adjustsFontSizeToFitWidth=YES;
    self.cloudLabel.minimumScaleFactor=0.7;
    self.cloudLabel.layer.cornerRadius=5;
    self.cloudLabel.layer.masksToBounds=YES;
    self.cloudLabel.userInteractionEnabled=NO;
    [self.view addSubview:self.cloudLabel];
#if DESTINIA_DIAGNOSTIC_HUD
    self.debugHUD=[[DestiniaDiagnosticHUD alloc] initWithFrame:CGRectZero];
    self.debugHUD.hidden=YES;
    [self.view addSubview:self.debugHUD];
#endif
    UILongPressGestureRecognizer *settings=[[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(openCloudSettings:)];
    settings.numberOfTouchesRequired=2;
    settings.minimumPressDuration=1.5;
    settings.cancelsTouchesInView=NO;
    [self.view addGestureRecognizer:settings];
}

- (void)openCloudSettings:(UILongPressGestureRecognizer *)gesture {
    if (gesture.state==UIGestureRecognizerStateBegan && self.cloudSettingsCallback) self.cloudSettingsCallback();
}
- (void)openCloudSettingsButton { if (self.cloudButtonCallback) self.cloudButtonCallback(); }
- (void)requestSettings { if (self.settingsCallback) self.settingsCallback(); }
- (void)toggleMetrics { if (self.metricsCallback) self.metricsCallback(); }
- (void)requestProfile { if (self.profileCallback) self.profileCallback(); }
- (void)requestReport { if (self.reportCallback) self.reportCallback(); }
- (void)requestSave { if (self.saveCallback) self.saveCallback(); }
- (void)requestPotion { if (self.potionCallback) self.potionCallback(); }
- (void)requestQuest { if (self.questCallback) self.questCallback(); }
- (void)requestTeleport { if (self.teleportCallback) self.teleportCallback(); }
- (void)requestCatalog { if (self.catalogCallback) self.catalogCallback(); }
- (void)requestStash { if (self.stashCallback) self.stashCallback(); }
- (void)requestReset { if (self.resetCallback) self.resetCallback(); }
- (void)requestBounty { if (self.bountyCallback) self.bountyCallback(); }
- (void)requestMage { if (self.mageCallback) self.mageCallback(); }
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    DestiniaCaptureSafeArea(self.view);
    CGRect safe=self.view.safeAreaLayoutGuide.layoutFrame;
    // Build 61: imagem encaixada na safe area — nada do jogo sob a
    // Dynamic Island nem sob os cantos arredondados. Antes da
    // captura (view fora da janela) nao chama DestiniaGameWidth p/
    // nao travar a largura no fallback da tela inteira.
    CGRect picture=DestiniaSafeAreaCaptured
        ? DestiniaPictureRect(self.view.bounds,self.view.safeAreaInsets)
        : self.view.bounds;
    self.gameView.frame=picture;
    // FPS (diagnostico): na margem esquerda fora da safe area quando
    // ela existe, sem cobrir o HUD; sem margem, pequeno no topo.
    const CGFloat margin=CGRectGetMinX(picture)-CGRectGetMinX(self.view.bounds);
    self.fpsLabel.hidden=NO;
    if (margin>=40) {
        self.fpsLabel.frame=CGRectMake(
            CGRectGetMinX(self.view.bounds)+2,6,margin-4,18);
    } else {
        self.fpsLabel.frame=CGRectMake(
            CGRectGetMidX(safe)-32,safe.origin.y+2,64,18);
    }
    const CGFloat buttonY=safe.origin.y+48;
    // Fase 5: a fileira de diagnostico centraliza so os botoes visiveis
    // (DADOS/PERFIL/RELATORIO/AJUSTES). Nenhum botao novo cobre o jogo: a
    // fileira ocupa a mesma faixa que os 3 botoes ja ocupavam.
    {
        // Build 74: 13 botoes sempre dentro da safe area. Largura
        // natural 608 (560 + gaps); se a safe area for mais estreita,
        // as larguras encolhem proporcionalmente (fonte acompanha) e,
        // abaixo de 520 pt uteis, quebra em duas fileiras (7 + 6) —
        // nenhum botao fora da tela nem cortado, CODEX incluido.
        UIButton *rowButtons[13]={self.metricsButton,self.profileButton,self.reportButton,self.settingsButton,self.saveButton,self.potionButton,self.questButton,self.teleportButton,self.catalogButton,self.stashButton,self.resetButton,self.bountyButton,self.mageButton};
        const CGFloat rowWidths[13]={42,42,54,48,38,44,44,44,44,34,44,42,40};
        const CGFloat rowGap=4;
        const CGFloat usable=MAX(200,safe.size.width-16);
        int visibleCount=0;
        CGFloat naturalWidth=-rowGap;
        for (int i=0;i<13;++i) if (!rowButtons[i].hidden) {
            ++visibleCount;
            naturalWidth+=rowWidths[i]+rowGap;
        }
        const BOOL twoRows=visibleCount>7 && usable<520;
        const int perRow=twoRows ? (visibleCount+1)/2 : visibleCount;
        int index=0;
        for (int row=0;row<2;++row) {
            const int inRow=MIN(perRow,visibleCount-index);
            if (inRow<=0) break;
            // Largura natural so dos botoes desta fileira.
            CGFloat rowNatural=-rowGap;
            int seen=0;
            for (int i=0;i<13 && seen<index+inRow;++i) {
                if (rowButtons[i].hidden) continue;
                if (seen>=index) rowNatural+=rowWidths[i]+rowGap;
                ++seen;
            }
            const CGFloat scale=rowNatural>usable ? usable/rowNatural : 1;
            CGFloat x=CGRectGetMidX(safe)-rowNatural*scale/2;
            seen=0;
            for (int i=0;i<13 && seen<index+inRow;++i) {
                if (rowButtons[i].hidden) continue;
                if (seen>=index) {
                    const CGFloat w=floor(rowWidths[i]*scale);
                    rowButtons[i].frame=CGRectMake(
                        x,buttonY+row*44,w,40);
                    [self.view bringSubviewToFront:rowButtons[i]];
                    x+=w+rowGap*scale;
                }
                ++seen;
            }
            index+=inRow;
            if (!twoRows) break;
        }
    }
    self.statusLabel.frame=CGRectMake(
        safe.origin.x+10,safe.origin.y+6,
        MAX(100,safe.size.width-20),self.profileExpanded?140:38);
    self.cloudButton.frame=CGRectMake(safe.origin.x+8,CGRectGetMaxY(safe)-40,76,30);
    self.cloudLabel.frame=CGRectMake(safe.origin.x+92,CGRectGetMaxY(safe)-40,MIN(260.0,MAX(100.0,safe.size.width-108.0)),30);
#if DESTINIA_DIAGNOSTIC_HUD
    // Place the debug panel outside the game HUD's top status region.
    const CGFloat panelWidth=MIN(236.0,MAX(180.0,safe.size.width*0.39));
    self.debugHUD.frame=CGRectMake(CGRectGetMaxX(safe)-panelWidth-8,
        CGRectGetMaxY(safe)-166, panelWidth, 162);
#endif
}

- (void)forwardTouches:(NSSet<UITouch *> *)touches type:(int)type {
    if (!self.touchCallback) return;
    const CGFloat gameW=static_cast<CGFloat>(DestiniaGameWidth());
    // Build 61: toque mapeia pelo mesmo retangulo da safe area onde
    // a imagem esta (hitboxes alinhadas com o HUD visivel).
    const CGRect picture=DestiniaPictureRect(self.view.bounds,
                                             self.view.safeAreaInsets);
    const CGFloat scale=picture.size.width/gameW;
    if (scale<=0) return;
    const CGFloat left=picture.origin.x;
    const CGFloat top=picture.origin.y;
    // Fase 5: encaminha TODOS os dedos do conjunto, nao so um. Antes, so
    // [touches anyObject] chegava ao jogo — segurar um botao virtual e
    // tocar outro ao mesmo tempo perdia um dos dois. O controle fisico ja
    // manda varios toques ao mesmo tempo pelo mesmo caminho (o jogo aceita);
    // aqui o toque virtual ganha o mesmo tratamento. O envio continua sendo
    // o mesmo bloco touchCallback do controle fisico, sem atraso novo.
    for (UITouch *touch in touches) {
        NSValue *key=[NSValue valueWithNonretainedObject:touch];
        const CGPoint p=[touch locationInView:self.view];
        const CGFloat x=(p.x-left)/scale;
        const CGFloat y=(p.y-top)/scale;
        const CGPoint converted=CGPointMake(
            MAX(0,MIN(gameW-1,x)),
            MAX(0,MIN(kHeight-1,y)));
        if (type==0) {
            // Toque novo fora da area do jogo nao entra (como antes).
            if (x<0 || y<0 || x>=gameW || y>=kHeight) continue;
            self.activeTouches[key]=[NSValue valueWithCGPoint:converted];
            self.touchCallback(converted,0);
        } else if (type==2) {
            if (!self.activeTouches[key]) continue;
            self.activeTouches[key]=[NSValue valueWithCGPoint:converted];
            self.touchCallback(converted,2);
        } else {
            // Soltar: usa o ultimo ponto conhecido, igual ao controle
            // fisico (que solta o toque na coordenada guardada do botao).
            NSValue *last=self.activeTouches[key];
            if (!last) continue;
            [self.activeTouches removeObjectForKey:key];
            self.touchCallback([last CGPointValue],1);
        }
    }
}
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self forwardTouches:touches type:0];
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self forwardTouches:touches type:2];
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self forwardTouches:touches type:1];
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self forwardTouches:touches type:1];
}

@end

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@property (strong,nonatomic) UIWindow *window;
// Build 63: scene lifecycle de verdade (manifest no Info.plist +
// delegate de cena). Sem isso, app linkado com SDK novo e morto na
// abertura pelo iOS novo (crash da build 55 do PC, SDK 27.3); o
// contorno -Wl,-platform_version,ios,15.0,18.5 sai do script do PC.
- (void)attachWindowScene:(UIWindowScene *)scene;
- (void)sceneWillResignActive;
- (void)sceneDidBecomeActive;
@end

@interface DestiniaSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (strong,nonatomic) UIWindow *window;
@end

@implementation DestiniaSceneDelegate
- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options {
    if (![scene isKindOfClass:[UIWindowScene class]]) return;
    AppDelegate *app=(AppDelegate *)UIApplication.sharedApplication.delegate;
    [app attachWindowScene:(UIWindowScene *)scene];
    self.window=app.window;
}
- (void)sceneWillResignActive:(UIScene *)scene {
    [(AppDelegate *)UIApplication.sharedApplication.delegate
        sceneWillResignActive];
}
- (void)sceneDidBecomeActive:(UIScene *)scene {
    [(AppDelegate *)UIApplication.sharedApplication.delegate
        sceneDidBecomeActive];
}
@end

// Fase 5: telas nativas desligadas (runtime ou compile-time) = comportamento
// do build 35: botao NUVEM e gesto abrem o alerta "Telemetria privada".
static BOOL DestiniaNativeScreensEnabled(void) {
#if !DESTINIA_NATIVE_SCREENS
    return NO;
#else
    NSUserDefaults *defaults=NSUserDefaults.standardUserDefaults;
    if (![defaults objectForKey:DESTINIA_SCREENS_NATIVE_KEY]) return YES;
    return [defaults boolForKey:DESTINIA_SCREENS_NATIVE_KEY];
#endif
}

@implementation AppDelegate {
    dispatch_queue_t _gameQueue;
    dispatch_source_t _timer;
    dispatch_source_t _freezeMonitor;
    DestiniaViewController *_controller;
    std::atomic<bool> _paused;
    std::atomic<bool> _showMetrics;
    std::atomic<bool> _framePresentationPending;
    std::vector<uint8_t> _reusablePixels;
    bool _ready;
    uint32_t _frameIndex;
    std::chrono::steady_clock::time_point _measureStarted;
    uint32_t _measureFrames;
    double _totalArmMs;
    double _totalPreparationMs;
    double _peakPreparationMs;
    uint32_t _profiledFrames;
    uint32_t _overBudgetFrames;
    double _totalFrameMs;
    double _maxFrameMs;
    uint64_t _slowFrameCount;
    double _peakArmMs;
    double _peakTimerLateMs;
    uint32_t _previousGuestDelayMs;
    std::chrono::steady_clock::time_point _timerDeadline;
    std::chrono::steady_clock::time_point _lastSlowLog;
    bool _hasTimerDeadline;
    std::chrono::steady_clock::time_point _previousFrameStart;
    bool _hasPreviousFrame;
    NSString *_lastProfile;
    DestiniaDiagnosticLog _diagnosticLog;
    NSString *_checkpointSymbols; // Written and read only on main UIKit queue.
    destinia::StallWatchdog _stallWatchdog;
    destinia::DeepTelemetry _deepTelemetry;
    DestiniaCloudTelemetry *_cloudTelemetry;
    std::atomic<uint64_t> _presentationDrops;
    std::atomic<uint64_t> _presentedFrames;
    uint64_t _lastPresentedCount;
    uint64_t _identicalFrames;
    std::vector<uint8_t> _lastSubmittedPixels;
    std::atomic<uint32_t> _lastUiQueueDelayUs;
    // Fase 5: quantas telas nativas estao abertas (0 = jogo rodando). Enquanto
    // for > 0 o jogo fica pausado, igual a quando o app vai para o fundo.
    std::atomic<int> _nativeScreensOpen;
    // Fase 5: ultimo resumo de desempenho (fila principal), para a tela de
    // relatorio. Sao os mesmos numeros do relatorio exportado.
    NSString *_lastPerfSummary;
    // Build 43: log de crash na tela (pedido do Marcio).
    NSString *_crashSessionId;
    NSString *_lastCrashSummary;
    destinia::PreviousSession _prevSession;
    BOOL _hasPrevSession;
    // Build 51: ponte de diagnostico (PC/Tailscale). Ultimos numeros da
    // amostra em atomicos p/ a ordem "status" responder sem tocar na
    // fila do jogo.
    DestiniaBridge *_bridge;
    std::atomic<double> _bridgeLastFps;
    std::atomic<double> _bridgeLastArmMs;
    std::atomic<double> _bridgeLastPrepMs;
    std::atomic<uint32_t> _bridgeLastFrame;
    std::atomic<uint64_t> _bridgeFrameHash;
    std::atomic<uint32_t> _bridgeProfileEvery;
    unsigned _lastSoundVolumeSequence; // build 73: log SOUND_VOLUME
    std::atomic<double> _bridgeRegionMs[7];
    std::atomic<uint64_t> _bridgeRegionCalls[7];
}

- (void)showStatus:(NSString *)status {
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_controller.statusLabel.hidden=NO;
        self->_controller.statusLabel.text=status;
    });
}

// Fase 7, opcao (a): o jogador tentou entrar no Multi Mode. O jogo ja
// voltou sozinho ao menu principal, sem esperar rede; o aviso so explica
// que o modo online nao existe. Nao pausa o jogo: atras do aviso esta o
// menu principal parado, e o toque fica bloqueado enquanto o aviso esta
// na tela. Se outro aviso ja estiver aberto, este e dispensado.
- (void)showSingleModeNotice {
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self->_controller.presentedViewController) return;
        UIAlertController *alert=[UIAlertController
            alertControllerWithTitle:@"Só modo individual"
            message:@"O modo online (Multi Mode) não está disponível. O jogo continua só no modo individual, sem mudar nada."
            preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"OK"
            style:UIAlertActionStyleDefault handler:nil]];
        [self->_controller presentViewController:alert animated:YES completion:nil];
    });
}

- (void)showPixels:(const std::vector<uint8_t> &)pixels
          frameNum:(uint32_t)frameNumber {
    // Skip unchanged images only. The guest still runs every scheduled tick.
    if (pixels == _lastSubmittedPixels) { ++_identicalFrames; return; }
    // Drop stale presentation submissions, never ARM32 gameplay ticks.
    if (_framePresentationPending.exchange(true)) {
        _presentationDrops.fetch_add(1,std::memory_order_relaxed);
        return;
    }
    UIImage *image=DestiniaImageFromRGB565(pixels.data());
    if (!image) {
        _framePresentationPending.store(false);
        [self showStatus:@"Erro ao converter RGB565"];
        return;
    }
    _lastSubmittedPixels=pixels;
    const auto queuedAt=std::chrono::steady_clock::now();
    dispatch_async(dispatch_get_main_queue(), ^{
        const auto startedAt=std::chrono::steady_clock::now();
        const double delayUs=std::chrono::duration<double,std::micro>(
            startedAt-queuedAt).count();
        self->_lastUiQueueDelayUs.store(
            static_cast<uint32_t>(std::max(0.0,std::min(delayUs,10000000.0))),
            std::memory_order_relaxed);
        self->_controller.gameView.image=image;
        self->_presentedFrames.fetch_add(1,std::memory_order_relaxed);
        self->_controller.statusLabel.hidden=
            !self->_showMetrics.load() && !self->_lastProfile;
        self->_framePresentationPending.store(false);
    });
}

// Runs on the UIKit/main queue, independently of the serial ARM32 game queue.
- (void)startFreezeMonitor {
    if (_freezeMonitor) return;
    _freezeMonitor=dispatch_source_create(
        DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_main_queue());
    __weak AppDelegate *weakSelf=self;
    dispatch_source_set_event_handler(_freezeMonitor,^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        destinia::StallSnapshot stall;
        if (!owner->_stallWatchdog.poll(stall)) return;
        NSString *entry=[NSString stringWithFormat:
            @"WATCHDOG severity=%u frame=%u active_ms=%.1f phase=%u previous_guest_delay_ms=%u last_guest_entry_pc=0x%08x thermal=%ld",
            stall.severity,stall.frame,stall.elapsedMs,
            static_cast<unsigned>(stall.phase),stall.previousGuestDelayMs,
            stall.lastGuestFunctionEntryPc,
            static_cast<long>(NSProcessInfo.processInfo.thermalState)];
        owner->_diagnosticLog.add([entry UTF8String]);
        [owner->_bridge logLine:entry];
        [owner->_cloudTelemetry enqueue:@{
            @"kind": @"stall", @"frame": @(stall.frame), @"active_ms": @(stall.elapsedMs),
            @"phase": @(static_cast<unsigned>(stall.phase)),
            @"thermal": @(NSProcessInfo.processInfo.thermalState),
            @"severity": @(stall.severity),
            @"checkpoint_pc": @(stall.lastGuestFunctionEntryPc),
            @"previous_guest_delay_ms": @(stall.previousGuestDelayMs)
        }];
        destinia::crashNoteGuestPc(stall.lastGuestFunctionEntryPc);
        destinia::crashNoteStall(static_cast<uint32_t>(stall.elapsedMs));
        NSLog(@"%@",entry);
    });
    dispatch_source_set_timer(
        _freezeMonitor,dispatch_time(DISPATCH_TIME_NOW,250*NSEC_PER_MSEC),
        250*NSEC_PER_MSEC,25*NSEC_PER_MSEC);
    dispatch_resume(_freezeMonitor);
}
- (void)armTimerNs:(uint64_t)delayNs {
    if (!_timer) {
        _timer=dispatch_source_create(
            DISPATCH_SOURCE_TYPE_TIMER,0,0,_gameQueue);
        __weak AppDelegate *weakSelf=self;
        dispatch_source_set_event_handler(_timer,^{
            AppDelegate *owner=weakSelf;
            if (owner) { @autoreleasepool { [owner gameTick]; } }
        });
        dispatch_resume(_timer);
    }
    const uint64_t ns=std::max<uint64_t>(
        NSEC_PER_MSEC,std::min<uint64_t>(delayNs,1000ULL*NSEC_PER_MSEC));
    // Tighten the 5ms leeway of 0.3.8 to 0.5ms. The precise 62.5ms
    // start-to-start target is calculated in nextFrameWait().
    _timerDeadline=std::chrono::steady_clock::now()+
        std::chrono::nanoseconds(ns);
    _hasTimerDeadline=true;
    dispatch_source_set_timer(
        _timer,dispatch_time(DISPATCH_TIME_NOW,static_cast<int64_t>(ns)),
        DISPATCH_TIME_FOREVER,500000ULL);
}

- (void)armTimer:(uint32_t)delay {
    [self armTimerNs:static_cast<uint64_t>(delay)*NSEC_PER_MSEC];
}

- (void)gameTick {
    if (!_ready) return;
    // Fase 5: com uma tela nativa aberta o jogo pausa (o ritmo de 16 FPS nao
    // muda: ao fechar, o temporizador volta a armar 62,5 ms por quadro).
    if (_paused.load() || _nativeScreensOpen.load() > 0) {
        [self armTimer:250];
        _hasPreviousFrame=false;
        _hasTimerDeadline=false;
        return;
    }

    // Build 51: perfil detalhado periodico sob ordem da ponte
    // (0 = desligado; contamina o quadro perfilado, como o botao PERFIL).
    {
        const uint32_t every=_bridgeProfileEvery.load(
            std::memory_order_relaxed);
        if (every>0 && ((_frameIndex+1)%every)==0)
            destinia_game_profile_next();
    }
    const auto tickStart=std::chrono::steady_clock::now();
    const double timerLateMs=_hasTimerDeadline
        ? std::max(0.0,std::chrono::duration<double,std::milli>(
              tickStart-_timerDeadline).count())
        : 0.0;
    _peakTimerLateMs=std::max(_peakTimerLateMs,timerLateMs);
    double frameGapMs=0.0;
    if (_hasPreviousFrame) {
        frameGapMs=std::chrono::duration<double,std::milli>(
            tickStart-_previousFrameStart).count();
        _totalFrameMs+=frameGapMs;
        _maxFrameMs=std::max(_maxFrameMs,frameGapMs);
        if (destinia::isNoticeablySlowFrame(frameGapMs))
            ++_slowFrameCount;
    }
    _previousFrameStart=tickStart;
    _hasPreviousFrame=true;
    _stallWatchdog.begin(_frameIndex+1,_previousGuestDelayMs);
    destinia::crashNoteFrame(_frameIndex + 1);
    destinia::crashNoteGuestPc(0);
    uint32_t nextMs=0;
    char error[512]={};
    if (!destinia_game_step(
            _reusablePixels.data(),_reusablePixels.size(),&nextMs,error,sizeof(error))) {
        _stallWatchdog.complete();
        _ready=false;
        NSString *message=[NSString stringWithFormat:
            @"Erro no quadro ARM32:\n%s",error];
        [self showStatus:message];
        return;
    }
    const auto emulationFinished=std::chrono::steady_clock::now();
    _stallWatchdog.phase(destinia::StallPhase::Pixels);
    ++_frameIndex;
    // Fase 7, opcao (a): o hook do login do Multi ja desfez a espera de
    // rede e devolveu o jogo ao menu principal; aqui so aparece o aviso
    // e fica o registro no log de diagnostico.
    const uint32_t singleModeBlocked=destinia_game_single_mode_blocked();
    if (singleModeBlocked>0) {
        NSString *entry=[NSString stringWithFormat:
            @"SINGLE_MODE login Multi bloqueado (%u vez(es)): Menu.state 8 -> 1, sem tentativa de rede",
            singleModeBlocked];
        _diagnosticLog.add([entry UTF8String]);
        NSLog(@"%@",entry);
        [self showSingleModeNotice];
    }
    [self showPixels:_reusablePixels frameNum:_frameIndex];
    if (error[0] && std::strncmp(error,"TOP ARM32:",10)==0) {
        _stallWatchdog.phase(destinia::StallPhase::Diagnostics);
        NSString *top=[NSString stringWithUTF8String:error];
        _lastProfile=top;
        NSString *profileEntry=[NSString stringWithFormat:@"PROFILE frame=%u (instrumentado, pode reduzir FPS)\n%@",_frameIndex,top];
        _diagnosticLog.add([profileEntry UTF8String]);
        [_bridge logLine:profileEntry];
        NSLog(@"Destinia gameplay profile: %@",top);
        dispatch_async(dispatch_get_main_queue(), ^{
            self->_showMetrics.store(true);
            self->_controller.profileExpanded=YES;
            self->_controller.statusLabel.numberOfLines=7;
            const CGRect safe=self->_controller.view.safeAreaLayoutGuide.layoutFrame;
            self->_controller.statusLabel.frame=CGRectMake(
                safe.origin.x+10,safe.origin.y+6,
                MAX(100,safe.size.width-20),140);
            self->_controller.statusLabel.text=top;
            self->_controller.statusLabel.hidden=NO;
        });
    }
    // Build 58 (diagnostico): SLOW_PROFILE automatico do quadro
    // lento vai p/ a ponte e p/ o log, sem abrir UI nem mexer no
    // ritmo. O profile manual (TOP ARM32) continua como antes.
    if (error[0] && std::strncmp(error,"SLOW_PROFILE",12)==0) {
        NSString *slowProfile=[NSString stringWithUTF8String:error];
        _diagnosticLog.add([slowProfile UTF8String]);
        [_bridge logLine:slowProfile];
        NSLog(@"%@",slowProfile);
    }
    // Build 73: evidencia dos argumentos reais de setSoundVolume
    // (canal, nivel, maximo) na ponte, fora do caminho do quadro:
    // so le atomicos 1x por quadro e loga quando muda.
    {
        const auto call=destinia::SoundManager::shared().lastGameVolumeCall();
        if (call.sequence!=_lastSoundVolumeSequence) {
            _lastSoundVolumeSequence=call.sequence;
            NSString *entry=[NSString stringWithFormat:
                @"SOUND_VOLUME seq=%u channel=%d level=%d max=%d music=%d effects=%d",
                call.sequence,call.channel,call.level,call.maxLevel,
                destinia::SoundManager::shared().musicLevel(),
                destinia::SoundManager::shared().effectsLevel()];
            _diagnosticLog.add([entry UTF8String]);
            [_bridge logLine:entry];
            NSLog(@"%@",entry);
        }
    }
    const auto prepared=std::chrono::steady_clock::now();
    const double armMs=std::chrono::duration<double,std::milli>(
        emulationFinished-tickStart).count();
    const double preparationMs=std::chrono::duration<double,std::milli>(
        prepared-emulationFinished).count();
    _peakArmMs=std::max(_peakArmMs,armMs);
    destinia::DeepFrame sample;
    sample.uptimeMs=static_cast<uint64_t>(
        NSProcessInfo.processInfo.systemUptime*1000.0);
    sample.frame=_frameIndex;
    sample.armMs=static_cast<float>(armMs);
    sample.preparationMs=static_cast<float>(preparationMs);
    sample.gapMs=static_cast<float>(frameGapMs);
    sample.timerLateMs=static_cast<float>(timerLateMs);
    sample.requestedNextMs=nextMs;
    sample.previousRequestMs=_previousGuestDelayMs;
    sample.lastGuestEntryPc=destinia::g_lastGuestFunctionEntryPc.load(
        std::memory_order_relaxed);
    sample.presentationDrops=_presentationDrops.load(std::memory_order_relaxed);
    sample.uiQueueDelayMs=static_cast<float>(
        _lastUiQueueDelayUs.load(std::memory_order_relaxed)/1000.0);
    sample.profiled=(error[0] && std::strncmp(error,"TOP ARM32:",10)==0);
    _deepTelemetry.record(sample);
    destinia::crashNoteGuestPc(sample.lastGuestEntryPc);
    _peakPreparationMs=std::max(_peakPreparationMs,preparationMs);
    if (sample.profiled) ++_profiledFrames;
    else if (armMs+preparationMs>62.5) ++_overBudgetFrames;
    // Rate limit anomaly logs to avoid amplifying a performance incident.
    if ((armMs>90.0 || frameGapMs>120.0 || timerLateMs>50.0) &&
        tickStart-_lastSlowLog>std::chrono::seconds(3)) {
        _lastSlowLog=tickStart;
        NSString *slowFrame=[NSString stringWithFormat:
            @"SLOW_FRAME frame=%u arm_ms=%.2f prep_ms=%.2f previous_gap_ms=%.2f "
             "timer_late_ms=%.2f checkpoint_pc=0x%08x profiled=%u",
            sample.frame,armMs,preparationMs,frameGapMs,timerLateMs,
            sample.lastGuestEntryPc,static_cast<unsigned>(sample.profiled)];
        _diagnosticLog.add([slowFrame UTF8String]);
        [_bridge logLine:slowFrame];
        [_cloudTelemetry enqueue:@{
            @"kind": @"slow_frame", @"frame": @(sample.frame),
            @"measured_arm_ms": @(armMs), @"measured_prep_ms": @(preparationMs),
            @"previous_gap_ms": @(frameGapMs), @"timer_late_ms": @(timerLateMs),
            @"checkpoint_pc": @(sample.lastGuestEntryPc),
            @"previous_guest_delay_ms": @(sample.previousRequestMs),
            @"profiled": @(sample.profiled)
        }];
        NSLog(@"DESTINIA_STALL gap=%.1fms arm=%.1fms timerLate=%.1fms "
               @"previousGuestDelay=%ums thermal=%ld frame=%u",
              frameGapMs,armMs,timerLateMs,_previousGuestDelayMs,
              static_cast<long>([NSProcessInfo processInfo].thermalState),
              _frameIndex);
    }
    ++_measureFrames;
    _totalArmMs+=armMs;
    _totalPreparationMs+=preparationMs;
    const double sampleMs=std::chrono::duration<double,std::milli>(
        prepared-_measureStarted).count();
    if (sampleMs>=2000.0 && _measureFrames>0) {
        const double fps=1000.0*_measureFrames/sampleMs;
        const uint64_t presented=_presentedFrames.load(std::memory_order_relaxed);
        const double uiFPS=1000.0*(presented-_lastPresentedCount)/sampleMs;
        _lastPresentedCount=presented;
        const uint64_t identical=_identicalFrames;
        _identicalFrames=0;
        const double avgArm=_totalArmMs/_measureFrames;
        const double avgPrep=_totalPreparationMs/_measureFrames;
        const double avgFrame=_totalFrameMs/std::max(1u,_measureFrames);
        const double peakFrame=_maxFrameMs;
        const uint64_t slowFrames=_slowFrameCount;
        NSString *entry=[NSString stringWithFormat:
            @"SAMPLE uptime=%.1fs frame=%u fps=%.2f ui_fps=%.2f identical=%llu arm_avg_ms=%.2f arm_peak_ms=%.2f prep_ms=%.2f gap_avg_ms=%.2f gap_peak_ms=%.2f timer_late_peak_ms=%.2f guest_delay_ms=%u slow_total=%llu thermal=%ld ram_mib=%.1f",
            NSProcessInfo.processInfo.systemUptime,_frameIndex,fps,uiFPS,(unsigned long long)identical,avgArm,_peakArmMs,avgPrep,avgFrame,peakFrame,_peakTimerLateMs,nextMs,
            (unsigned long long)slowFrames,(long)NSProcessInfo.processInfo.thermalState,
            DestiniaResidentMemoryMiB()];
        _diagnosticLog.add([entry UTF8String]);
        dispatch_async(dispatch_get_main_queue(), ^{
            self->_controller.fpsLabel.text=[NSString stringWithFormat:@"%.1f FPS",fps];
            self->_controller.cloudLabel.text=[self->_cloudTelemetry shortCloudStatus];
        });
        // Build 50: tempo/chamadas por regiao do jogo na janela da
        // amostra. Servidor antigo nao recebe estes campos (o formato
        // legado filtra); servidor novo grava nas colunas ms_*/calls_*.
        double regionMs[7]={};
        uint64_t regionCalls[7]={};
        destinia_game_region_perf_snapshot(regionMs,regionCalls,7);
        NSString *regionEntry=[NSString stringWithFormat:
            @"REGIONS frame=%u proc_new_action=%.1fms/%llu proc_skill=%.1fms/%llu move_monster=%.1fms/%llu proc_monster=%.1fms/%llu map_check=%.1fms/%llu m_paint=%.1fms/%llu draw_buff=%.1fms/%llu",
            _frameIndex,
            regionMs[0],(unsigned long long)regionCalls[0],
            regionMs[1],(unsigned long long)regionCalls[1],
            regionMs[2],(unsigned long long)regionCalls[2],
            regionMs[3],(unsigned long long)regionCalls[3],
            regionMs[4],(unsigned long long)regionCalls[4],
            regionMs[5],(unsigned long long)regionCalls[5],
            regionMs[6],(unsigned long long)regionCalls[6]];
        _diagnosticLog.add([regionEntry UTF8String]);
        // Build 51: ultimos numeros p/ a ponte + log ao vivo em lote.
        _bridgeLastFps.store(fps,std::memory_order_relaxed);
        _bridgeLastArmMs.store(avgArm,std::memory_order_relaxed);
        _bridgeLastPrepMs.store(avgPrep,std::memory_order_relaxed);
        _bridgeLastFrame.store(_frameIndex,std::memory_order_relaxed);
        for (int i=0;i<7;++i) {
            _bridgeRegionMs[i].store(regionMs[i],
                std::memory_order_relaxed);
            _bridgeRegionCalls[i].store(regionCalls[i],
                std::memory_order_relaxed);
        }
        {
            // Hash do framebuffer (1x por amostra, fora do quadro):
            // confere paridade visual A/B sem mandar imagem.
            uint64_t hash=1469598103934665603ULL;
            for (uint8_t byte : _reusablePixels) {
                hash^=byte; hash*=1099511628211ULL;
            }
            _bridgeFrameHash.store(hash,std::memory_order_relaxed);
        }
        [_bridge logLine:entry];
        [_bridge logLine:regionEntry];
        [_cloudTelemetry enqueue:@{@"kind":@"sample",@"frame":@(_frameIndex),@"fps":@(fps),@"ui_fps":@(uiFPS),@"identical_frames":@(identical),@"arm_avg_ms":@(avgArm),@"arm_peak_ms":@(_peakArmMs),@"prep_ms":@(avgPrep),@"frame_avg_ms":@(avgFrame),@"frame_peak_ms":@(peakFrame),@"timer_late_peak_ms":@(_peakTimerLateMs),@"guest_delay_ms":@(nextMs),@"slow_total":@(slowFrames),@"thermal":@(NSProcessInfo.processInfo.thermalState),@"ram_mib":@(DestiniaResidentMemoryMiB()),@"ui_drops":@(_presentationDrops.load(std::memory_order_relaxed)),@"ui_delay_ms":@(_lastUiQueueDelayUs.load(std::memory_order_relaxed)/1000.0),@"profiled":@(_profiledFrames>0),
            @"profiled_frames":@(_profiledFrames),
            @"measured_frames":@(_measureFrames),
            @"work_over_budget_frames":@(_overBudgetFrames),
            @"prep_peak_ms":@(_peakPreparationMs),
            @"ms_proc_new_action":@(regionMs[0]),@"calls_proc_new_action":@(regionCalls[0]),
            @"ms_proc_skill":@(regionMs[1]),@"calls_proc_skill":@(regionCalls[1]),
            @"ms_move_monster":@(regionMs[2]),@"calls_move_monster":@(regionCalls[2]),
            @"ms_proc_monster":@(regionMs[3]),@"calls_proc_monster":@(regionCalls[3]),
            @"ms_map_check":@(regionMs[4]),@"calls_map_check":@(regionCalls[4]),
            @"ms_m_paint":@(regionMs[5]),@"calls_m_paint":@(regionCalls[5]),
            @"ms_draw_buff":@(regionMs[6]),@"calls_draw_buff":@(regionCalls[6])}];
        destinia::crashNoteStats(static_cast<uint32_t>(fps * 100),
                                 static_cast<uint32_t>(_peakArmMs * 100),
                                 static_cast<uint32_t>(DestiniaResidentMemoryMiB()));
        // FPS (2026-12-12): marcador de sessao em disco e resumo da
        // telemetria profunda sao trabalho de relatorio, nao do quadro.
        // Rodavam a cada ~2 s na fila serial do jogo (escrita em disco +
        // copia de ate 4096 quadros com ordenacao para percentis),
        // disputando o orcamento de 62,5 ms. Agora vao para uma fila de
        // fundo; o ritmo de 16 FPS e os numeros nao mudam.
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0), ^{
        destinia::crashUpdateSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
        // Fase 5: resumo para a tela de relatorio — os mesmos numeros do
        // relatorio exportado (SAMPLE + resumo da telemetria profunda).
        // Montado na fila principal, que e onde UIDevice pode ser lido.
        {
            const double summaryFps=fps, summaryUiFps=uiFPS, summaryAvgArm=avgArm,
                summaryPeakArm=_peakArmMs, summaryAvgPrep=avgPrep,
                summaryAvgFrame=avgFrame, summaryPeakFrame=peakFrame;
            const uint64_t summarySlow=slowFrames;
            const uint64_t summaryDrops=_presentationDrops.load(std::memory_order_relaxed);
            const double summaryUiDelay=_lastUiQueueDelayUs.load(std::memory_order_relaxed)/1000.0;
            NSString *deepText=[NSString stringWithUTF8String:_deepTelemetry.summaryText().c_str()];
            NSString *regionText=[regionEntry copy];
            dispatch_async(dispatch_get_main_queue(), ^{
                NSString *crashPrefix = self->_lastCrashSummary
                    ? [NSString stringWithFormat:@"%@\n\n", self->_lastCrashSummary]
                    : @"";
                self->_lastPerfSummary=[NSString stringWithFormat:
                    @"%@FPS %.1f (tela %.1f)\n"
                    @"ARM32 medio %.1f ms | pico %.1f ms\n"
                    @"Preparo %.2f ms\n"
                    @"Quadro medio %.1f ms | pico %.1f ms\n"
                    @"Lentos (>70 ms): %llu\n"
                    @"Termico: %@\n"
                    @"RAM: %.1f MiB\n"
                    @"Bateria: %.0f%%\n"
                    @"Quedas de apresentacao: %llu | atraso UI %.2f ms\n"
                    @"%@\n"
                    @"\n%@",
                    crashPrefix,
                    summaryFps,summaryUiFps,summaryAvgArm,summaryPeakArm,summaryAvgPrep,
                    summaryAvgFrame,summaryPeakFrame,
                    (unsigned long long)summarySlow,
                    DestiniaThermalName(NSProcessInfo.processInfo.thermalState),
                    DestiniaResidentMemoryMiB(),
                    UIDevice.currentDevice.batteryLevel*100.0f,
                    (unsigned long long)summaryDrops,summaryUiDelay,
                    regionText,
                    deepText];
            });
        }
        });
#if DESTINIA_DIAGNOSTIC_HUD
        dispatch_async(dispatch_get_main_queue(), ^{
            [self->_controller.debugHUD refreshFPS:fps
                armMs:avgArm cpuPrepMs:avgPrep
                avgFrameMs:avgFrame maxFrameMs:peakFrame
                slowFrames:slowFrames];
        });
#endif
        NSLog(@"Destinia perf FPS=%.1f ARM32=%.1fms ARM32_PEAK=%.1fms "
               @"RGB565=%.1fms TIMER_LATE_PEAK=%.1fms frames=%u",
              fps,avgArm,_peakArmMs,avgPrep,_peakTimerLateMs,_measureFrames);
        if (_showMetrics.load() && !_lastProfile) {
            NSString *summary=[NSString stringWithFormat:
                @"FPS %.1f | UI %.1f | ARM32 %.1fms | RGB %.1fms",
                fps,uiFPS,avgArm,avgPrep];
            dispatch_async(dispatch_get_main_queue(), ^{
                self->_controller.statusLabel.hidden=NO;
                self->_controller.statusLabel.text=summary;
            });
        }
        // Save seguro (Fase 3): se o save foi restaurado do backup
        // (ou houve aviso/erro), mostra na tela e registra no log.
        // A consulta e barata (um bool) e roda no resumo de 1 s.
        // O registro duradouro fica no log e no relatorio (SAVE_STATUS).
        {
            char eventText[512]={};
            if (destinia_game_safe_save_event(eventText,sizeof(eventText))) {
                _diagnosticLog.add(std::string("SAVE_EVENT ")+eventText);
                [self showStatus:[NSString stringWithUTF8String:eventText]];
            }
        }
        _measureStarted=prepared;
        _measureFrames=0;
        _totalArmMs=0;
        _totalPreparationMs=0;
        _peakPreparationMs=0;
        _profiledFrames=0;
        _overBudgetFrames=0;
        _totalFrameMs=0;
        _maxFrameMs=0;
        _peakArmMs=0;
        _peakTimerLateMs=0;
    }
    if (nextMs==0) {
        _stallWatchdog.complete();
        _ready=false;
        destinia::crashClearSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
        [self showStatus:@"Destinia encerrou a execucao."];
        return;
    }
    // Never accelerate gameplay beyond the original 16Hz logic cadence.
    // Honor larger guest-requested delays, including loading/transitions.
    const auto wait=destinia::nextFrameWait(
        tickStart,std::chrono::steady_clock::now(),nextMs);
    _previousGuestDelayMs=nextMs;
    if (nextMs>=500u) {
        NSString *entry=[NSString stringWithFormat:
            @"GUEST_WAIT frame=%u requested_ms=%u arm_ms=%.1f (requested_ms is NEXT-frame delay; arm_ms is CURRENT-frame wall time)",
            _frameIndex,nextMs,armMs];
        _diagnosticLog.add([entry UTF8String]);
    }
    _stallWatchdog.complete();
    [self armTimerNs:static_cast<uint64_t>(wait.count())];
}

- (void)exportReportFromView:(UIView *)sourceView {
    // Snapshot on the main thread: exporting must work even if ARM32 is blocked.
    NSString *title = [NSString stringWithFormat:@"Destinia iOS %@ (build %ld) - cloud telemetry\n",
        DestiniaBundleVersion(), (long)DestiniaBuildNumber()];
    std::string text=[title UTF8String];
    text +=
        "Amostras recentes; PROFILE conta blocos ARM32, nao tempo por funcao, e pode reduzir FPS.\n"
        "Sem saves, nomes de personagem ou toques. Tempo uptime em segundos.\n\n";
    if (_checkpointSymbols) {
        text += [_checkpointSymbols UTF8String];
    }
    NSString *environment=[NSString stringWithFormat:
        @"ENV_EXPORT uptime_s=%.1f battery_pct=%.1f thermal=%ld ram_mib=%.1f ui_drops=%llu ui_last_delay_ms=%.2f\n",
        NSProcessInfo.processInfo.systemUptime,
        UIDevice.currentDevice.batteryLevel*100.0f,
        (long)NSProcessInfo.processInfo.thermalState,
        DestiniaResidentMemoryMiB(),
        (unsigned long long)_presentationDrops.load(std::memory_order_relaxed),
        _lastUiQueueDelayUs.load(std::memory_order_relaxed)/1000.0];
    text += [environment UTF8String];
    // Save seguro (Fase 3): quantos backups, escritas e
    // restauracoes nesta execucao.
    {
        char saveStatus[512]={};
        if (destinia_game_safe_save_status(saveStatus,
                                           sizeof(saveStatus))) {
            text += "SAVE_STATUS ";
            text += saveStatus;
            text += "\n";
        }
    }
    // Build 43: secoes CRASH_LAST / CRASH_1..3 no relatorio exportado.
    std::string crashText = destinia::crashReportText([DestiniaCrashLogDirectory() UTF8String]);
    if (!crashText.empty()) { text += crashText; text += "\n"; }
    text+=_diagnosticLog.text();
    text+="\n";
    text+=_deepTelemetry.reportText();
    const auto stall=_stallWatchdog.snapshot();
    if (stall.active) {
        NSString *live=[NSString stringWithFormat:
            @"WATCHDOG_EXPORT frame=%u active_ms=%.1f phase=%u previous_guest_delay_ms=%u last_guest_entry_pc=0x%08x\n",
            stall.frame,stall.elapsedMs,static_cast<unsigned>(stall.phase),
            stall.previousGuestDelayMs,stall.lastGuestFunctionEntryPc];
        text += [live UTF8String];
    }
    NSData *data=[NSData dataWithBytes:text.data() length:text.size()];
    NSString *filename=[NSString stringWithFormat:@"Destinia-diagnostico-%@.txt",NSUUID.UUID.UUIDString];
    NSURL *url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:filename]];
    NSError *writeError=nil;
    if (![data writeToURL:url options:NSDataWritingAtomic error:&writeError]) {
        [self showStatus:@"Nao foi possivel criar o relatorio."];
        return;
    }
    UIActivityViewController *sheet=[[UIActivityViewController alloc] initWithActivityItems:@[url] applicationActivities:nil];
    UIView *source=sourceView ?: _controller.reportButton;
    sheet.popoverPresentationController.sourceView=source;
    sheet.popoverPresentationController.sourceRect=source.bounds;
    [_controller presentViewController:sheet animated:YES completion:nil];
}

- (void)presentNativeScreen:(UIViewController *)screen from:(UIViewController *)from {
    _nativeScreensOpen.fetch_add(1);
    screen.modalPresentationStyle=UIModalPresentationFullScreen;
    [from presentViewController:screen animated:YES completion:nil];
}

- (void)closeNativeScreen:(UIViewController *)screen {
    __weak AppDelegate *weakSelf=self;
    [screen dismissViewControllerAnimated:YES completion:^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        owner->_nativeScreensOpen.fetch_sub(1);
    }];
}

// Fase 5: o que o alerta antigo chamava de "Alternar diagnostico local".
// Mostra/esconde a fileira DADOS/PERFIL/RELATORIO/AJUSTES e as metricas.
- (void)toggleLocalDiagnostics {
    BOOL visible=_controller.metricsButton.hidden;
    for (UIButton *button in @[_controller.metricsButton,_controller.profileButton,_controller.reportButton,_controller.settingsButton,_controller.saveButton,_controller.potionButton,_controller.questButton,_controller.teleportButton,_controller.catalogButton,_controller.stashButton,_controller.resetButton,_controller.bountyButton,_controller.mageButton]) button.hidden=!visible;
    // Build 74: escolha salva; padrao (sem chave) e fileira visivel.
    [[NSUserDefaults standardUserDefaults]
        setBool:visible forKey:@"destinia.hostRow.visible"];
    [_controller.view setNeedsLayout];
    _showMetrics.store(visible);
    _controller.statusLabel.hidden=!visible;
    _controller.debugHUD.hidden=!visible;
    if (!visible) { _lastProfile=nil; _controller.profileExpanded=NO; }
}

- (void)setMetricsVisible:(BOOL)visible {
    _lastProfile=nil;
    _controller.profileExpanded=NO;
    _controller.statusLabel.numberOfLines=2;
    [_controller.view setNeedsLayout];
    _showMetrics.store(visible);
    _controller.statusLabel.hidden=!visible;
#if DESTINIA_DIAGNOSTIC_HUD
    _controller.debugHUD.hidden=!visible;
#endif
    if (visible)
        _controller.statusLabel.text=@"Medindo FPS e custo ARM32...";
}

- (void)openTelemetryScreen {
    if (!DestiniaNativeScreensEnabled()) {
        // Reserva: o alerta antigo do build 35, com o gesto funcionando.
        __weak AppDelegate *weakSelf=self;
        [_cloudTelemetry configureFrom:_controller toggleLocal:^{
            AppDelegate *owner=weakSelf;
            if (owner) [owner toggleLocalDiagnostics];
        }];
        return;
    }
    DestiniaTelemetryScreen *screen=[[DestiniaTelemetryScreen alloc] initWithTelemetry:_cloudTelemetry];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaTelemetryScreen *weakScreen=screen;
    screen.openReport=^{
        AppDelegate *owner=weakSelf;
        DestiniaTelemetryScreen *from=weakScreen;
        if (owner && from) [owner openPerformanceScreenFrom:from];
    };
    screen.openSettings=^{
        AppDelegate *owner=weakSelf;
        DestiniaTelemetryScreen *from=weakScreen;
        if (owner && from) [owner openSettingsScreenFrom:from];
    };
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaTelemetryScreen *s=weakScreen;
        if (owner && s) [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:_controller];
}

- (void)openPerformanceScreenFrom:(UIViewController *)from {
    DestiniaPerformanceScreen *screen=[DestiniaPerformanceScreen new];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaPerformanceScreen *weakScreen=screen;
    screen.snapshotProvider=^NSString *{
        AppDelegate *owner=weakSelf;
        return owner ? owner->_lastPerfSummary : nil;
    };
    screen.exportReport=^(UIButton *sender){
        AppDelegate *owner=weakSelf;
        if (owner) [owner exportReportFromView:sender];
    };
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaPerformanceScreen *s=weakScreen;
        if (owner && s) [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:from];
}

- (void)openSettingsScreenFrom:(UIViewController *)from {
    DestiniaSettingsScreen *screen=[DestiniaSettingsScreen new];
    screen.metricsVisible=_showMetrics.load();
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaSettingsScreen *weakScreen=screen;
    screen.metricsVisibleChanged=^(BOOL visible){
        AppDelegate *owner=weakSelf;
        if (owner) [owner setMetricsVisible:visible];
    };
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaSettingsScreen *s=weakScreen;
        if (owner && s) [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:from];
}


// Build 64: tela de backup do save. Mesmo encadeamento das telas da
// Fase 5 (jogo pausado enquanto aberta). Funciona mesmo com as telas
// nativas desligadas no ajuste: backup nao e telemetria.
- (void)openSaveScreenFrom:(UIViewController *)from {
    DestiniaSaveScreen *screen=[DestiniaSaveScreen new];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaSaveScreen *weakScreen=screen;
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaSaveScreen *s=weakScreen;
        if (owner && s) [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:from];
}

// Build 65: tela da auto-pocao. Mesmo encadeamento das telas da
// Fase 5 (jogo pausado enquanto aberta, entao nenhuma pocao e gasta
// com a tela aberta). A config gravada e aplicada no runtime na
// fila do jogo a cada mudanca e ao fechar.
- (void)applyAutoPotionConfig {
    BOOL enabled=YES;
    NSInteger hp=35, mp=25;
    DestiniaAutoPotionLoadConfig(&enabled,&hp,&mp);
    dispatch_async(_gameQueue,^{
        destinia_game_set_autopotion(enabled?1:0,(int)hp,(int)mp);
    });
}
- (void)openPotionScreenFrom:(UIViewController *)from {
    DestiniaPotionScreen *screen=[DestiniaPotionScreen new];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaPotionScreen *weakScreen=screen;
    screen.changedHandler=^{
        AppDelegate *owner=weakSelf;
        if (owner) [owner applyAutoPotionConfig];
    };
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaPotionScreen *s=weakScreen;
        if (!owner || !s) return;
        [owner applyAutoPotionConfig];
        [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:from];
}

// Build 66: tela do rastreador de missao. Mesmo encadeamento da
// auto-pocao (jogo pausado enquanto aberta); a config gravada e
// aplicada no runtime na fila do jogo a cada mudanca e ao fechar.
- (void)applyQuestTrackerConfig {
    BOOL enabled=DestiniaQuestTrackerLoadEnabled();
    dispatch_async(_gameQueue,^{
        destinia_game_set_questtracker(enabled?1:0);
    });
}
- (void)openQuestScreenFrom:(UIViewController *)from {
    DestiniaQuestScreen *screen=[DestiniaQuestScreen new];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaQuestScreen *weakScreen=screen;
    screen.changedHandler=^{
        AppDelegate *owner=weakSelf;
        if (owner) [owner applyQuestTrackerConfig];
    };
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaQuestScreen *s=weakScreen;
        if (!owner || !s) return;
        [owner applyQuestTrackerConfig];
        [owner closeNativeScreen:s];
    };
    [self presentNativeScreen:screen from:from];
}

// Build 67: tela de teleporte. O estado (area/mapa/ouro) e lido na
// fila do jogo antes de apresentar (jogo pausado com a tela aberta,
// igual as outras); o CONFIRMAR pede o destino na fila do jogo e a
// execucao acontece entre quadros, com as travas conferidas de novo
// na hora (so de cidade segura, ouro cobrado apos o sucesso).
- (void)openTeleportScreenFrom:(UIViewController *)from {
    __weak AppDelegate *weakSelf=self;
    dispatch_async(_gameQueue,^{
        int area=-1, map=-1, gold=-1;
        const BOOL available=
            destinia_game_teleport_state(&area,&map,&gold)!=0;
        dispatch_async(dispatch_get_main_queue(),^{
            AppDelegate *owner=weakSelf;
            if (!owner) return;
            DestiniaTeleportScreen *screen=
                [DestiniaTeleportScreen new];
            screen.currentArea=area;
            screen.currentMap=map;
            screen.gold=gold;
            screen.available=available;
            __weak DestiniaTeleportScreen *weakScreen=screen;
            screen.teleportHandler=^(int index){
                AppDelegate *o=weakSelf;
                if (!o) return;
                dispatch_async(o->_gameQueue,^{
                    destinia_game_teleport_request((int)index);
                });
            };
            screen.closeHandler=^{
                AppDelegate *o=weakSelf;
                DestiniaTeleportScreen *sc=weakScreen;
                if (!o || !sc) return;
                [o closeNativeScreen:sc];
            };
            [owner presentNativeScreen:screen from:from];
        });
    });
}

// Build 68: catalogo de equipamentos + codex de drops (so leitura).
// O codex le os assets originais de dentro do app (assets/) quando a
// aba e aberta; nada toca save/ARM e o jogo fica pausado, igual as
// outras telas. Assets ilegiveis mostram indisponivel, sem crash.
- (void)openCatalogScreenFrom:(UIViewController *)from {
    DestiniaCatalogScreen *screen=[DestiniaCatalogScreen new];
    screen.assetsPath=[[[NSBundle mainBundle] bundlePath]
        stringByAppendingPathComponent:@"assets"];
    __weak AppDelegate *weakSelf=self;
    __weak DestiniaCatalogScreen *weakScreen=screen;
    screen.closeHandler=^{
        AppDelegate *owner=weakSelf;
        DestiniaCatalogScreen *sc=weakScreen;
        if (!owner || !sc) return;
        [owner closeNativeScreen:sc];
    };
    [self presentNativeScreen:screen from:from];
}

// Build 69: bau compartilhado entre personagens (48 slots). O
// estado e lido na fila do jogo antes de apresentar (jogo pausado
// com a tela aberta, igual as outras); cada transferencia confirmada
// roda na fila do jogo (backup antes, sidecar atomico, SaveGame
// original no runtime) e a tela recebe o estado relido + mensagem,
// ficando aberta p/ a proxima. Nada novo no caminho do quadro.
- (void)openStashScreenFrom:(UIViewController *)from {
    __weak AppDelegate *weakSelf=self;
    dispatch_async(_gameQueue,^{
        destinia_stash::State state;
        destinia_game_stash_state(&state);
        dispatch_async(dispatch_get_main_queue(),^{
            AppDelegate *owner=weakSelf;
            if (!owner) return;
            DestiniaStashScreen *screen=[DestiniaStashScreen new];
            __weak DestiniaStashScreen *weakScreen=screen;
            screen.transferHandler=^(BOOL deposit,int index){
                AppDelegate *o=weakSelf;
                if (!o) return;
                dispatch_async(o->_gameQueue,^{
                    char message[256]={};
                    const BOOL ok=destinia_game_stash_transfer(
                        deposit?1:0,(int)index,
                        message,sizeof(message))!=0;
                    destinia_stash::State next;
                    destinia_game_stash_state(&next);
                    NSString *text=[NSString
                        stringWithUTF8String:message];
                    dispatch_async(dispatch_get_main_queue(),^{
                        DestiniaStashScreen *sc=weakScreen;
                        if (sc) [sc applyState:next message:text ok:ok];
                    });
                });
            };
            screen.closeHandler=^{
                AppDelegate *o=weakSelf;
                DestiniaStashScreen *sc=weakScreen;
                if (!o || !sc) return;
                [o closeNativeScreen:sc];
            };
            [screen applyState:state message:nil ok:YES];
            [owner presentNativeScreen:screen from:from];
        });
    });
}

// Build 70: santuario do poder (reset de atributos/habilidades,
// 5.000 G cada). Estado lido na fila do jogo antes de apresentar
// (jogo pausado com a tela aberta, igual as outras); cada reset
// confirmado roda na fila do jogo (snapshot antes, escrita
// original, cobranca conferida e rollback no runtime) e a tela
// recebe o estado relido + mensagem. Nada novo no quadro.
- (void)openResetScreenFrom:(UIViewController *)from {
    __weak AppDelegate *weakSelf=self;
    dispatch_async(_gameQueue,^{
        destinia_reset::State state;
        destinia_game_reset_state(&state);
        dispatch_async(dispatch_get_main_queue(),^{
            AppDelegate *owner=weakSelf;
            if (!owner) return;
            DestiniaResetScreen *screen=[DestiniaResetScreen new];
            __weak DestiniaResetScreen *weakScreen=screen;
            screen.resetHandler=^(int kind){
                AppDelegate *o=weakSelf;
                if (!o) return;
                dispatch_async(o->_gameQueue,^{
                    char message[256]={};
                    const BOOL ok=destinia_game_reset_apply(
                        kind,message,sizeof(message))!=0;
                    destinia_reset::State next;
                    destinia_game_reset_state(&next);
                    NSString *text=[NSString
                        stringWithUTF8String:message];
                    dispatch_async(dispatch_get_main_queue(),^{
                        DestiniaResetScreen *sc=weakScreen;
                        if (sc) [sc applyState:next message:text ok:ok];
                    });
                });
            };
            screen.closeHandler=^{
                AppDelegate *o=weakSelf;
                DestiniaResetScreen *sc=weakScreen;
                if (!o || !sc) return;
                [o closeNativeScreen:sc];
            };
            [screen applyState:state message:nil ok:YES];
            [owner presentNativeScreen:screen from:from];
        });
    });
}

// Build 71: mural de contratos (bounties diarias). Estado lido na
// fila do jogo antes de apresentar (jogo pausado com a tela aberta,
// igual as outras); cada resgate confirmado roda na fila do jogo
// (snapshot antes, sidecar gravado antes do credito, ouro conferido
// e rollback no runtime) e a tela recebe o estado relido + mensagem.
- (void)openBountyScreenFrom:(UIViewController *)from {
    __weak AppDelegate *weakSelf=self;
    dispatch_async(_gameQueue,^{
        destinia_bounty::State state;
        destinia_game_bounty_state(&state);
        dispatch_async(dispatch_get_main_queue(),^{
            AppDelegate *owner=weakSelf;
            if (!owner) return;
            DestiniaBountyScreen *screen=[DestiniaBountyScreen new];
            __weak DestiniaBountyScreen *weakScreen=screen;
            screen.claimHandler=^(int index){
                AppDelegate *o=weakSelf;
                if (!o) return;
                dispatch_async(o->_gameQueue,^{
                    char message[256]={};
                    const BOOL ok=destinia_game_bounty_claim(
                        index,message,sizeof(message))!=0;
                    destinia_bounty::State next;
                    destinia_game_bounty_state(&next);
                    NSString *text=[NSString
                        stringWithUTF8String:message];
                    dispatch_async(dispatch_get_main_queue(),^{
                        DestiniaBountyScreen *sc=weakScreen;
                        if (sc) [sc applyState:next message:text ok:ok];
                    });
                });
            };
            screen.closeHandler=^{
                AppDelegate *o=weakSelf;
                DestiniaBountyScreen *sc=weakScreen;
                if (!o || !sc) return;
                [o closeNativeScreen:sc];
            };
            [screen applyState:state message:nil ok:YES];
            [owner presentNativeScreen:screen from:from];
        });
    });
}

// Build 72: classe Mago (item 10 de 10). Estado lido na fila do
// jogo antes de apresentar (jogo pausado com a tela aberta, igual
// as outras); consagrar/desfazer confirmado roda na fila do jogo
// (snapshot antes, sidecar atomico, escrita original, SaveGame
// conferido e rollback no runtime) e a tela recebe o estado
// relido + mensagem.
- (void)openMageScreenFrom:(UIViewController *)from {
    __weak AppDelegate *weakSelf=self;
    dispatch_async(_gameQueue,^{
        destinia_mage::State state;
        destinia_game_mage_state(&state);
        dispatch_async(dispatch_get_main_queue(),^{
            AppDelegate *owner=weakSelf;
            if (!owner) return;
            DestiniaMageScreen *screen=[DestiniaMageScreen new];
            __weak DestiniaMageScreen *weakScreen=screen;
            screen.actionHandler=^(int kind){
                AppDelegate *o=weakSelf;
                if (!o) return;
                dispatch_async(o->_gameQueue,^{
                    char message[256]={};
                    const BOOL ok=destinia_game_mage_apply(
                        kind,message,sizeof(message))!=0;
                    destinia_mage::State next;
                    destinia_game_mage_state(&next);
                    NSString *text=[NSString
                        stringWithUTF8String:message];
                    dispatch_async(dispatch_get_main_queue(),^{
                        DestiniaMageScreen *sc=weakScreen;
                        if (sc) [sc applyState:next message:text ok:ok];
                    });
                });
            };
            screen.closeHandler=^{
                AppDelegate *o=weakSelf;
                DestiniaMageScreen *sc=weakScreen;
                if (!o || !sc) return;
                [o closeNativeScreen:sc];
            };
            [screen applyState:state message:nil ok:YES];
            [owner presentNativeScreen:screen from:from];
        });
    });
}

// Build 51: ordens da ponte (lista branca em DestiniaBridge). Roda na
// fila da ponte: so atomicos, log com mutex e despachos; nada aqui toca
// save, gameplay ou a fila do quadro. Peca nativa e update 4/5 sao
// compile-time (flags do workflow): ligar/desligar exige build novo, e
// a ordem set_native diz isso em vez de fingir.
- (NSDictionary *)handleBridgeAction:(NSString *)action
                              params:(NSDictionary *)params {
    if ([action isEqualToString:@"help"]) {
        return @{@"ok": @YES, @"actions": @[
            @"ping", @"status", @"help", @"mark {label}",
            @"profile_next", @"set_profile_every {frames:0=off}",
            @"set_region_perf {enabled}", @"set_live_log {enabled}",
            @"log_tail {lines}", @"frame_hash",
            @"set_native {piece,enabled} (compile-time: exige build)"]};
    }
    if ([action isEqualToString:@"ping"] ||
        [action isEqualToString:@"status"]) {
        static NSString *const names[7]={
            @"proc_new_action",@"proc_skill",@"move_monster",
            @"proc_monster",@"map_check",@"m_paint",@"draw_buff"};
        NSMutableDictionary *regions=[NSMutableDictionary dictionary];
        for (int i=0;i<7;++i) {
            regions[names[i]]=@{
                @"ms": @(_bridgeRegionMs[i].load(
                    std::memory_order_relaxed)),
                @"calls": @(_bridgeRegionCalls[i].load(
                    std::memory_order_relaxed))};
        }
        return @{@"ok": @YES,
            @"build": @(DestiniaBuildNumber()),
            @"version": DestiniaBundleVersion(),
            @"ready": @(_ready),
            @"frame": @(_bridgeLastFrame.load(
                std::memory_order_relaxed)),
            @"fps": @(_bridgeLastFps.load(std::memory_order_relaxed)),
            @"arm_avg_ms": @(_bridgeLastArmMs.load(
                std::memory_order_relaxed)),
            @"prep_ms": @(_bridgeLastPrepMs.load(
                std::memory_order_relaxed)),
            @"thermal": @(NSProcessInfo.processInfo.thermalState),
            @"low_power": @(NSProcessInfo.processInfo.lowPowerModeEnabled),
            @"uptime_s": @(NSProcessInfo.processInfo.systemUptime),
            @"region_perf": @(destinia_game_region_perf_enabled()!=0),
            @"profile_every": @(_bridgeProfileEvery.load(
                std::memory_order_relaxed)),
            @"live_log": @(_bridge.liveLogEnabled),
            @"regions_last_sample": regions};
    }
    if ([action isEqualToString:@"mark"]) {
        NSString *label=[params[@"label"] isKindOfClass:[NSString class]]
            ? params[@"label"] : @"";
        if (label.length>120) label=[label substringToIndex:120];
        NSString *entry=[NSString stringWithFormat:
            @"MARK frame=%u label=%@",
            _bridgeLastFrame.load(std::memory_order_relaxed),label];
        _diagnosticLog.add([entry UTF8String]);
        [_bridge logLine:entry];
        return @{@"ok": @YES, @"mark": entry};
    }
    if ([action isEqualToString:@"profile_next"]) {
        dispatch_async(_gameQueue, ^{
            if (self->_ready) destinia_game_profile_next();
        });
        return @{@"ok": @YES,
            @"message": @"perfil de 1 quadro enfileirado; resultado no log (PROFILE)"};
    }
    if ([action isEqualToString:@"set_profile_every"]) {
        long frames=[params[@"frames"] longValue];
        if (frames!=0 && frames<16) frames=16;
        if (frames>100000) frames=100000;
        _bridgeProfileEvery.store(static_cast<uint32_t>(frames),
            std::memory_order_relaxed);
        return @{@"ok": @YES, @"profile_every": @(frames),
            @"message": frames
                ? @"quadro perfilado contamina a medicao daquele quadro"
                : @"perfil periodico desligado"};
    }
    if ([action isEqualToString:@"set_region_perf"]) {
        BOOL enabled=[params[@"enabled"] boolValue];
        int applied=destinia_game_set_region_perf(enabled?1:0);
        return @{@"ok": @(applied!=0), @"region_perf": @(enabled),
            @"message": enabled
                ? @"medicao por regiao ligada"
                : @"medicao por regiao desligada: ms_*/calls_* da telemetria vao a zero enquanto desligada (A/B do custo da medicao)"};
    }
    if ([action isEqualToString:@"set_live_log"]) {
        BOOL enabled=[params[@"enabled"] boolValue];
        [_bridge setLiveLogEnabled:enabled];
        return @{@"ok": @YES, @"live_log": @(enabled)};
    }
    if ([action isEqualToString:@"log_tail"]) {
        long lines=[params[@"lines"] longValue];
        if (lines<=0) lines=30;
        if (lines>50) lines=50;
        NSString *text=[NSString stringWithUTF8String:
            _diagnosticLog.text().c_str()];
        NSArray<NSString *> *all=
            [text componentsSeparatedByString:@"\n"];
        NSUInteger start=all.count>(NSUInteger)lines
            ? all.count-(NSUInteger)lines : 0;
        return @{@"ok": @YES, @"lines":
            [all subarrayWithRange:
                NSMakeRange(start,all.count-start)]};
    }
    if ([action isEqualToString:@"frame_hash"]) {
        return @{@"ok": @YES,
            @"frame": @(_bridgeLastFrame.load(
                std::memory_order_relaxed)),
            @"fnv1a64": [NSString stringWithFormat:@"%016llx",
                (unsigned long long)_bridgeFrameHash.load(
                    std::memory_order_relaxed)],
            @"width": @(DestiniaGameWidth()), @"height": @(kHeight)};
    }
    if ([action isEqualToString:@"set_native"]) {
        return @{@"ok": @NO,
            @"message": @"peca nativa/update e compile-time neste codigo (flags do workflow); ligar ou desligar exige build novo. Ligadas na build 53: gfx (fillRect e drawClip inteiros, incl. aura), heap, alpha, dodge, simpleclip, pxlmultiply, screen, single_mode, combat_u3, u4_leaf(animacao). Desligadas: combat_fase6, u4_completo (defeito morte de monstro), u5_mapa (nem compilado). A/B sem build: set_region_perf, set_profile_every, set_live_log, mark+status na mesma cena."};
    }
    return @{@"ok": @NO, @"message": @"acao desconhecida"};
}

- (BOOL)application:(UIApplication *)application
    didFinishLaunchingWithOptions:(NSDictionary *)options {
    _paused.store(false);
    _showMetrics.store(false);
    _cloudTelemetry=[[DestiniaCloudTelemetry alloc] init];
    // Build 43: log de crash. Ordem obrigatoria: checar a sessao
    // anterior -> girar os registros -> instalar os handlers ->
    // escrever o marcador novo.
    _crashSessionId = NSUUID.UUID.UUIDString;
    NSString *crashDir = DestiniaCrashLogDirectory();
    _prevSession = destinia::crashCheckPreviousSession([crashDir UTF8String]);
    _hasPrevSession = _prevSession.markerPresent || _prevSession.hasRecord;
    destinia::crashRotate([crashDir UTF8String]);
    if (!DestiniaCrashLogInstallIOS((int)DestiniaBuildNumber(), _crashSessionId))
        NSLog(@"Destinia crash log: install falhou");
    destinia::crashWriteSessionMarker([crashDir UTF8String], (int)DestiniaBuildNumber(),
                                      [DestiniaTelemetryVersion() UTF8String],
                                      [_crashSessionId UTF8String], nullptr);
    if (_prevSession.hasRecord)
        _lastCrashSummary = [NSString stringWithUTF8String:
            destinia::crashSummaryLine(_prevSession.record).c_str()];
    else if (_prevSession.markerPresent)
        _lastCrashSummary = _prevSession.markerFrame > 0
            ? [NSString stringWithFormat:
                @"Último fechamento: sem registro de erro interno — o app foi fechado pelo sistema ou à força (quadro %u)",
                _prevSession.markerFrame]
            : @"Último fechamento: sem registro de erro interno — o app foi fechado pelo sistema ou à força";
    else
        _lastCrashSummary = nil;
    _framePresentationPending.store(false);
    _nativeScreensOpen.store(0);
    _lastPerfSummary=nil;
    _presentationDrops.store(0);
    _presentedFrames.store(0,std::memory_order_relaxed);
    _bridgeLastFps.store(0,std::memory_order_relaxed);
    _bridgeLastArmMs.store(0,std::memory_order_relaxed);
    _bridgeLastPrepMs.store(0,std::memory_order_relaxed);
    _bridgeLastFrame.store(0,std::memory_order_relaxed);
    _bridgeFrameHash.store(0,std::memory_order_relaxed);
    _bridgeProfileEvery.store(0,std::memory_order_relaxed);
    for (int i=0;i<7;++i) {
        _bridgeRegionMs[i].store(0,std::memory_order_relaxed);
        _bridgeRegionCalls[i].store(0,std::memory_order_relaxed);
    }
    _lastPresentedCount=0;
    _identicalFrames=0;
    _lastUiQueueDelayUs.store(0);
    // Build 61: _reusablePixels so dimensiona depois de capturar a
    // safe area (a largura do jogo depende dela).
    _ready=false;
    _frameIndex=0;
    _measureStarted=std::chrono::steady_clock::now();
    _measureFrames=0;
    _totalArmMs=0;
    _totalPreparationMs=0;
    _peakPreparationMs=0;
    _profiledFrames=0;
    _overBudgetFrames=0;
    _totalFrameMs=0;
    _maxFrameMs=0;
    _slowFrameCount=0;
    _peakArmMs=0;
    _peakTimerLateMs=0;
    _previousGuestDelayMs=0;
    _hasPreviousFrame=false;
    _hasTimerDeadline=false;
    _lastSlowLog=std::chrono::steady_clock::now();
    UIDevice.currentDevice.batteryMonitoringEnabled=YES;
    _gameQueue=dispatch_queue_create(
        "com.destinia.arm32.interpreter",DISPATCH_QUEUE_SERIAL);
    _controller=[[DestiniaViewController alloc] init];
    // Build 63: a janela nasce na cena (attachWindowScene:), que o
    // sistema chama logo apos este retorno. Tudo que depende da
    // largura do jogo (safe area) comeca la, na mesma ordem de antes.
    return YES;
}

- (UISceneConfiguration *)application:(UIApplication *)application
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)options {
    UISceneConfiguration *config=[[UISceneConfiguration alloc]
        initWithName:@"Default Configuration" sessionRole:session.role];
    config.delegateClass=[DestiniaSceneDelegate class];
    return config;
}

- (void)attachWindowScene:(UIWindowScene *)scene {
    if (self.window) return; // cena unica; reconexao nao reinicia o jogo
    self.window=[[UIWindow alloc] initWithWindowScene:scene];
    self.window.rootViewController=_controller;
    [self.window makeKeyAndVisible];
    // Build 61: captura os safeAreaInsets reais com a view ja na
    // janela, antes de qualquer uso da largura do jogo.
    [_controller.view layoutIfNeeded];
    DestiniaCaptureSafeArea(_controller.view);
    _reusablePixels.resize(DestiniaFrameBytes());

    // Fase 2: som nativo. A pasta res/raw entra no IPA pelo workflow
    // (cp -R game/res/raw "$APP/res/raw"); sem ela o gerenciador fica
    // mudo, sem erro e sem travar o jogo.
    NSString *soundsRoot=[[[NSBundle mainBundle] bundlePath]
        stringByAppendingPathComponent:@"res/raw"];
    destinia::SoundManager::shared().setSoundsRoot(
        [soundsRoot fileSystemRepresentation]);

    __weak AppDelegate *weakSelf=self;
    _controller.cloudSettingsCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        // Fase 5: gesto escondido e botao NUVEM abrem a tela de telemetria
        // (ou o alerta antigo, se as telas estiverem desligadas).
        [owner openTelemetryScreen];
    };
    _controller.cloudButtonCallback=_controller.cloudSettingsCallback;
    _controller.profileCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner showStatus:@"Perfilando 1 quadro ARM32..."];
        dispatch_async(owner->_gameQueue,^{
            if (owner->_ready) destinia_game_profile_next();
        });
    };
    _controller.settingsCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openSettingsScreenFrom:owner->_controller];
    };
    _controller.reportCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        if (!DestiniaNativeScreensEnabled()) {
            // Reserva: exportacao direta, como no build 35.
            [owner exportReportFromView:owner->_controller.reportButton];
            return;
        }
        // Fase 5: RELATORIO abre a tela de relatorio; a exportacao continua
        // dentro dela, com o mesmo texto de antes.
        [owner openPerformanceScreenFrom:owner->_controller];
    };
    _controller.saveCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openSaveScreenFrom:owner->_controller];
    };
    _controller.potionCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openPotionScreenFrom:owner->_controller];
    };
    _controller.questCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openQuestScreenFrom:owner->_controller];
    };
    _controller.teleportCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openTeleportScreenFrom:owner->_controller];
    };
    _controller.catalogCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openCatalogScreenFrom:owner->_controller];
    };
    _controller.stashCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openStashScreenFrom:owner->_controller];
    };
    _controller.resetCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openResetScreenFrom:owner->_controller];
    };
    _controller.bountyCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openBountyScreenFrom:owner->_controller];
    };
    _controller.mageCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner openMageScreenFrom:owner->_controller];
    };
    _controller.metricsCallback=^{
        AppDelegate *owner=weakSelf;
        if (!owner) return;
        [owner setMetricsVisible:!owner->_showMetrics.load()];
    };
    auto sendTouchAction = ^(CGPoint point, int type) {
        AppDelegate *owner = weakSelf;
        if (!owner) return;
        dispatch_async(owner->_gameQueue, ^{
            if (!owner->_ready) return;
            char error[512] = {};
            if (!destinia_game_touch(
                    static_cast<uint32_t>(point.x),
                    static_cast<uint32_t>(point.y),
                    static_cast<uint32_t>(type),
                    error, sizeof(error))) {
                NSString *message = [NSString stringWithFormat:
                    @"Falha no toque ARM32: %s", error];
                [owner showStatus:message];
            }
        });
    };

    // Build 51: ponte de diagnostico p/ o PC (Tailscale). Fora do
    // caminho do quadro; sem PC, o jogo roda normal e nada aparece.
    _bridge=[[DestiniaBridge alloc] init];
    [_bridge startWithHandler:^NSDictionary *(NSString *action,
                                               NSDictionary *params) {
        AppDelegate *owner=weakSelf;
        if (!owner)
            return @{@"ok": @NO, @"message": @"app encerrando"};
        return [owner handleBridgeAction:action params:params];
    }];
    [_bridge logLine:[NSString stringWithFormat:
        @"BRIDGE start build=%ld version=%@ viewport=%zux240 "
        @"safe_insets=L%.0f T%.0f R%.0f B%.0f bounds=%.0fx%.0f",
        (long)DestiniaBuildNumber(),DestiniaBundleVersion(),
        DestiniaGameWidth(),
        DestiniaCapturedInsets.left,DestiniaCapturedInsets.top,
        DestiniaCapturedInsets.right,DestiniaCapturedInsets.bottom,
        DestiniaCapturedBounds.width,DestiniaCapturedBounds.height]];
    [self startFreezeMonitor];
    // Build 64: snapshot automatico do save na abertura (no maximo um
    // a cada 6 h, ultimos 5). Fora da thread principal, sem travar o
    // jogo; a rotacao por escrita da Fase 3 continua igual.
    DestiniaSaveAutoSnapshotOnLaunch();
    _controller.touchCallback = sendTouchAction;
    DestiniaGameControllerBridge::instance().setViewportWidth(
        static_cast<CGFloat>(DestiniaGameWidth()));
    DestiniaGameControllerBridge::instance().setup(sendTouchAction);

    dispatch_async(_gameQueue,^{
        @autoreleasepool {
            NSString *path=[[NSBundle mainBundle]
                pathForResource:@"libdestinia_jni" ofType:@"so"];
            if (!path) {
                [self showStatus:@"Biblioteca Destinia ausente."];
                return;
            }
            std::vector<uint8_t> pixels(DestiniaFrameBytes());
            char output[1024]={};
            if (!destinia_game_open_w(
                    [path fileSystemRepresentation],
                    output,sizeof(output),
                    pixels.data(),pixels.size(),
                    static_cast<uint32_t>(DestiniaGameWidth()))) {
                NSString *error=[NSString stringWithFormat:@"%s",output];
                [self showStatus:error];
                return;
            }
            NSLog(@"Destinia iOS: %s",output);
            // Build 65: config da auto-pocao salva (padrao ligado,
            // PV 35 / PM 25) aplicada antes do primeiro quadro.
            {
                BOOL potionEnabled=YES;
                NSInteger potionHp=35, potionMp=25;
                DestiniaAutoPotionLoadConfig(
                    &potionEnabled,&potionHp,&potionMp);
                destinia_game_set_autopotion(
                    potionEnabled?1:0,(int)potionHp,(int)potionMp);
            }
            // Build 66: rastreador de missao salvo (padrao ligado)
            // aplicado antes do primeiro quadro.
            destinia_game_set_questtracker(
                DestiniaQuestTrackerLoadEnabled()?1:0);
            char symbolMap[2048]={};
            if (destinia_game_stall_symbol_map(symbolMap,sizeof(symbolMap))) {
                NSString *checkpointText=[NSString stringWithUTF8String:symbolMap];
                dispatch_async(dispatch_get_main_queue(), ^{
                    self->_checkpointSymbols=checkpointText;
                });
            }
            _ready=true;
            _measureStarted=std::chrono::steady_clock::now();
            _measureFrames=0;
            _totalArmMs=0;
            _totalPreparationMs=0;
            _peakPreparationMs=0;
            _profiledFrames=0;
            _overBudgetFrames=0;
            _frameIndex=4;
            // Build 43: se a sessao anterior nao saiu limpa, mostra a
            // tela de crash por cima do jogo pausado (mesmo encadeamento
            // da Fase 5: presentNativeScreen / closeNativeScreen).
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self->_hasPrevSession) return;
                DestiniaCrashScreen *screen = DestiniaCrashScreenForSession(self->_prevSession);
                if (!screen) return;
                __weak AppDelegate *weakSelf = self;
                __weak DestiniaCrashScreen *weakScreen = screen;
                screen.openReport = ^{
                    AppDelegate *owner = weakSelf;
                    DestiniaCrashScreen *from = weakScreen;
                    if (owner && from) [owner openPerformanceScreenFrom:from];
                };
                screen.closeHandler = ^{
                    AppDelegate *owner = weakSelf;
                    DestiniaCrashScreen *s = weakScreen;
                    if (owner && s) [owner closeNativeScreen:s];
                };
                [self presentNativeScreen:screen from:self->_controller];
            });
            [self showPixels:pixels frameNum:_frameIndex];
            [self armTimerNs:62500000ULL];
        }
    });
}

// Build 63: com cena, resign/become chegam pela cena; os metodos de
// app abaixo seguem como reserva (ambos idempotentes).
- (void)sceneWillResignActive {
    _paused.store(true);
    destinia::SoundManager::shared().setBackgrounded(true);
    [_cloudTelemetry flush];
}
- (void)sceneDidBecomeActive {
    _paused.store(false);
    destinia::SoundManager::shared().setBackgrounded(false);
}
- (void)applicationWillResignActive:(UIApplication *)application {
    _paused.store(true);
    destinia::SoundManager::shared().setBackgrounded(true);
    [_cloudTelemetry flush];
}
- (void)applicationDidBecomeActive:(UIApplication *)application {
    _paused.store(false);
    destinia::SoundManager::shared().setBackgrounded(false);
}
- (void)applicationWillTerminate:(UIApplication *)application {
    destinia::crashClearSessionMarker([DestiniaCrashLogDirectory() UTF8String]);
    _paused.store(true);
    if (_freezeMonitor) dispatch_source_cancel(_freezeMonitor);
    dispatch_async(_gameQueue,^{ destinia_game_close(); });
}
@end

int main(int argc,char *argv[]) {
    @autoreleasepool {
        return UIApplicationMain(
            argc,argv,nil,NSStringFromClass([AppDelegate class]));
    }
}

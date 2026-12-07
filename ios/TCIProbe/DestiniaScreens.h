#pragma once
// Telas nativas por cima do jogo (Fase 5). UIKit, sem parar o ritmo de 16 FPS:
// o jogo e pausado enquanto uma tela esta aberta (o AppDelegate pausa o
// temporizador do jogo, igual a quando o app vai para o fundo) e volta
// sozinho ao fechar — sem perder o save.
//
// Chave de reserva (compile-time): compilar com -DDESTINIA_NATIVE_SCREENS=0
// volta ao comportamento do build 35 (botao NUVEM e gesto abrem o alerta
// "Telemetria privada"). Em runtime, a tela de ajustes tem o interruptor
// "Usar telas nativas" com o mesmo efeito.
//
// Nenhuma tela nova cobre um botao do jogo: as telas sao modais de tela
// cheia (so existem enquanto o jogo esta pausado) e nenhum botao novo
// sempre visivel foi criado — NUVEM continua no mesmo lugar, e AJUSTES e
// RELATORIO entram na fileira de diagnostico que ja existia.
#import <UIKit/UIKit.h>

@class DestiniaCloudTelemetry;

// Chaves no NSUserDefaults (os mesmos textos estao em destinia_settings.h,
// para a Fase 2 ler os volumes na integracao).
#define DESTINIA_SCREENS_NATIVE_KEY @"destinia.screens.native"
#define DESTINIA_SETTINGS_MUSIC_VOLUME_KEY @"destinia.settings.musicVolume"
#define DESTINIA_SETTINGS_EFFECTS_VOLUME_KEY @"destinia.settings.effectsVolume"

#ifndef DESTINIA_NATIVE_SCREENS
#define DESTINIA_NATIVE_SCREENS 1
#endif

// Todas as telas avisam o app quando fecham, para ele retomar o jogo.
// O app define closeHandler ao apresentar; a tela so fecha por esse caminho
// (modal de tela cheia, sem gesto de arrastar para fechar).
@protocol DestiniaNativeScreen <NSObject>
@property (nonatomic,copy,nullable) void (^closeHandler)(void);
@end

// Base comum das telas (fundo preto, rolagem, botao "Fechar e voltar ao jogo").
@interface DestiniaScreenBase : UIViewController <DestiniaNativeScreen>
@end

// Tela (a): status da telemetria — o que hoje e o alerta "Telemetria privada".
// Mesmo conteudo do alerta: status, URL e token, "Testar e ativar",
// "Escanear QR Code", "Colar configuracao JSON" e "Desativar envio".
// O gesto escondido (2 dedos por 1,5 s) e o botao NUVEM continuam abrindo
// esta tela; com as telas desligadas, abrem o alerta antigo.
@interface DestiniaTelemetryScreen : DestiniaScreenBase
- (instancetype)initWithTelemetry:(DestiniaCloudTelemetry *)telemetry NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithCoder:(NSCoder *)coder NS_UNAVAILABLE;
// Abertos pela tela; o app apresenta a tela pedida por cima desta.
@property (nonatomic,copy,nullable) void (^openReport)(void);
@property (nonatomic,copy,nullable) void (^openSettings)(void);
@end

// Tela (b): relatorio de desempenho — os mesmos numeros do relatorio
// exportado (FPS, arm_avg/arm_peak, travamentos, termico, RAM).
// O texto vem de snapshotProvider, chamado na tela principal ~1x/s.
@interface DestiniaPerformanceScreen : DestiniaScreenBase
@property (nonatomic,copy,nullable) NSString * _Nullable (^snapshotProvider)(void);
@property (nonatomic,copy,nullable) void (^exportReport)(UIButton *sender);
@end

// Tela (c): configuracoes.
// Volumes de musica e efeitos (0-5, mesma escala do jogo): ficam DESLIGADOS
// ate a integracao do som nativo (Fase 2) — nao ha gerenciador de som neste
// ramo. Os valores mostrados sao os padroes (5/5) que a Fase 2 vai ler.
@interface DestiniaSettingsScreen : DestiniaScreenBase
@property (nonatomic,assign) BOOL metricsVisible;
@property (nonatomic,copy,nullable) void (^metricsVisibleChanged)(BOOL visible);
@end

#pragma once
#import <UIKit/UIKit.h>
#import <AVFoundation/AVFoundation.h>

// Network work is isolated from the game and UI queues. Only bounded numeric
// diagnostic samples are uploaded. No saves, account data or input events.
@interface DestiniaQRScanner : UIViewController <AVCaptureMetadataOutputObjectsDelegate>
@property(nonatomic,copy) void (^result)(NSString *);
@property(nonatomic,strong) AVCaptureSession *capture;
@property(nonatomic,strong) AVCaptureVideoPreviewLayer *preview;
@property(nonatomic,assign) BOOL finished;
@property(nonatomic,strong) dispatch_queue_t captureQueue;
@end

@interface DestiniaCloudTelemetry : NSObject
- (void)enqueue:(NSDictionary *)sample;
- (void)flush;
- (NSString *)shortCloudStatus;
- (void)configureFrom:(UIViewController *)controller toggleLocal:(void (^)(void))toggle;
// Fase 5: nucleo sem UI, usado pela tela de telemetria. O completion roda na
// fila principal. O alerta antigo (configureFrom:) continua usando os mesmos
// metodos por baixo, com o comportamento de antes.
- (void)testEndpoint:(NSString *)endpoint token:(NSString *)token completion:(void (^)(BOOL ok, NSString *message))completion;
- (void)importConfigString:(NSString *)value completion:(void (^)(BOOL ok, NSString *message))completion;
- (NSString *)currentEndpoint;
- (NSString *)currentToken;
- (NSString *)detailedStatus;
- (void)disableSending;
@end


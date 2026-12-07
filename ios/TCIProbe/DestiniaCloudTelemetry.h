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

@implementation DestiniaQRScanner
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor=UIColor.blackColor;
    self.captureQueue=dispatch_queue_create("com.destinia.qr",DISPATCH_QUEUE_SERIAL);
    UIButton *close=[UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"Cancelar" forState:UIControlStateNormal];
    [close setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    close.backgroundColor=[UIColor colorWithWhite:0 alpha:0.7];
    close.translatesAutoresizingMaskIntoConstraints=NO;
    [close addTarget:self action:@selector(cancelScan) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:close];
    [NSLayoutConstraint activateConstraints:@[
        [close.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor constant:10],
        [close.trailingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.trailingAnchor constant:-12],
        [close.widthAnchor constraintEqualToConstant:100],
        [close.heightAnchor constraintEqualToConstant:44]]];
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL granted){
        dispatch_async(dispatch_get_main_queue(), ^{
            if(self.finished) return;
            if(!granted){[self failScan:@"Permissao de camera negada. Use a opcao de colar configuracao."];return;}
            AVCaptureDevice *device=[AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
            NSError *error=nil;
            AVCaptureDeviceInput *input=device?[AVCaptureDeviceInput deviceInputWithDevice:device error:&error]:nil;
            AVCaptureSession *session=[AVCaptureSession new];
            AVCaptureMetadataOutput *output=[AVCaptureMetadataOutput new];
            if(!input || ![session canAddInput:input] || ![session canAddOutput:output]){[self failScan:@"Camera indisponivel neste container. Use a opcao de colar configuracao."];return;}
            [session addInput:input];[session addOutput:output];
            if(![output.availableMetadataObjectTypes containsObject:AVMetadataObjectTypeQRCode]){[self failScan:@"Leitura QR indisponivel."];return;}
            [output setMetadataObjectsDelegate:self queue:dispatch_get_main_queue()];
            output.metadataObjectTypes=@[AVMetadataObjectTypeQRCode];
            self.capture=session;
            self.preview=[AVCaptureVideoPreviewLayer layerWithSession:session];
            self.preview.videoGravity=AVLayerVideoGravityResizeAspectFill;
            self.preview.frame=self.view.bounds;
            [self.view.layer insertSublayer:self.preview atIndex:0];
            [self updateOrientation];
            dispatch_async(self.captureQueue, ^{[session startRunning];});
        });
    }];
}
- (void)updateOrientation {
    AVCaptureConnection *connection=self.preview.connection;
    if(!connection.isVideoOrientationSupported)return;
    UIInterfaceOrientation orientation=self.view.window.windowScene.interfaceOrientation;
    connection.videoOrientation=orientation==UIInterfaceOrientationLandscapeLeft?AVCaptureVideoOrientationLandscapeLeft:orientation==UIInterfaceOrientationLandscapeRight?AVCaptureVideoOrientationLandscapeRight:AVCaptureVideoOrientationPortrait;
}
- (void)viewDidLayoutSubviews {[super viewDidLayoutSubviews]; self.preview.frame=self.view.bounds;[self updateOrientation];}
- (void)finish:(NSString *)value {
    if(self.finished)return; self.finished=YES;
    AVCaptureSession *session=self.capture;
    if(session)dispatch_async(self.captureQueue, ^{[session stopRunning];});
    void (^callback)(NSString *)=self.result;
    [self dismissViewControllerAnimated:YES completion:^{if(callback)callback(value);}];
}
- (void)cancelScan {[self finish:nil];}
- (void)failScan:(NSString *)message {
    UIAlertController *a=[UIAlertController alertControllerWithTitle:@"QR Code" message:message preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:^(UIAlertAction *x){[self finish:nil];}]];
    [self presentViewController:a animated:YES completion:nil];
}
- (void)captureOutput:(AVCaptureOutput *)output didOutputMetadataObjects:(NSArray<__kindof AVMetadataObject *> *)objects fromConnection:(AVCaptureConnection *)connection {
    for(AVMetadataObject *object in objects)if([object isKindOfClass:AVMetadataMachineReadableCodeObject.class]){
        NSString *value=((AVMetadataMachineReadableCodeObject *)object).stringValue;
        if(value.length){[self finish:value];return;}
    }
}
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

@implementation DestiniaCloudTelemetry {
    dispatch_queue_t _queue;
    NSMutableArray<NSDictionary *> *_samples;
    NSString *_endpoint;
    NSString *_token;
    NSString *_status;
    NSString *_session;
    BOOL _inFlight;
    NSDate *_lastAttempt;
    NSUInteger _generation;
}
- (instancetype)init {
    if ((self=[super init])) {
        _queue=dispatch_queue_create("com.destinia.telemetry",DISPATCH_QUEUE_SERIAL);
        _samples=[NSMutableArray array];
        _endpoint=[[NSUserDefaults standardUserDefaults] stringForKey:@"destinia.telemetry.endpoint"] ?: @"";
        _token=[[NSUserDefaults standardUserDefaults] stringForKey:@"destinia.telemetry.token"] ?: @"";
        _status=@"Envio ainda nao testado.";
        _session=NSUUID.UUID.UUIDString;
        _lastAttempt=[NSDate distantPast];
    }
    return self;
}
// Status curto para mostrar na tela sem abrir a janela de configuracao
// (build 35, Fase 0). So pode ser chamado fora da fila interna (_queue).
- (NSString *)shortCloudStatus {
    __block NSString *result = nil;
    dispatch_sync(_queue, ^{
        if (!self->_endpoint.length || !self->_token.length) {
            result = @"Nuvem: nao configurada";
        } else if ([self->_status hasPrefix:@"Ultimo envio confirmado"] ||
                   [self->_status hasPrefix:@"Conexao confirmada"]) {
            result = @"Nuvem: ativa";
        } else if ([self->_status hasPrefix:@"Falha de envio"]) {
            result = @"Nuvem: falha - tentando de novo";
        } else if ([self->_status isEqualToString:@"Desativado."]) {
            result = @"Nuvem: desativada";
        } else {
            result = @"Nuvem: aguardando teste";
        }
    });
    return result ?: @"Nuvem: nao configurada";
}
- (void)enqueue:(NSDictionary *)sample {
    dispatch_async(_queue,^{
        if (!self->_endpoint.length || !self->_token.length) return;
        NSMutableDictionary *entry=[sample mutableCopy];
        entry[@"uptime_s"]=@(NSProcessInfo.processInfo.systemUptime);
        entry[@"low_power"]=@(NSProcessInfo.processInfo.lowPowerModeEnabled);
        [self->_samples addObject:entry];
        if (self->_samples.count>120) [self->_samples removeObjectAtIndex:0];
        if (self->_samples.count>=25 && -[self->_lastAttempt timeIntervalSinceNow]>=60) [self send];
    });
}
- (void)flush { dispatch_async(_queue,^{ if (-[self->_lastAttempt timeIntervalSinceNow]>=15) [self send]; }); }
- (void)send {
    if (_inFlight || !_samples.count || !_endpoint.length || !_token.length) return;
    NSURL *url=[NSURL URLWithString:_endpoint];
    if (![url.scheme isEqualToString:@"https"] || ![url.host isEqualToString:@"script.google.com"] || ![url.path hasSuffix:@"/exec"]) return;
    NSArray *batch=[_samples copy];
    [_samples removeAllObjects];
    NSString *batchId=NSUUID.UUID.UUIDString;
    NSDictionary *payload=@{@"token":_token,@"version":@"0.5.7",@"build":@36,@"session":_session,@"batch":batchId,@"samples":batch};
    NSData *body=[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil];
    if (!body) { [_samples addObjectsFromArray:batch]; return; }
    NSMutableURLRequest *request=[NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod=@"POST";
    [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
    request.HTTPBody=body;
    request.timeoutInterval=20;
    _inFlight=YES;
    _lastAttempt=[NSDate date];
    NSUInteger generation=_generation;
    NSURLSessionDataTask *task=[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data,NSURLResponse *response,NSError *error){
        dispatch_async(self->_queue,^{
            self->_inFlight=NO;
            if (generation!=self->_generation) return;
            id parsed=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
            BOOL ok=!error && [response isKindOfClass:NSHTTPURLResponse.class] && ((NSHTTPURLResponse *)response).statusCode==200 && [parsed isKindOfClass:NSDictionary.class] && [parsed[@"ok"] isEqual:@YES];
            if (ok) {
                self->_status=[NSString stringWithFormat:@"Ultimo envio confirmado: %@",[NSDate date]];
            } else {
                self->_status=@"Falha de envio. Novas tentativas automaticas durante o jogo.";
                // bounded retry buffer; older samples are discarded first
                NSIndexSet *indexes=[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0,batch.count)];
                [self->_samples insertObjects:batch atIndexes:indexes];
                if (self->_samples.count>120) [self->_samples removeObjectsInRange:NSMakeRange(0,self->_samples.count-120)];
            }
        });
    }];
    [task resume];
}
- (BOOL)validEndpoint:(NSString *)e token:(NSString *)t {
    NSURLComponents *u=[NSURLComponents componentsWithString:e];
    return [u.scheme isEqualToString:@"https"] && [u.host isEqualToString:@"script.google.com"] &&
        [u.path hasSuffix:@"/exec"] && !u.user && !u.password && !u.port && !u.query && !u.fragment && t.length>=32 && t.length<=512;
}
- (void)showResult:(NSString *)message from:(UIViewController *)controller toggle:(void (^)(void))toggle {
    dispatch_async(dispatch_get_main_queue(), ^{
        if(controller.presentedViewController)return;
        UIAlertController *a=[UIAlertController alertControllerWithTitle:@"Telemetria" message:message preferredStyle:UIAlertControllerStyleAlert];
        [a addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:^(UIAlertAction *x){[self configureFrom:controller toggleLocal:toggle];}]];
        [controller presentViewController:a animated:YES completion:nil];
    });
}
// Fase 5: leitura do estado para a tela de telemetria.
// So podem ser chamados fora da fila interna (_queue), como shortCloudStatus.
- (NSString *)currentEndpoint {
    __block NSString *result = nil;
    dispatch_sync(_queue, ^{ result = [self->_endpoint copy]; });
    return result ?: @"";
}
- (NSString *)currentToken {
    __block NSString *result = nil;
    dispatch_sync(_queue, ^{ result = [self->_token copy]; });
    return result ?: @"";
}
- (NSString *)detailedStatus {
    __block NSString *result = nil;
    dispatch_sync(_queue, ^{ result = [self->_status copy]; });
    return result ?: @"";
}
- (void)disableSending {
    dispatch_async(_queue,^{
        ++self->_generation;self->_endpoint=@"";self->_token=@"";[self->_samples removeAllObjects];self->_status=@"Desativado.";
        [NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.endpoint"];[NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.token"];
    });
}
- (void)testEndpoint:(NSString *)e token:(NSString *)t completion:(void (^)(BOOL ok, NSString *message))completion {
    if(![self validEndpoint:e token:t]){
        if (completion) completion(NO, @"URL invalida: use a URL HTTPS do Apps Script terminada em /exec e token de pelo menos 32 caracteres.");
        return;
    }
    dispatch_async(_queue,^{
        NSDictionary *payload=@{@"token":t,@"version":@"0.5.7",@"build":@36,@"session":self->_session,@"batch":NSUUID.UUID.UUIDString,@"samples":@[@{@"kind":@"sample",@"phase":@(-1),@"uptime_s":@(NSProcessInfo.processInfo.systemUptime)}]};
        NSMutableURLRequest *request=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:e]];
        request.HTTPMethod=@"POST";request.timeoutInterval=20;
        [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
        request.HTTPBody=[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil];
        [[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data,NSURLResponse *response,NSError *error){
            NSInteger code=[response isKindOfClass:NSHTTPURLResponse.class]?((NSHTTPURLResponse *)response).statusCode:0;
            id parsed=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
            BOOL ok=!error && code==200 && [parsed isKindOfClass:NSDictionary.class] && [parsed[@"ok"] isEqual:@YES];
            NSString *message;
            if(ok){
                dispatch_async(self->_queue,^{
                    ++self->_generation;[self->_samples removeAllObjects];self->_endpoint=e;self->_token=t;
                    self->_lastAttempt=[NSDate distantPast];self->_status=@"Conexao confirmada; envio ativo.";
                    NSUserDefaults *d=NSUserDefaults.standardUserDefaults;
                    [d setObject:e forKey:@"destinia.telemetry.endpoint"];[d setObject:t forKey:@"destinia.telemetry.token"];
                });
                message=@"Conexao confirmada. O servidor aceitou o relatorio de teste. Envio automatico ativado.";
            }else if(error){
                message=[NSString stringWithFormat:@"Falha de rede (codigo %ld). Verifique a conexao e tente novamente.",(long)error.code];
            }else if(code!=200){
                message=[NSString stringWithFormat:@"Servidor retornou HTTP %ld. Verifique a implantacao e o acesso Qualquer pessoa.",(long)code];
            }else if([parsed isKindOfClass:NSDictionary.class]){
                message=@"Servidor recusou o teste. Confira o token, as propriedades e a permissao da pasta no Apps Script.";
            }else{
                message=@"Resposta inesperada (nao JSON). Confira a URL /exec e a implantacao publica do Apps Script.";
            }
            dispatch_async(dispatch_get_main_queue(), ^{
                if (completion) completion(ok, message);
            });
        }] resume];
    });
}
- (void)testEndpoint:(NSString *)e token:(NSString *)t from:(UIViewController *)controller toggle:(void (^)(void))toggle {
    [self testEndpoint:e token:t completion:^(BOOL ok, NSString *message) {
        [self showResult:message from:controller toggle:toggle];
    }];
}
- (void)importConfigString:(NSString *)value completion:(void (^)(BOOL ok, NSString *message))completion {
    if(value.length>8192){if (completion) completion(NO, @"Configuracao muito grande.");return;}
    id parsed=[NSJSONSerialization JSONObjectWithData:[value dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if(![parsed isKindOfClass:NSDictionary.class] || ![parsed[@"url"] isKindOfClass:NSString.class] || ![parsed[@"token"] isKindOfClass:NSString.class]){
        if (completion) completion(NO, @"QR invalido. Use JSON com os campos url e token.");return;
    }
    [self testEndpoint:parsed[@"url"] token:parsed[@"token"] completion:completion];
}
- (void)importConfig:(NSString *)value from:(UIViewController *)controller toggle:(void (^)(void))toggle {
    [self importConfigString:value completion:^(BOOL ok, NSString *message) {
        [self showResult:message from:controller toggle:toggle];
    }];
}
- (void)configureFrom:(UIViewController *)controller toggleLocal:(void (^)(void))toggle {
    dispatch_async(_queue,^{
        NSString *endpoint=[self->_endpoint copy], *token=[self->_token copy], *status=[self->_status copy];
        dispatch_async(dispatch_get_main_queue(),^{
            if (controller.presentedViewController) return;
            UIAlertController *alert=[UIAlertController alertControllerWithTitle:@"Telemetria privada" message:status preferredStyle:UIAlertControllerStyleAlert];
            [alert addTextFieldWithConfigurationHandler:^(UITextField *f){f.placeholder=@"URL HTTPS do Apps Script /exec"; f.text=endpoint; f.autocapitalizationType=UITextAutocapitalizationTypeNone; f.autocorrectionType=UITextAutocorrectionTypeNo; f.keyboardType=UIKeyboardTypeURL;}];
            [alert addTextFieldWithConfigurationHandler:^(UITextField *f){f.placeholder=@"Token dedicado"; f.text=token; f.secureTextEntry=YES; f.autocapitalizationType=UITextAutocapitalizationTypeNone; f.autocorrectionType=UITextAutocorrectionTypeNo;}];
            [alert addAction:[UIAlertAction actionWithTitle:@"Testar e ativar" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){
                NSString *e=[alert.textFields[0].text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
                NSString *t=[alert.textFields[1].text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{[self testEndpoint:e token:t from:controller toggle:toggle];});
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Escanear QR Code" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    if(controller.presentedViewController)return;
                    DestiniaQRScanner *scanner=[DestiniaQRScanner new];scanner.modalPresentationStyle=UIModalPresentationFullScreen;
                    scanner.result=^(NSString *v){if(v.length)[self importConfig:v from:controller toggle:toggle];else [self configureFrom:controller toggleLocal:toggle];};
                    [controller presentViewController:scanner animated:YES completion:nil];
                });
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Colar configuracao JSON" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){
                NSString *v=UIPasteboard.generalPasteboard.string ?: @"";
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{[self importConfig:v from:controller toggle:toggle];});
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Desativar envio" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *a){
                [self disableSending];
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Alternar diagnostico local" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){if(toggle)toggle();}]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Fechar" style:UIAlertActionStyleCancel handler:nil]];
            [controller presentViewController:alert animated:YES completion:nil];
        });
    });
}
@end

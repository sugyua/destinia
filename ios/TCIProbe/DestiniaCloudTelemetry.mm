#import "DestiniaCloudTelemetry.h"
#import "DestiniaBuildInfo.h"
#import "destinia_telemetry_queue.h"
#import <Network/Network.h>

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


// Fila persistente de reenvio (pedido do Marcio em 2026-12-12): cada
// entrada e um dicionario {id, session, queued_at, batch?, sample} gravado
// em Documents/Destinia/telemetry-queue.json. Se o envio falhar, a entrada
// continua em disco; quando a conexao voltar (NWPathMonitor), ou na
// proxima abertura do jogo, tudo que ficou pendente e mandado de novo.
// O id do lote e gravado na entrada na primeira tentativa e reusado nas
// retentativas, para o servidor ignorar lote repetido se a resposta se
// perder depois de gravar. Tudo roda na fila serial de telemetria, fora
// do caminho do quadro (orcamento de 62,5 ms a 16 FPS).
@implementation DestiniaCloudTelemetry {
    dispatch_queue_t _queue;
    NSMutableArray<NSDictionary *> *_entries;
    NSString *_endpoint;
    NSString *_token;
    NSString *_status;
    NSString *_session;
    BOOL _inFlight;
    BOOL _supportsExtendedDiagnostics;
    NSUInteger _generation;
    NSUInteger _consecutiveFailures;
    NSUInteger _discardedCount;
    // Build 49: lote adaptativo. Comeca em kBatchSize; recusa do servidor
    // (erro_interno) divide o lote ate 1 para isolar relatorio
    // problematico; sucesso faz crescer de volta.
    NSUInteger _batchLimit;
    NSUInteger _singleRefusalStreak;
    NSDate *_nextRetryAt;
    BOOL _retryScheduled;
    nw_path_monitor_t _pathMonitor;
    NSString *_cachedShortStatus;
}
- (NSString *)queueFilePath {
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
    NSString *dir=[docs stringByAppendingPathComponent:@"Destinia"];
    [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    return [dir stringByAppendingPathComponent:@"telemetry-queue.json"];
}
// So na fila de telemetria. Arquivo corrompido ou de formato antigo vira
// fila vazia (nunca trava a abertura do jogo).
- (void)loadQueue {
    _entries=[NSMutableArray array];
    NSData *data=[NSData dataWithContentsOfFile:[self queueFilePath]];
    id parsed=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
    if ([parsed isKindOfClass:NSArray.class]) {
        for (id entry in (NSArray *)parsed) {
            if ([entry isKindOfClass:NSDictionary.class] &&
                [entry[@"sample"] isKindOfClass:NSDictionary.class] &&
                [entry[@"id"] isKindOfClass:NSString.class]) {
                [_entries addObject:entry];
            }
        }
    }
    [self trimQueue];
}
// Escrita atomica: ou grava o arquivo inteiro novo, ou o antigo continua.
- (void)persistQueue {
    NSData *data=[NSJSONSerialization dataWithJSONObject:_entries options:0 error:nil];
    if (data) [data writeToFile:[self queueFilePath] atomically:YES];
}
- (void)trimQueue {
    std::size_t excess=destinia_telemetry_queue::trimCount(_entries.count);
    if (excess>0) {
        [_entries removeObjectsInRange:NSMakeRange(0,excess)];
        _discardedCount+=excess;
    }
}
- (instancetype)init {
    if ((self=[super init])) {
        _queue=dispatch_queue_create("com.destinia.telemetry",DISPATCH_QUEUE_SERIAL);
        _endpoint=[[NSUserDefaults standardUserDefaults] stringForKey:@"destinia.telemetry.endpoint"] ?: @"";
        _token=[[NSUserDefaults standardUserDefaults] stringForKey:@"destinia.telemetry.token"] ?: @"";
        _supportsExtendedDiagnostics=[[NSUserDefaults standardUserDefaults] boolForKey:@"destinia.telemetry.schema2"];
        _status=@"Envio ainda nao testado.";
        _batchLimit=destinia_telemetry_queue::kBatchSize;
        _session=NSUUID.UUID.UUIDString;
        _cachedShortStatus=@"Nuvem: aguardando teste";
        dispatch_async(_queue,^{
            [self loadQueue];
            if (self->_entries.count>0) {
                self->_status=[NSString stringWithFormat:@"%lu relatorio(s) aguardando envio.",(unsigned long)self->_entries.count];
            }
            [self refreshShortStatus];
            // Reabriu o jogo com pendencia: tenta mandar o que ficou.
            [self maybeSend];
        });
        // Conexao voltou: manda tudo que estava esperando, na hora.
        _pathMonitor=nw_path_monitor_create();
        nw_path_monitor_set_queue(_pathMonitor,_queue);
        nw_path_monitor_set_update_handler(_pathMonitor,^(nw_path_t path){
            if (nw_path_get_status(path)==nw_path_status_satisfied) {
                self->_nextRetryAt=nil;
                [self maybeSend];
            }
        });
        nw_path_monitor_start(_pathMonitor);
    }
    return self;
}
// Status curto para mostrar na tela sem abrir a janela de configuracao
// (build 35, Fase 0). So pode ser chamado fora da fila interna (_queue).
- (void)refreshShortStatus {
    NSString *result;
    if (!_endpoint.length || !_token.length) {
        result=_entries.count>0
            ? [NSString stringWithFormat:@"Nuvem: nao configurada (%lu aguardando)",(unsigned long)_entries.count]
            : @"Nuvem: nao configurada";
    } else if ([_status hasPrefix:@"Falha de envio"]) {
        result=[NSString stringWithFormat:@"Nuvem: falha - %lu aguardando reenvio",(unsigned long)_entries.count];
    } else if ([_status isEqualToString:@"Desativado."]) {
        result=@"Nuvem: desativada";
    } else if (_entries.count>0) {
        result=[NSString stringWithFormat:@"Nuvem: ativa (%lu aguardando)",(unsigned long)_entries.count];
    } else if ([_status hasPrefix:@"Ultimo envio confirmado"] ||
               [_status hasPrefix:@"Conexao confirmada"]) {
        result=@"Nuvem: ativa";
    } else {
        result=@"Nuvem: aguardando teste";
    }
    @synchronized (self) { _cachedShortStatus=result; }
}
// Status curto para mostrar na tela sem abrir a janela de configuracao
// (build 35, Fase 0). Le o cache: nao espera a fila de telemetria.
- (NSString *)shortCloudStatus {
    @synchronized (self) { return _cachedShortStatus ?: @"Nuvem: nao configurada"; }
}
- (void)enqueue:(NSDictionary *)sample {
    dispatch_async(_queue,^{
        // Sem configuracao tambem guarda: quando o Marcio ativar a nuvem,
        // o que ja foi medido sai junto (antes era descartado em silencio).
        // O relatorio detalhado (slow_frame) tambem entra na fila e so sai
        // depois que o servidor confirma diagnostics_schema 2.
        NSMutableDictionary *entrySample=[sample mutableCopy];
        entrySample[@"uptime_s"]=@(NSProcessInfo.processInfo.systemUptime);
        entrySample[@"low_power"]=@(NSProcessInfo.processInfo.lowPowerModeEnabled);
        NSString *entryId=NSUUID.UUID.UUIDString;
        entrySample[@"sample_id"]=entryId;
        [_entries addObject:@{@"id":entryId,@"session":_session,
                              @"queued_at":@([NSDate date].timeIntervalSince1970),
                              @"sample":entrySample}];
        [self trimQueue];
        [self persistQueue];
        [self refreshShortStatus];
        [self maybeSend];
    });
}
- (void)flush {
    dispatch_async(_queue,^{
        self->_nextRetryAt=nil;
        [self send];
    });
}
- (NSArray<NSDictionary *> *)eligibleEntries {
    NSMutableArray *eligible=[NSMutableArray array];
    for (NSDictionary *entry in _entries) {
        // Quarentena: relatorio unico recusado varias vezes fica guardado
        // em disco, fora do envio, para nao travar os demais.
        if ([entry[@"quarantined"] boolValue]) continue;
        const char *kind=[entry[@"sample"][@"kind"] UTF8String];
        if (destinia_telemetry_queue::kindEligible(kind,_supportsExtendedDiagnostics)) {
            [eligible addObject:entry];
        }
    }
    return eligible;
}
- (void)maybeSend {
    if (_inFlight || !_endpoint.length || !_token.length) return;
    if (_nextRetryAt && [_nextRetryAt timeIntervalSinceNow]>0) return;
    NSArray *eligible=[self eligibleEntries];
    double oldestAge=0;
    if (eligible.count>0) {
        oldestAge=[NSDate date].timeIntervalSince1970-[eligible.firstObject[@"queued_at"] doubleValue];
    }
    if (destinia_telemetry_queue::shouldSendNow(eligible.count,oldestAge)) {
        [self send];
    } else if (eligible.count>0) {
        // Relatorio curto nao fica preso: agenda o envio pela idade.
        [self scheduleRetryAfter:destinia_telemetry_queue::kSendMaxAgeSeconds-oldestAge];
    }
}
- (void)scheduleRetryAfter:(double)seconds {
    if (_retryScheduled || seconds<=0) return;
    _retryScheduled=YES;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(seconds*NSEC_PER_SEC)),_queue,^{
        self->_retryScheduled=NO;
        [self maybeSend];
    });
}
// Formato legado enxuto para o servidor antigo (build 49): so os campos
// que ele grava, so numeros finitos e booleanos. Campos novos
// (sample_id, profiled_frames, severity...) so vao para servidor que ja
// confirmou diagnostics_schema 2. O servidor antigo recusava o lote da
// build 48 com erro_interno; o relatorio de teste passava porque ele
// responde ok antes de gravar na planilha.
- (NSDictionary *)wireSample:(NSDictionary *)sample {
    if (_supportsExtendedDiagnostics) return sample;
    static NSSet *legacyKeys=nil;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        legacyKeys=[NSSet setWithArray:@[@"kind",@"frame",@"fps",@"ui_fps",
            @"identical_frames",@"arm_avg_ms",@"arm_peak_ms",@"prep_ms",
            @"frame_avg_ms",@"frame_peak_ms",@"timer_late_peak_ms",
            @"guest_delay_ms",@"slow_total",@"thermal",@"ram_mib",
            @"ui_drops",@"ui_delay_ms",@"profiled",@"active_ms",@"phase",
            @"uptime_s",@"low_power"]];
    });
    NSMutableDictionary *wire=[NSMutableDictionary dictionary];
    for (NSString *key in sample) {
        if (![legacyKeys containsObject:key]) continue;
        id value=sample[key];
        if ([value isKindOfClass:NSString.class]) {
            wire[key]=value;
        } else if ([value isKindOfClass:NSNumber.class] &&
                   isfinite([value doubleValue])) {
            wire[key]=value;
        }
    }
    if (!wire[@"kind"]) wire[@"kind"]=@"sample";
    return wire;
}
- (void)send {
    if (_inFlight || !_endpoint.length || !_token.length) return;
    NSURL *url=[NSURL URLWithString:_endpoint];
    if (![url.scheme isEqualToString:@"https"] || ![url.host isEqualToString:@"script.google.com"] || ![url.path hasSuffix:@"/exec"]) return;
    NSArray *eligible=[self eligibleEntries];
    if (!eligible.count) return;
    NSUInteger take=MIN(eligible.count,_batchLimit);
    NSArray *batchEntries=[eligible subarrayWithRange:NSMakeRange(0,take)];
    // Id do lote estavel: gravado nas entradas na primeira tentativa e
    // reusado ate o servidor confirmar. Se a resposta se perder depois de
    // gravar, o reenvio leva o mesmo lote e o servidor ignora o repetido.
    NSString *batchId=batchEntries.firstObject[@"batch"];
    if (![batchId isKindOfClass:NSString.class] || !batchId.length) {
        batchId=NSUUID.UUID.UUIDString;
        for (NSDictionary *entry in batchEntries) {
            NSMutableDictionary *updated=[entry mutableCopy];
            updated[@"batch"]=batchId;
            NSUInteger index=[_entries indexOfObject:entry];
            if (index!=NSNotFound) [_entries replaceObjectAtIndex:index withObject:updated];
        }
        batchEntries=[self eligibleEntries];
        batchEntries=[batchEntries subarrayWithRange:NSMakeRange(0,take)];
        [self persistQueue];
    }
    NSMutableArray *samples=[NSMutableArray arrayWithCapacity:take];
    for (NSDictionary *entry in batchEntries) [samples addObject:[self wireSample:entry[@"sample"]]];
    NSString *session=batchEntries.firstObject[@"session"] ?: _session;
    NSDictionary *payload=@{@"token":_token,@"version":DestiniaTelemetryVersion(),@"build":@(DestiniaBuildNumber()),@"session":session,@"batch":batchId,@"samples":samples};
    NSData *body=[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil];
    if (!body) return;
    NSMutableURLRequest *request=[NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod=@"POST";
    [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
    request.HTTPBody=body;
    request.timeoutInterval=20;
    _inFlight=YES;
    NSUInteger generation=_generation;
    NSArray *sentEntries=batchEntries;
    NSURLSessionDataTask *task=[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:^(NSData *data,NSURLResponse *response,NSError *error){
        dispatch_async(self->_queue,^{
            self->_inFlight=NO;
            if (generation!=self->_generation) return;
            id parsed=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
            NSInteger code=[response isKindOfClass:NSHTTPURLResponse.class]?((NSHTTPURLResponse *)response).statusCode:0;
            BOOL ok=!error && code==200 && [parsed isKindOfClass:NSDictionary.class] && [parsed[@"ok"] isEqual:@YES];
            if (ok) {
                // So sai da fila o que o servidor confirmou.
                for (NSDictionary *entry in sentEntries) [self->_entries removeObject:entry];
                [self persistQueue];
                self->_consecutiveFailures=0;
                self->_singleRefusalStreak=0;
                self->_batchLimit=destinia_telemetry_queue::batchLimitAfterSuccess(self->_batchLimit);
                self->_nextRetryAt=nil;
                if ([parsed[@"diagnostics_schema"] isEqual:@2] && !self->_supportsExtendedDiagnostics) {
                    self->_supportsExtendedDiagnostics=YES;
                    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"destinia.telemetry.schema2"];
                }
                self->_status=[NSString stringWithFormat:@"Ultimo envio confirmado: %@",[NSDate date]];
                [self refreshShortStatus];
                // Ainda tem pendencia (inclusive o que falhou antes):
                // continua mandando ate esvaziar a fila.
                [self send];
            } else if (!error && code==200 && [parsed isKindOfClass:NSDictionary.class] &&
                       parsed[@"error"] && ![parsed[@"error"] isEqual:@"ocupado"]) {
                // Servidor recusou o lote (ex.: erro_interno). Em vez de
                // repetir o mesmo lote para sempre, divide o lote ate
                // isolar o relatorio problematico; os bons saem nos lotes
                // menores. Relatorio unico recusado vai para quarentena
                // (guardado, nao apagado) ate o limite da sequencia; alem
                // disso o problema e do servidor e volta a espera normal.
                NSString *detail=[NSString stringWithFormat:@"servidor recusou (%@)",parsed[@"error"]];
                if (sentEntries.count>1) {
                    self->_batchLimit=destinia_telemetry_queue::batchLimitAfterServerRefusal(self->_batchLimit);
                    self->_status=[NSString stringWithFormat:@"Falha de envio (%@). %lu relatorio(s) guardado(s); nova tentativa automatica em 5 s com lote menor (%lu) ou quando a conexao voltar.",detail,(unsigned long)self->_entries.count,(unsigned long)self->_batchLimit];
                    self->_nextRetryAt=[NSDate dateWithTimeIntervalSinceNow:5];
                    [self refreshShortStatus];
                    [self scheduleRetryAfter:5];
                } else {
                    ++self->_singleRefusalStreak;
                    if (destinia_telemetry_queue::shouldQuarantine(sentEntries.count,self->_singleRefusalStreak)) {
                        NSDictionary *bad=sentEntries.firstObject;
                        NSUInteger index=[self->_entries indexOfObject:bad];
                        if (index!=NSNotFound) {
                            NSMutableDictionary *marked=[bad mutableCopy];
                            marked[@"quarantined"]=@YES;
                            [self->_entries replaceObjectAtIndex:index withObject:marked];
                            [self persistQueue];
                        }
                        self->_status=[NSString stringWithFormat:@"Falha de envio (%@). 1 relatorio isolado em quarentena; seguindo com os demais. %lu relatorio(s) guardado(s).",detail,(unsigned long)self->_entries.count];
                        self->_nextRetryAt=nil;
                        [self refreshShortStatus];
                        [self send];
                    } else {
                        ++self->_consecutiveFailures;
                        double wait=destinia_telemetry_queue::backoffSeconds(self->_consecutiveFailures);
                        self->_nextRetryAt=[NSDate dateWithTimeIntervalSinceNow:wait];
                        self->_status=[NSString stringWithFormat:@"Falha de envio (%@). %lu relatorio(s) guardado(s); nova tentativa automatica em %.0f s ou quando a conexao voltar.",detail,(unsigned long)self->_entries.count,wait];
                        [self refreshShortStatus];
                        [self scheduleRetryAfter:wait];
                    }
                }
            } else {
                ++self->_consecutiveFailures;
                double wait=destinia_telemetry_queue::backoffSeconds(self->_consecutiveFailures);
                self->_nextRetryAt=[NSDate dateWithTimeIntervalSinceNow:wait];
                NSString *detail=error
                    ? [NSString stringWithFormat:@"rede (codigo %ld)",(long)error.code]
                    : code!=200
                        ? [NSString stringWithFormat:@"HTTP %ld",(long)code]
                        : [parsed isKindOfClass:NSDictionary.class] && parsed[@"error"]
                            ? [NSString stringWithFormat:@"servidor recusou (%@)",parsed[@"error"]]
                            : @"resposta inesperada";
                self->_status=[NSString stringWithFormat:@"Falha de envio (%@). %lu relatorio(s) guardado(s); nova tentativa automatica em %.0f s ou quando a conexao voltar.",detail,(unsigned long)self->_entries.count,wait];
                [self refreshShortStatus];
                [self scheduleRetryAfter:wait];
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
    dispatch_sync(_queue, ^{
        NSUInteger quarantined=0;
        for (NSDictionary *entry in self->_entries) if ([entry[@"quarantined"] boolValue]) ++quarantined;
        result=[NSString stringWithFormat:@"%@\nAguardando envio: %lu%@%@",
            self->_status,(unsigned long)self->_entries.count,
            quarantined>0
                ? [NSString stringWithFormat:@" (%lu em quarentena, guardado(s) no aparelho)",(unsigned long)quarantined]
                : @"",
            self->_discardedCount>0
                ? [NSString stringWithFormat:@" (fila cheia: %lu mais antigo(s) descartado(s))",(unsigned long)self->_discardedCount]
                : @""];
    });
    return result ?: @"";
}
- (void)disableSending {
    dispatch_async(_queue,^{
        ++self->_generation;self->_supportsExtendedDiagnostics=NO;self->_endpoint=@"";self->_token=@"";[self->_entries removeAllObjects];[self persistQueue];self->_status=@"Desativado.";
        [NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.endpoint"];[NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.token"];[NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.schema2"];
        [self refreshShortStatus];
    });
}
- (void)testEndpoint:(NSString *)e token:(NSString *)t completion:(void (^)(BOOL ok, NSString *message))completion {
    if(![self validEndpoint:e token:t]){
        if (completion) completion(NO, @"URL invalida: use a URL HTTPS do Apps Script terminada em /exec e token de pelo menos 32 caracteres.");
        return;
    }
    dispatch_async(_queue,^{
        NSDictionary *payload=@{@"token":t,@"version":DestiniaTelemetryVersion(),@"build":@(DestiniaBuildNumber()),@"session":self->_session,@"batch":NSUUID.UUID.UUIDString,@"samples":@[@{@"kind":@"sample",@"phase":@(-1),@"uptime_s":@(NSProcessInfo.processInfo.systemUptime)}]};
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
                    ++self->_generation;
                    self->_supportsExtendedDiagnostics=[parsed[@"diagnostics_schema"] isEqual:@2];
                    [[NSUserDefaults standardUserDefaults] setBool:self->_supportsExtendedDiagnostics forKey:@"destinia.telemetry.schema2"];
                    self->_endpoint=e;self->_token=t;
                    self->_consecutiveFailures=0;self->_singleRefusalStreak=0;
                    self->_batchLimit=destinia_telemetry_queue::kBatchSize;self->_nextRetryAt=nil;
                    self->_status=@"Conexao confirmada; envio ativo.";
                    [self refreshShortStatus];
                    // Manda na hora tudo que estava guardado esperando.
                    [self send];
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

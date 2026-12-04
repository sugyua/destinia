#pragma once
#import <UIKit/UIKit.h>

// Network work is isolated from the game and UI queues. Only bounded numeric
// diagnostic samples are uploaded. No saves, account data or input events.
@interface DestiniaCloudTelemetry : NSObject
- (void)enqueue:(NSDictionary *)sample;
- (void)flush;
- (void)configureFrom:(UIViewController *)controller toggleLocal:(void (^)(void))toggle;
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
    NSDictionary *payload=@{@"token":_token,@"version":@"0.5.5",@"build":@32,@"session":_session,@"batch":batchId,@"samples":batch};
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
- (void)configureFrom:(UIViewController *)controller toggleLocal:(void (^)(void))toggle {
    dispatch_async(_queue,^{
        NSString *endpoint=[self->_endpoint copy], *token=[self->_token copy], *status=[self->_status copy];
        dispatch_async(dispatch_get_main_queue(),^{
            if (controller.presentedViewController) return;
            UIAlertController *alert=[UIAlertController alertControllerWithTitle:@"Telemetria privada" message:status preferredStyle:UIAlertControllerStyleAlert];
            [alert addTextFieldWithConfigurationHandler:^(UITextField *f){ f.placeholder=@"URL HTTPS do Apps Script /exec"; f.text=endpoint; f.autocapitalizationType=UITextAutocapitalizationTypeNone; f.autocorrectionType=UITextAutocorrectionTypeNo; f.keyboardType=UIKeyboardTypeURL; }];
            [alert addTextFieldWithConfigurationHandler:^(UITextField *f){ f.placeholder=@"Token dedicado"; f.text=token; f.secureTextEntry=YES; f.autocapitalizationType=UITextAutocapitalizationTypeNone; f.autocorrectionType=UITextAutocorrectionTypeNo; }];
            [alert addAction:[UIAlertAction actionWithTitle:@"Salvar e ativar" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){
                NSString *e=[alert.textFields[0].text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
                NSString *t=[alert.textFields[1].text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
                NSURL *u=[NSURL URLWithString:e];
                if (![u.scheme isEqualToString:@"https"] || ![u.host isEqualToString:@"script.google.com"] || ![u.path hasSuffix:@"/exec"] || t.length<32) return;
                dispatch_async(self->_queue,^{
                    ++self->_generation; [self->_samples removeAllObjects]; self->_endpoint=e; self->_token=t; self->_lastAttempt=[NSDate distantPast];
                    NSUserDefaults *d=NSUserDefaults.standardUserDefaults;
                    [d setObject:e forKey:@"destinia.telemetry.endpoint"]; [d setObject:t forKey:@"destinia.telemetry.token"];
                    self->_status=@"Ativado; aguardando primeira amostra.";
                });
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Desativar envio" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *a){
                dispatch_async(self->_queue,^{
                    ++self->_generation; self->_endpoint=@""; self->_token=@""; [self->_samples removeAllObjects]; self->_status=@"Desativado.";
                    [NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.endpoint"]; [NSUserDefaults.standardUserDefaults removeObjectForKey:@"destinia.telemetry.token"];
                });
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Alternar diagnostico local" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){ if (toggle) toggle(); }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"Fechar" style:UIAlertActionStyleCancel handler:nil]];
            [controller presentViewController:alert animated:YES completion:nil];
        });
    });
}
@end

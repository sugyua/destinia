#import "DestiniaBridge.h"

// Build 51: ponte iPhone -> PC (Tailscale). Receptor no PC:
// destinia_bridge_receiver.py, porta 8792 (o relogio usa a 8791).
// O endereco e o IP Tailscale do PC; NSUserDefaults
// "destinia.bridge.baseURL" pode trocar sem build novo, se um dia mudar.
static NSString *const kBridgeDefaultBaseURL = @"http://100.108.92.19:8792";
static NSString *const kBridgeExecutedKey = @"destinia.bridge.executedIds";
static NSString *const kBridgeLiveLogKey = @"destinia.bridge.liveLog";

@implementation DestiniaBridge {
    dispatch_queue_t _queue;
    dispatch_source_t _timer;
    NSURLSession *_session;
    DestiniaBridgeHandler _handler;
    NSMutableSet<NSNumber *> *_executedIds;
    NSMutableArray<NSString *> *_logBuffer;
    NSMutableArray<NSDictionary *> *_pendingResults;
    NSLock *_lock;
    NSDate *_nextPollAllowed;
    NSDate *_lastLogFlush;
    BOOL _liveLogEnabled;
    BOOL _started;
}

- (instancetype)init {
    self = [super init];
    if (!self) return nil;
    _queue = dispatch_queue_create("com.destinia.bridge",
                                   DISPATCH_QUEUE_SERIAL);
    NSURLSessionConfiguration *config =
        [NSURLSessionConfiguration ephemeralSessionConfiguration];
    config.timeoutIntervalForRequest = 2.0;
    config.timeoutIntervalForResource = 3.0;
    config.waitsForConnectivity = NO;
    _session = [NSURLSession sessionWithConfiguration:config];
    _logBuffer = [NSMutableArray array];
    _pendingResults = [NSMutableArray array];
    _lock = [[NSLock alloc] init];
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    _executedIds = [NSMutableSet set];
    for (id value in [defaults arrayForKey:kBridgeExecutedKey] ?: @[]) {
        if ([value isKindOfClass:[NSNumber class]])
            [_executedIds addObject:value];
    }
    _liveLogEnabled = [defaults objectForKey:kBridgeLiveLogKey]
        ? [defaults boolForKey:kBridgeLiveLogKey] : YES;
    _nextPollAllowed = [NSDate date];
    _lastLogFlush = [NSDate date];
    return self;
}

- (NSString *)baseURL {
    NSString *override =
        [NSUserDefaults.standardUserDefaults stringForKey:@"destinia.bridge.baseURL"];
    return override.length ? override : kBridgeDefaultBaseURL;
}

- (BOOL)liveLogEnabled {
    [_lock lock];
    BOOL enabled = _liveLogEnabled;
    [_lock unlock];
    return enabled;
}

- (void)setLiveLogEnabled:(BOOL)enabled {
    [_lock lock];
    _liveLogEnabled = enabled;
    if (!enabled) [_logBuffer removeAllObjects];
    [_lock unlock];
    [NSUserDefaults.standardUserDefaults setBool:enabled
                                          forKey:kBridgeLiveLogKey];
}

- (void)logLine:(NSString *)line {
    if (!line.length) return;
    [_lock lock];
    if (_liveLogEnabled) {
        [_logBuffer addObject:line];
        while (_logBuffer.count > 200)
            [_logBuffer removeObjectAtIndex:0];
    }
    [_lock unlock];
}

- (void)startWithHandler:(DestiniaBridgeHandler)handler {
    if (_started) return;
    _started = YES;
    _handler = [handler copy];
    __weak DestiniaBridge *weakSelf = self;
    _timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, _queue);
    dispatch_source_set_event_handler(_timer, ^{
        [weakSelf tick];
    });
    dispatch_source_set_timer(
        _timer, dispatch_time(DISPATCH_TIME_NOW, 1 * NSEC_PER_SEC),
        3 * NSEC_PER_SEC, 250 * NSEC_PER_MSEC);
    dispatch_resume(_timer);
}

// Requisicao sincrona SO na fila da ponte (timeout curto, falha muda).
- (NSData *)request:(NSString *)path
             method:(NSString *)method
               body:(NSData *)body
        contentType:(NSString *)contentType {
    NSURL *url = [NSURL URLWithString:
        [[self baseURL] stringByAppendingString:path]];
    if (!url) return nil;
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    request.HTTPMethod = method;
    request.cachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
    if (body) request.HTTPBody = body;
    if (contentType)
        [request setValue:contentType forHTTPHeaderField:@"Content-Type"];
    __block NSData *result = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    NSURLSessionDataTask *task = [_session
        dataTaskWithRequest:request
          completionHandler:^(NSData *data, NSURLResponse *response,
                              NSError *error) {
              NSInteger status =
                  [(NSHTTPURLResponse *)response statusCode];
              if (!error && status >= 200 && status < 300) result = data;
              dispatch_semaphore_signal(done);
          }];
    [task resume];
    if (dispatch_semaphore_wait(
            done, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC)) != 0) {
        [task cancel];
        return nil;
    }
    return result;
}

- (void)tick {
    @autoreleasepool {
        NSDate *now = [NSDate date];
        if ([now compare:_nextPollAllowed] != NSOrderedAscending)
            [self pollCommands];
        if ([now timeIntervalSinceDate:_lastLogFlush] >= 5.0) {
            _lastLogFlush = now;
            [self flushLog];
        }
    }
}

- (void)pollCommands {
    NSData *data = [self request:@"/commands" method:@"GET"
                            body:nil contentType:nil];
    if (!data) {
        // PC fora do ar: espera 10 s e tenta de novo, sem barulho.
        _nextPollAllowed =
            [NSDate dateWithTimeIntervalSinceNow:10.0];
        return;
    }
    _nextPollAllowed = [NSDate date];
    [self flushResults];
    id parsed = [NSJSONSerialization JSONObjectWithData:data
                                                options:0 error:nil];
    if (![parsed isKindOfClass:[NSArray class]]) return;
    static NSSet<NSString *> *whitelist = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        whitelist = [NSSet setWithObjects:
            @"ping", @"status", @"help", @"mark", @"profile_next",
            @"set_profile_every", @"set_region_perf", @"set_live_log",
            @"log_tail", @"frame_hash", @"set_native", nil];
    });
    for (id item in (NSArray *)parsed) {
        if (![item isKindOfClass:[NSDictionary class]]) continue;
        NSDictionary *command = item;
        NSNumber *commandId = command[@"id"];
        NSString *action = command[@"action"];
        if (![commandId isKindOfClass:[NSNumber class]] ||
            ![action isKindOfClass:[NSString class]])
            continue;
        if ([_executedIds containsObject:commandId]) continue;
        NSDictionary *params =
            [command[@"params"] isKindOfClass:[NSDictionary class]]
                ? command[@"params"] : @{};
        NSDictionary *outcome;
        if (![whitelist containsObject:action]) {
            outcome = @{@"ok": @NO,
                        @"message": @"acao fora da lista branca"};
        } else if (_handler) {
            outcome = _handler(action, params) ?:
                @{@"ok": @NO, @"message": @"sem resposta do app"};
        } else {
            outcome = @{@"ok": @NO, @"message": @"ponte sem handler"};
        }
        [_executedIds addObject:commandId];
        [self persistExecutedIds];
        NSMutableDictionary *result = [outcome mutableCopy];
        result[@"id"] = commandId;
        result[@"action"] = action;
        [_lock lock];
        [_pendingResults addObject:result];
        while (_pendingResults.count > 20)
            [_pendingResults removeObjectAtIndex:0];
        [_lock unlock];
        [self logLine:[NSString stringWithFormat:
            @"BRIDGE ordem id=%@ action=%@ ok=%@",
            commandId, action, outcome[@"ok"] ?: @NO]];
    }
    [self flushResults];
}

- (void)persistExecutedIds {
    NSArray<NSNumber *> *ids = [_executedIds allObjects];
    if (ids.count > 300)
        ids = [ids subarrayWithRange:
            NSMakeRange(ids.count - 300, 300)];
    [NSUserDefaults.standardUserDefaults setObject:ids
                                            forKey:kBridgeExecutedKey];
}

- (void)flushResults {
    while (YES) {
        [_lock lock];
        NSDictionary *result = _pendingResults.firstObject;
        [_lock unlock];
        if (!result) return;
        NSData *body = [NSJSONSerialization dataWithJSONObject:result
                                                       options:0 error:nil];
        if (!body ||
            ![self request:@"/result" method:@"POST" body:body
               contentType:@"application/json"])
            return;  // tenta no proximo ciclo; nada se perde ate o teto
        [_lock lock];
        if (_pendingResults.firstObject == result)
            [_pendingResults removeObjectAtIndex:0];
        [_lock unlock];
    }
}

- (void)flushLog {
    [_lock lock];
    if (!_liveLogEnabled || _logBuffer.count == 0) {
        [_lock unlock];
        return;
    }
    NSArray<NSString *> *lines = [_logBuffer copy];
    [_logBuffer removeAllObjects];
    [_lock unlock];
    NSString *text = [lines componentsJoinedByString:@"\n"];
    NSData *body = [text dataUsingEncoding:NSUTF8StringEncoding];
    if (![self request:@"/log" method:@"POST" body:body
           contentType:@"text/plain; charset=utf-8"]) {
        // PC fora do ar: devolve ao buffer (com teto) p/ o proximo lote.
        [_lock lock];
        NSMutableArray<NSString *> *merged =
            [lines mutableCopy];
        [merged addObjectsFromArray:_logBuffer];
        while (merged.count > 200) [merged removeObjectAtIndex:0];
        _logBuffer = merged;
        [_lock unlock];
    }
}

@end

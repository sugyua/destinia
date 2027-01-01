#pragma once
#import <Foundation/Foundation.h>

// Ponte de diagnostico build 51 (desenho do Umbra Haylou, porta propria):
// o app busca ordens no PC do Marcio via Tailscale (GET /commands a cada
// ~3 s), executa so acoes da lista branca, posta o resultado em /result e
// manda log ao vivo em lotes para /log. Tudo numa fila propria, fora do
// caminho do quadro: PC desligado ou fora da rede = jogo normal, sem erro
// na tela e sem travar. Nenhuma ordem toca save, conta ou gameplay; as
// acoes sao diagnostico e interruptores de medicao (ver main.mm).
//
// Ordem: {"id": 1, "action": "status", "params": {...}}
// Id ja executado e ignorado (persistido); toda acao set_* recebe o valor
// desejado (idempotente), nunca "inverte".

typedef NSDictionary * (^DestiniaBridgeHandler)(NSString *action,
                                                NSDictionary *params);

@interface DestiniaBridge : NSObject
// handler roda na fila da ponte (nunca na fila do jogo nem na principal);
// quem implementa usa atomicos ou despacha para a fila certa.
- (void)startWithHandler:(DestiniaBridgeHandler)handler;
// Linha de log ao vivo (buffer com teto; envio em lote a cada ~5 s).
// Barato e seguro de chamar da fila do jogo.
- (void)logLine:(NSString *)line;
@property(nonatomic, readonly) BOOL liveLogEnabled;
- (void)setLiveLogEnabled:(BOOL)enabled;
@end

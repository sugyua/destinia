# Análise do build 39 — teste do Marcio (07/12/2026)

Sessão: 1 sessão (5EBBBA21), 51 amostras, ~2 minutos de jogo (122 s, quadros 36 a 1191).
Fonte: planilha "Destinia Telemetria", abas Amostras e Travamentos.
Observação: o `recebido_em` da planilha está 5 h atrás de São Paulo e só traz a data, sem hora; a duração vem do `uptime_s`. A coluna de versão grava "2000.5.7".
Atenção: o teste foi curto — 51 amostras em ~2 minutos, não os 10 minutos combinados. Os números abaixo valem para essa sessão curta.

## Resultado em uma frase

O jogo abre (o crash foi resolvido) e o jogo típico melhorou um pouco, mas as piores travas pioraram: o maior congelamento passou de 2,3 s para 5,5 s, com 25 segundos parado em 2 minutos de jogo.

## FPS (51 amostras)

- Mínimo: 0,53
- Típico (mediana): 12,18
- Médio: 11,00
- Máximo: 16,15
- Build 35 fazia: mínimo 0,44, mediana 11,68, médio 11,85, máximo 15,97.
- 18 amostras a 14 FPS ou mais; 15 entre 10 e 14; 18 abaixo de 10.
- 9 amostras abaixo de 5 FPS e 2 abaixo de 1 FPS (build 35: 4 e 1, em 110 amostras).

## Trabalho do tradutor ARM32 (arm_ms)

- arm_avg típico (mediana): 73,72 ms — um pouco abaixo do build 35 (82,03 ms)
- arm_avg médio: 109,04 ms; máximo: 554,96 ms
- arm_peak máximo: 5.559,35 ms — mais que o dobro do build 35 (2.324,49 ms)
- arm_peak acima de 2.000 ms: 5 de 51 amostras (build 35: 3 de 110); acima de 4.000 ms: 3 (build 35: zero)
- Só 16 de 51 amostras ficaram dentro do orçamento de 62,5 ms por quadro.
- prep_ms médio: 0,06 ms — irrelevante, como antes. A conversão de imagem não é o gargalo.

## Travamentos (14, somando ~25 s parado)

- Durações: 517, 516, 542, 516, 604, 659, 680, 704, 2.017, 2.023, 2.104, 2.181, 2.203, 5.105 e 5.181 ms.
- Mínimo 516 ms, médio 1.788 ms, máximo 5.181 ms; 7 passam de 2.000 ms, 2 passam de 5.000 ms.
- Build 35 teve 9 travamentos em 3 min 47 s (~9,8 s parado, máximo 2.213 ms).
- Taxa: ~6,9 travamentos por minuto (build 35: ~2,4/min). Tempo parado: ~20% da sessão (25 s em 122 s), contra ~4% no build 35.
- Padrão: no mesmo quadro, uma trava de ~0,5 s seguida, ~1,5 s depois, de uma trava de ~2 s — o mesmo padrão dos críticos do build 34 e do 35. Em 2 quadros (106 e 765) veio ainda uma terceira trava de ~5,1 s.

## Começo ruim, fim melhor

- Primeiras 10 amostras: FPS típico 3,61 (quadros 36 a 72, começo do jogo, provável carregamento + primeira luta).
- Últimas 10 amostras: FPS típico 12,89, com arm_avg típico abaixo de 76 ms.

## Memória e temperatura

- RAM: 65 a 135 MiB — começou em ~116 MiB e terminou em ~71 MiB. Bem abaixo do build 35 (162–169 MiB).
- Temperatura: 0 o tempo todo — o celular não esquentou.
- Quadros lentos acumulados (slow_total): de 0 a 374 na sessão.

## Conclusão

A sensação do Marcio ("melhorou muito, mas ainda não tá perfeito") bate com os dados só no jogo típico: a mediana subiu de 11,68 para 12,18 FPS, o trabalho típico do tradutor caiu de 82 para 74 ms e 18 de 51 amostras ficaram a 14 FPS ou mais. O crash foi resolvido — o jogo abre — e o celular não esquentou.
Mas os piores momentos pioraram: o pico do tradutor foi de 2,3 s para 5,6 s num único quadro, e o jogo ficou parado 25 segundos em 2 minutos. As travas de crítico continuam com o mesmo padrão de antes (~0,5 s + ~2 s), agora com uma terceira trava de ~5 s em alguns quadros.
Só ligar o combate nativo (Fase 6, build 40) ataca essas travas de frente. Antes disso, vale o teste completo de 10 minutos, para confirmar se o começo ruim foi só o carregamento.

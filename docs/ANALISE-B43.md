# Análise do build 43 — teste do Marcio (08/12/2026)

Sessões: 2 sessões com build 43 na planilha. Principal: 246A4C74, 62 amostras,
~2 min 11 s de jogo (131,4 s, quadros 5 a 1423). Curta: D629354E, 4 amostras,
10 s (quadros 36 a 90), provável teste rápido.
Fonte: planilha "Destinia Telemetria", abas Amostras e Travamentos.
Observação: o `recebido_em` da planilha está 5 h atrás de São Paulo e só traz
a data, sem hora; a duração vem do `uptime_s`. A coluna de versão grava
"2000.5.7". O log de crash na tela NÃO vai para a telemetria — nada aqui diz
se a tela de crash apareceu ou não; o Marcio não relatou ter testado ela.

## Resultado em uma frase

Os sons voltaram, o jogo ficou jogável por mais tempo (2 min 11 s, a sessão
mais longa até agora) e o tempo parado caiu para o menor de todos os builds
(11%, contra 28% no 42) — mas o lag do crítico continua: o mesmo par de
travas (~0,6 s + ~2,2 s) aparece em todo golpe forte (quadros 47, 90 e 136),
só que sem a terceira trava de ~5 s que o 42 tinha.

## FPS (62 amostras, sessão principal)

- Mínimo: 0,10 (quadro 5, arranque)
- Típico (mediana): 11,89
- Médio: 11,00
- Máximo: 15,82
- Build 39 fazia: mediana 12,18; build 41: 14,51; build 42: 8,88.
- 23 amostras a 14 FPS ou mais; 16 entre 10 e 14; 23 abaixo de 10.
- 9 amostras abaixo de 5 FPS e 1 abaixo de 1 FPS (build 42: 29 abaixo de 10).

## Trabalho do tradutor ARM32 (arm_ms)

- arm_avg típico (mediana): 75,26 ms — praticamente empatado com o build 39
  (73,72 ms), bem abaixo do build 42 (110,27 ms), acima do build 41 (61,89 ms)
- arm_avg médio: 114,36 ms; máximo: 633,05 ms
- arm_peak típico (mediana): 127,13 ms
- arm_peak máximo: 3.405,08 ms — **o menor máximo de todos os builds**
  (build 39: 5.559 ms; build 41: 4.547 ms; build 42: 5.742 ms)
- arm_peak acima de 2.000 ms: 2 de 62 amostras; acima de 4.000 ms: **zero**
  (build 39: 3; build 42: 2)
- 20 de 62 amostras ficaram dentro do orçamento de 62,5 ms por quadro (32,3%).
- prep_ms médio: 0,06 ms — irrelevante, como antes. A conversão de imagem
  não é o gargalo.

## Travamentos (19, somando ~14,6 s parado)

- Durações: 668,6 e 2.168,9 (quadro 47); 537,8 (66); 743,1 e 2.243,4 (136);
  653,1 (363); 685,7 (644); 564,6 (666); 536,1 (711); 579,9 (713); 515,2
  (777); 550,5 (867); 599,2 (932); 543,1 (935); 672,6 (1001); 531,7 (1097);
  577,3 (1099); 612,6 (1101); 583,6 (1234).
- Mínimo 515 ms, mediano 584 ms, médio 767 ms, máximo 2.243 ms; 2 passam de
  2.000 ms, nenhuma passa de 5.000 ms.
- Build 39 teve 14 travamentos em 122 s (~25 s parado, máximo 5.181 ms);
  build 42 teve 26 em 105 s (~29,7 s parado, máximo 5.742 ms).
- Taxa: ~8,7 travamentos por minuto (build 39: ~6,9/min; build 42: ~14,9/min).
  Tempo parado: ~11,1% da sessão (build 39: 20,5%; build 41: 15,2%;
  build 42: 28,4%) — **o menor tempo parado de todos os builds**.
- Padrão: no mesmo quadro, uma trava de ~0,5–0,7 s seguida de uma trava de
  ~2,1–2,2 s — o mesmo padrão dos críticos do build 34, 35, 39, 40 e 41.
  Ele aparece 3 vezes no 43: quadros 47, 90 (sessão curta) e 136.
  **Depois do quadro 136, as 13 travas restantes têm todas entre 515 e
  686 ms** — nenhuma passa de 700 ms.
- Quadro 47, somando as 2 sessões do 43: 4 travamentos, 5.406 ms
  (curta: 534 + 2.035; principal: 669 + 2.169). No 42 o quadro 47 travou
  3 vezes somando 7.777 ms (com a terceira trava de ~5 s, que sumiu).

## Começo ruim, fim melhor

- Primeiras 10 amostras: FPS típico 7,59 (arm_avg típico 101,38 ms).
- Últimas 10 amostras: FPS típico 13,63 (arm_avg típico 71,51 ms).
- Por terços: FPS típico 10,13 / 12,16 / 12,65 — o jogo melhora ao longo
  da sessão, como no 39 e no 41 (o 42 piorava).

## Memória e temperatura

- RAM: 114,69 a 131,78 MiB — começou em ~115 MiB e terminou em ~132 MiB.
  Sobe devagar ao longo da sessão, mesmo padrão do build 42 (116→133 MiB).
  Não é aquecimento: thermal 0 o tempo todo.
- Quadros lentos acumulados (slow_total): de 0 a 434 na sessão.
- ui_fps típico (mediana): 11,59 (build 39: 11,33; build 42: 8,52) — a
  interface também engasga menos que no 42.

## Sessão curta D629354E (4 amostras, 10 s)

- Quadros 36 a 90, FPS típico 9,50, arm_avg típico 125,12 ms,
  arm_peak máximo 4.249,02 ms.
- 4 travamentos somando 5.289 ms (52,6% da sessão parada): quadro 47
  (534 + 2.035 ms) e quadro 90 (614 + 2.106 ms) — o mesmo par de travas
  grandes. Parece um teste rápido abandonado logo após 2 golpes; teve
  flush (o lote chegou), então não dá para afirmar corte abrupto.
- A sessão principal terminou de forma normal: último quadro 1423 com
  FPS 13,35, 3 batches com flush, sem sinal de corte abrupto. Nenhum
  crash registrado nesta sessão de teste.

## Comparação com 39 / 41 / 42 (sessão principal do 43)

| Métrica | 39 | 41 | 42 | **43** |
|---|---|---|---|---|
| Amostras / duração | 51 / 122,0 s | 18 / 38,9 s | 44 / 104,6 s | **62 / 131,4 s** |
| FPS mediano | 12,18 | 14,51 | 8,88 | **11,89** |
| arm_avg mediano (ms) | 73,72 | 61,89 | 110,27 | **75,26** |
| arm_peak mediano / máx (ms) | 118,85 / 5559 | 67,89 / 4547 | 175,04 / 5742 | **127,13 / 3405** |
| arm_peak > 4.000 ms | 3 | 1 | 2 | **0** |
| Dentro de 62,5 ms | 31,4% | 50,0% | 6,8% | **32,3%** |
| Travamentos / soma | 14 / 25,0 s | 4 / 5,9 s | 26 / 29,7 s | **19 / 14,6 s** |
| Tempo parado | 20,5% | 15,2% | 28,4% | **11,1%** |
| Travamentos/min | 6,89 | 6,16 | 14,92 | **8,67** |
| ui_fps mediano | 11,33 | 8,86 | 8,52 | **11,59** |
| slow_total (delta) | 374 | 23 | 617 | **434** |

Ressalva: a sessão do 41 durou só 39 s, então a comparação com ela é mais
fraca; a do 43 é a mais longa (131 s) e a mais representativa depois da do 39.

## O que dá para melhorar (em ordem de ganho esperado)

1. **Update 3 — resto do combate (recomendado como próximo passo).**
   Ataca o caminho logo depois do golpe: `addEffData`/`addEffNum` (os
   números e dados do efeito do golpe), morte do monstro, drop e XP —
   tudo que roda no quadro do crítico junto com o flash. Já está pronto
   só no código (ramo `ios/u3-resto-combate`, hook desligado, teste de
   comparação 231 casos / 108.665 verificações / 0 falhas). Um sistema por
   vez, com teste de 10 minutos no iPhone como porta, como combinado.
   Risco honesto: o hook da Fase 6 crashou 2 vezes no primeiro golpe
   (builds 40/41) — o hook do update 3 precisa do mesmo cuidado:
   retorno seguro em erro + teste vivo no Unicorn antes de ligar (a
   metodologia de teste do hook já foi provada na 2ª investigação do
   crash). O update 3 sozinho não tira a trava do flash — ele tira o
   resto do trabalho do quadro do crítico.
2. **Fase 4 — efeitos de tela (o flash do crítico em si).** Os 4 efeitos
   (`bright/dark/gray/blur`) já existem e estão desligados por padrão.
   Antes de ligar, falta a prova por imagem no CI (comparação de hashes
   de quadros contra o original) — sem ela, não se liga. É a outra
   metade da trava de ~2,2 s, junto com o update 3.
3. **Updates 4 e 5 depois do 3 provar.** Monstros e IA (ramo
   `ios/u4-monstros-ia`) e mapa/NPCs/missões (ramo `ios/u5-mapa-npcs`)
   estão prontos só no código, hooks desligados. Não adianta pular a
   ordem: cada um precisa do teste de 10 minutos como porta.
4. **Observar (sem ação agora):** a RAM sobe devagar na sessão
   (115→132 MiB, igual no 42) — vale acompanhar nas próximas sessões;
   ainda há 9 amostras com FPS abaixo de 5 e 8 amostras com arm_avg
   acima de 200 ms (quadros 47, 136, 400, 667, 715, 777, 934, 1101).

## Conclusão

A sensação do Marcio ("sons voltaram, um pouquinho de lag no crítico, mas
razoavelmente bom") bate com os dados: os efeitos tocam de novo (a
conversão .ogg→.m4a funcionou), o jogo durou mais (131 s, quadros até
1423), o tempo parado é o menor de todos os builds (11%) e o pior pico
caiu para 3,4 s, sem nenhuma trava acima de 4 s. O lag do crítico
continua — o par de travas (~0,6 s + ~2,2 s) aparece em todo golpe forte
(quadros 47, 90 e 136) — mas perdeu a terceira trava de ~5 s do 42 e,
depois do quadro 136, nenhuma trava passa de 700 ms. O FPS típico
(11,89) e o trabalho típico do tradutor (75 ms) ficaram empatados com o
build 39, não melhores. O próximo passo que ataca o lag de frente é o
update 3, seguido dos efeitos de tela da Fase 4 — nenhum dos dois é
grátis: o update 3 precisa do teste do hook vivo antes de ligar, e a
Fase 4 precisa da prova por imagem no CI.

# Análise do build 35 — golpes críticos (07/12/2026)

Período: 02:27:26 a 02:31:35 (São Paulo). 110 amostras, build 35 (versão 0.5.7, build 35).
Fonte: planilha "Destinia Telemetria", abas Amostras e Travamentos.
Observação: o `recebido_em` da planilha está 5 h atrás de São Paulo; a coluna de versão grava "2000.5.7".

## Resultado em uma frase

Melhorou só no começo da sessão. No geral e nos golpes críticos, o build 35 continua igual ao build 34.

## FPS (110 amostras)

- Mínimo: 0,44
- Típico (mediana): 11,68
- Médio: 11,85
- Máximo: 15,97
- Build 34 fazia 12 a 15 típicos — o 35 ficou até um pouco abaixo.

## Trabalho do tradutor ARM32 (arm_ms)

- arm_avg típico (mediana): 82,03 ms — dentro da faixa do build 34 (70–115 ms)
- arm_avg máximo: 2.271,25 ms
- arm_peak máximo: 2.324,49 ms — praticamente igual ao do build 34 (2.310 ms, +0,6%)

## Momentos críticos (únicas 4 amostras com FPS abaixo de 5)

| Hora | FPS | arm_avg | arm_peak |
|------|-----|---------|----------|
| 02:30:38 | 0,44 | 2.271,25 ms | 2.271,25 ms |
| 02:28:35 | 3,16 | 315,21 ms | 445,72 ms |
| 02:31:35 | 3,61 | 275,32 ms | 625,77 ms |
| 02:31:35 | 4,09 | 202,02 ms | 536,20 ms |

Só 1 amostra ficou abaixo de 1 FPS e 4 abaixo de 5 FPS.

## Travamentos (9, somando ~9,8 s parado)

Todos entre 02:30:38 e 02:31:35, nos últimos 57 segundos da sessão.
Durações: 514, 517, 535, 556, 636, 701, 2.014, 2.149 e 2.213 ms.
Mínimo 514 ms, médio 1.093 ms, máximo 2.213 ms; 3 passam de 2.000 ms.
Build 34 teve 16 travamentos em ~3 min (~5,3/min); build 35 teve 9 em 4 min 9 s (~2,2/min no total), mas concentrados no minuto final (~9,5/min nessa janela).

## A melhora do começo

- Primeiras 26 amostras: FPS típico 15,58, arm_avg típico 37,46 ms, arm_peak máximo 445,72 ms — bem melhor que o build 34.
- 84 amostras restantes: FPS típico 10,98, arm_avg típico 88,57 ms, arm_peak máximo 2.324,49 ms — de volta ao patamar do build 34.

## Conclusão

A sensação do Marcio ("melhorou no geral, mas ainda trava nos críticos") bate com os dados só para o começo da sessão. No conjunto do período e nos críticos, o build 35 não resolveu. A trava continua sendo o tradutor ARM32 fazendo ~2,2 s de trabalho num único quadro no crítico. Só a reescrita nativa do combate (Fase 6 do roteiro) tira isso de vez.

# DES-2 — Reconciliação da issue #25 (FPS iOS) com o build atual

Data: 2026-12-11. Tarefa DES-2 do backlog de melhorias. **A issue #25 não
foi fechada** — este documento só reconcilia a evidência antiga com o build
mais recente documentado. Fechar exige teste físico no iPhone mostrando a
meta atingida.

## Linha do tempo da evidência

| Data | Build | Evidência | FPS | Pico | Térmico |
|---|---|---|---|---|---|
| 2026-11-09 | iOS 0.5.4 | Screenshots em jogo (issue #25) | 15,8 área aberta; 13,9 combate; **1,3** no engasgo grave | FRAME pico **5.265 ms** | ALTO reportado pelo iOS |
| 2026-11-09 (correção) | iOS 0.5.4 | Comentário na issue #25 | — | — | Sessão real foi de ~2 min (não 20); drenagem ~29–30%/h era ruído amostral do HUD. Causa primária não é saturação térmica longa: é gargalo imediato em combate/efeito crítico |
| 2026-11-16 | Build 29 (v0.5.5 DIAG 27 nas capturas) | Relatório de diagnóstico exportado, janela de ~10m24s, 285 amostras | mediana **8,74**; mín. 1,14; máx. 15,93; 124/285 amostras < 8 FPS | `arm_peak_ms` até **2.786,45 ms**; `arm_avg_ms` mediana 106,62 ms | `thermal=2` (Serious/ALTO) em todas as 285 amostras |
| 2026-12-07 | **Build 35** (iOS nativo 0.5.7, Fase 0) | Teste no iPhone 02:27–02:31, registrado no `README.md` da `main` (commit `db2dcb9`) | típico **11,68** em 110 amostras | `arm_peak` máximo **2.324 ms**; 9 travamentos somando ~9,8 s | **sem dado** — o registro do build 35 não cita estado térmico |

## Conclusão da reconciliação

- O problema da issue #25 **persiste no build 35**: o próprio README registra
  que o resultado foi "praticamente igual ao build 34" e que "o build 35 não
  resolveu o golpe crítico; só a reescrita nativa do combate (Fase 6)
  resolve".
- Houve melhora de FPS típico entre o build 29 (mediana 8,74) e o build 35
  (típico 11,68), mas as janelas e métricas não são diretamente comparáveis
  (sessões, cenas e estatística diferentes) e o pico continua na casa dos
  segundos (2.324 ms), muito acima do orçamento de 62,5 ms/quadro dos
  16 FPS nominais. Não afirmar tendência sem medição padronizada.
- O que mudou no build 35 (flash do golpe crítico otimizado, reuso de
  buffers na conversão de imagem em vez de alocar 384 KB/quadro, telemetria
  0.5.7/build 35) não atacou o gargalo dominante, consistente com o
  diagnóstico da issue: custo ARM32 interpretado em `Grp_drawClipWImageP`,
  `Grp_drawWPNImage2`, `_drawMiniMap` e afins.
- Fonte do build 35: branch `ios/b35-fase0`, **ainda não está na `main`**
  (README). A `main` só documenta o iOS nativo; não contém o código.
- **Sem dado** no build 35 para: estado térmico, P50/P95/P99 de tempo de
  quadro, separação timer × custo ARM32 × espera do guest, e sessão longa
  (>10 min) comparável à do build 29.

## Critério para um dia fechar a issue #25

Conforme o plano já escrito na issue, sem mudar a meta:

1. Preservar 16 atualizações lógicas/s em combate sustentado, sem picos
   multissegundos, no iPhone real.
2. Comparar P50/P95/P99 de tempo de quadro e térmico em sessão padronizada
   (mesma cena de golpe crítico; registrar duração, build e estado térmico
   inicial/final), com logs `DESTINIA_STALL`/`ARM32_PEAK`/
   `TIMER_LATE_PEAK` separando espera do guest, atraso de timer e custo
   ARM32.
3. Não aumentar o FPS nominal para 30/60, não ignorar ticks de lógica e
   não reduzir o efeito gráfico sem confirmação visual.

## Próximo passo sugerido

DES-4 (extrair telemetria útil da cadeia de PRs #24→#28) e a localização da
fonte canônica pós-build 35 são pré-condições para medir de novo com a
instrumentação certa; a correção em si é a Fase 6 (reescrita nativa do
combate), fora do escopo desta reconciliação documental.

Fontes: issue #25 e seus 2 comentários (2026-11-09 e 2026-11-16);
`README.md` da `main` (seção iOS nativo build 35, commit `db2dcb9`,
2026-12-07); `docs/triagem-prs-2026-12-11.md` (DES-1).

# Destinia — análise dos golpes críticos (telemetria)

Data: 07/12/2026, período 01:06 às 01:09 (horário de São Paulo)
Fonte: planilha "Destinia Telemetria", abas Amostras e Travamentos, depois do teste do Marcio com golpes críticos.

## Resumo em uma frase

O travamento do golpe crítico é o tradutor ARM32 fazendo ~2,2 segundos de trabalho num único quadro. A conversão da imagem não é o problema.

## Números

- Amostras novas: 116 (de 53 para 169 linhas)
- FPS: mínimo 0,44; maioria entre 8 e 16
- FPS abaixo de 5: 6 em 116 amostras
- FPS abaixo de 1: 1 amostra (0,44, frame 7236)
- arm_avg_ms: média ~115 ms, típico 70 a 90 ms, pico 2.233 ms
- arm_peak_ms: pico máximo 2.310 ms; picos em dois patamares, ~500-570 ms e ~2.000-2.310 ms
- prep_ms: média ~0,07 ms, pico 0,67 ms — praticamente zero
- Quadros lentos (frame_peak_ms): 23 de 116 passaram de 250 ms (20%), 17 passaram de 500 ms (15%)
- Thermal: 0 no início, 1 depois; RAM: ~169,3 para ~171,8 MiB
- Travamentos novos: 16 (de 3 para 19 no total), somando ~18,0 s no período
- Padrão: quase sempre um travamento de ~0,5 s seguido, ~1,5 s depois, de outro de ~2,0-2,25 s no mesmo frame. Repetiu 7 vezes.

## Conclusão

- Peso maior é o tradutor ARM32, com muita folga: ~1.000 vezes maior que o preparo da imagem.
- Os travamentos coincidem com os golpes críticos: cada travamento tem o número do frame em que o arm_peak explode (ex.: frames 6152, 6432, 6804, 7236 e 7577, com picos de ~2.250 ms e FPS até 0,44). O guest_delay_ms salta de 60 para 1.000 ms nessas amostras.
- Próximo passo: atacar o custo do tradutor no golpe crítico (efeito de flash/overlay), não a conversão da imagem.

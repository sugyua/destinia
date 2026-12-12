# Destinia iOS build 48 — fila de reenvio da telemetria + FPS

Pedido do Marcio em 2026-12-12, depois de testar a build 47 no iPhone:
mal passava de 10 FPS e a conexão do relatório de telemetria ficava
falhando. Ele pediu: se der problema no envio, assim que a conexão
voltar o jogo manda tudo de novo, inclusive o que falhou antes — e a
build 48 pronta para testar.

## O que a investigação achou (evidência)

- Na planilha "Destinia Telemetria" **não há nenhuma amostra das builds
  45, 46 ou 47**. A última é da build 44, de 08/12/2026. Ou seja: o
  relatório da 47 não estava chegando mesmo.
- A fila antiga vivia **só na memória**, com teto de 120 amostras
  (~4 minutos). Fechar o jogo, ou ficar sem conexão por mais tempo,
  perdia o relatório. O reenvio só acontecia se novas amostras
  chegassem e 60 s tivessem passado desde a última tentativa.
- O relatório detalhado de quadros lentos (`slow_frame`) era
  **descartado** até o servidor responder `diagnostics_schema: 2` — e o
  servidor implantado ainda é o antigo, que não responde isso. A
  atualização do servidor já existia em `ios/telemetry/Sheets.gs`, mas
  nunca foi implantada (a planilha não tem a aba "Quadros lentos").
- Apertar "Testar e ativar" com sucesso **apagava** as amostras
  pendentes.
- FPS: a build 44 mediu FPS mediano 15,08 na planilha (117 amostras,
  `arm_avg` mediano 61,5 ms, preparo de imagem ~0,05 ms — irrelevante).
  Sem telemetria da 47 não dá para provar onde ela perde; o custo
  continua sendo o caminho ARM32 traduzido estourando os 62,5 ms por
  quadro (meta: 16 FPS estáveis, nunca 30/60).

## O que a build 48 muda

### Fila de reenvio (o pedido principal)

- Cada relatório (amostra, travamento, quadro lento) entra numa fila
  **gravada em disco** (`Documents/Destinia/telemetry-queue.json`,
  escrita atômica), teto de 1.500 entradas com descarte da mais antiga.
  Sobrevive a fechar e reabrir o jogo.
- Só sai da fila o que o servidor confirmar (`ok: true`). Falhou, fica
  guardado e tenta de novo sozinho: espera crescente de 15 s até 5 min,
  **na hora quando a conexão volta** (NWPathMonitor), ao reabrir o jogo
  e ao ativar a nuvem. Continua mandando até esvaziar a fila.
- O id do lote é gravado na entrada e reusado nas retentativas; cada
  amostra leva `sample_id`. O servidor atualizado ignora lote/amostra
  repetida, então reenvio não duplica linha na planilha.
- Sem configuração da nuvem, o relatório também fica guardado e sai
  quando ativar (antes era descartado em silêncio). "Testar e ativar"
  não apaga mais a fila. Desativar o envio apaga fila e configuração.
- O relatório detalhado de quadros lentos fica guardado até o servidor
  confirmar `diagnostics_schema: 2` e sai no primeiro envio depois
  disso — não é mais descartado.
- A tela mostra quantos relatórios estão aguardando e o motivo da
  última falha (rede, HTTP ou recusa do servidor).
- Tudo roda na fila serial de telemetria, fora do caminho do quadro.

### FPS (só o que é seguro sem medição da 47)

- A cada ~2 s, na fila serial do jogo, o código gravava o marcador de
  sessão em disco e montava o resumo da telemetria profunda (cópia de
  até 4.096 quadros com ordenação para percentis), disputando o
  orçamento de 62,5 ms. Isso passou para uma fila de fundo.
- O status curto da nuvem não espera mais a fila de telemetria
  (`dispatch_sync` removido; lê um cache).
- **Não entrou**: ligar update 4/5 inteiro, mexer no combate ou no
  caminho traduzido pós-golpe. Sem a telemetria da 48, isso seria
  chute; a recomendação é medir primeiro com a fila funcionando.

### Servidor (precisa o Marcio implantar)

`ios/telemetry/Sheets.gs` ganhou deduplicação por lote e por
`sample_id`, coluna `sample_id` nas 3 abas e continua respondendo
`diagnostics_schema: 2` com a aba "Quadros lentos". Para valer: colar o
código no projeto Apps Script "Destinia Telemetria", criar implantação
nova (app da Web, acesso "Qualquer pessoa") e atualizar a URL/token no
iPhone se a URL mudar. Sem isso, a fila do jogo já guarda e reenvia
amostras e travamentos para o servidor antigo; só o relatório detalhado
de quadros lentos espera o servidor novo.

## Testes

- `destinia_telemetry_queue_test.cpp` (regras puras da fila: teto,
  espera crescente, elegibilidade, gatilho) roda no CI da build.
- Servidor testado localmente com mocks do Apps Script: gravar lote,
  reenviar o mesmo lote sem duplicar, reenvio parcial por `sample_id`,
  quadro lento na aba certa e token errado recusado.
- Só o iPhone prova FPS e reenvio de verdade (roteiro abaixo).

## Roteiro de teste no iPhone (build 48)

1. **Cópia do save antes.** Instalar a 48 por cima da 47, sem apagar.
2. Abrir o jogo, confirmar build 48 e ativar a telemetria no botão
   NUVEM ("Testar e ativar"). Se o servidor novo já estiver implantado,
   usar a URL nova.
3. Jogar 10 minutos (2 no menu, 5 andando, 3 lutando com críticos) e
   anotar o FPS que aparece na tela.
4. **Teste do reenvio**: ligar o modo avião (ou desligar o Wi-Fi),
   jogar 2 minutos — a tela deve mostrar relatórios aguardando.
   Desligar o modo avião e esperar: em até ~1 minuto o status volta a
   "Nuvem: ativa" e a planilha recebe tudo, inclusive o período sem
   conexão.
5. Fechar o jogo no meio de uma falha e reabrir: o pendente sai sozinho.

## Build 49 — servidor antigo recusava o lote (erro_interno)

Teste do Marcio em 2026-12-12 na build 48: a fila segurou 110+
relatórios, o relatório de teste foi aceito, mas todo lote real voltava
`erro_interno` e a fila nunca esvaziava. O teste passa porque o servidor
antigo responde ok antes de gravar na planilha; o lote é o primeiro que
grava. Nada das builds 45–48 chegou à planilha.

Correção sem depender de implantar o servidor novo:

- Formato legado enxuto enquanto o servidor não confirma
  `diagnostics_schema: 2`: só os campos que o servidor antigo grava,
  só números finitos e booleanos.
- Lote menor (25 em vez de 120) e adaptativo: recusa do servidor divide
  o lote até 1, isolando o relatório problemático; os bons saem nos
  lotes menores. Sucesso faz o lote crescer de volta.
- Relatório único recusado vai para quarentena: fica guardado em disco,
  fora do envio, contado na tela — nunca apagado e nunca travando os
  demais. Se muitos seguidos falham, para de quarentenar (problema do
  servidor) e volta a espera crescente normal.
- Continua valendo: só sai da fila o confirmado, reenvio quando a
  conexão volta, tudo fora do caminho do quadro (16 FPS / 62,5 ms).

Implantar o servidor novo (`ios/telemetry/Sheets.gs`) continua pendente
para o relatório detalhado de quadros lentos chegar à aba
"Quadros lentos"; amostras e travamentos chegam ao servidor antigo.

## Build 50 — causa raiz no servidor + anti-acúmulo + regiões de FPS

Teste da 49 em vídeo (2026-12-12): a fila cresceu de 166 para 240 sem
esvaziar. Investigação provou que o payload da 49 é inocente (formato
mínimo igual ao da 44, que gravava): o teste passa porque responde ok
antes de gravar; o lote real cai em `erro_interno` na gravação, fora do
payload. A planilha está com grade 1000x26 (Amostras 631 linhas,
Travamentos 128, sem aba "Quadros lentos") e nada das builds 45–49.
Não há correção só de cliente que esvazie sem perder dados.

### Servidor (`ios/telemetry/Sheets.gs`) — pronto para colar

Três defeitos do Sheets.gs anterior repetiriam o erro; corrigidos:

1. `sampleIdsExistentes` lia a coluna 29 (`sample_id`) fora da grade de
   26 e derrubava o lote. Agora, coluna fora da grade = nenhum id
   gravado; a coluna é procurada pelo nome.
2. `anexarLinhas` não expandia linhas (631/1000 + fila de ~240 estoura
   logo). Agora expande linhas e colunas antes de ler/escrever.
3. Deduplicação por lote perdia dados no dreno parcial (cliente reusa o
   id do lote quando ele encolhe; servidor respondia "duplicado" sem
   gravar e o cliente apagava como confirmado). Agora deduplica **só**
   por `sample_id`, um a um.
4. Bônus: `version` gravada como texto (não vira 2000.5.7) e colunas
   novas de região (`ms_*`/`calls_*`) depois do `sample_id`.

Teste local com mock fiel da planilha real
(`node ios/telemetry/sheets_test.js`, roda no CI): lote real grava,
dreno parcial 25→12 sem perda, reenvio sem duplicar, estouro de linhas
expandindo a grade, versão como texto.

**Para implantar (Marcio):** colar o `Sheets.gs` novo no Apps Script e
editar a implantação **existente** (Implantar → Gerenciar implantações →
editar → Nova versão). A URL não muda e nada precisa ser reconfigurado
no iPhone. Conferir as propriedades `TELEMETRY_TOKEN`/`SHEET_ID` sem
trocar o token; "Executar como: Eu", acesso "Qualquer pessoa". Depois,
no jogo: NUVEM → Testar e ativar; a fila guardada drena sozinha. Se o
`erro_interno` persistir, foto da tela Execuções do Apps Script.

### Cliente anti-acúmulo

- Estado "servidor recusando": 3 recusas `erro_interno` em lote de 1 com
  entradas distintas provam que é o servidor. Para de quarentenar,
  solta as quarentenas (eram inocentes), sonda com 1 relatório por
  tentativa com espaçamento de 1, 5, 15, 30, 30 min (jitter ±20%),
  persistido em disco. Mudança de rede só antecipa se a última falha
  foi de rede; "Testar e ativar" tenta na hora.
- Geração reduzida nesse estado: amostra comum 1/30 s, quadro lento
  1/10 s, travamento sempre com teto de 100 na fila. Fora do estado,
  ritmo normal.
- Tela: "Nuvem: servidor recusando — falta atualizar o servidor
  (N guardados, nada perdido)" + detalhe com a próxima tentativa.
- Saída: ok de lote real ou `diagnostics_schema: 2` limpa o estado,
  restaura o lote de 25, solta quarentenas e o ritmo normal. Teste com
  sucesso também solta quarentenas (mas não sai do estado sem schema 2,
  porque o servidor antigo passa no teste e recusa o lote real).

### FPS: medição por região (sem mudar gameplay)

Base da 49 na mesma cena: 10,4 FPS, ARM médio 94,9 ms (orçamento
62,5 ms para 16 FPS), preparo 0,06 ms, 58/158 quadros lentos. Update 4
composto e update 5 **não** entraram (bloqueados/sem ganho provado).

A build 50 mede chamadas e tempo atribuído por região do jogo —
`proc_new_action`, `proc_skill`, `move_monster`, `proc_monster`,
`map_check`, `m_paint`, `draw_buff` — só com hooks de entrada (mesmo
mecanismo dos checkpoints), sem mudar RNG/ordem/gameplay. Vai na
amostra de telemetria (servidor novo grava; o antigo nem recebe os
campos), no log de diagnóstico (`REGIONS ...`) e no resumo de
desempenho. Limite: tempo é atribuição entre entradas (inclui o que a
região chama por dentro); chamadas são exatas.

### Roteiro de teste no iPhone (build 50)

1. Cópia do save antes. Instalar a 50 por cima, sem apagar.
2. Implantar o `Sheets.gs` novo editando a implantação existente
   (passos acima). No jogo: NUVEM → Testar e ativar.
3. Ver a fila guardada (~240) cair até zero sozinha.
4. Jogar 10 min na mesma cena da 49 e comparar: FPS, `arm_avg` e
   quadros lentos contra a base (10,4 FPS, 94,9 ms, 58/158 lentos), e
   as regiões `REGIONS` no relatório.

# Histórico do port Destinia para iOS

> Esta cronologia acompanha o **host iOS** e não deve ser confundida com
> [as alterações de gameplay do Windows 0.17.4 Beta](../CHANGELOG.md).
> O motor efetivamente carregado continua sendo o APK Android 1.0.6.

## Build 54 (0.5.7.54) — 01/01/2027

- Zlib_inflate inteiro em nativo: a ponte da build 53 mediu as
  travadas restantes (troca de menu com quadro de ate ~8,9 s,
  golpe critico caindo p/ 1-4 FPS, inicio/fim de cutscene a
  1-2 FPS por ~2 s) e o perfil da transicao apontou
  Zlib_readBits/Img_loadWPN — ao trocar de tela o jogo carrega
  recursos "ZCP" (cabecalho de 12 bytes + stream zlib) e
  descomprime tudo em ARM32 emulado num quadro so. Agora um
  hook na entrada de Zlib_inflate (+0xd904) valida
  cabecalho/tamanhos, descomprime em C++ (Adler conferido,
  tamanho exato) e volta pelo LR; qualquer desvio cai p/ o
  corpo emulado original. Gameplay normal da 53 (14,4-15,6
  FPS), ponte, save e updates 4/5 intactos/desligados; meta
  16 FPS / 62,5 ms.
- Prova: teste diferencial do inflate (vetores
  stored/fixed/dynamic + assets ZCP reais title/menubg/
  effect_bsword/crieff/touch_ok com tamanho e hash conferidos)
  e quadros com hash identico ao original no CI (50 no
  validate, 360 no ARM32 tests).

## Build 53 (0.5.7.53) — 01/01/2027

- Grp_drawClipWImageP inteiro em nativo (todos os drawOp 0-22 e o
  normal, incl. _Grp_drawAura16): a ponte da build 52 mediu na
  gameplay 8,7-9,5 FPS com ~104-114 ms/quadro e o perfil apontou
  Grp_drawClipWImageP como funcao mais quente (872.440
  instrucoes/quadro, mais 137.408 do aura), mesmo com a coluna do
  modo normal ja nativa — o custo era setup, clipping, laco de
  colunas e os modos inline/callees emulados. Agora um hook na
  entrada executa a funcao inteira em C++ (flip/transposicao, clip
  identico ao original com write-back de sx/sy/sw/sh na pilha,
  formulas e scratch iguais) e volta pelo LR; fora dos casos
  cobertos (sobreposicao, leitura fora da imagem, handle>4) o
  corpo emulado roda como antes. Selecao de personagens segue
  15,8 FPS (fillRect da 52); ponte, save e gameplay intactos;
  meta 16 FPS / 62,5 ms.
- Prova: teste diferencial da logica (todos os ops/flips, clip nos
  quatro lados, aura, scratch) e quadros com hash identico ao
  original no CI (50 no validate, 360 no ARM32 tests).

## Build 52 (0.5.7.52) — 01/01/2027

- Grp_fillRect inteiro em nativo: a ponte da build 51 mediu na tela
  de selecao de personagens 9,5 FPS com ~104 ms/quadro e o perfil
  apontou Grp_fillRect como funcao mais quente (477.416 instrucoes),
  mesmo com o loop de pixels ja nativo — o custo era o ARM32 em
  volta (entrada, clipping, laco de linhas). Agora um hook na
  entrada executa a funcao inteira em C++ (solido e alpha, clip
  identico ao original, inclusive o comportamento de x negativo) e
  volta pelo LR; fora dos casos cobertos, o corpo emulado roda como
  antes. Ponte, save e gameplay intactos; meta 16 FPS / 62,5 ms.
- Prova: teste diferencial da logica (clip/solido/alpha/rascunho do
  ALPHA16) e 50 quadros com hash identico ao original no CI
  (validate verde em 01/01/2027; job do IPA cancelado na fila do
  runner e redisparado por este registro).

## Build 51 (0.5.7.51) — 01/01/2027

- Ponte de diagnostico iPhone -> PC via Tailscale (mesmo desenho do
  Umbra Haylou, porta 8792): log ao vivo em lotes (amostra + regioes a
  cada ~2 s, quadro lento, travamento, perfil) e ordens em lista branca
  buscadas a cada ~3 s fora do caminho do quadro (ping/status, mark,
  profile_next, set_profile_every, set_region_perf, set_live_log,
  log_tail, frame_hash, set_native). Id executado nao repete; PC fora
  do ar = jogo normal, sem erro na tela. Nenhuma ordem toca save ou
  gameplay; peca nativa/update 4/5 seguem compile-time (set_native
  explica). Sem mudar gameplay; meta continua 16 FPS / 62,5 ms.
- Interruptor em runtime da medicao por regiao (set_region_perf) p/
  A/B do custo da propria medicao da build 50.

## Build 50 (0.5.7.50) — 12/12/2026

- Servidor de telemetria (`ios/telemetry/Sheets.gs`) corrigido para a
  planilha real (grade 1000x26): leitura de `sample_id` fora da grade,
  expansão de linhas/colunas, deduplicação só por `sample_id` (dreno
  parcial sem perda), `version` como texto. Teste com mock fiel no CI
  (`ios/telemetry/sheets_test.js`). Implantação pelo Marcio editando a
  implantação existente (URL não muda).
- Cliente anti-acúmulo: estado "servidor recusando" (3 recusas distintas
  em lote de 1), sondas espaçadas 1/5/15/30 min persistidas, geração
  reduzida (amostra 1/30 s, quadro lento 1/10 s, travamento com teto
  100), quarentena que volta a ser elegível, tela clara.
- Medição de FPS por região do jogo (chamadas + tempo atribuído:
  procNewAction, procSkill, moveMonster, procMonster, mapCheck,
  mPaint, Map_drawBuff) na telemetria, no log e no resumo. Sem ligar
  update 4/5, sem mudar gameplay; meta continua 16 FPS / 62,5 ms.
- Detalhes em `docs/TELEMETRIA-FILA-REENVIO.md` (seção Build 50).

## Auditoria de paridade — 05/11/2026 (branch ios/unicorn-poc)

- Identificada a origem do APK: `game.destiniaeng`, Android 1.0.6,
  `versionCode=106`; `libdestinia_jni.so` com SHA-256
  `f12f1d20ab42646ef81df27516851acccb9fffe7be07a054db83890d992df7e9`.
- Confirmado que o repositório Windows mantém `VERSION=0.17.4`, mas
  o iOS ainda não executa os adaptadores das expansões Windows.
- Incluída auditoria automática em `ios/tools/audit_game_source.py`;
  manifesto de proveniência incluído nas novas IPAs.
- Criada matriz de funcionalidades e lacunas em
  [`PORTING_0174.md`](PORTING_0174.md), usando o CHANGELOG e as
  verificações existentes no GitHub.
- Nenhum gameplay mod do Windows foi declarado como portado por esta
  atualização. A integridade de saves deve ser preservada.

## iOS 0.3.x — interface e desempenho

- Renderização real RGB565 400×240 do motor ARM32 via `jniRun`.
- Tela em paisagem, passagem de eventos de toque via `jniTouch`.
- Faixa de diagnóstico removida durante gameplay.
- Unicorn-TCI em build Release e correção de pacing.
- Aceleradores nativos de desenho de retângulos/sprites sob
  comparação byte a byte dos framebuffers.
- Ajustes de reuso de buffers JNI para sustentar mais quadros.
- Desempenho no iPhone e campanha completa ainda em validação.

## Inicialização experimental iOS 0.1–0.2

- Unicorn-TCI ARM32 sem JIT no iOS ARM64.
- Leitura e mapeamento da biblioteca ELF32 ARM original.
- Resolução das 213 relocações; 26 imports ARM32 mapeados.
- Emulação de partes da libc, matemática, arquivos, JNI e
  execução de `initGame` original.

## Expansões de jogo Windows 0.2–0.17.4

Consulte o [CHANGELOG geral](../CHANGELOG.md) e a
[matriz de portabilidade](PORTING_0174.md). Estes itens não se tornam
funcionais no iPhone simplesmente pela presença das fontes `common/`.
É necessária integração e validação explícita por módulo.

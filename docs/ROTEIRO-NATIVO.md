# Destinia iOS — roteiro para voltar a ser 100% nativo

Data: 07/12/2026 — só arquivo local para revisão. **Nada foi publicado no GitHub e nenhum código foi alterado.**
Base: código do build 34 (revisão `f79defbd...` em `sugyua/destinia`, pasta `ios/TCIProbe`), telemetria do teste do Marcio (01:06–01:09 de 07/12/2026) e `ios/PORTING_0174.md`.

Regra de ouro: **16 FPS, 62,5 ms por quadro, nunca 30 ou 60.** O jogo não pode acelerar.

## A verdade em uma frase

Hoje o jogo **não é nativo por dentro**: o app é nativo por fora, mas toda a lógica do jogo vive numa biblioteca antiga ARM32 (`libdestinia_jni.so`, 284 KB, 584 funções) que é traduzida na hora pelo Unicorn TCI. Não existe código-fonte original do motor do jogo — só a biblioteca pronta e os arquivos de dados. Voltar a ser 100% nativo quer dizer **reescrever o motor do jogo, função por função, em código novo para ARM64**, usando os mesmos arquivos de dados originais. É o trabalho maior do projeto, e por isso ele é feito em fases, uma peça por vez, sem quebrar o jogo que já roda.

## O que existe hoje (mapa rápido)

**Já é nativo (não precisa refazer):**
- A casca do app: tela, toque, controle físico (GameController), ritmo de 16 FPS (`frame_pacing.h`), conversão da imagem RGB565 400×240 para a tela, HUD de diagnóstico, telemetria e envio para a nuvem, vigia de travamentos.
- Alguns desenhos já acelerados em C++ nativo: retângulos, sprites, mistura de cores, transparência e o flash do golpe crítico (`_Grp_drawScreen16` / `_Grp_drawAlpScreen16`). Isso prova que o método funciona: trocar uma função antiga por uma nativa e conferir se a imagem sai igual.

**Ainda depende do tradutor (tudo dentro da biblioteca antiga):**
- Lógica do jogo: `GameCanvas` (o jogo em si), `MMain`, menus (`MenuCanvas`, `GameUI` — 67 funções), monstros (23 funções), mapa, missões, NPCs.
- Desenho: `Grp_*` (33 funções — sprites, fontes, retângulos, efeitos de tela), `Font_*` (14 funções), decodificação de imagens (`.wmb`, `.agd`).
- Combate e golpe crítico: o cálculo do dano e o efeito de flash vivem lá dentro — é por isso que o crítico trava.
- Som: `Sound_*` (10 funções) existe na biblioteca, mas no iPhone o som **não toca**: a chamada de som é ignorada (`CallStaticVoidMethod` é um "não faz nada" no iOS). No Windows o som já funciona com SDL_mixer.
- Save: o jogo salva em formato binário original, com `fopen`/`fwrite` redirecionados para a pasta `Documents/Destinia` do app. Funciona, mas sem backup, sem proteção e sem o sistema seguro do Windows.
- Rede (Multi Mode): `Comm_*` (35 funções, protocolo binário próprio). Os servidores originais não existem mais; no Windows há um servidor de teste local. No iPhone, é só menu — não é jogo online.
- Arquivos de dados originais (9,4 MB): sprites, animações, tabelas de itens/atributos (`.tdt`, `.gdt`), sons. Esses arquivos **não precisam ser refeitos** — o motor novo lê os mesmos arquivos.

**Os números que provam onde dói (telemetria 01:06–01:09):**
- `arm_avg_ms` típico 70–115 ms por quadro (o orçamento é 62,5 ms) e picos de 2.310 ms no crítico.
- `prep_ms` (preparo da imagem) médio 0,07 ms — a imagem não é o problema.
- FPS mínimo 0,44; 16 travamentos somando ~18 s em 3 minutos; padrão repetido 7 vezes: travamento de ~0,5 s e depois um de ~2,2 s no mesmo quadro.

## Como cada fase é testada (vale para todas)

Antes de trocar qualquer peça: jogar 10 minutos no build atual e anotar os números da telemetria (FPS, `arm_avg_ms`, `arm_peak_ms`, travamentos, temperatura). Depois de trocar: jogar os mesmos 10 minutos (2 min no menu, 5 andando, 3 lutando com críticos) e comparar. Só passa para a próxima fase se: o jogo abre, o save volta, o FPS não piorou e a imagem do jogo está igual (nada sumiu, nada mudou de lugar). Se piorar, volta a peça antiga — ela fica guardada como reserva em cada fase.

---

## Fase 0 — Alívio imediato: build 35 (tamanho pequeno)

**O que muda:** só alívio, sem tirar o tradutor. Corrigir o texto da versão (ainda diz "0.5.6 build 33"), mostrar o status da telemetria na tela (sem gesto escondido), reutilizar o buffer RGBA em vez de criar um novo de 384 KB por quadro, e fazer o flash do crítico usar o caminho direto de memória (sem ler/escrever pixel por pixel e sem alocar buffer por linha). Se o flash continuar pesado, reduzir a área ou a duração do efeito — sem mudar o ritmo de 16 FPS.

**O que o Marcio nota jogando:** menos engasgo no crítico, talvez, mas não some. O jogo continua com o tradutor.

**O que pode dar errado:** o flash ficar diferente do original (mais fraco, ou com cor errada). Por isso se compara a imagem quadro a quadro antes de aprovar.

**Como medir se melhorou:** `arm_peak_ms` no crítico e número de travamentos por 10 minutos. Se o pico de 2.310 ms não baixar, o alívio não resolveu — e está tudo bem, porque a solução de verdade é a Fase 6.

## Fase 1 — Blindar a base (tamanho pequeno)

**O que muda:** trazer o código do iPhone da revisão fixada para um lugar visível (ramo `ios/oficial`), trocar os 6 atalhos de build (b29–b34) por 1 só, e deixar o build 34 guardado como reserva que sempre funciona. Nada de jogo muda aqui — é organização.

**O que o Marcio nota jogando:** nada. É por dentro, para o trabalho não se perder.

**O que pode dar errado:** apontar o build novo para o lugar errado e gerar um IPA vazio ou antigo. Por isso o primeiro build novo é testado no iPhone antes de qualquer outra fase.

**Como medir:** o build novo monta, instala e joga igual ao build 34 (mesmo FPS, mesmo save).

## Fase 2 — Som nativo (tamanho pequeno, ganho bem visível)

**O que muda:** ligar o som de verdade no iPhone. Hoje a chamada de som é ignorada. O Windows já tem o mapa pronto: som de efeito é `effXX.ogg` (id menor que 100) e música é `bgXXX.mp3` (id 100 ou mais). No iOS, isso vira `AVAudioPlayer`/`AVAudioEngine`, com volume de música e de efeitos separados e pausa quando o app vai para o fundo.

**O que o Marcio nota jogando:** música no menu e nas fases, som de golpe, de crítico e de poção — pela primeira vez no iPhone.

**O que pode dar errado:** som fora de hora, música que não para ao trocar de tela, ou volume muito alto/baixo. Testar com o jogo no mudo também.

**Como medir:** não é FPS — é ouvir: cada ação tem seu som, e nada trava por causa do som (`arm_ms` não pode subir quando o som toca).

## Fase 3 — Save seguro nativo (tamanho médio)

**O que muda:** um gerenciador de saves nativo por cima do formato original: backup antes de escrever, cópia de segurança que gira (últimos saves guardados), verificação de arquivo estragado e aviso claro se o save não carregar — em vez de perder tudo em silêncio. O Windows já tem esse sistema (`common/safe_save.h`); no iOS ele é adaptado, não copiado. O formato do save **não muda** — o jogo antigo e o novo leem o mesmo arquivo.

**O que o Marcio nota jogando:** nada no dia a dia — e é esse o ponto. A diferença aparece quando algo dá errado: o save volta, em vez de sumir.

**O que pode dar errado:** é a fase mais perigosa para o save. Um erro aqui apaga progresso. Por isso se testa com cópia de save, nunca com o save verdadeiro primeiro, e o rollback é obrigatório.

**Como medir:** fechar e abrir o jogo 5 vezes, trocar de build, e o save voltar igual todas as vezes; apagar o save de propósito num teste e ver o backup restaurar.

## Fase 4 — Gráficos nativos completos (tamanho médio a grande)

**O que muda:** terminar o que a Fase 0 começou: trocar **todas** as funções de desenho da biblioteca antiga por versões nativas — sprites (`Grp_drawWImage`, `Grp_drawExpandWImage`), fontes (`Font_drawString`), efeitos de tela inteira (`Grp_blurScreen`, `Grp_brightScreen`, `Grp_darkScreen`, `Grp_grayScreen`, `Grp_closeupScreen2`) e decodificação de imagens (`.wmb`). Cada função é trocada uma por vez e conferida com comparação de imagem (o mesmo teste que já provou 360/360 quadros iguais no computador).

**O que o Marcio nota jogando:** o jogo normal (andando, menus, lutas sem crítico) fica mais leve e esquenta menos. O crítico ainda trava — ele é lógica, não só desenho (Fase 6).

**O que pode dar errado:** um sprite com cor errada, uma fonte com letra trocada, um efeito que some. A comparação de imagem pega isso antes do iPhone.

**Como medir:** `arm_avg_ms` típico (hoje 70–115 ms) tem que cair; FPS andando tem que chegar mais perto de 16; `prep_ms` continua perto de zero.

## Fase 5 — Controles e telas nativas (tamanho médio)

**O que muda:** o que hoje é gesto escondido vira tela de verdade: status da telemetria, relatório de desempenho e configurações, em telas nativas por cima do jogo (o jogo em si continua igual). Controles virtuais na tela já existem; aqui eles ganham o mesmo tratamento do controle físico (que já é nativo e funciona).

**O que o Marcio nota jogando:** não precisa mais lembrar gesto secreto para ver se a nuvem está funcionando; e os botões da tela respondem melhor.

**O que pode dar errado:** um botão nativo cobrir um botão do jogo, ou um toque cair no lugar errado. Testar tocando em cada canto da tela.

**Como medir:** abrir cada tela, voltar ao jogo sem travar e sem perder o save; telemetria continua chegando.

## Fase 6 — A lógica do jogo, nativa, um sistema por vez (tamanho grande — o coração do roteiro)

**O que muda:** reescrever, em código novo ARM64, os sistemas que hoje só existem dentro da biblioteca antiga. Um por vez, sempre com a peça antiga guardada como reserva e uma chave para voltar a ela. Ordem sugerida (do mais valioso e mais testável para o mais difícil):

1. **Combate e dano (inclui o crítico):** o cálculo do dano, o acerto crítico e o efeito de flash. É onde está a dor medida (pico de 2.310 ms). Quando isso virar nativo, o travamento do crítico some.
2. **Monstros e IA:** movimento, ataque e comportamento dos monstros e chefes.
3. **Mapa, NPCs e missões:** andar pelo mapa, falar com NPCs, completar missões.
4. **Inventário, itens e drops:** o que cai dos monstros, o que cabe na bolsa, equipamentos.
5. **Progressão:** nível, XP, atributos, títulos e pós-jogo.

Cada sistema precisa ser descoberto a partir do comportamento do jogo, da tabela de símbolos da biblioteca (584 funções com nomes claros, como `GameCanvas_mRun`, `Monster_*`, `GameUI_*`) e dos arquivos de dados. Não há atalho: é reescrever observando o original jogar.

**O que o Marcio nota jogando:** a cada sistema trocado, o jogo fica mais leve e mais estável — e, no fim desta fase, o crítico não trava mais e o FPS fica perto de 16 o tempo todo.

**O que pode dar errado:** o sistema novo se comportar diferente do original (dano diferente, monstro que não ataca, missão que não completa). Por isso cada sistema só é aprovado depois de jogar a campanha de verdade no iPhone, comparando com o comportamento antigo. Mudar número de dano, drop ou XP é proibido — o jogo tem que continuar o mesmo jogo.

**Como medir:** `arm_avg_ms` e `arm_peak_ms` caem a cada sistema trocado; travamentos por 10 minutos caem; FPS sobe em direção a 16. A telemetria é o juiz de cada sistema.

## Fase 7 — Rede / Multi Mode: decidir, não assumir (tamanho médio a grande — opcional)

**O que muda:** nada, até o Marcio decidir. O modo online original dependia de servidores que não existem mais, e o jogo funciona muito bem só no modo individual (Single Mode). As opções são: (a) deixar o Multi Mode desligado, com o menu mostrando que é só individual; ou (b) reescrever o protocolo de rede (`Comm_*`) contra um servidor novo — existe documentação do protocolo e um servidor de teste no Windows, mas é um projeto à parte.

**O que o Marcio nota jogando:** na opção (a), nada muda — o jogo individual continua igual. Na opção (b), volta a ter modo online, mas é a fase mais incerta do roteiro.

**O que pode dar errado:** na opção (b), quase tudo — é outro jogo (servidor, contas, trapaça). Por isso ela fica por último e só começa com decisão explícita do Marcio.

**Como medir:** na opção (a), o menu não pode mais dar erro de rede (o famoso erro 15). Na opção (b), login e partida online funcionam do início ao fim.

## Fase 8 — Tirar o tradutor de vez (tamanho grande — a linha de chegada)

**O que muda:** quando nenhum sistema mais chamar a biblioteca antiga, o Unicorn, o libffi e a `.so` saem do app. O jogo passa a ser só código nativo + os arquivos de dados originais. O app fica menor, usa menos memória e menos bateria.

**O que o Marcio nota jogando:** o jogo abre mais rápido, esquenta bem menos, a bateria dura mais, e o FPS fica estável em 16 — inclusive no crítico.

**O que pode dar errado:** alguma função esquecida ainda chamar a biblioteca antiga e o jogo fechar. Por isso, antes de tirar, roda-se uma campanha completa no iPhone (do início ao fim) no build sem tradutor.

**Como medir (o teste final):** campanha completa jogável; `arm_ms` some da telemetria (não há mais tradutor para medir); FPS 16 estáveis no menu, andando e lutando; nenhum travamento em 10 minutos de combate com críticos; save migrado do build antigo abre no novo; temperatura e bateria melhores que no build 34.

---

## O que o build 35 alivia e o que só resolve sem o tradutor

**O build 35 (Fase 0) alivia, mas não resolve:**
- Texto da versão errado, status da telemetria escondido, buffer de imagem criado a cada quadro, flash do crítico lendo pixel por pixel.

**Só resolve quando o tradutor sair de vez (Fases 6 e 8):**
- O travamento de ~2,2 s no golpe crítico.
- O custo de 70–115 ms por quadro só para traduzir o jogo (o orçamento é 62,5 ms).
- O aquecimento e o gasto de bateria de rodar um tradutor a 100% de CPU.
- A fragilidade de depender de uma biblioteca de 2012 que ninguém mais mantém.

**Resolve antes, sem esperar o fim (Fases 2 e 3):**
- Som (Fase 2) e save seguro (Fase 3) não dependem do tradutor sair.

## Regras que valem o roteiro inteiro

1. **Nunca subir para 30 ou 60 FPS.** A meta é 16 estáveis. Se um quadro ficar mais rápido que 62,5 ms, o jogo espera — não acelera.
2. **Nunca mudar o jogo.** Mesmo dano, mesmo drop, mesmo XP, mesmas missões. Nativo é o motor, não o jogo.
3. **Nunca quebrar o save.** Formato original preservado; backup antes de qualquer mudança em save.
4. **Uma peça por vez, com reserva.** Cada fase guarda a peça antiga e só avança com o teste de 10 minutos no iPhone aprovado.
5. **A telemetria decide.** Sem número antes e depois, não se sabe se melhorou — e não se avança.

## Resumo das fases, na ordem

| Fase | O que é | Tamanho | O que resolve |
|---|---|---|---|
| 0 | Alívio imediato (build 35) | Pequeno | Engasgo menor no crítico; versão e status certos |
| 1 | Blindar a base (código visível, 1 build só) | Pequeno | O trabalho não se perde |
| 2 | Som nativo | Pequeno | Música e efeitos tocam no iPhone |
| 3 | Save seguro nativo | Médio | Save não se perde mais |
| 4 | Gráficos nativos completos | Médio a grande | Jogo normal mais leve, esquenta menos |
| 5 | Controles e telas nativas | Médio | Nada escondido; botões respondem |
| 6 | Lógica do jogo nativa, um sistema por vez | Grande | O crítico para de travar; FPS perto de 16 |
| 7 | Rede / Multi Mode: decidir | Médio a grande (opcional) | Online só se o Marcio quiser |
| 8 | Tirar o tradutor de vez | Grande | Jogo 100% nativo; 16 FPS estáveis |

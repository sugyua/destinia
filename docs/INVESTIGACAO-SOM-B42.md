# Investigação: efeitos mudos no Destinia build 42 (0.5.7.42)

Data: 2026-12-07 ~19:00. Sintoma do Marcio: "A música tá rolando de fundo mas os outros sons não estão reproduzindo".

## Causa (provada no código)

**O AVAudioPlayer não decodifica OGG Vorbis — e os 27 efeitos são `.ogg`.**

- `ios/TCIProbe/DestiniaSound.h:34-36` — mapa id → arquivo: `id < 100` vira `eff%02d.ogg`; `id >= 100` vira `bg%03d.mp3`.
- `ios/TCIProbe/DestiniaSound.mm:PlayEffectLocked` (linhas ~134-160) — o efeito é tocado com
  `[[AVAudioPlayer alloc] initWithContentsOfURL:url error:&error]` direto no arquivo `.ogg`.
  Não há nenhum decodificador (nada de stb_vorbis, libvorbis, ExtAudioFile, AVAudioEngine),
  nenhuma conversão e nenhum fallback. Grep por `ogg|vorbis|stb_|AVAudioEngine` em todo
  `ios/TCIProbe/` só acha o mapa de nomes — zero código de decodificação.
- A música usa o **mesmo** AVAudioPlayer (`PlayMusicLocked`), mas o arquivo é `.mp3`,
  formato que o AVAudioPlayer suporta. Por isso a música toca e os efeitos não:
  é exatamente o sintoma esperado de "AVAudioPlayer não decodifica OGG".
  Formatos suportados pelo AVAudioPlayer (doc Apple / Core Audio): AAC, ALAC, MP3,
  WAV, AIFF, PCM — OGG Vorbis não está na lista.
- A falha é **silenciosa para o usuário**: `initWithContentsOfURL` devolve `nil`,
  o código só faz `NSLog(@"Destinia som: nao abriu %@: %@", ...)` e retorna
  (`DestiniaSound.mm`, em `PlayEffectLocked` e `PlayMusicLocked`). Nada aparece na
  tela, o jogo continua. E como o player falho nunca entra no cache
  (`sEffectPlayers`), **cada** chamada de efeito tenta de novo e loga de novo —
  o console do iPhone deve estar cheio de `Destinia som: nao abriu effXX.ogg`.
  Prova no aparelho: ligar o iPhone no Console e procurar essa linha.
- Os arquivos **existem** no IPA: conferido no `b42/TCIProbe-iOS-unsigned.ipa` —
  os 27 `eff*.ogg` e os 8 `bg*.mp3` estão em `Payload/TCIProbe.app/res/raw/`.
  Não é arquivo ausente. Os `.ogg` são Vorbis válidos (ffprobe: `codec_name=vorbis`,
  22050 Hz, estéreo, 21,5 s no total) — não é arquivo corrompido.
- O host Windows toca os efeitos porque usa SDL_mixer (`host/main.cpp:315`,
  `Mix_LoadWAV`, que decodifica OGG). O port iOS trocou o SDL_mixer pelo
  AVAudioPlayer sem trocar o formato dos arquivos.

## Não é regressão do 42 — nunca funcionou

- `git log` de `DestiniaSound.mm`: só 2 commits em toda a história —
  `48d13ce` (Fase 2, criação) e `5f4c191` (build 39, correção do crash).
  O diff do `5f4c191` só mexe em `SoundFileURL` (guarda contra nil) e
  `setSoundsRoot` (cópia por valor); **não toca em nada da reprodução**.
- Builds 40/41/42 não mudaram uma linha de som. Diff workflow b41 → b42:
  só versão e remoção de `-DDESTINIA_NATIVE_COMBAT=1`. Nada de som.
- Logo: os efeitos estão mudos desde o build 37 (primeiro com som nativo).
  O build 38 nem abria (crash do `setSoundsRoot`); o 39 abriu, mas ninguém
  reparou nos efeitos — o Marcio só percebeu agora no 42.

## Os efeitos chegam a ser chamados? Sim (quase certo)

- O caminho JNI é um só: `arm_import_runtime.cpp:1687-1700` (índice 141,
  `CallStaticVoidMethod`, método 5 = `playSound`, método 6 = `setSoundVolume`),
  atrás de `#if DESTINIA_NATIVE_SOUND` (padrão 1, `arm_import_runtime.cpp:26-27`).
  A música chega por esse caminho e toca — prova que o dispatch funciona e
  que o jogo chama `playSound`. Efeitos usam o mesmo caminho; só o formato
  do arquivo difere.
- O gerenciador está instalado: `main.mm:916` chama `setSoundsRoot` com
  `<App>.app/res/raw` na abertura. `setEnabled` padrão é `true`.
- **Volumes não são a causa**: volumes padrão 1.0/1.0 no gerenciador
  (`DestiniaSound.mm: sMusicVolume=1.0f, sEffectsVolume=1.0f`) e padrão 5/5
  nos ajustes (`destinia_settings.h:25-26`). E os sliders de volume da tela
  de Ajustes estão **desligados** (`DestiniaScreens.mm:332-336`,
  `enabled = NO`, texto desatualizado dizendo que a Fase 2 "ainda não está
  integrada") — o usuário nem consegue mutar os efeitos por ali. O jogo
  também pode mandar `setSoundVolume`, mas o padrão já é máximo.
- Não há outro caminho para os efeitos tocarem: antes da Fase 2 as chamadas
  eram ignoradas (no-op no índice 141); não existe player alternativo.

## Proposta de correção — recomendada: (a) converter .ogg → .m4a no workflow

| Opção | Tamanho do IPA | Trabalho | Risco |
|---|---|---|---|
| **(a) Converter os 27 .ogg para .m4a (AAC) no workflow + trocar o mapa no gerenciador** | **MENOR: 372 KB → 282 KB** (teste real com ffmpeg, AAC 96k; economiza ~90 KB) | Pequeno: 1 passo `ffmpeg` no workflow + 1 linha no mapa (`eff%02d.m4a`) | **Baixíssimo**: AAC tem decodificação por hardware no iPhone, mesmo player, mesmo código |
| (b) Decodificar OGG em código (stb_vorbis) + AVAudioEngine/PCM | Igual (mantém .ogg) | Médio: integrar decoder, buffer PCM, reescrever PlayEffectLocked | Médio: código novo de áudio, CPU em software, risco de estalo/atraso |
| (c) Voltar efeitos ao caminho traduzido original | Igual | Médio/grande: reativar som no tradutor ARM32 | Alto: ressuscita o caminho que era no-op; som no tradutor é lento e arriscado para os 16 FPS |

**Recomendação: (a).** É a mais simples e confiável: muda o formato na origem,
o player continua o mesmo, o som ganha decodificação por hardware, e o IPA até
encolhe. (WAV também funcionaria, mas custaria 1,9 MB — ~5x o tamanho dos .ogg —
sem vantagem.) Detalhe: converter no workflow (em build) preserva os `.ogg`
originais no repo; ou converter os arquivos no repo de uma vez — tanto faz,
desde que o mapa `destiniaSoundFileName` aponte para `.m4a`.
Teste de fumaça antes de publicar: tocar um efeito no iPhone (ou ao menos
confirmar no log que sumiu o `nao abriu effXX.ogg`).

## Build 43

**Cabe junto, sem atrapalhar.** A correção (a) é independente do log de crash
(`crashlog-work/`): arquivos diferentes (`DestiniaSound.h` + workflow),
nenhum conflito de código, nenhum risco compartilhado. O 43 já vai mexer no
workflow e no `main.mm` para o crash log; somar o passo de conversão + 1 linha
no mapa é pouco trabalho extra e evita gastar um build inteiro só para o som.
Só não misturar os testes: no iPhone, testar o crash log e os efeitos
separadamente (efeito: entrar no jogo e ouvir hit/morte; crash log: forçar
fechamento e reabrir).

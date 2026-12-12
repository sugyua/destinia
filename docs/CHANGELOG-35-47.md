# Changelog — Destinia iOS, builds 35 a 47

De 2026-12-07 a 2026-12-09, conferido na loja em 2026-12-10.
Builds 35 a 44: ramo `ios/oficial` do repo `sugyua/destinia`.
Builds 45 a 47: experimentais, publicadas na loja por quem não ficou registrado
(possivelmente o Marcio com o Codex) — só o que a loja mostra, sem código conferido aqui.
Regra que vale para todas as builds: o jogo roda a **16 FPS** (62,5 ms por quadro).
Nunca 30 ou 60 FPS.

## Resumo

| Build | Versão | Publicada | O que mudou | Teste no iPhone |
|---|---|---|---|---|
| 35 | 0.5.7.35 | 07/12 ~02:25 | Fase 0: alívio do crítico | Testado — melhor, mas ainda trava no crítico |
| 36 | 0.5.7.36 | Não publicada | Fase 1: base blindada | Nunca testado |
| 37 | 0.5.7.37 | 07/12 ~07:18 | Fases 2, 3, 4, 5 e 7 | Nunca testado |
| 38 | 0.5.7.38 | 07/12 ~08:43 | Fase 6 integrada, combate desligado | Crash ao abrir |
| 39 | 0.5.7.39 | 07/12 ~13:08 | Correção do crash de som | Testado — desempenho bem melhor |
| 40 | 0.5.7.40 | 07/12 ~14:19 | Combate nativo ligado | Crash no primeiro golpe |
| 41 | 0.5.7.41 | 07/12 ~16:00 | Correção fail-safe do combate | Crash no primeiro golpe de novo |
| 42 | 0.5.7.42 | 07/12 ~17:37 | Combate desligado de novo | Testado — pior FPS, efeitos mudos |
| 43 | 0.5.7.43 | 07/12 ~20:35 | Som .m4a + log de crash na tela | Testado — melhor build até então |
| 44 | 0.5.7.44 | 08/12 ~13:58 | Update 3: resto do combate nativo | Falta testar — superado pela 47 |
| 45 | 0.5.7.45 | 08/12 | Experimental: direção horizontal da animação dos monstros | Nunca testado |
| 46 | 0.5.7.46 | 09/12 | Experimental: identificação da build na telemetria + diagnóstico de efeitos e mapas | Nunca testado |
| 47 | 0.5.7.47 | 09/12 | Experimental: relatório de quadros lentos | Falta testar — é a mais nova |

## 0.5.7.35 — Build 35 (Fase 0: alívio imediato)

- Publicada na loja em 2026-12-07 ~02:25. IPA 4.711.949 bytes.
- Flash do golpe crítico otimizado, buffer RGBA reutilizado.
- Telemetria passa a identificar o build 35; botão NUVEM e etiqueta de status.
- **Teste (07/12 ~02:28):** desempenho geral pareceu melhor, mas ainda travava nos críticos.
- **Telemetria (sessão 02:27–02:31, 110 amostras):** FPS mediano 11,68; `arm_avg` mediano 82,03 ms; 9 travamentos somando 9,8 s. A melhora existiu só nas primeiras 26 amostras; depois voltou ao patamar do build 34.

## 0.5.7.36 — Build 36 (Fase 1: blindar a base)

- Build passou em 2026-12-07 04:12 (run 47769985333, 56 s, artefato 4,36 MB).
- **Não publicada na loja. Teste no iPhone nunca foi feito.**

## 0.5.7.37 — Build 37 (Fases 2, 3, 4, 5 e 7)

- Publicada na loja em 2026-12-07 ~07:18. IPA 8.127.827 bytes.
- **Som nativo (Fase 2):** 27 efeitos + 8 músicas, AVAudioPlayer, música em loop, respeito ao modo silencioso.
- **Save seguro (Fase 3):** backup rotativo de 3, escrita atômica, restauração do backup mais recente com aviso.
- **Efeitos de tela (Fase 4):** 4 efeitos prontos e **desligados por padrão**.
- **Controles e telas nativas (Fase 5):** tela de telemetria, relatório, ajustes e multi-toque.
- **Multi Mode desligado (Fase 7):** volta ao menu com aviso "Só modo individual".
- **Teste no iPhone nunca foi feito.**

## 0.5.7.38 — Build 38 (Fase 6 integrada, combate desligado)

- Publicada na loja em 2026-12-07 ~08:43. IPA 8.135.782 bytes.
- Lógica do combate nativa integrada no código, com o hook **desligado**.
- **Teste (07/12 12:17): "O Destinia não tá abrindo".**
- Causa: `main.mm` passava um `std::string` temporário para o som; o bloco assíncrono lia memória liberada e o jogo explodia antes de rodar. O save não foi tocado.

## 0.5.7.39 — Build 39 (correção do crash de som)

- Publicada na loja em 2026-12-07 ~13:08. IPA 8.136.057 bytes.
- Correção: copiar a string do som antes do bloco assíncrono e só adicionar se não for nula. Som ausente nunca mais derruba o jogo; no máximo fica mudo.
- **Teste (07/12 13:26): "Acho que agora melhorou muito o desempenho mas ainda não tá perfeito".**
- **Telemetria (sessão 5EBBBA21, 51 amostras, 122 s):** FPS mediano 12,18; `arm_avg` mediano 73,72 ms; 14 travamentos somando 25 s (cerca de 20% do tempo parado). Quadro 47 travou 704 ms e depois 2.203 ms; pares parecidos nos quadros 62, 106, 406 e 765.

## 0.5.7.40 — Build 40 (combate nativo ligado)

- Publicada na loja em 2026-12-07 ~14:19. IPA 8.136.049 bytes.
- Hook do combate **ligado** (`-DDESTINIA_NATIVE_COMBAT=1`); Multi Mode continua desligado.
- **Teste (07/12 15:08): "O jogo crashou no primeiro hit".** Fechou sozinho e voltou para a tela inicial.
- **Telemetria (sessão F0509BFC, só 3 linhas):** dois travamentos no quadro 47 (645 ms e 2.140 ms); depois silêncio.
- Investigação: o hook dispara (provado depois num teste vivo), e a trava de ~2,2 s está no caminho original traduzido depois do golpe, não no hook.

## 0.5.7.41 — Build 41 (correção fail-safe do combate)

- Publicada na loja em 2026-12-07 ~16:00. IPA 8.136.919 bytes.
- Correção só no hook: todo retorno de erro vira zero (`failReturnZero`); `loadGame` tolera tabela ilegível; GOT resolvida com avidez antes de remendar; falhas contadas (`failCount`/`lastFailure`).
- **Teste (07/12 17:03): "Denovo crashou no primeiro golpe acertado".**
- **Telemetria (sessão 47EBEA74, 18 amostras + 4 travamentos, ~39 s):** o jogo sobreviveu ao primeiro golpe e jogou até o quadro 470. Quadro 47 repetiu 732 ms + 2.238 ms; segundo par no quadro 150. Só o log `.ips` distingue congelamento fechado à força de morte posterior.

## 0.5.7.42 — Build 42 (combate desligado de novo)

- Publicada na loja em 2026-12-07 ~17:37. IPA 8.136.926 bytes.
- Sem mudança de código em relação à 39/41, só o combate desligado.
- **Teste (07/12 18:54): "O desempenho piorou. A música tá rolando de fundo mas os outros sons não estão reproduzindo".**
- **Telemetria (sessão 1B84FEEA, 44 amostras + 26 travamentos, 104,6 s):** FPS mediano 8,88; `arm_avg` mediano 110,27 ms; tempo parado 29,7 s = 28,4%. Quadro 47 travou três vezes (757 + 2.010 + 5.010 ms).
- Causa dos efeitos mudos: o mapa apontava para `.ogg` e o AVAudioPlayer não decodifica OGG. Os efeitos nunca tocaram desde o build 37 — não era regressão da 42.

## 0.5.7.43 — Build 43 (som .m4a + log de crash na tela)

- Publicada na loja em 2026-12-07 ~20:35. IPA 8.058.793 bytes.
- Efeitos convertidos de `.ogg` para `.m4a` (AAC) antes de montar o IPA — os efeitos voltaram a tocar.
- **Log de crash na tela:** se o jogo fechar sozinho, na próxima abertura mostra "O jogo fechou sozinho" com o motivo (sinal capturado ou sessão sem saída limpa), botões "Fechar" e "Ver relatório". Crash não vai para a telemetria.
- Combate nativo continua **desligado**.
- **Teste (08/12 06:58):** sons dos golpes voltaram, ainda um pouquinho de lag no crítico, desempenho razoavelmente bom.
- **Telemetria (sessão principal 246A4C74, 62 amostras, 131,4 s — a mais longa até então):** FPS mediano 11,89; `arm_avg` mediano 75,26 ms; `arm_peak` máximo 3.405 ms (o menor de todos, zero acima de 4.000); 19 travamentos somando 14,6 s parado = 11,1% da sessão (menor tempo parado de todos). Quadro 47 ainda trava 2x (~0,6 s + ~2,2 s), mas sem a terceira trava de ~5 s da 42; depois do quadro 136 nenhuma trava passa de 700 ms. RAM 115→132 MiB, thermal 0. Sessão terminou normal, sem crash.
- **Veredito:** melhor em tempo parado e pico máximo, praticamente empatada com a 39 em FPS mediano. A tela do log de crash ainda não foi testada.

## 0.5.7.44 — Build 44 (Update 3: resto do combate nativo)

- Publicada na loja em 2026-12-08 ~13:58. IPA 8.076.373 bytes (SHA256 `ffb5138c…`).
- Update 3 integrado em `ios/oficial` (commits `bc9838a8` + `41af169d`): o que acontece logo depois do golpe — efeito, drop e XP — agora é código nativo, com flag própria `DESTINIA_NATIVE_COMBAT_U3`.
- Fase 6 continua **desligada**. Compostos (`checkMonsterBeaten`, `procMonster`, `dropItem`, `gainExpProc`) travados até o update 4.
- Testes: 231 casos / 108.665 verificações / 0 falhas; hook provado num Unicorn vivo com a `.so` real.
- Build: run #13 falhou (3 lambdas `[this]` sem uso no teste do U3), corrigido, run #14 passou em 08/12 08:03 (1m21s, artefato 7,56 MB).
- IPA recebido do PC do trabalho (Marcio mandou no chat) e publicado: upload commit `fba31d7`, source.json commit `3e95a7a`. Verificação fresca: link cru da 44 → 200, 8.076.373 bytes; da 43 → 200, 8.058.793 bytes.
- **Teste no iPhone: falta fazer.** 10 minutos, lutando com críticos, com cópia do save antes. Risco honesto: o teste vivo não prova que não crasha no iPhone, e a trava de ~2,2 s do crítico pode não sumir por inteiro porque o flash continua traduzido.
- **Superado:** em 2026-12-09 o Marcio escolheu testar a 47, a mais nova, em vez da 44.

## 0.5.7.45 — Build 45 (experimental: animação dos monstros)

- Publicada na loja em 2026-12-08. IPA 8.090.947 bytes, no GitHub.
- Correção da direção horizontal na animação dos monstros.
- Paridade ARM/nativa validada em 440 casos (mesma base de testes do update 4).
- Quem publicou não ficou registrado. **Teste no iPhone nunca foi feito.**

## 0.5.7.46 — Build 46 (experimental: telemetria e diagnóstico)

- Publicada na loja em 2026-12-09. IPA 8.092.692 bytes, no GitHub.
- Corrige a identificação da build na telemetria e adiciona pontos de diagnóstico para efeitos e carregamento de mapas.
- Quem publicou não ficou registrado. **Teste no iPhone nunca foi feito.**

## 0.5.7.47 — Build 47 (experimental: relatório de quadros lentos)

- Publicada na loja em 2026-12-09. IPA 8.094.239 bytes (SHA256 `623d875b…`).
- **Download no Google Drive, não no GitHub** — diferente das builds 43 a 46.
- Traz relatório de quadros lentos com tempos do jogo e da preparação da imagem, atrasos e pontos de diagnóstico dos engasgos.
- **Ressalva:** o envio detalhado desse relatório depende do servidor de telemetria atualizado, e o servidor atual (versão 1.0, de 07/12) só grava amostras comuns e travamentos — o relatório detalhado da 47 pode não chegar à planilha. O que aparecer na tela do jogo continua valendo: vale anotar ou mandar print.
- Quem publicou não ficou registrado. **É a mais nova na loja em 2026-12-10 (conferido hoje, sem build 48). Teste no iPhone: falta fazer.** 10 minutos, por cima da que está no iPhone, sem apagar, com cópia do save antes.

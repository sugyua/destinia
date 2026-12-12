# Destinia iOS — os 10 próximos updates

Data: 07/12/2026. Lista feita a partir do que NÃO deu para atualizar durante a noite
(ver `FASE8-CHECKLIST.md` e `FASES-NOTURNO.md`).

## O que não deu para atualizar durante a noite

- Integração do build 37 travada: 2 aprovações do GitHub expiraram sem resposta
  (criação dos PRs das Fases 2–5 e envio dos 4 commits da Fase 6).
  **RESOLVIDO em 07/12/2026, manhã, por ordem do Marcio ("compile e mande para
  a loja"):** as Fases 2, 3, 4, 5 e 7 foram integradas em `ios/oficial` (HEAD
  `471289f8`, PRs #29/#30 mergeados, F4/F5/F7 por push manual, bump 37 feito)
  e a Fase 6 foi enviada ao GitHub (`ios/f6-combate`, HEAD `d9ab761b`, 4
  commits) — desta vez todas as aprovações foram concedidas. Falta: colar o
  workflow b37 pelo navegador (arquivo local já corrigido com a flag
  `-DDESTINIA_NATIVE_SINGLE_MODE=1`), disparar o build 37 e publicar na
  loja como 0.5.7.37.
- Fase 6 pronta só no disco (combate, 201 vetores, 0 falhas), não enviada ao GitHub.
  **RESOLVIDO em 07/12/2026, manhã:** enviada (`ios/f6-combate`, HEAD `d9ab761b`).
- Nenhum teste no iPhone foi feito (build 36 nem testado ainda).
- Fase 8 provou que ainda não dá para tirar o tradutor.

## Os 10 próximos updates (em ordem)

1. **Build 37 na loja** — juntar som, save seguro, telas, efeitos e Multi desligado
   (Fases 2, 3, 4, 5 e 7), compilar e publicar na Sugyua Store como 0.5.7.37.
   **CONCLUÍDO em 07/12/2026 07:18:** build passou (run #6, 47793048807, 56 s,
   artefato 7,61 MB), publicado na loja como 0.5.7.37 (IPA 8.127.827 bytes,
   SHA256 28aca570..., link cru 200, source.json verificado). Falta Marcio
   testar 10 min no iPhone. O teste de 10 min do build 36 ainda não foi feito.
2. **Combate nativo ligado** — enviar a Fase 6 ao GitHub e ligar o hook do combate;
   medir se o pico de 2.324 ms no crítico cai.
   **EM ANDAMENTO (07/12/2026, manhã):** Fase 6 INTEGRADA em `ios/oficial`
   com o hook DESLIGADO e build 38 PUBLICADO na loja como 0.5.7.38 em 08:43
   (run #7, 47804423342, 1m6s, IPA 8.135.782 bytes, link cru 200).
   **CRASH NO TESTE (07/12/2026 12:17):** o build 38 trava ao abrir no iPhone
   (`NSException` `addObject:nil` em `SoundFileURL`, chamado de `playSound`) —
   causa: `setSoundsRoot` capturava referência de `std::string` temporário num
   bloco `dispatch_async`. **Correção pronta em `ios/oficial`** (commit
   `5f4c191`: cópia por valor antes do `dispatch_async` + guarda contra nil em
   `SoundFileURL`; bump 39 commit `cbcaf78`; workflow b39 pronto local,
   30/30 arquivos conferidos, combate continua DESLIGADO). **O teste do 38 foi
   SUBSTITUÍDO pelo teste do 39:** **build 39 PASSOU em 07/12/2026 (run #8,
   47854153061, 1m6s)** e foi **PUBLICADO na loja como 0.5.7.39 às 13:08**
   (IPA 8.136.057 bytes, SHA256 `bf9a85f1...`, link cru 200; commits
   `cfa0b61`/`e187ae80`). **Teste do 39 (07/12/2026 ~13:10–13:26, sessão curta
   de ~2 min, 51 amostras):** jogo abre, FPS mediano 12,18, mas a pior trava
   subiu para 5,5 s e foram 14 travamentos somando 25 s parado (detalhes em
   `ANALISE-B39.md`). **Build 40 (combate LIGADO) PUBLICADO:** Marcio
   aprovou em 13:41; bump 40 em `ios/oficial` (commit `582e7bcc`: `main.mm`
   "build 40" + telemetria `@40` nos 2 lugares); workflow b40 pronto local
   (0.5.7.40, `-DDESTINIA_NATIVE_COMBAT=1` só no clang++ do IPA, 27/27
   arquivos conferidos no HEAD `582e7bcc`). **Build 40 PASSOU em 07/12/2026
   (run #9, 47870838875, 1m1s; workflow commit `91f49f4`) e o IPA foi baixado
   e conferido (~13:56): 8.136.049 bytes, SHA256 `85302ffd...`, cópia local em
   `~/workspace/destinia-diagnostico/b40/` (renomeada `TCIProbe-iOS-unsigned.ipa`,
   pronta para conceder). **PUBLICADO na loja como 0.5.7.40 em 07/12/2026
   ~14:19** (IPA 8.136.049 bytes, SHA256 `85302ffd...`; upload `d3a62fa`,
   source.json `2778333` + destaque `05dcd41`; link cru 200 conferido).
   Falta Marcio testar 10 min no iPhone** (comparar dano/crítico com
   o original e medir o `arm_peak`).
   **Teste do 40 (~15:08): CRASH no primeiro hit** — quadro 47 travou e o
   jogo fechou sozinho. **Build 41 (correção) PUBLICADO:** Marcio aprovou
   em 15:23; correção enviada a `ios/oficial` (commit `ace3cb5`:
   `failReturnZero()` escreve R0=0 em todo erro, `loadGame` tolera
   `Game+0x4a70` ilegível, GOT resolvida com avidez, falhas contadas) + bump
   41 (commit `eba8299`); workflow b41 colado (commit `a2cf214`) e **build
   PASSOU em 07/12/2026 (run #10, 47891150759, 1m11s)**; IPA baixado e
   conferido (~15:52): 8.136.919 bytes, SHA256 `000eb9f5...`, cópia local em
   `~/workspace/destinia-diagnostico/b41/`. **PUBLICADO na loja como 0.5.7.41
   em 07/12/2026 ~16:00** (upload `eab3805`, source.json `8fdad0a` — versão e
   destaque no mesmo commit; link cru 200 conferido). **Teste do 41
   (~17:03): CRASH DE NOVO no primeiro golpe acertado** — a correção não
   segurou; segunda investigação em andamento em paralelo. **Build 42
   (combate DESLIGADO, volta a 39) EM ANDAMENTO:** Marcio aprovou em 17:05;
   bump 42 em `ios/oficial` (commit `589bb77`: `main.mm` "build 42" +
   telemetria `@42` nos 2 lugares); workflow b42 pronto local (0.5.7.42,
   `-DDESTINIA_NATIVE_COMBAT=1` removida do clang++ do IPA, 24/24 arquivos +
   9 PNGs conferidos no HEAD `589bb77`). Workflow b42 colado no navegador
   (commit `300ab6f`) e **build PASSOU (run #11, 47908485703, 1m10s)**; IPA
   baixado e conferido (~17:22): 8.136.926 bytes, SHA256 `1e72e551...`,
   cópia local em `~/workspace/destinia-diagnostico/b42/` (já renomeada
   `TCIProbe-iOS-unsigned.ipa`). **PUBLICADO na loja como 0.5.7.42 em
   07/12/2026 ~17:37** (upload `d013fa9`, source.json `c3eeeae` — versão e
   destaque no mesmo commit; link cru 200 conferido). **Teste do 42
   (~18:54): Marcio disse que o desempenho piorou e que a música toca mas
   os outros sons não reproduzem.** Investigação concluiu: desempenho
   piorou mesmo na sessão (FPS mediano 8,88; 26 travamentos, 29,7 s parado),
   mas o código é o mesmo da 39 (sem causa de código); efeitos mudos porque
   o AVAudioPlayer não decodifica OGG — nunca funcionou desde o build 37.
   **Build 43 (som .m4a + log de crash) EM ANDAMENTO:** Marcio aprovou em
   20:06; código enviado a `ios/oficial` (commit `21dad40`: CrashLog novo +
   `DestiniaSound.h` `.m4a` + `main.mm` "build 43" + telemetria `@43`,
   conferido por leitura de volta); workflow b43 colado no navegador
   (commit `4a27f0f`) e **build PASSOU (run #12, 47942463652, 1m28s)**; IPA
   baixado e conferido (~20:21): 8.058.793 bytes, SHA256 `1af35d87...`,
   cópia local em `~/workspace/destinia-diagnostico/b43/` (já renomeada
   `TCIProbe-iOS-unsigned.ipa`). **PUBLICADO na loja como 0.5.7.43 em
   07/12/2026 ~20:35** (upload `69a52a2`, source.json `a6cd92f` — versão e
   destaque no mesmo commit; link cru 200 conferido). **Teste do 43
   (08/12/2026 ~06:58): Marcio disse que os sons dos golpes voltaram,
   ainda tem um pouquinho de lag no crítico, mas o desempenho está
   razoavelmente bom.** Análise em `ANALISE-B43.md`: sessão principal
   246A4C74 (62 amostras, 131,4 s, quadros 5→1423), FPS mediano 11,89,
   arm_avg mediano 75,26 ms, arm_peak máximo 3.405 ms (menor de todos),
   19 travamentos somando 14,6 s parado (11,1%, menor tempo parado de
   todos); o quadro 47 ainda trava 2x (~0,6 s + ~2,2 s), mesmo par nos
   quadros 90 e 136, mas sem a terceira trava de ~5 s do 42. **Próximo
   passo recomendado: update 3 (resto do combate)** — ataca o caminho
   logo depois do golpe; depois Fase 4 (efeitos de tela, falta a prova
   por imagem no CI). O Marcio ainda não testou a tela do log de crash.
3. **Resto do combate** — `checkMonsterBeaten`, `procMonster`, efeitos de dano,
   morte do monstro com drop e XP.
   **PRONTO NO CÓDIGO em 07/12/2026 ~10:15, ENVIADO ao GitHub em 2026-12-07:**
   `checkMonsterBeaten`, `procMonster`, `dropItem`, `gainExpProc`/`getGainExp`/
   `getLvUpExp` + 8 folhas instaláveis no hook implementados em C++ nativo,
   hook DESLIGADO; teste de comparação 231 casos / 108.665 verificações /
   0 falhas. Ramo `ios/u3-resto-combate` (a partir de `ios/oficial` `aad02ee`),
   1 commit `48061be` com os 5 arquivos, conferido por leitura de volta.
   Integração só depois dos testes do build 38 no iPhone.
   Código em `~/workspace/destinia-diagnostico/u3-work/`.
   **INTEGRADO em `ios/oficial` em 2026-12-08 ~07:35 (relatório em
   `u3-work/RELATORIO-U3.md`):** commits `bc9838a8` (8 arquivos: núcleo,
   teste, hook endurecido, `elf_probe.cpp`, bumps 44) e `41af169d`
   (`test_vectors_u3.txt`), HEAD novo `41af169d`, 9 arquivos conferidos
   byte a byte por leitura de volta. Flag PRÓPRIA
   `DESTINIA_NATIVE_COMBAT_U3` (Fase 6 continua desligada); callbacks com
   padrão fail-safe do build 41; **hook provado num Unicorn vivo**
   (install na `.so` real, valores certos, cenário B do TB,
   `getNItemIdx` na tabela real); testes 231/108.665/0 (rerodado nos
   arquivos endurecidos) + F6 201/32.062/0 sem regressão. Workflow b44
   pronto só local (`u3-int-work/ios-device-diagnostics-b44.yml`, 529
   linhas, conferido contra o novo HEAD). **Build 44 gerado (run #14 passou 08:03); IPA recebido do PC do trabalho em 2026-12-08 13:52 (8.076.373 bytes, SHA256 ffb5138c…). Falta publicar como 0.5.7.44 (upload via navegador + source.json) → teste de 10 min no iPhone.**
4. **Monstros e IA nativos** — movimento, ataque e skills dos monstros e chefes.
   **PRONTO NO CÓDIGO em 07/12/2026 ~10:33, ENVIADO ao GitHub em 2026-12-07:**
   `Monster_setAction`, `Monster_procSkill`, `Monster_procNewAction`, 9 chefes
   (Diablo, Kaiser, Tamur, Defcan, Cave, Salamender, Magma, Baramos, Sires) +
   3 ações de rede, `moveMonster`, `setDir`/`isBeatable`/`setTarget`
   implementados em C++ nativo, hook DESLIGADO (flag própria
   `-DDESTINIA_NATIVE_MONSTERS=1`, nunca definida); teste de comparação 440
   casos / 32.576 verificações / 0 falhas (conferido de forma independente).
   Ramo `ios/u4-monstros-ia` (a partir de `ios/oficial` `aad02ee`), 4 commits
   `cf28743`/`5a2b639`/`008d11a`/`fe67de1`, conferidos por leitura de volta.
   Integração só depois dos testes do build 38 no iPhone. Código em
   `~/workspace/destinia-diagnostico/u4-work/`.
5. **Mapa, NPCs e missões nativos** — andar pelo mapa, falar com NPCs, completar missões.
   **PRONTO NO CÓDIGO em 07/12/2026 ~10:33, ENVIADO ao GitHub em 2026-12-07:**
   mapa `.mpd` (parse, colisão, câmera), NPCs (`NpcDef`, diálogo) e missões
   (`quest.gdt`, 6 tipos, conclusão) implementados em C++ nativo, hook
   DESLIGADO (só `mapCheck` e `setMapView` têm hook, com
   `-DDESTINIA_NATIVE_MAP=1`); teste de comparação 474 casos / 508
   verificações / 0 falhas (conferido de forma independente). Ramo
   `ios/u5-mapa-npcs` (a partir de `ios/oficial` `aad02ee`), 4 commits
   `f009aee`/`1e98dfa`/`8fab98d`/`6aef355`, conferidos por leitura de volta.
   Integração só depois dos testes do build 38 no iPhone. Código em
   `~/workspace/destinia-diagnostico/u5-work/`.
6. **Inventário, itens e drops nativos** — bolsa, equipamentos e o que cai dos monstros.
7. **Progressão nativa** — nível, XP, atributos e títulos.
8. **Gráficos restantes e fontes** — `Grp_*`/`Font_*` que faltam e decodificação
   `.wmb`/`.agd` (precisa descobrir o formato dos arquivos primeiro).
9. **Esqueleto do jogo nativo e fim do tradutor** — `GameCanvas`/`MMain`/menus
   reescritos e o Unicorn + `.so` removidos do app.
10. **Teste final** — campanha completa jogável, 16 FPS estáveis no menu, andando
    e lutando, zero travamentos em 10 minutos de combate com críticos, save
    antigo abrindo no novo e celular esquentando menos.

## Regras que valem para todos

- 16 FPS, 62,5 ms por quadro, nunca 30 ou 60.
- Mesmo dano, drop, XP e missões — o jogo não muda, só o motor.
- Save original preservado, com backup antes de qualquer mudança.
- Cada update só vale depois do teste de 10 minutos no iPhone.

# Update 3 — Resto do combate nativo INTEGRADO em `ios/oficial` (build 44 pronto para gerar)

**Data:** 2026-12-08 ~07:01–07:35. **Autorização:** Marcio, 2026-12-08 07:01 ("Sim, faz o update 3").
**Status: INTEGRADO e VERIFICADO no GitHub. Nenhum build disparado, nada publicado na loja.**
Falta só: Marcio aprovar gerar o build 44 → colar o workflow b44 no navegador → run → baixar o IPA → publicar.

## O que foi integrado (2 commits em `ios/oficial`)

HEAD anterior: `4a27f0f` (build 43). HEAD novo: **`41af169d`**.

- **`bc9838a8`** — "Update 3: resto do combate nativo + bump build 44 (hook U3 ligado, Fase 6 desligada)": 8 arquivos
  - Novos: `ios/TCIProbe/destinia_combat_u3.h` / `.cpp` (núcleo), `destinia_combat_u3_test.cpp` (teste), `destinia_combat_hook_u3.h` / `.cpp` (hook, **endurecido** — ver abaixo).
  - Patchados: `elf_probe.cpp` (922 → 948 linhas, 5 inserções), `main.mm` ("build 44"), `DestiniaCloudTelemetry.mm` (`@44` nos 2 lugares).
- **`41af169d`** — "Update 3: vetores de teste (231 casos) para o CI rodar o teste diferencial": `ios/TCIProbe/test_vectors_u3.txt` (849.650 bytes).
- **Verificação por leitura de volta: os 9 arquivos conferem byte a byte** (SHA de blob do GitHub = `git hash-object` local em todos os 9). `main.mm`: "build 44" ×1, "build 43" ×0. Telemetria: `@44` ×2, `@43`/`@42` ×0. `DestiniaSound.h` não mexido (continua `.m4a`). `elf_probe.cpp`: as 5 inserções presentes (include linha 4, membro linha 30, holder linha 193, bloco de instalação linhas 380–400, `game->nativeCombatU3=...` linha 720) e o bloco da Fase 6 intacto (linhas 373/719).

## Decisão crítica: flag PRÓPRIA para o Update 3

**O Update 3 NÃO usa a flag `DESTINIA_NATIVE_COMBAT` da Fase 6.** Definir aquela flag ligaria os dois hooks — inclusive o da Fase 6, que crashou nos builds 40/41. A integração criou a chave própria **`DESTINIA_NATIVE_COMBAT_U3`** (com fallback de ambiente `DESTINIA_FAST_COMBAT_U3`), para o U3 ligar com a Fase 6 desligada. Isso desvia das notas do ramo `ios/u3-resto-combate` (que assumiam a flag compartilhada). O workflow b44 define só `-DDESTINIA_NATIVE_COMBAT_U3=1` no clang++ do IPA; `-DDESTINIA_NATIVE_COMBAT=1` aparece só num comentário.

## Endurecimento aplicado (padrão fail-safe do build 41)

O Update 3, como veio do ramo u3, **não** seguia o padrão fail-safe do build 41 (`b41-work/CORRECAO-B41.md`). O hook foi endurecido antes de integrar (só `destinia_combat_hook_u3.h/.cpp` mudaram; o núcleo `destinia_combat_u3.*` está byte a byte igual ao payload):

- `failReturnZero()` novo: **todo retorno de erro dos 7 callbacks que devolvem em R0 agora escreve R0=0** (12 caminhos: getLvUpExp 1, getHeroSkillNum 1, getEquipIdx 1, isInterRect 2, Monster_isBeatable 2, getGainExp 3, getNItemIdx 2). `setAttackRect` é void e mantém só `fail()` (4 caminhos).
- `fail()` agora incrementa `failCount_` e guarda a última mensagem (`lastFail_[128]`); getters públicos `failCount()` / `lastFailure()`.
- `install()` resolve a **GOT com avidez antes de remendar** qualquer código; se falhar, devolve `false` com erro ("combate U3: nao resolveu ponteiros da GOT") e o jogo nem abre (falha visível, não silenciosa). A tabela `itemInfoData` continua preguiçosa (só no primeiro `getNItemIdx`), porque o conteúdo pode depender do `initGame`.
- Trade-off anotado: R0=0 em `getLvUpExp` significa 0 XP para subir — só ocorre numa falha de leitura de registrador, que na prática não acontece. Em `getNItemIdx`, R0=0 é o índice do primeiro item.
- Sintaxe conferida com os headers reais do Unicorn TCI (o stub mínimo de `f6-work/` só define R0/R1 e o hook U3 usa R2/R3/SP): hook passa com e sem a flag; `elf_probe.cpp` patchado passa nas 4 variantes de flag (sem flag, só U3, só F6, ambas).

## Prova do hook num Unicorn vivo — TUDO PASSOU

Teste real com os arquivos endurecidos e a `.so` real, no TCI (`unicorn-tci-test/build-uc`). Fonte e saída completa em `u3-int-work/live-test/` (`test_hook_u3_live.cpp`, `RESULTADO-U3-LIVE.txt`, exit 0, 0 falhas).

- **(a) `install()` na `.so` real: PASSOU.** Retorna `true`, `failCount=0`, erro vazio. As 8 entradas remendadas com `bx lr` (1º halfword `0x4770` lido de volta em todas). Nenhuma folha falhou na assinatura.
- **(b) Callback dispara e devolve o valor certo: PASSOU.** `getLvUpExp`: nível 10 → 504, 5 → 101, 0 → 24. `getGainExp`: (mon 10/herói 10) → 22, (30,10) → 122, (5,20) → 2, (0,0) → 2. Todos iguais a `test_vectors_u3.txt`. `calls==1`, `failCount==0` em cada caso.
- **(c) Cenário B (regra do TB): PASSOU** (2 variantes). Executar a folha 1x antes do `install()` → o TB velho vence e o hook é ignorado silenciosamente para sempre. Provado de novo para o U3 — por isso o `install()` tem que rodar antes de qualquer execução do jogo, como está em `elf_probe.cpp` (antes do `initGame`).
- **(d) `getNItemIdx` com a tabela `itemInfoData` real: PASSOU.** (2,2) → 3, (24,2) → 6, (7,0) → 0. Prova que `loadItemInfo` lê a tabela do guest no endereço resolvido pela GOT (não um valor fixo) e que o cache sobrevive a chamadas repetidas. A leitura da tabela termina antes do fim da `.bss` — sem estouro de segmento.

**Portão cumprido: pode ligar o hook no build 44.** Ressalva de ordem: qualquer reordenação futura que execute código do jogo antes do `install()` do U3 reintroduz o problema do TB sem nenhum erro visível.

## Testes rodados

| Teste | Resultado |
|---|---|
| U3 com vetores (231 casos) | **108.665 verificações, 0 falhas** (rerodado sobre os arquivos endurecidos) |
| U3 embutidos | 25 verificações, 0 falhas |
| F6 rerodado com vetores (sem regressão) | 201 casos, 32.062 verificações, 0 falhas |
| Sintaxe `-Wall -Wextra -Werror` (hook U3, stub estendido F7) | passa nos 4 casos |
| Sintaxe `elf_probe.cpp` patchado | passa nas 4 variantes de flag |
| Hook vivo no TCI (a)–(d) | tudo passou (acima) |

Objective-C++ não compila neste Linux — a compilação real é o CI; o workflow b44 compila tudo com `-Wall -Wextra -Werror`.

## Workflow b44 — pronto (só local)

`u3-int-work/ios-device-diagnostics-b44.yml` (529 linhas, YAML válido), a partir do b43 commitado (524 linhas — o "482" do relatório b43 era erro de contagem). Diff contra b43: **só as mudanças pretendidas** — cabeçalho reescrito (build 44); `destinia_combat_u3.cpp` + `destinia_combat_hook_u3.cpp` nas duas linhas clang++ (host test e IPA); `-DDESTINIA_NATIVE_COMBAT_U3=1` no clang++ do IPA (Fase 6 continua sem a flag); teste do U3 no CI **com os vetores** (`/tmp/destinia-combat-u3-test ios/TCIProbe/test_vectors_u3.txt`, 3 TUs — compilar só o teste sozinho falha no link); versão 0.5.7.44, CFBundleVersion 44. `-DDESTINIA_NATIVE_SINGLE_MODE=1` mantido; conversão OGG→M4A (ffmpeg) intacta.

**Conferido contra o NOVO HEAD (`41af169d`):** todos os 27 arquivos `ios/TCIProbe/*` referenciados existem (incluindo os 3 novos do U3 + `test_vectors_u3.txt`), os 9 PNGs de `ios/AppIcons/` existem, `ios/tools/audit_game_source.py` existe. `ios/unicorn-poc` não existe como caminho, mas já estava no b43 — é só um filtro de trigger do workflow, inofensivo. O cabeçalho do b44 diz que o hook "foi provado num Unicorn vivo" — agora é verdade (prova acima).

## Run #13 falhou — correção do teste do U3 (2026-12-08 ~08:05)

- **Run #13** (https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/48040384168, 2026-12-08 07:31, 51 s) **FALHOU** no passo "Test diagnostic report buffer and frame pacing": 3 erros de compilação em `ios/TCIProbe/destinia_combat_u3_test.cpp` com `-Werror` — `lambda capture 'this' is not used [-Werror,-Wunused-lambda-capture]` nas linhas 195 (`monsterSetAction`), 204 (`monsterProcNewAction`) e 211 (`monsterProcSkill`). Os testes anteriores do passo passaram; o teste do U3 nem rodou; sem artefato. O workflow b44 está certo — o problema é só o código de teste.
- **Confirmação:** os 3 corpos usam só `mon` (e `(void)` nos parâmetros) — nenhum usa `this` nem `g`. Os outros 6 lambdas `[this]` do mesmo arquivo (linhas 200, 222, 249, 262, 266, 270) usam `g->...` de verdade — por isso o clang não os sinalizou.
- **Correção, commit `03c4816`** ("Build 44: corrige captura this nao usada no teste do U3", HEAD de `ios/oficial` `f10e058` → `03c4816`): só `[this]` → `[]` nas 3 linhas, nenhum outro arquivo. Conferido byte a byte por leitura de volta (blob do GitHub `7bcf4500db7713e6c947cde226fded46c59f8e0b` = `git hash-object` local).
- **Teste local rerodado** (g++ 13.3, `-std=c++17 -O2 -Wall -Wextra -Werror`, 3 TUs como no workflow): compila limpo; vetores **231 casos / 108.665 verificações / 0 falhas**; embutidos 25/0. Nota honesta: o g++ 13 local **não emite** `-Wunused-lambda-capture` (o aviso é do clang; no GCC só existe a partir do 14) — a prova real do aviso é o CI na run #14.
- **Pronto para a run #14** (passo do navegador, do agente principal). Loja intacta na 0.5.7.43; nada publicado.

## O que falta para o build 44

1. Marcio APROVOU gerar o build 44 com o update 3 ligado (2026-12-08 07:27). Workflow b44 colado (commit `f10e058`); run #13 falhou só no teste do U3 — corrigido no commit `03c4816` (ver seção acima). Falta disparar a **run #14**.
2. Agente principal: colar o workflow b44 no navegador (workflows não vão por API — 403), disparar o run no `Destinia_iOS_Builds`, baixar o IPA, conferir tamanho/SHA256, publicar na loja como 0.5.7.44.
3. Marcio testar no iPhone instalando por cima (com cópia do save antes): 10 minutos (2 min menu, 5 andando, 3 lutando com críticos). Comparar com o 43 (tempo parado 11,1%, FPS mediano 11,89).

## Risco honesto que resta

- **O teste vivo prova que o hook dispara e devolve os valores certos — não prova que o jogo não crasha no iPhone.** Os builds 40/41 também tinham o hook "certo" no papel e crasharam no primeiro golpe; a morte em si continua sem explicação (só o `.ips` distingue). O que mudou: os callbacks do U3 agora têm retorno seguro em erro, a GOT é resolvida com avidez, e o caminho nativo do U3 é o que vem logo depois do golpe — exatamente onde mora a trava do crítico. Mas **só o teste no iPhone prova**.
- Se o 44 crashar no primeiro golpe: o log de crash na tela (build 43) mostra o motivo na próxima abertura; desligar o U3 é só tirar a flag do workflow (o código antigo continua intacto na `.so`).
- As 8 folhas são puras e não chamam nada do update 4; os compostos (`checkMonsterBeaten`, `procMonster`, `dropItem`, `gainExpProc`, etc.) continuam travados por `DESTINIA_U3_ALLOW_COMPOSITE` até o Update 4. A trava de ~2,2 s do crítico pode não sumir por inteiro — o flash/efeito (`addEffData`, `mPaint`) continua traduzido; o U3 ataca o que vem logo depois do golpe (drop, XP, nº do efeito), não o flash em si.
- Dependências respeitadas: ordem de RNG e de chamadas entre updates 3 e 4; `checkQuestComplete` tipo 3 e `endupQuest` só ganham hook com o update 6; `mapCheck`/`mapMoveCheck2` são do update 5.

## Lições / notas de processo

- **Envio grande por API não cabe num argumento:** `push_files` com `--arguments-json` inline falha com "Argument list too long" acima de ~128 KB por argumento (limite do kernel por string). O caminho certo é `github push-files --owner/--repo/--branch/--message/--source-dir/--paths-file` (lê os arquivos do disco; o arquivo de paths é NUL-delimitado **e termina em NUL**). Foi assim que saíram os 2 commits (251 KB de código + 850 KB de vetores).
- O include em `destinia_combat_u3.h` (`"../f6-work/destinia_combat.h"` → `"destinia_combat.h"`) já estava corrigido no payload `u3-push/`.
- Nada mexido: main, ramos `ios/u4-monstros-ia`, `ios/u5-mapa-npcs`, `DestiniaSound.h`.

## Arquivos

- Relatório: `~/workspace/destinia-diagnostico/u3-work/RELATORIO-U3.md` (este arquivo).
- Trabalho: `~/workspace/destinia-diagnostico/u3-int-work/` (arquivos endurecidos, `elf_probe.cpp` patchado, bumps, workflow b44, `live-test/`, `push/`).
- Origem: `~/workspace/destinia-diagnostico/u3-work/` (ramo `ios/u3-resto-combate`, HEAD `48061be`) e `u3-push/` (payload verificado).

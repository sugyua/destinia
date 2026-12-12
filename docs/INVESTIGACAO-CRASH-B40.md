# Investigação — crash do Destinia build 40 no primeiro hit

Data: 2026-12-07 ~15:09. Marcio testou a 0.5.7.40 e disse: "O jogo crashou no primeiro hit".
Build 40 = primeiro teste com o hook do combate nativo LIGADO (Fase 6, -DDESTINIA_NATIVE_COMBAT=1,
run #9, commits 582e7bcc/91f49f4). Teste local passava (201 casos / 32.062 verificações / 0 falhas),
mas provava o C++ contra a desmontagem, não o hook ligado no jogo vivo.

## 1. Telemetria — planilha "Destinia Telemetria" (lida 15:09:20, releitura confirmou: nada mais chegou)

Sessão build 40: F0509BFC-E32B-462A-BE9D-7025D10915E8, batch B06B6C99-E133-4D94-9A02-3D190A1D002F.
Só 3 linhas no total (1 amostra + 2 travamentos). Nenhuma linha nova depois.

Amostra única (build 40):
- quadro 36, FPS 15,75, ui_fps 5,91, identical_frames 21, arm_avg_ms 1,72, arm_peak_ms 4,92,
  prep_ms 0,089, frame_avg_ms 61,45, frame_peak_ms 64,14, timer_late_peak_ms 1,64,
  guest_delay_ms 60, slow_total 0, thermal 0, RAM 116,6 MiB, uptime_s 140568,2653.
- Leitura: jogo no menu/parado (arm_avg de 1,72 ms é quase nada; 21 quadros idênticos).
  uptime_s é o uptime do aparelho desde o boot (140568 s = ~39 h), não o tempo da sessão.

Travamentos (build 40), os dois no quadro 47, phase 1 (Arm32):
- 644,79 ms, uptime 140569,606
- 2.139,89 ms, uptime 140571,1011

### Linha do tempo reconstruída
- uptime 140568,27: amostra do quadro 36 (menu).
- uptime ~140568,96: começa o quadro 47 (primeiro hit). 11 quadros em 0,7 s = ~15,7 FPS, ritmo normal.
- uptime 140569,61: vigia reporta o quadro 47 travado há 644,79 ms (severidade 1, limiar 500 ms).
- uptime 140571,10: vigia reporta o MESMO quadro 47 travado há 2.139,89 ms (severidade 2, limiar 2000 ms).
  O vigia só reporta uma vez por nível de severidade; os dois registros são o mesmo quadro
  parado cruzando dois limiares (ver stall_watchdog.h: severity 1 >= 500 ms, 2 >= 2000 ms,
  3 >= 5000 ms; phase 1 = Arm32, ou seja, a thread do jogo estava dentro do tradutor).
- Depois disso: silêncio total. Nenhuma amostra de severidade 3 (>= 5 s), nenhuma amostra de
  quadro. O processo morreu (ou foi fechado à força) entre 140571,10 e ~140573,96, ou seja,
  até ~2,9 s depois do segundo registro — ou ficou parado e foi suspenso ao trocar de app.

### Como o lote chegou ao servidor
- As amostras vivem SÓ na memória do app (nunca vão para o disco). O envio automático só
  dispara com 25 amostras e 60 s desde a última tentativa — não foi o caso (3 amostras, ~3 s).
- O único outro caminho é `flush`, chamado só em `applicationWillResignActive` (main.mm:1022):
  o app indo para o fundo (trocar de app, bloquear a tela, ligação). Ou seja: o processo
  estava VIVO depois do segundo travamento, tempo suficiente para o Marcio trocar de app
  (provavelmente para avisar no Muse) e o flush mandar o lote. O "crash" visto pelo Marcio
  foi, na telemetria, um TRAVAMENTO (hang) do quadro 47 que nunca se resolveu — não uma
  morte instantânea no instante do golpe. Se foi SIGSEGV de verdade depois, ou se o app
  ficou parado até ser fechado/morto pelo iOS, a telemetria não distingue: falta o log de
  crash do iPhone (Ajustes > Privacidade e Segurança > Análise e Melhorias > Dados de Análise).

### Comparação com o build 39 — o detalhe mais importante
- A sessão do build 39 também começou no quadro 36 e o primeiro par de travamentos também
  foi no quadro 47: 704 ms e depois 2.203 ms. Mesmo fluxo de teste do Marcio, mesmo primeiro
  golpe, mesmo quadro. No build 39 o jogo sobreviveu e continuou (51 amostras). No build 40
  morreu ali. A ÚNICA diferença no caminho do golpe entre 39 e 40 é o hook do combate nativo.
- Ou seja: o travamento de ~2,1 s do crítico continuou existindo no build 40 (o golpe crítico
  ainda custa ~2 s no tradutor, ou o hook não tirou esse custo), e dessa vez o quadro 47
  nunca terminou.

## 2. Código do hook — o que já foi verificado (cópias locais + ios/oficial via curl)
- Instalação (elf_probe.cpp ~364-376): com DESTINIA_NATIVE_COMBAT definido, NativeCombat::install
  roda na abertura do jogo; se falhasse, o jogo nem abriria (throw). O jogo abriu: install OK.
- install (destinia_combat_hook.cpp): escreve `bx lr` (0x4770) na entrada de heroHitProc (0x135f0),
  monsterHitProc (0x132b4) e monsterHitMonProc (0x13088), após conferir a assinatura Thumb
  (push {r4-r7,lr} + mov), e registra UC_HOOK_CODE em cada entrada. O objeto NativeCombat fica
  vivo em ActiveGame (elf_probe.cpp:694).
- onHeroHitProc: lê R0 (índice do monstro) e R1 (applyFlag); resolve ponteiros da GOT na primeira
  vez (lazy); lê Game/monstro/RNG da memória do convidado; roda heroHitProc nativo; devolve
  monstro/Game/efeitos/RNG por uc_mem_write; escreve R0 = retorno (0 erro, 1 acerto, 2 crítico).
- Caminhos de falha (resolve/load/store falhar): o callback retorna SEM escrever R0 — o convidado
  volta com R0 = índice do monstro (valor original do argumento), que pode ser 0..63, ou seja,
  um retorno inesperado (3..63) para quem espera 0/1/2.
- Matemática nativa: sem nenhum `while` (só `for` limitados); CombatRng::next é um passo de LCG
  sem laço; armDiv tem guarda contra divisor zero e INT32_MIN/-1. A conta nativa, sozinha,
  não tem como travar em laço infinito nem dividir por zero.
- main.mm (ios/oficial): NÃO menciona combate/flash — o flash do crítico é disparado pelo
  próprio código do convidado (ou pelo hook de tela nativo), não pelo main.mm.

## 3. Hipóteses (a confirmar com a análise do código — analista em andamento)
- H1 (mais provável pela telemetria): hang no quadro 47 — a thread do jogo ficou presa dentro
  do tradutor no primeiro golpe e nunca saiu; o processo morreu/foi fechado depois.
- H2: execução dupla por cache de tradução (TB) desatualizado — o patch `bx lr` via uc_mem_write
  pode não invalidar o TB em cache no Unicorn TCI, e o heroHitProc ORIGINAL rodaria depois do
  callback nativo (dano/RNG/efeitos aplicados duas vezes + o custo de ~2 s mantido).
- H3: retorno errado no caminho de falha (R0 = índice do monstro, 3..63) faz o convidado
  desviar para um caminho inesperado (tabela/switch) e travar ou pular para endereço ruim.
- H4: outro: a confirmar (GOT, convenção de chamada, monsterHitProc do contra-ataque, flash).

## 3b. Verificações feitas pelo coordenador (07/12/2026 ~15:15-15:25)
- `uc_mem_write` NÃO invalida TBs: conferido no fonte do unicorn-tci (uc.c) — a invalidação só
  existe via `uc_ctl` (UC_CTL_TB_REMOVE_CACHE / UC_CTL_TB_FLUSH), que o código do hook nunca
  chama (nenhum `uc_ctl` nos arquivos do combate). PORÉM o patch é escrito antes da primeira
  execução (install roda na abertura do jogo, antes do initGame e de qualquer quadro), e a
  tradução no QEMU/TCI é preguiçosa (TB gerado ao executar o PC pela primeira vez) — logo TB
  desatualizado para essas 3 entradas é IMPROVÁVEL. H2 fica enfraquecida, mas não descartada:
  não consegui terminar de ler como o UC_HOOK_CODE dispara dentro do interpretador TCI
  (o /tmp com o clone foi apagado pelo runtime após um alerta de segurança; NÃO re-clonar).
- O teste local NUNCA instalou o hook num Unicorn vivo: destinia_combat_test.cpp:362 chama
  `heroHitProc(...)` direto como função C++. O mecanismo (patch + UC_HOOK_CODE + callback +
  retorno por `bx lr`) nunca foi provado no host nem no aparelho antes do build 40.
- Bifurcação que a telemetria não distingue:
  (A) hook dispara e o nativo roda: dano/RNG/efeitos aplicados, R0 = 0/1/2 correto — o
  travamento estaria nos writes nativos ou na reação do convidado ao retorno correto;
  (B) hook NÃO dispara e só o patch vale: o convidado pula heroHitProc inteiro (`bx lr`
  imediato), R0 fica = índice do monstro, nenhum dano/RNG/efeito é aplicado, e quem chamou
  decide o caminho com um retorno falso (0..63);
  (C) hook dispara E o original também roda (TB velho): aplicação dupla + custo de ~2 s mantido.
  O stall de 2,14 s no build 40 é compatível com (B) — o original não rodou, mas o custo do
  crítico pode estar em outras funções — e com (C). Só um teste com o hook ligado num Unicorn
  vivo (ou o log do iPhone) distingue A de B/C.
- Arquivos do combate em f6-work são byte a byte idênticos aos de ios/oficial (conferido por
  diff): destinia_combat.cpp/.h e destinia_combat_hook.cpp/.h. elf_probe.cpp e
  arm_import_runtime.cpp diferem (cópias locais antigas); as versões lidas do GitHub valem.

## 4. Correção
PREPARADA — ver seção 7 abaixo e [CORRECAO-B41.md](sandbox://workspace/destinia-diagnostico/b41-work/CORRECAO-B41.md).
O que faltava para confirmar a causa (log `.ips` do iPhone) continua faltando — a correção
remove os defeitos provados, mas não prova que um deles foi o crash.

## 5. Análise do código (analista, 07/12/2026 ~15:18 — GitHub ios/oficial)

- Único chamador de `heroHitProc`: `checkMonsterBeaten` (`0x17572: bl #0x135f0`, LR=0x17576|1).
  Após o retorno: `str r0,[sp,#0x24]`; `cmp r0,#0` (0 = erro, volta ao loop); se `ret==2`:
  `strh #4 → Game+0x4862` (flag de crítico) e depois `getRandom(7)` + `bl addEffData`.
  NÃO existe flash nativo chamado pelo retorno 2 — o flash é o `mPaint` traduzido lendo a
  flag `Game+0x4862`. `main.mm` não menciona combate/flash.
- GOT verificada: 5 slots com relocação `R_ARM_RELATIVE`; base `0x10000000`, imagem mapeada
  `span = 0x8dfd4` (inclui `.bss`); `Game 0x77ee0`, `MMain 0x73dc0`, `SKILL_DATA 0x8df78`
  (91 bytes, termina 1 byte antes do fim do mapeamento), `ATTR_UP_DATA_T 0x44b64`,
  `netData 0x81bf4`. Assinaturas conferidas byte a byte contra a `.so` local.
- `install()` parcial: se o 2º/3º `uc_hook_add` falhar, o 1º já está remendado — refutado
  para o build 40 (o jogo abriu; falha em `install()` dá `throw` e o jogo nem abriria).
- O teste local cobre SÓ `destinia_combat.cpp` (aritmética). O hook inteiro nunca foi
  executado antes do iPhone, e o CI roda o teste SEM argumento (só vetores embutidos;
  os 201 casos diferenciais só rodaram localmente pelo autor, nunca no CI).
- Hipótese nº 1 do analista: o crash não está na execução do hook, e sim na SAÍDA dele —
  o hook devolveu ao guest um resultado/estado que o original não produziria naquelas
  entradas vivas (muito provavelmente pelo caminho de falha silenciosa, via a leitura
  da tabela `Game+0x4a70`, fabricando um acerto/crítico, ou por divergência do cálculo
  nativo em valores reais não cobertos pelos 201 vetores) e o código traduzido a jusante
  (`checkMonsterBeaten` → `addEffData` → flag `Game+0x4862=4` → flash no `mPaint`) falhou
  dentro do quadro 47. Evidência: os ~2,8 s de stall provam que o guest continuou
  executando código traduzido depois do hook retornar; o hook nativo leva microssegundos.
- Descartado: divisão por zero (`armDiv` guardado), laço infinito na matemática (só
  `for` limitados), segfault do host via `uc_mem_*` (só devolvem `false`), registradores
  callee-saved (só `R0` é escrito), `SKILL_DATA` fora do mapeamento (dentro, por 1 byte).

## 6. Hipóteses ordenadas (final)

1. **Falha silenciosa do hook fabricando crítico/acerto (MAIS PROVÁVEL — defeito provado
   no código).** Qualquer falha de `readReg`/`resolvePointers`/`loadGame`/`loadMonster`/
   `store*` voltava sem escrever `R0`; o chamador lia o índice do monstro como resultado.
   Com índice 2, fabricava um crítico: flag `Game+0x4862=4` + `addEffData` com dano nunca
   aplicado e RNG nunca avançado. O gatilho mais plausível é a leitura de `Game+0x4a70`
   (tabela que `heroHitProc` nunca usa) em `loadGame` — único ponteiro vivo-desconhecido
   do caminho do herói. O quadro 47 travou em Arm32 e nunca saiu, igual ao padrão do
   crítico do build 39 — mas dessa vez o estado estava inconsistente.
2. **Divergência do cálculo nativo em valores vivos não cobertos pelos 201 vetores.**
   Ex.: `atkKind >= 3` (divergência conhecida e deliberada — o original leria além de
   `ATTR_UP_DATA_T`, o nativo pula o loop). Muda o dano; poderia deixar o estado do
   convidado inconsistente e travar o caminho a jusante. Sem o `.ips`, não dá para
   separar da hipótese 1.
3. **Hook não dispara e só o patch vale (patch sem callback).** O convidado pularia
   `heroHitProc` inteiro (`bx lr` imediato), `R0` ficaria = índice do monstro, nenhum
   dano/RNG/efeito seria aplicado. Efeito parecido com a hipótese 1 (retorno fabricado),
   mas por outro mecanismo. Enfraquecida: o mecanismo `UC_HOOK_CODE + bx lr` é o mesmo
   dos hooks de gráficos já em produção — mas nunca foi provado especificamente para o
   combate num Unicorn vivo.
4. **Execução dupla por TB desatualizado (hook + original).** Enfraquecida: o patch é
   escrito antes da primeira execução (install antes do initGame/quadros) e a tradução
   é preguiçosa; `uc_mem_write` não invalida TBs (conferido no fonte do unicorn-tci),
   mas não deveria haver TB velho dessas entradas. Não descartada de todo — a mecânica
   do `UC_HOOK_CODE` dentro do interpretador TCI não foi totalmente verificada.
5. **Jetsam (morte por memória).** Descartada na prática: RAM 116,6 MiB na última amostra,
   sem crescimento anormal; sem `.ips` de jetsam não há como confirmar, mas nada aponta
   para isso.

## 7. Correção PREPARADA (local, NÃO enviada ao GitHub)

Ver [CORRECAO-B41.md](sandbox://workspace/destinia-diagnostico/b41-work/CORRECAO-B41.md).
Arquivos prontos em `~/workspace/destinia-diagnostico/b41-work/`:
- `destinia_combat_hook.cpp` (489 linhas) e `destinia_combat_hook.h` (117 linhas) corrigidos;
  `destinia_combat.cpp`/`.h` inalterados. Sintaxe conferida com `g++ -fsyntax-only`
  (stub Unicorn de `f6-work/`), com e sem `-DDESTINIA_NATIVE_COMBAT=1`.
- Mudanças (só elas; o `diff -u` confirma): (1) `failReturnZero()` — todo retorno de erro
  dos 3 callbacks escreve `R0=0` (valor de "erro/sem dano" do próprio contrato);
  (2) `loadGame()` tolera a tabela `Game+0x4a70` ilegível (zeros, como ponteiro nulo);
  (3) `install()` resolve a GOT com avidez, antes de remendar (falha na abertura, não
  no meio da luta); (4) falhas contadas (`failCount()`/`lastFailure()`).
- O QUE FALTA para confirmar a causa: o log de crash `.ips` do iPhone do Marcio
  (Ajustes > Privacidade e Segurança > Análise e Melhorias > Dados de Análise).
  Sem ele, a correção remove os únicos defeitos provados no caminho do golpe, mas não
  prova que um deles foi o crash. Follow-ups: plugar `failCount()` no relatório do app;
  CI rodando o teste COM `test_vectors.txt`; teste de host com o hook instalado num
  Unicorn vivo.

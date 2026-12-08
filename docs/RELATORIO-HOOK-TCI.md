# UC_HOOK_CODE no Unicorn TCI — o hook dispara?

Investigação de 2026-12-07 (build 41 crashou de novo no primeiro hit).
Pergunta: o callback do combate nativo executa, ou só o patch `bx lr` vale?

## Veredicto

**O hook DISPARA no TCI, na ordem em que o Destinia instala.**
Provado por teste real (não só leitura de código). A hipótese "o hook nunca
dispara" está **refutada** para a ordem de instalação do Destinia — o crash
do build 41 tem outra causa (o callback roda; o que ele faz lá dentro, ou
outra coisa no primeiro hit, é o próximo lugar a olhar).

## O teste (rodou aqui, Linux x86_64, TCI compilado do fork)

- Fonte: `~/workspace/destinia-diagnostico/unicorn-tci-test/test_hook_tci.c`
- Biblioteca: `unicorn-tci` clonado em
  `~/workspace/destinia-diagnostico/unicorn-tci/` (commit e3f075a, base
  unicorn 2.1.4 + QEMU 5.0.1, `-DUNICORN_INTERPRETER=on`), compilado só ARM
  em `unicorn-tci-test/build-uc/` (`libunicorn.so.2`, cmake confirmou
  `interpreter yes`).
- Guest Thumb: caller `movs r0,#7; bl func; b sentinela`, func
  `movs r0,#42; bx lr`; hook UC_HOOK_CODE na entrada da func, callback
  escreve R0=99. (Espelha o Destinia: `bl` de checkMonsterBeaten para
  heroHitProc, entrada remendada com `bx lr` 0x4770.)

Resultado (`./test_hook_tci`):

| Cenário | Resultado |
|---|---|
| A — ordem do Destinia: patch `bx lr` + hook ANTES de executar | callback=1, R0=99 — **hook disparou, corpo pulado** |
| B — executa 1x sem hook, depois patch + hook | callback=0, R0=42 — **TB velho venceu** |
| C — patch sozinho depois de 1 execução (sem hook) | R0=42 — **patch ignorado** |
| D — hook + início direto na entrada da função | callback=1, R0=99 — **hook disparou** |

## Achado nº 2 (provado, e perigoso): TB velho nunca é invalidado

`uc_mem_write` **não** invalida TBs já traduzidos e `uc_hook_add` **também
não** (`uc.c:952-1010` e `uc.c:1908-2032` — nenhum dos dois chama
`uc_invalidate_tb`; só `uc_hook_del` invalida, via `hooked_regions`,
`uc.c:2047-2055`). Depois que um endereço já foi traduzido, patch e hook
são silenciosamente ignorados até um `uc_ctl(UC_CTL_TB_FLUSH)` /
`UC_CTL_TB_REMOVE_CACHE` (`uc.c:2880-2920`).

No Destinia isso **não** se aplica ao combate: `install()` roda em
`elf_probe.cpp:369-377`, antes de `getMyCash`, `initGame` e qualquer quadro.
Antes dele só roda `runtime->install()` + `selfTest()` (linha 195), que só
chama stubs de import (strlen, memcpy, malloc, fopen… —
`arm_import_runtime.cpp:1935+`), nunca código do jogo. Nenhum TB de
heroHitProc existe antes do `install()`. Mas vale como regra para qualquer
outro hook/patch instalado depois do jogo já ter rodado.

## Como o hook funciona (leitura do código, com linhas)

- O hook **não** é checado em tempo de execução. Ele é embutido no TB na
  hora da **tradução**: `qemu/target/arm/translate.c:10947` (ARM) e
  `:11594` (Thumb) — `if (HOOK_EXISTS_BOUNDED(s->uc, UC_HOOK_CODE,
  s->pc_curr)) gen_uc_tracecode(...)`. Ou seja: vale o que existia no
  momento em que aquele endereço foi traduzido pela primeira vez.
- `gen_uc_tracecode` (`qemu/include/tcg/tcg-op.h:32-74`) emite uma chamada
  TCG para o callback (inlining direto via `uc_add_inline_hook` quando há
  1 só hook do tipo — `qemu/tcg/tcg.c:691-714`; senão o helper genérico
  `helper_uc_tracecode`, `uc.c:2104+`, que percorre a lista e confere os
  limites). No Destinia há 3 hooks UC_HOOK_CODE, então vai pelo helper
  genérico — funciona igual.
- O TCI executa a chamada: `qemu/tcg/tci.c:518` (`case INDEX_op_call`)
  chama o ponteiro do helper com os args nos registradores. Nada no TCI
  pula ou ignora essa op — helpers são o mecanismo normal do TCI.
- O `bl` termina o TB do chamador; a entrada da função começa um TB novo,
  então "meio de TB" não é problema aqui — e o teste A (via `bl`) prova.
- `hooked_regions_check` (`qemu/accel/tcg/translator.c:151`,
  `include/uc_priv.h:504-521`) só registra regiões para o `uc_hook_del`
  invalidar depois; não afeta o `uc_hook_add`.
- Nenhuma limitação TCI-específica encontrada neste fork que impeça o
  callback (o README só alerta que o TCI é menos testado que o JIT).

## O que isso implica para o crash do build 41

- A correção b41 (`failReturnZero` escreve R0=0) **só ajuda se o callback
  roda e falha**. O teste prova que o callback roda. Então, se o jogo
  trava no primeiro hit mesmo com a b41, as hipóteses vivas passam a ser:
  1. o callback roda e **trava lá dentro** (loop, leitura/escrita que
     nunca retorna, `uc_reg_write`/`uc_mem_read` em estado inesperado);
  2. o callback roda, **tem sucesso, mas devolve dados errados** (R0 com
     valor que o chamador interpreta mal — ex.: `loadGame` lendo lixo);
  3. o travamento **não está no hook** (o quadro 47 travou 2x antes do
     silêncio; o primeiro hit pode só ser o momento em que outra coisa
     quebra).
- O log `.ips` do iPhone continua sendo o dado decisivo.
- Nota: Marcio aprovou o build 42 com o combate desligado (volta a 39)
  enquanto isso se resolve — ver MEMORY.md atualizado em 2026-12-07 17:05.

## Para reproduzir

```
cd ~/workspace/destinia-diagnostico/unicorn-tci-test
gcc -I../unicorn-tci/unicorn-engine-sys-tci/include test_hook_tci.c \
    -L./build-uc -lunicorn -Wl,-rpath,$PWD/build-uc -o test_hook_tci
./test_hook_tci
```

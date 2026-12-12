# Correção preparada — Destinia build 41 (candidata, NÃO enviada ao GitHub)

Data: 2026-12-07 ~15:25. Motivo: build 40 (0.5.7.40, combate nativo ligado)
travou/crashou no primeiro hit no iPhone do Marcio.

## Arquivos (cópias completas, prontas para enviar a ios/oficial)

- `destinia_combat_hook.cpp` (489 linhas; original 454) — CORRIGIDO
- `destinia_combat_hook.h` (117 linhas; original 95) — CORRIGIDO
- `destinia_combat.cpp` / `destinia_combat.h` — INALTERADOS (cópias idênticas
  às de `f6-work/`, que são byte a byte iguais às de `ios/oficial`).

Conferência: `g++ -std=c++17 -fsyntax-only` com o stub Unicorn de `f6-work/`
passa, com e sem `-DDESTINIA_NATIVE_COMBAT=1`. O `diff -u` contra `f6-work/`
mostra SÓ as mudanças abaixo — nada mais mudou.

## O defeito concreto (provado no código, não é palpite)

Em `onHeroHitProc` / `onMonsterHitProc` / `onMonsterHitMonProc`
(`destinia_combat_hook.cpp`), TODOS os retornos de erro voltavam SEM escrever
`R0`. O convidado então voltava com `R0` = argumento original:

- `heroHitProc`: `R0` = índice do monstro (0..63). Quem chama é
  `checkMonsterBeaten` (`0x17572: bl #0x135f0`): `0x17576 str r0,[sp,#0x24]`,
  `cmp r0,#0` (0 = erro, volta ao loop), e se `R0==2` põe `Game+0x4862=4`
  (flag de crítico) e chama `addEffData` — com dano nunca aplicado, RNG nunca
  avançado e nenhuma fila de efeito escrita. Ou seja: **índice 2 fabricava um
  crítico; índice 1 fabricava um acerto; índice 3..63 era um retorno que o
  original nunca produz.**
- O único ponteiro vivo-desconhecido lido no caminho do herói era
  `Game+0x4a70` → tabela de skill do monstro: `loadGame` a lia em TODO golpe
  do herói, embora `heroHitProc` nunca a use (só `monsterHitProc` /
  `monsterHitMonProc` usam, em `monsterCritCheck` e no ramo monstro x
  monstro). Se esse ponteiro fosse não-nulo e não-mapeado, `loadGame`
  retornava `false` e caía no defeito acima.
- `fail()` só fazia `fprintf(stderr)` — a falha era invisível no relatório
  do app.
- Os ponteiros da GOT só eram resolvidos no primeiro golpe (lazy): uma
  falha ali só aparecia no meio da luta.

## O que muda (4 pontos, todos preservam o comportamento no caminho de sucesso)

1. **Falha segura — `failReturnZero()` (novo):** todo retorno de erro dos 3
   callbacks agora escreve `R0=0` antes de voltar. `R0=0` é o valor de
   "erro/sem dano" do próprio contrato: `heroHitProc` 0 = erro e
   `checkMonsterBeaten` volta ao loop; `monsterHitProc`/`monsterHitMonProc`
   0 = sem dano (o próprio `monsterApply` devolve `dmg > 0 ? 1 : 0`, e
   `monsterHitProc` devolve 0 quando `field498c != 0`). O golpe falhado vira
   um erro, não um crítico fabricado.
2. **Tabela `Game+0x4a70` tolerada em `loadGame()`:** se o ponteiro não puder
   ser lido, ou apontar para fora do mapeamento, a tabela fica zerada (o
   mesmo que ponteiro nulo, que já era tolerado) e o golpe continua, em vez
   de abortar. Não muda nada quando o ponteiro é válido.
3. **Resolve com avidez em `install()`:** os ponteiros da GOT são resolvidos
   ANTES de remendar qualquer código. Se a GOT não estiver legível, `install`
   falha e o jogo nem abre (falha visível na abertura, via `throw` em
   `elf_probe.cpp`) em vez de falhar no meio da luta. A chamada preguiçosa
   nos callbacks continua como reserva.
4. **Falhas contadas e visíveis:** `fail()` conta em `failCount_` e guarda a
   última mensagem em `lastFail_`; getters `failCount()` / `lastFailure()`.
   Falta plugar no relatório do app (main.mm) para aparecer na tela — isso
   é follow-up, não está neste patch.

Também corrigidos os comentários desatualizados no cabeçalho do hook
("ainda NAO define" — a flag está ligada desde o build 40). Os comentários
iguais em `elf_probe.cpp:358-363` continuam desatualizados; corrigir junto
quando enviar (1 linha, sem efeito no comportamento).

## O que esta correção NÃO prova

- Não está provado que o defeito acima FOI a causa do crash do build 40:
  a telemetria prova que o quadro 47 travou em Arm32 (644 ms e 2.139 ms,
  mesmo quadro cruzando dois limiares) e o processo morreu depois, e o
  build 39 sobreviveu ao mesmo par de travamentos no mesmo quadro — mas
  sem o log de crash do iPhone (`.ips`) não dá para saber se a morte foi
  dentro do callback, no `mPaint`/`addEffData` depois do retorno, ou se foi
  o app parado e fechado à força. O `.ips` é decisivo: PC na thread do
  interpretador dentro de `mPaint`/`addEffData` confirma morte no guest
  após a saída do hook; PC dentro de `onHeroHitProc`/`uc_mem_read` aponta
  execução do hook.
- O mecanismo do hook (patch + `UC_HOOK_CODE` + `bx lr`) nunca foi provado
  num Unicorn vivo: o teste local só chama `heroHitProc()` direto como C++
  e o CI roda o teste SEM argumento (só os vetores embutidos; os 201 casos
  diferenciais nunca rodaram no CI). Um teste de host que instala o hook
  num Unicorn vivo e faz o convidado dar um golpe é o gap real — propor
  como follow-up, não cabe neste patch.
- Divergência conhecida e deliberada NÃO mexida: `atkKind >= 3` (o original
  leria além de `ATTR_UP_DATA_T`; o nativo pula o loop). Muda o dano, não
  derruba — mas é um caminho vivo não coberto pelos vetores.

## Para enviar (quando o agente principal decidir — NÃO enviado)

1. Enviar `destinia_combat_hook.cpp` e `destinia_combat_hook.h` a
   `sugyua/destinia`, ramo `ios/oficial` (push_files, como o bump 40).
2. (Opcional, junto) corrigir o comentário desatualizado em
   `elf_probe.cpp:358-363`.
3. Bump 41 (`main.mm` "build 41" + telemetria `@41` nos 2 lugares) +
   workflow b41 (versão 0.5.7.41, CFBundleVersion 41, MESMA flag
   `-DDESTINIA_NATIVE_COMBAT=1` — o combate continua ligado, agora com a
   falha segura).
4. Build, publicar na loja como 0.5.7.41, e pedir o teste no iPhone:
   10 min com críticos, cópia do save antes. Se travar de novo, pedir o
   log `.ips` (Ajustes > Privacidade e Segurança > Análise e Melhorias >
   Dados de Análise) e o RELATORIO do app.
5. Follow-up separado: plugar `failCount()`/`lastFailure()` no relatório
   do app; fazer o CI rodar o teste COM `test_vectors.txt` (hoje roda sem
   argumento); escrever o teste de host com o hook instalado num Unicorn
   vivo.

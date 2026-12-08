# elf_probe — o que muda na integração do Update 3

**NÃO modificar nenhum arquivo fora de `u3-work/` nesta etapa.**
Este arquivo é só o roteiro da integração (a ser feita pelo agente
pai / no ramo do update 3, depois que o Marcio testar o build 38).
Nada aqui foi aplicado em `ios/oficial`, nenhum workflow foi editado,
nenhum build foi disparado.

## 0. Resumo

O Update 3 entrega 4 arquivos novos + 1 teste (local). A integração
no `elf_probe.cpp` segue **exatamente o padrão da Fase 6** (só 5
inserções). A diferença: o hook U3 instala **só as folhas puras**;
os compostos ficam travados até o Update 4 (ver §5).

## 1. Arquivos novos (copiar para `ios/TCIProbe/`)

| Arquivo local (`u3-work/`) | Destino | Vai p/ o repo? |
|---|---|---|
| `destinia_combat_u3.h` | `ios/TCIProbe/destinia_combat_u3.h` | sim |
| `destinia_combat_u3.cpp` | `ios/TCIProbe/destinia_combat_u3.cpp` | sim |
| `destinia_combat_hook_u3.h` | `ios/TCIProbe/destinia_combat_hook_u3.h` | sim |
| `destinia_combat_hook_u3.cpp` | `ios/TCIProbe/destinia_combat_hook_u3.cpp` | sim |
| `destinia_combat_u3_test.cpp` | — (fica local) | **não** |
| `test_vectors_u3.txt` | — (fica local) | **não** |
| `ref_model_u3.py`, `MAPA-U3.md`, este arquivo | — (fica local) | **não** |

**ATENÇÃO — o include muda na cópia.** Em `u3-work/`, o header tem:

```cpp
#include "../f6-work/destinia_combat.h"   // caminho local de trabalho
```

Em `ios/TCIProbe/`, o header da Fase 6 está no **mesmo diretório**,
então a linha tem que virar:

```cpp
#include "destinia_combat.h"              // ios/TCIProbe/
```

Os outros includes já estão certos p/ o destino
(`"destinia_combat_u3.h"`, `"destinia_combat_hook_u3.h"`,
`<unicorn/unicorn.h>`). **Conferir o nome exato antes de disparar o
build** — o build 35 falhou porque o workflow procurava
`deep-telemetry-test.cpp` e o arquivo se chamava
`deep_telemetry_test.cpp` (ver `~/AGENTS.md`).

## 2. As 5 inserções em `ios/TCIProbe/elf_probe.cpp`

Base: o `elf_probe.cpp` já remendado pela Fase 6 (que tem
`#include "destinia_combat_hook.h"`, o membro `nativeCombat` em
`ActiveGame`, o holder local, o bloco de ligação e o `move`).
As inserções U3 vão **logo depois** das correspondentes da Fase 6.

### 2.1 Include (perto da linha 3, depois do include da Fase 6)

```cpp
#include "destinia_combat_hook_u3.h"
```

### 2.2 Membro em `ActiveGame` (perto da linha 28)

```cpp
    std::unique_ptr<destinia::NativeCombatU3> nativeCombatU3;
```

### 2.3 Holder local (na função de setup, perto da linha 190, depois do holder da Fase 6)

```cpp
        std::unique_ptr<destinia::NativeCombatU3> nativeCombatU3;
```

### 2.4 Bloco de ligação (depois do bloco da Fase 6, linhas ~300–320)

```cpp
#if defined(DESTINIA_NATIVE_COMBAT)
            // Update 3: folhas puras do resto do combate
            // (getLvUpExp, getHeroSkillNum, getEquipIdx, isInterRect,
            // Monster_isBeatable, setAttackRect, getGainExp,
            // getNItemIdx). Os compostos (checkMonsterBeaten,
            // procMonster, dropItem, gainExpProc, ...) NAO sao
            // instalados aqui — ver destinia_combat_hook_u3.h e §5
            // abaixo. Mesma chave da Fase 6: DESLIGADO no build do
            // iPhone ate o teste no iPhone provar igualdade com o
            // original; o workflow ainda NAO define
            // DESTINIA_NATIVE_COMBAT.
            const bool nativeCombatU3Enabled=true;
#else
            const bool nativeCombatU3Enabled=
                std::getenv("DESTINIA_FAST_COMBAT")!=nullptr;
#endif
            if (nativeCombatU3Enabled) {
                nativeCombatU3=std::make_unique<destinia::NativeCombatU3>(uc);
                if (!nativeCombatU3->install(
                        static_cast<uint32_t>(base),runtimeError)) {
                    throw std::runtime_error(
                        "Falha no combate nativo (update 3): "+runtimeError);
                }
            }
```

**Ordem:** instalar o U3 **depois** da Fase 6. Os dois hooks remendam
endereços disjuntos (não há sobreposição de entradas), então a ordem
não muda o comportamento — é só clareza. Os dois usam o mesmo
`uc_engine` e o mesmo `imageBase`; não há conflito.

### 2.5 Move (no bloco `retainGame`, perto da linha 616)

```cpp
            game->nativeCombatU3=std::move(nativeCombatU3);
```

## 3. Workflow (`ios-device-diagnostics.yml`)

### 3.1 Compilar o Update 3 no teste do host (macOS)

No passo "Regression test original Destinia ARM32 loader on macOS",
na linha do `clang++ -std=c++17 -O2`, depois de
`ios/TCIProbe/destinia_combat_hook.cpp` acrescentar:

```sh
            ios/TCIProbe/destinia_combat_u3.cpp \
            ios/TCIProbe/destinia_combat_hook_u3.cpp \
```

### 3.2 Compilar o Update 3 no build do dispositivo (IPA)

No passo "Build TCIProbe IPA", na linha do `xcrun --sdk iphoneos
clang++`, depois de `ios/TCIProbe/destinia_combat_hook.cpp`
acrescentar as mesmas 2 linhas.

Nenhum framework novo é preciso. Nenhum arquivo precisa ser copiado
para dentro do IPA.

### 3.3 (Opcional, recomendado) Rodar o teste de comparação no CI

No passo "Test diagnostic report buffer and frame pacing", depois das
linhas dos outros testes, acrescentar:

```sh
          clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_combat_u3_test.cpp ios/TCIProbe/destinia_combat_u3.cpp ios/TCIProbe/destinia_combat.cpp -o /tmp/destinia-combat-u3-test
          /tmp/destinia-combat-u3-test ios/TCIProbe/test_vectors_u3.txt
```

**Nota:** o teste precisa de `test_vectors_u3.txt` (231 casos,
gerado por `ref_model_u3.py`). Se o arquivo não for enviado ao repo,
o teste ainda roda sem argumento (vetores embutidos, se houver) — mas
o diferencial completo (231 casos, 108.665 verificações) só roda com
o arquivo. Ele já foi rodado localmente com **0 falhas**. Decidir na
integração se o arquivo vai p/ o repo (como a Fase 6 fez com
`test_vectors.txt`, que NÃO foi enviado).

## 4. NÃO ligar neste build

- O workflow **NÃO** deve definir `-DDESTINIA_NATIVE_COMBAT=1`.
  O hook fica desligado por padrão; só liga com a variável de ambiente
  `DESTINIA_FAST_COMBAT` (teste) ou com a flag de compilação, depois
  que o teste no iPhone provar igualdade com o original.
- O workflow **NUNCA** deve definir `-DDESTINIA_U3_ALLOW_COMPOSITE`.
  Se definir, o build **falha de propósito** com:
  `#error "Compostos do Update 3 travados: exigem as funcoes de
  fronteira do Update 4"`. É a trava, não um bug.

## 5. O que o hook U3 faz (e o que NÃO faz)

### 5.1 Faz — as 8 folhas puras

Quando ligado (`DESTINIA_NATIVE_COMBAT=1` ou `DESTINIA_FAST_COMBAT`),
o `install()` remenda a entrada de cada folha com `bx lr` (depois de
verificar 4 halfwords da assinatura Thumb + o literal, quando a função
tem um) e instala um callback Unicorn que calcula o retorno em C++:

| Folha | Entrada | O que o callback lê |
|---|---|---|
| `getLvUpExp` | 0x24428 | `r0` (nível) |
| `getHeroSkillNum` | 0x11b14 | `r0` (nível) |
| `getEquipIdx` | 0x23c40 | `r0..r3` |
| `isInterRect` | 0x11e40 | 2 retângulos de 16 B (`r0`, `r1`) |
| `Monster_isBeatable` | 0x3d868 | `mon+0x0a`, `mon+0x3c` |
| `setAttackRect` | 0x119dc | `r0`, `r1`, `r2`, `r3`, `[sp]` (flip), `[sp+4]` (widen) |
| `getGainExp` | 0x123f0 | `mon+0x10`, `Game+0x48fa` (via GOT 0x44278) |
| `getNItemIdx` | 0x23ee8 | `r0`, `r1` + tabela `itemInfoData` (via GOT 0x44224, com cache) |

`mapCheck` (0x15008) é folha pura mas **não** está instalado: lê o mapa
vivo via GOT 0x44344 e o layout do struct do mapa ainda não foi
verificado contra o jogo rodando. O C++ (`u3MapCheck`) já está pronto
e testado; falta só a ligação do hook (ver `MAPA-U3.md` §2.9).

### 5.2 NÃO faz — os compostos (travados)

`checkMonsterBeaten` (0x17470), `procMonster` (0x18580), `dropItem`
(0x16b7c), `gainExpProc` (0x17adc), `checkQuestMonster` (0x178a0),
`Mon_initMonster` (0x1740c), `addInfoMsg` (0x17844) e `addGetNickMsg`
(0x17a98) **não** são instalados. Motivo: eles chamam funções do
Update 4 (`Monster_setAction` 0x3d78c, `Monster_setTarget` 0x3d8ec,
`Monster_procNewAction` 0x3f5d8, `Monster_procSkill` 0x3f105) e/ou
funções de string do convidado (`getEquipName`, `formatEquipDropName`,
...). Instalar um composto antes do Update 4 mudaria o jogo (o monstro
não agiria / o drop não teria nome).

### 5.3 O que destrava os compostos (Update 4)

Para ligar os compostos, o Update 4 precisa entregar, nesta ordem:

1. **As 4 funções de IA nativas** (`Monster_setAction`,
   `Monster_setTarget`, `Monster_procNewAction`, `Monster_procSkill`)
   com o mesmo padrão (C++ puro + teste de comparação + hook).
   `setAction` e `setTarget` já estão **mapeados por completo**
   (ver `MAPA-U3.md` §9.1/§9.2): `setAction(mon,action,param)` faz
   `mon+0x34=action`, `mon+0x48=param`; `setTarget(mon)` faz
   `mon+0x42=heroX`, `mon+0x44=heroY`. O Update 4 só precisa
   transcrever isso — não precisa remapear.
2. **O mecanismo de "chamar o original de volta"** p/ as funções de
   string do convidado (`getEquipName`, `formatEquipDropName`, ...):
   o hook U3 não faz emulação aninhada (mesma regra da Fase 6).
   O Update 4 precisa decidir como o código nativo obtém esses nomes
   (chamar o original via `uc_emu_start` aninhado, ou ler as tabelas
   de string direto da memória do convidado).
3. **Os bosses / ação especial** (`monsterSpecialAction`): o corpo que
   decide se a ação trata o monstro (spawn de retângulos na tabela
   `Game+0x2c84`).
4. Só então: trocar o `#error` dentro de
   `#ifdef DESTINIA_U3_ALLOW_COMPOSITE` pelos callbacks dos compostos
   (carregar o estado completo, chamar a função nativa com um
   `U3GuestCalls` ligado ao original, devolver o estado) e definir
   a macro no build de teste.

## 6. Verificação antes do build (checklist)

- [ ] Os 4 arquivos estão em `ios/TCIProbe/` com os nomes exatos
      (`destinia_combat_u3.h/.cpp`, `destinia_combat_hook_u3.h/.cpp`).
- [ ] O include em `destinia_combat_u3.h` é `"destinia_combat.h"`
      (não `"../f6-work/destinia_combat.h"`).
- [ ] As 5 inserções no `elf_probe.cpp` estão presentes (include,
      membro, holder, bloco de ligação, move) e o diff é aditivo.
- [ ] O workflow tem as 2 linhas novas nos 2 passos clang++
      (host e IPA).
- [ ] O workflow **NÃO** define `-DDESTINIA_NATIVE_COMBAT=1` nem
      `-DDESTINIA_U3_ALLOW_COMPOSITE`.
- [ ] `g++ -fsyntax-only` passa com o stub do Unicorn, com e sem
      `-DDESTINIA_NATIVE_COMBAT=1` (já verificado localmente).
- [ ] `git diff --check` limpo.
- [ ] O teste U3 passa local (231 casos, 0 falhas) e o teste F6
      continua passando (201 casos, 0 falhas).

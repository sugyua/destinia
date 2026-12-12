# Fase 6 — o que falta colar no workflow na integração (build 37+)

O ramo `ios/f6-combate` já tem o código, mas o workflow do build 36
(`ios-device-diagnostics.yml`) NÃO inclui os arquivos novos. Sem estas
linhas o build QUEBRA (o `elf_probe.cpp` remendado referencia
`destinia::NativeCombat`, que vive nos arquivos novos). Colar junto com o
workflow da integração — NÃO dá para enviar workflow pela API (403).

## 1. Compilar o combate nativo no teste do host (macOS)

No passo "Regression test original Destinia ARM32 loader on macOS", na
linha do `clang++ -std=c++17 -O2`, depois de
`ios/TCIProbe/arm_import_runtime.cpp` acrescentar:

```sh
            ios/TCIProbe/destinia_combat.cpp \
            ios/TCIProbe/destinia_combat_hook.cpp \
```

## 2. Compilar o combate nativo no build do dispositivo (IPA)

No passo "Build TCIProbe IPA", na linha do `xcrun --sdk iphoneos
clang++`, depois de `ios/TCIProbe/arm_import_runtime.cpp` acrescentar as
mesmas 2 linhas:

```sh
            ios/TCIProbe/destinia_combat.cpp \
            ios/TCIProbe/destinia_combat_hook.cpp \
```

Nenhum framework novo é preciso. Nenhum arquivo precisa ser copiado
para dentro do IPA.

## 3. (Opcional, recomendado) Rodar o teste de comparação no CI

No passo "Test diagnostic report buffer and frame pacing", depois das
linhas dos outros testes, acrescentar:

```sh
          clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_combat_test.cpp ios/TCIProbe/destinia_combat.cpp -o /tmp/destinia-combat-test
          /tmp/destinia-combat-test
```

Sem argumento, o teste roda os 71 vetores embutidos (RNG, getHitRate,
getMonsterAtkRanNum). O diferencial completo (201 casos, 32.062
verificações) precisa do arquivo `test_vectors.txt`, que NÃO foi para o
repo (214 KB gerado pelo modelo Python em
`~/workspace/destinia-diagnostico/f6-work/ref_model.py`); ele já foi
rodado localmente com 0 falhas (ver FASES-NOTURNO.md, Fase 6).

## 4. NÃO ligar o hook neste build

O workflow NÃO deve definir `-DDESTINIA_NATIVE_COMBAT=1`. O hook fica
desligado por padrão; só liga com a variável de ambiente
`DESTINIA_FAST_COMBAT` (teste) ou com a flag de compilação, depois que o
teste no iPhone provar igualdade de dano/crítico com o original. Ligar
sem a prova seria trocar sem conferir.

# Update 4 — o que falta colar no workflow na integração (build 39+)

O ramo `ios/u4-monstros-ia` (a criar) já tem o código, mas o workflow do
build 38 (`ios-device-diagnostics.yml`) NÃO inclui os arquivos novos. Sem
estas linhas o build QUEBRA (o `elf_probe.cpp` remendado referencia
`destinia::NativeMonsters`, que vive nos arquivos novos). Colar junto com
o workflow da integração — NÃO dá para enviar workflow pela API (403).

## 1. Compilar os monstros nativos no teste do host (macOS)

No passo "Regression test original Destinia ARM32 loader on macOS", na
linha do `clang++ -std=c++17 -O2`, depois de
`ios/TCIProbe/arm_import_runtime.cpp` acrescentar:

```sh
            ios/TCIProbe/destinia_monsters.cpp \
            ios/TCIProbe/destinia_monsters_hook.cpp \
```

## 2. Compilar os monstros nativos no build do dispositivo (IPA)

No passo "Build TCIProbe IPA", na linha do `xcrun --sdk iphoneos
clang++`, depois de `ios/TCIProbe/arm_import_runtime.cpp` acrescentar as
mesmas 2 linhas:

```sh
            ios/TCIProbe/destinia_monsters.cpp \
            ios/TCIProbe/destinia_monsters_hook.cpp \
```

Nenhum framework novo é preciso. Nenhum arquivo precisa ser copiado
para dentro do IPA.

## 3. (Opcional, recomendado) Rodar o teste novo no CI

No passo "Test diagnostic report buffer and frame pacing", depois das
linhas dos outros testes, acrescentar:

```sh
          clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_monsters_test.cpp ios/TCIProbe/destinia_monsters.cpp -o /tmp/destinia-monsters-test
          /tmp/destinia-monsters-test
```

Sem argumento, o teste roda só os vetores embutidos do RNG (4 seeds,
36 verificações). Os vetores reais de IA já existem e passaram local:
`test_vectors_u4.txt` (440 casos, 32.576 verificações, 0 falhas — ver
u4-work/), mas o arquivo NÃO vai para o repo; ele já foi rodado
localmente (ver u4-work/, relatório do preparador).

## 4. NÃO ligar o hook neste build

O workflow NÃO deve definir `-DDESTINIA_NATIVE_MONSTERS=1`. O hook fica
desligado por padrão; só liga com a variável de ambiente
`DESTINIA_FAST_MONSTERS` (teste) ou com a flag de compilação, depois que
o teste no iPhone provar igualdade de comportamento com o original. Os
corpos das funções de IA já estão implementados e o teste de comparação
local passa (440 casos, 0 falhas) — falta só a prova no iPhone.

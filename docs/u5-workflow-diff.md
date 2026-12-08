# Update 5 — o que falta colar no workflow na integração (build 39+)

O ramo `ios/u5-mapa-npcs` já tem o código, mas o workflow do build 38
(`ios-device-diagnostics.yml`) NÃO inclui os arquivos novos. Sem estas
linhas o build QUEBRA (o `elf_probe.cpp` remendado referencia
`destinia::NativeMap`, que vive nos arquivos novos). Colar junto com o
workflow da integração — NÃO dá para enviar workflow pela API (403).

## 1. Compilar o mapa nativo no teste do host (macOS)

No passo "Regression test original Destinia ARM32 loader on macOS", na
linha do `clang++ -std=c++17 -O2`, depois de
`ios/TCIProbe/arm_import_runtime.cpp` acrescentar:

```sh
            ios/TCIProbe/destinia_map.cpp \
            ios/TCIProbe/destinia_map_hook.cpp \
```

## 2. Compilar o mapa nativo no build do dispositivo (IPA)

No passo "Build TCIProbe IPA", na linha do `xcrun --sdk iphoneos
clang++`, depois de `ios/TCIProbe/arm_import_runtime.cpp` acrescentar as
mesmas 2 linhas:

```sh
            ios/TCIProbe/destinia_map.cpp \
            ios/TCIProbe/destinia_map_hook.cpp \
```

Nenhum framework novo é preciso. Nenhum arquivo precisa ser copiado
para dentro do IPA.

## 3. (Opcional, recomendado) Rodar o teste de comparação no CI

No passo "Test diagnostic report buffer and frame pacing", depois das
linhas dos outros testes, acrescentar:

```sh
          clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_map_test.cpp ios/TCIProbe/destinia_map.cpp -o /tmp/destinia-map-test
          /tmp/destinia-map-test
```

Sem argumento, o teste roda os 30 vetores embutidos (mapCheck, setMapView,
tabelas de tile, parse de .mpd, parse de quest.gdt, conclusão de missão,
passos de monstro/item, títulos, npc.gdt, createOneNPC). O diferencial
completo (474 casos, 508 verificações) precisa do arquivo
`test_vectors_map.txt`, que NÃO foi para o repo (gerado pelo modelo
Python em `~/workspace/destinia-diagnostico/u5-work/ref_model_map.py`);
ele já foi rodado localmente com 0 falhas.

## 4. NÃO ligar o hook neste build

O workflow NÃO deve definir `-DDESTINIA_NATIVE_MAP=1`. O hook fica
desligado por padrão; só liga com a variável de ambiente
`DESTINIA_FAST_MAP` (teste) ou com a flag de compilação, depois que o
teste no iPhone provar igualdade de colisão/câmera com o original. Ligar
sem a prova seria trocar sem conferir.

## 5. Ordem de integração

O update 5 só compila e roda junto com a Fase 6 (o `elf_probe.cpp`
remendado aqui parte do `ios/oficial` do build 38, que já inclui o
combate nativo). Os updates 3, 4, 6 e 7 são independentes deste, mas
`checkQuestComplete` (tipo 3) e `endupQuest` só ganham hook quando o
update 6 (inventário/XP) existir nativo — até lá, essas funções seguem
no tradutor.

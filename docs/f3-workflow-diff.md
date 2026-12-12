# Fase 3 — o que falta colar no workflow na integração (build 36/37)

O ramo `ios/f3-save` já tem o código, mas o workflow do build 35
(`ios-device-diagnostics.yml`, cópia em
`ios-device-diagnostics-b35-github.yml`) NÃO compila o gerenciador
novo. Sem a linha abaixo o build compila sem save seguro (o jogo
segue com fopen/fwrite direto, como o build 35). Colar junto com o
workflow da integração — NÃO dá para enviar workflow pela API (403).

## 1. Compilar o gerenciador de save seguro

No passo "Build TCIProbe IPA", na linha do
`xcrun --sdk iphoneos clang++`, depois de
`ios/TCIProbe/arm_import_runtime.cpp` acrescentar:

```
ios/TCIProbe/DestiniaSafeSave.cpp
```

Nenhum framework novo é preciso: o arquivo é C++17 puro (só
`<filesystem>`, `<fstream>`, `<mutex>` — tudo na libc++ do iOS 15).
Nenhum arquivo novo precisa ser copiado para dentro do IPA (não há
sons nem dados novos; backups e registro de integridade são criados
em runtime dentro de `Documents/Destinia/.destinia-backups/`).

## 2. (Opcional, recomendado) Rodar o teste do save seguro no CI

No passo "Test diagnostic report buffer and frame pacing", depois da
linha do `deep-telemetry-test`, acrescentar:

```sh
clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_safe_save_test.cpp ios/TCIProbe/DestiniaSafeSave.cpp -o /tmp/destinia-safe-save-test
/tmp/destinia-safe-save-test
```

O teste usa só diretórios temporários e saves sintéticos; nunca
toca num save verdadeiro.

## O que NÃO mudar aqui

- Não mudar CFBundleVersion / CFBundleShortVersionString nesta fase: a
  integração define o próximo build (provavelmente 37).
- Não mudar dano, drop, XP, missões ou o ritmo de 16 FPS.
- O formato do save não muda: o gerenciador só envolve o arquivo
  original com backup + publicação atômica + validação.

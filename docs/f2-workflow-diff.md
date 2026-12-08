# Fase 2 — o que falta colar no workflow na integração (build 36/37)

O ramo `ios/f2-som` já tem o código, mas o workflow do build 35
(`ios-device-diagnostics.yml`, cópia em
`ios-device-diagnostics-b35-github.yml`) NÃO inclui os sons nem o arquivo
novo. Sem estas 2 linhas o build compila sem som (o IPA nem leva os
arquivos de áudio). Colar junto com o workflow da integração — NÃO dá para
enviar workflow pela API (403).

## 1. Copiar os sons para dentro do IPA

No passo "Build TCIProbe IPA", logo depois de:

```sh
cp -R game/assets "$APP/assets"
```

acrescentar:

```sh
cp -R game/res/raw "$APP/res/raw"
```

Sem isso o gerenciador não acha nenhum arquivo e fica mudo (sem erro e
sem travar o jogo — ele só registra "arquivo ausente" no log uma vez por
arquivo).

## 2. Compilar o gerenciador de som

Na mesma etapa, na linha do `xcrun --sdk iphoneos clang++`, depois de
`ios/TCIProbe/main.mm` acrescentar:

```
ios/TCIProbe/DestiniaSound.mm
```

Nenhum framework novo é preciso: o workflow já liga `-framework
AVFoundation` (e UIKit/Foundation). Alvo iOS 15.0: todas as APIs usadas
(AVAudioPlayer, AVAudioSessionCategoryAmbient, notificações de
background) existem desde o iOS 8 ou antes.

## 3. (Opcional, recomendado) Rodar o teste do mapa de som no CI

No passo "Test diagnostic report buffer and frame pacing", depois da
linha do `deep-telemetry-test`, acrescentar:

```sh
clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_sound_test.cpp -o /tmp/destinia-sound-test
/tmp/destinia-sound-test
```

## O que NÃO mudar aqui

- Não mudar CFBundleVersion / CFBundleShortVersionString nesta fase: a
  integração define o próximo build (provavelmente 37).
- Não mudar dano, drop, XP, missões, save ou o ritmo de 16 FPS.

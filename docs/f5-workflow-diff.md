# Fase 5 — o que falta colar no workflow na integração (build 37+)

O ramo `ios/f5-telas` já tem o código, mas o workflow do build 35
(`ios-device-diagnostics.yml`, cópia em
`ios-device-diagnostics-b35-github.yml`) NÃO inclui o arquivo novo. Sem
esta 1 linha o build nem compila (o `main.mm` importa
`DestiniaScreens.h`). Colar junto com o workflow da integração — NÃO dá
para enviar workflow pela API (403).

## 1. Compilar as telas nativas

No passo "Build TCIProbe IPA", na linha do
`xcrun --sdk iphoneos clang++`, depois de `ios/TCIProbe/main.mm`
acrescentar:

```
ios/TCIProbe/DestiniaScreens.mm
```

Nenhum framework novo é preciso: o workflow já liga `-framework
AVFoundation` (o QR scanner já usava), UIKit e Foundation. Alvo iOS
15.0: todas as APIs usadas (UIViewController, UIScrollView, UIStackView,
UITextField, UISlider, UISwitch, NSLayoutAnchor, UIKeyboardWillShow/
HideNotification) existem desde o iOS 8/9/11 ou antes.

Os outros arquivos novos NÃO entram na linha do clang++:
- `DestiniaScreens.h`, `destinia_settings.h`, `deep_telemetry.h` e
  `DestiniaCloudTelemetry.h` são headers, incluídos pelos .mm/.cpp.
- `destinia_screens_test.cpp` é só teste (não vai para o IPA).

## 2. (Opcional) Rodar o teste no CI

No passo dos testes C++ (onde já rodam `diagnostic_log_test`,
`frame_pacing_test`, `stall_watchdog_test` e `deep-telemetry-test`),
acrescentar:

```sh
clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_screens_test.cpp -o /tmp/destinia-screens-test
/tmp/destinia-screens-test
```

O teste é C++ puro (sem UIKit, sem Unicorn): modelo de configurações
(volumes 0–5, padrões, som desligado) e `DeepTelemetry::summaryText()`
(mesmos números do relatório exportado, sem as linhas por quadro).

## 3. Chave de reserva (se as telas derem problema no iPhone)

Compilar com `-DDESTINIA_NATIVE_SCREENS=0` volta ao comportamento do
build 35: botão NUVEM e gesto escondido abrem o alerta "Telemetria
privada", e o botão RELATÓRIO volta a exportar direto (a tela de
relatório nem é apresentada — o código dela continua no binário, sem
ser chamado). Em runtime, a tela de Ajustes tem o interruptor "Usar
telas nativas" com o mesmo efeito, sem precisar de novo build.

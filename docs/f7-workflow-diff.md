# Fase 7 — o que falta colar no workflow na integração (build 38+)

O ramo `ios/f7-single` já tem o código, mas o workflow do build atual
NÃO liga a flag. Sem esta 1 linha o hook nem instala e o jogo volta ao
comportamento do build 35 (espera de rede e erro 15 no menu). Colar
junto com o workflow da integração — NÃO dá para enviar workflow pela
API (403).

## 1. Ligar o Single Mode no IPA

No passo "Build TCIProbe IPA", na linha do
`xcrun --sdk iphoneos clang++`, junto das outras flags
`-DDESTINIA_NATIVE_*`, acrescentar:

```
-DDESTINIA_NATIVE_SINGLE_MODE=1
```

Nenhum arquivo novo entra na linha do clang++:
- `destinia_single_mode.h` é header, incluído pelo
  `arm_import_runtime.cpp` (que já é compilado).
- `destinia_single_mode_test.cpp` é só teste (não vai para o IPA).
- Nenhum framework novo, nenhum arquivo para copiar para o IPA.

O passo `probe_host_test` do CI NÃO precisa de flag `=0`: o hook mora
no `arm_import_runtime.cpp` e só usa Unicorn + C++ padrão, sem
dependência nova de link (diferente do som e do save, que precisaram
de `-DDESTINIA_NATIVE_SOUND=0` / `-DDESTINIA_NATIVE_SAFE_SAVE=0`).

## 2. (Opcional) Rodar o teste no CI

No passo dos testes C++ (onde já rodam `diagnostic_log_test`,
`frame_pacing_test`, `stall_watchdog_test`, `deep-telemetry-test` e os
testes das Fases 2–5), acrescentar:

```sh
clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_single_mode_test.cpp -o /tmp/destinia-single-mode-test
/tmp/destinia-single-mode-test
```

O teste é C++ puro (sem UIKit, sem Unicorn): valida os 6 bytes do
local do login lidos da `.so`, a decisão de desfazer o login (só
estado 8 + espera de rede) e as constantes de endereço (Menu, MMain,
Comm).

## 3. Chave de reserva (se o bloqueio der problema no iPhone)

Compilar com `-DDESTINIA_NATIVE_SINGLE_MODE=0` volta ao comportamento
do build 35: o hook não instala, o login do Multi espera 150 quadros
e mostra o erro 15 como antes. O código do hook continua no binário,
sem ser chamado. Em ambiente de teste, `DESTINIA_SINGLE_MODE=1` liga
o hook sem a flag de compilação.

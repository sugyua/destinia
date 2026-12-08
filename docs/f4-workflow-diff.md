# Fase 4 — diff de workflow (preparado localmente, NÃO colado no GitHub)

Data: 07/12/2026. Ramo do código: `ios/f4-graficos` (3 commits, HEAD `23636e9`).
Nada aqui foi enviado: o GitHub App não tem permissão `workflows` (403
garantido). Quem cola é o navegador do Marcio, como no build 35.

## 0. O que NÃO precisa mudar

- O build do iPhone (`.github/workflows/ios-device-diagnostics.yml`)
  já compila `ios/TCIProbe/arm_import_runtime.cpp` e `elf_probe.cpp`.
  O header novo (`destinia_screenfx.h`) é incluído pelo runtime; o
  teste (`destinia_screenfx_test.cpp`) é standalone. **Nenhum arquivo
  .cpp novo entra na linha do clang++ do IPA.**
- Com o workflow como está, o build do iPhone compila o código novo
  mas os hooks ficam DESLIGADOS (o workflow não define
  `DESTINIA_NATIVE_SCREENFX`). O jogo roda exatamente como o build 35.
  Isso é de propósito: a troca só liga depois da prova por imagem.

## 1. Teste da matemática (pode colar já — roda sem Unicorn)

Em `ios-device-diagnostics.yml`, no passo "Test diagnostic report
buffer and frame pacing", depois da linha do `deep-telemetry-test`:

```yaml
          clang++ -std=c++17 -O2 -Wall -Wextra -Werror ios/TCIProbe/destinia_screenfx_test.cpp -o /tmp/destinia-screenfx-test
          /tmp/destinia-screenfx-test
```

Prova: a matemática (brilho/escuro/cinza/desfoque) bate com a
desmontagem. NÃO prova igualdade com o original rodando — para isso é
o passo 2.

## 2. Prova por imagem no CI (o passo que falta para ligar)

Em `.github/workflows/ios-stage-navigation.yml`, depois do passo
"Compare native PxlMultiply against validated 0.3.7" (antes do passo
"Upload original game scene captures and hotspots"), acrescentar:

```yaml
      - name: Compare native screen effects (Fase 4) against validated 0.3.7
        run: |
          set -euo pipefail
          DESTINIA_FAST_ALPHA16=1 DESTINIA_FAST_ALPHA=1 \
            DESTINIA_FAST_DODGE=1 DESTINIA_FAST_SIMPLECLIP=1 \
            DESTINIA_FAST_PXLMULTIPLY=1 \
            DESTINIA_FAST_BRIGHT=1 DESTINIA_FAST_DARK=1 \
            DESTINIA_FAST_GRAY=1 DESTINIA_FAST_BLUR=1 \
            DESTINIA_HASH_FRAMES=1 DESTINIA_PROBE_FRAMES=420 \
            DESTINIA_AUTOTOUCH="65,200,211;120,200,67;185,370,211;220,362,17" \
            /tmp/destinia-stage-test game/lib/armeabi/libdestinia_jni.so \
            2> /tmp/destinia-stage-screenfx.log
          grep '^ARM32_FRAME_HASH' /tmp/destinia-stage-screenfx.log > /tmp/destinia-stage-hashes-screenfx.txt
          test "$(wc -l < /tmp/destinia-stage-hashes-screenfx.txt)" -eq 420
          cmp /tmp/destinia-stage-hashes-original.txt /tmp/destinia-stage-hashes-screenfx.txt
          cmp /tmp/destinia-stage-hashes-pxlmultiply.txt /tmp/destinia-stage-hashes-screenfx.txt
          grep '^ARM32_NATIVE_BRIGHTSCREEN calls=' /tmp/destinia-stage-screenfx.log || true
          grep '^ARM32_NATIVE_DARKSCREEN calls=' /tmp/destinia-stage-screenfx.log || true
          grep '^ARM32_NATIVE_GRAYSCREEN calls=' /tmp/destinia-stage-screenfx.log || true
          grep '^ARM32_NATIVE_BLURSCREEN calls=' /tmp/destinia-stage-screenfx.log || true
          echo "420/420 frame hashes match with native screen effects"
```

Como disparar: o workflow só roda por `workflow_dispatch` (ou push
no ramo `ios/unicorn-poc`). Na aba Actions, escolher
"Destinia ARM32 Stage Navigation" → Run workflow → Branch:
`ios/f4-graficos` → Run. Não precisa de merge para rodar.

Como ler o resultado:
- **420/420 hashes iguais E algum contador > 0**: os efeitos
  dispararam no roteiro e saíram idênticos ao original — APROVADO,
  pode ligar no iPhone (passo 3).
- **420/420 iguais mas todos os contadores = 0**: os efeitos nunca
  dispararam nesses 420 quadros (o roteiro de toques não passa por
  flash/transição). Não prova nada sobre a matemática — só prova que
  instalar o hook não quebrou nada. Nesse caso a prova fica para o
  teste de 10 minutos no iPhone com o build ligado, ou para um
  roteiro de toques que passe por uma transição com flash.
- **Qualquer hash diferente**: NÃO ligar. O hook tem um erro de
  matemática; voltar para a análise da desmontagem.

Também acrescentar `/tmp/destinia-stage-screenfx.log` na lista de
`path:` do passo "Upload original game scene captures and hotspots"
(e na lista do passo de upload, se houver a de hashes).

## 3. SÓ DEPOIS do passo 2 aprovado: ligar no iPhone

Em `.github/workflows/ios-device-diagnostics.yml`, na linha do
`xcrun --sdk iphoneos clang++` do passo "Build TCIProbe IPA",
acrescentar UMA linha junto com as outras `-DDESTINIA_NATIVE_*`:

```yaml
            -DDESTINIA_NATIVE_SCREENFX=1 \
```

Nada mais muda no workflow: nenhum arquivo novo, nenhum framework
novo, nenhum asset novo para copiar. A partir daí o próximo build
(na integração, com o número de build definido pelo coordenador) já
nasce com os 4 efeitos nativos ligados. O teste de 10 minutos no
iPhone (2 menu, 5 andando, 3 lutando) é a prova final: o jogo tem
que abrir, o save voltar, o FPS não piorar e nada sumir ou mudar de
lugar na tela — em especial nas transições com flash.

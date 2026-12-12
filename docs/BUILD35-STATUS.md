# Build 35 (Fase 0) — status em 07/12/2026, ~01:30

Pedido do Marcio: "vamos testar então. gere a nova build para eu testar".

## Atualização — 07/12/2026, ~01:47: primeira tentativa falhou, correção pronta, falta disparar de novo

- Os 2 arquivos de workflow foram colados pelo navegador do Marcio: workflow
  no ramo `ios/b35-fase0` (commit `a02d06a`) e disparador na main do
  `Destinia_iOS_Builds` (commit `dc36f47`).
- Primeira execução do build 35: run 47751302280, 01:43–01:44, 51 s, **FALHOU**.
  Motivo: o passo "Test diagnostic report buffer and frame pacing" procura
  `ios/TCIProbe/deep-telemetry-test.cpp` (com hífens), mas o arquivo se
  chamava `deep_telemetry_test.cpp` (com underscores) — "no such file or
  directory". Os outros testes do passo passaram; montar o IPA e subir o
  artefato nem rodaram.
- Correção (commit `194de8d9` no ramo `ios/b35-fase0`, verificado por leitura
  de volta do GitHub, SHA do arquivo igual ao original): criado
  `ios/TCIProbe/deep-telemetry-test.cpp` com o conteúdo exato do arquivo
  antigo. **O arquivo antigo NÃO foi apagado** — a checagem achou outra
  referência a ele: `.github/workflows/ios-deep-telemetry-ci.yml` (linhas 8
  e 24) usa o nome com underscores. Apagar quebraria esse workflow, e
  workflow não pode ser editado pela API (sem permissão `workflows`). Ter os
  dois arquivos com o mesmo conteúdo é seguro: cada workflow compila o nome
  que espera. Limpeza futura: unificar os nomes quando der para editar os
  workflows.
- **Falta disparar o build de novo.** O conector GitHub não tem nenhuma
  ferramenta de `workflow_dispatch`, e o `gh` CLI não está logado (sem
  token). Disparar pelo navegador: em `sugyua/Destinia_iOS_Builds` → Actions
  → "Destinia iOS NATIVO 0.5.7 Build 35 - alivio fase 0" → Run workflow →
  branch main. Um commit na main que toque só o disparador também
  dispararia, mas a API bloqueia edição de workflow (403).
- Artefato esperado quando passar: `TCIProbe-iOS-unsigned` (IPA), retenção
  de 7 dias. Instalação e teste: ver "Depois que o build rodar" abaixo.

## O que já está pronto (código, no GitHub)

Ramo novo **`ios/b35-fase0`** em `sugyua/destinia`, criado a partir de
`codex/ios-b34-perf` (f79defbd, o código do build 34). Nada foi para a main
de nenhum repositório e os workflows b29–b34 não foram tocados.

4 commits no ramo (verificados por leitura de volta do GitHub):

| Commit | Arquivo | O que mudou |
|---|---|---|
| 5bce0058 | `ios/TCIProbe/arm_import_runtime.cpp` | Flash do crítico: leitura da origem em bloco (1 leitura quando as linhas são contíguas, em vez de 1 por linha), buffer reutilizado entre chamadas, tabelas pré-computadas da mistura "screen" RGB565 e caminho direto com ponteiro único quando o destino é contíguo no heap. Resultado idêntico ao original — as tabelas foram testadas localmente contra a fórmula original e deram igual. O efeito em si não mudou (mesma área, mesma duração, mesmo dano). |
| 454df404 | `ios/TCIProbe/arm_import_runtime.h` | Membro `drawScreenScratch_`: o buffer reutilizado do flash. |
| 6358a137 | `ios/TCIProbe/DestiniaCloudTelemetry.h` | Payload da telemetria (envio e teste) passa a mandar versão `0.5.7` / build `35` (antes `0.5.6` / `33`). Novo método `shortCloudStatus` com o status curto. |
| 8bdd3924 | `ios/TCIProbe/main.mm` | Texto do relatório: "Destinia iOS 0.5.7 build 35". Conversão RGB565→RGBA reutiliza 3 buffers em rotação em vez de alocar 384 KB por quadro. Nova etiqueta "Nuvem: ..." sempre visível no canto inferior esquerdo, atualizada a cada 2 s, e botão "NUVEM" que abre a janela "Telemetria privada" sem o gesto escondido de 2 dedos. |

Checagens locais feitas: o `.cpp` passou em `g++ -fsyntax-only -Wall -Wextra`
com stub do Unicorn; as tabelas de mistura foram comparadas com a fórmula
original e são idênticas. O `main.mm` (ObjC++/UIKit) não dá para compilar
neste Linux — a compilação de verdade é o próprio build no Actions.
Regra de ouro respeitada: 16 FPS / 62,5 ms por quadro, sem mudar dano, drop,
XP ou missões.

## O que está travado — permissão do GitHub App

O conector do GitHub (Muse GitHub App) **não tem permissão `workflows`** e o
GitHub bloqueia qualquer escrita em `.github/workflows/` via API. Duas
tentativas falharam com 403:

1. Atualizar `.github/workflows/ios-device-diagnostics.yml` no ramo
   `ios/b35-fase0` — `403 refusing to allow a GitHub App to create or update
   workflow ... without 'workflows' permission`.
2. Criar `.github/workflows/native-ios-b35.yml` no `sugyua/Destinia_iOS_Builds`
   (main) — `403 Resource not accessible by integration`.

Sem esses 2 arquivos o build não pode rodar: o workflow reutilizável do
build 34 baixa o código da revisão fixa `a679129c...` (o código antigo), e
não há como apontá-lo para o ramo novo sem editar o arquivo.

## O que falta — 2 edições pelo navegador (conta do Marcio, já logada)

Arquivo pronto para copiar: `ios-device-diagnostics-b35.yml` (nesta pasta)
é o workflow do build 34 com só 2 mudanças: o checkout passa a buscar o
ramo `ios/b35-fase0` e o `CFBundleVersion` passa de `34` para `35`.
Arquivo pronto para criar: `native-ios-b35.yml` (nesta pasta), o disparador.

Passo 1 — no `sugyua/destinia`, ramo `ios/b35-fase0`: abrir
`.github/workflows/ios-device-diagnostics.yml`, editar e commitar no mesmo
ramo com o conteúdo de `ios-device-diagnostics-b35.yml`.

Passo 2 — no `sugyua/Destinia_iOS_Builds`, main: criar
`.github/workflows/native-ios-b35.yml` com o conteúdo de
`native-ios-b35.yml` e commitar na main. **Criar esse arquivo dispara o
build sozinho** (o `push` com filtro de caminho), sem precisar apertar mais
nada. Também dá para disparar manual em Actions → "Destinia iOS NATIVO
0.5.7 Build 35 - alivio fase 0" → Run workflow.

## Depois que o build rodar

- Acompanhar em Actions no `Destinia_iOS_Builds` até terminar (build 34 levou
  53 s; este deve levar parecido). Se falhar, o log diz onde — são no máximo
  3 tentativas de correção.
- Artefato esperado: `TCIProbe-iOS-unsigned` (IPA), retenção de 7 dias.
- Instalar no iPhone: baixar o ZIP do artefato, tirar o `.ipa` de dentro e
  importar no LiveContainer, sem apagar o app antigo antes (para o save não
  se perder). A configuração da telemetria some a cada reinstalação — depois
  de instalar, abrir a janela "Telemetria privada" pelo botão NUVEM na tela
  e tocar "Testar e ativar" de novo (a URL e o token continuam os mesmos).
- Teste pedido (10 min): 2 min no menu, 5 andando, 3 lutando com críticos.
  Comparar com o build 34: FPS, `arm_peak_ms` no crítico e número de
  travamentos — a telemetria agora manda tudo como versão 0.5.7 build 35, e
  o status "Nuvem: ativa" aparece na tela sem gesto escondido.

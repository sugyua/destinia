# Destinia iOS — build 47 oficial (fonte canônica)

Decisão do Marcio em 2026-12-12: **sempre priorizar a build mais atual** dos
projetos. Para o Destinia iOS isso significa a **build 47 (0.5.7.47)**, não a
build 44 publicada antes. Este documento oficializa a build 47 como fonte
canônica do iOS e registra a reconciliação com a `main` (versão PC), o estado
atual e o plano de teste no iPhone rumo aos **16 fps** (62,5 ms por quadro —
nunca 30 ou 60 fps).

## Fonte canônica

| Item | Valor |
|---|---|
| Versão iOS canônica | **0.5.7.47 (build 47)** |
| Branch de origem da build 47 | `codex/ios-b47-frame-timing` @ `c920f2d87a4a` (2026-12-09) |
| Branch de integração | `muse/destinia/build-47-oficial` (build 47 + merge da `main` + este documento) |
| Destino | `main` — depois do merge deste PR, a `main` passa a conter `ios/` e é a fonte canônica única (PC + iOS) |
| Workflow que gera o IPA 47 | `.github/workflows/ios-b45-candidate.yml` ("Destinia iOS Build 47 experimental", `CFBundleShortVersionString=0.5.7.47`) |
| Bundle ID | `com.destinia.tcidiagnostic` (preserva saves entre atualizações) |

Até o merge, quem for mexer no iOS deve partir de
`muse/destinia/build-47-oficial` (ou da própria `codex/ios-b47-frame-timing`),
**não** de `ios/oficial` (build 44) nem de `ios/b35-fase0` (build 35).

## Build 44 preservada (nada apagado)

- A branch `ios/oficial` (build 44, Update 3) **não foi apagada nem alterada**
  por esta frente; o histórico das builds 35–44 continua nela.
- `docs/STATUS-B44.md` e o workflow da build 44
  (`.github/workflows/ios-device-diagnostics.yml`) vieram junto na integração.
- `docs/CHANGELOG-35-47.md` (cronologia 35–47, antes só em `ios/oficial`)
  foi trazido para esta branch sem alteração de conteúdo, para a `main`
  carregar o histórico completo.

## Estado atual da build 47 (sobre a 44)

Sobre a build 44 (Update 3: resto do combate nativo, flag
`DESTINIA_NATIVE_COMBAT_U3=1`; Fase 6 continua **desligada**), a linha
45 → 47 acrescentou, em 19 commits:

- **Build 45** — Update 4 (IA/animação dos monstros) encenado e depois ligado
  só na folha independente de animação (`DESTINIA_BUILD45_LEAF=1`), com gate
  de paridade byte a byte ARM × nativo (440 casos) antes de compilar o IPA.
  Fontes do Update 5 (mapas, `destinia_map*`) presentes, sem flag de ativação
  no IPA.
- **Build 46** — identificação correta da build na telemetria
  (`DestiniaBuildInfo.h` lê `CFBundleVersion`) e pontos de diagnóstico de
  efeitos/mapas.
- **Build 47** — diagnóstico de quadros lentos completo: relatório de
  slow-frames com tempos do jogo e da preparação da imagem, atrasos e
  checkpoints de engasgo, mantendo compatibilidade com a telemetria na nuvem.

**Teste no iPhone: builds 44, 45, 46 e 47 nunca foram testadas no aparelho.**
Não existe medição de fps da build 47; qualquer número citado antes do teste
abaixo é das builds 35–43.

### Linha de base medida (iPhone real)

| Build | FPS mediano | `arm_avg` mediano | Pico / travamentos |
|---|---|---|---|
| 35 | **11,68** | 82,03 ms | `arm_peak` máx. 2.324 ms; 9 travamentos, ~9,8 s parados (110 amostras) |
| 39 | 12,18 | 73,72 ms | 14 travamentos, 25 s (~20% do tempo parado) |
| 43 | 11,89 | 75,26 ms | pico máx. 3.405 ms; 19 travamentos, 14,6 s (11,1% — menor tempo parado) |

Meta: **16 fps sustentados** (quadro de 62,5 ms). A trava recorrente de
~0,6 s + ~2,2 s no quadro 47 / primeiro golpe crítico é o alvo principal
(ver issue #25 para o quadro térmico/fps de longa duração).

## Reconciliação com a `main` (evidência, 2026-12-12)

- `codex/ios-b47-frame-timing` estava **308 commits à frente e 22 atrás** da
  `main` (base comum `3410901fe9`).
- Em arquivos, a divergência é quase só adição: **129 arquivos novos**
  (81 em `ios/`, 36 em `docs/`, 12 workflows) e **1 modificado**
  (`README.md`, +7 linhas). Nenhum arquivo de código PC
  (`common/`, `host/`, `host_zoom/`, `tests/`, `release/`) é tocado.
- Os 22 commits da `main` desde a base mexem em PC/docs/remoção da versão
  web — conjuntos disjuntos, exceto o `README.md`.
- Merge da `main` nesta branch feito pela API do GitHub: **limpo, sem
  conflitos** (commit `f25fcda0e3ba`). Resultado: branch **309 à frente,
  0 atrás** da `main`; o PR de integração mostra só `ios/` + `docs/` +
  workflows novos + `README.md`.
- Os 12 workflows trazidos disparam só em branches antigas específicas ou
  `workflow_dispatch` — nenhum roda em push/PR para a `main`, então a
  integração não muda o CI do PC.
- Frente `ci-verde` (PR #36, corrigindo as suítes Windows da `main`): arquivos
  disjuntos dos desta integração (ela mexe em `common/`, `host/`,
  `host_zoom/`, `tests/`, `release/manifest.json`). Sem conflito de arquivos;
  a ordem de merge entre os dois PRs é indiferente para o código. O merge
  desta integração, porém, só deve acontecer com o CI verde confirmado —
  hoje a `main` está vermelha no workflow "Verificar hosts e pacotes"
  (falha pré-existente, anterior a esta frente).

## Plano de integração fatiado (depois deste PR)

1. **Merge deste PR** (squash) assim que o CI estiver verde (depende da
   frente `ci-verde`, PR #36). A `main` vira a fonte canônica PC + iOS.
2. **Workflow da build**: renomear/reapontar `ios-b45-candidate.yml`
   (hoje dispara só em `codex/ios-b47-frame-timing`) para a branch canônica
   e nome de build atual, em PR próprio — não foi mexido aqui para não
   disparar build de IPA sem necessidade.
3. **Branches antigas** (`ios/oficial`, `ios/b35-fase0`, `codex/ios-b4*` etc.):
   manter como histórico; arquivar/apagar só com confirmação explícita do
   Marcio, depois do teste da 47 no iPhone.
4. **Paridade PC → iOS**: trazer as novidades do PC (0.17.4+) para o iOS por
   módulo, com validação própria (ver `ios/PORTING_0174.md`) — presença das
   fontes `common/` na `main` não ativa nada no iPhone por si só.

## Plano de teste no iPhone (build 47, rumo aos 16 fps)

Pré-requisitos: **cópia do save antes** (o save não foi confirmado íntegro
depois dos crashes das builds 40/41); instalar a 47 **por cima** da atual,
sem apagar o app (preserva save e bundle ID); reativar a telemetria no botão
**NUVEM** ("Testar e ativar") e confirmar que a tela mostra build 47.

Sessões (anotar horário de início de cada uma para casar com a telemetria):

1. **Abertura fria** — abrir, título, menu, carregar save. Critério: sem
   crash ao abrir (regressão da build 38) e sem tela de "fechou sozinho".
2. **Combate com críticos (10 min)** — lutar forçando golpes críticos.
   Critério: sem crash no primeiro golpe (regressão das builds 40/41);
   observar se a trava de ~2,2 s do crítico diminuiu.
3. **Área aberta + troca de mapa** — andar, trocar de mapa, abrir menus
   (inventário, códex). Observar engasgos de carregamento (diagnóstico novo
   da 46/47).
4. **Sessão longa (~20 min)** — reproduzir o cenário da issue #25 (queda
   para ~1,3 fps e térmico alto após ~20 min). Anotar temperatura/thermal
   state e bateria no início e no fim.

O que capturar de cada sessão:

- FPS mediano, `arm_avg` mediano, `arm_peak` máximo, nº de travamentos e
  tempo total parado — comparáveis direto com a linha de base acima
  (build 35: 11,68 fps; build 43: 11,89 fps e 11,1% parado).
- **Print do relatório de quadros lentos da 47 na tela**: o servidor de
  telemetria atual (versão 1.0) só grava amostras comuns e travamentos, então
  o relatório detalhado pode não chegar à planilha — o que aparece na tela é
  a evidência principal.
- Sons de efeito tocando (regressão .ogg das builds 37–42) e música de fundo.
- Save íntegro ao fechar e reabrir.

Critérios de avanço rumo aos 16 fps: nenhum crash nas sessões 1–2; FPS
mediano acima da linha de base da build 35 (11,68) e tempo parado abaixo dos
11,1% da build 43; sem a terceira trava de ~5 s. Se a 47 regredir ou crashar,
o caminho de volta é a build 44 em `ios/oficial` (preservada) — registrar o
resultado em `docs/CHANGELOG-35-47.md` e na issue #25 antes de qualquer
build 48.

## Riscos conhecidos

- Pilha 44 → 47 (U3 + folha U4) nunca rodou no aparelho; o gate de paridade
  no CI não prova ausência de crash no iPhone.
- IPA da 47 publicado fora do GitHub (Google Drive, segundo o changelog);
  esta frente oficializa o **código-fonte**, não redistribui o IPA.
- Relatório detalhado da 47 depende de atualizar o servidor de telemetria
  (`ios/telemetry/Code.gs` / `Sheets.gs` trazidos nesta integração).

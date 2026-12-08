# Build 44 — status da publicação (2026-12-08 ~08:45 GMT-3)

## Run #14 — CONFIRMADA
- URL: https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/48045640019
- Status: **Success**, 1m21s, disparo manual 2026-12-08 08:01, commit `68223e5`
  (confirmado por print do navegador do agente principal: "Success", 1m 21s, 1 artefato)
- Artefato: `TCIProbe-iOS-unsigned`, 7,56 MB
- Digest do ZIP: `sha256:fa686797a8eadef842dd727bd04574114fb9d6526fe6e6c8cc2c6c04e82da857`
- Loja ainda na **0.5.7.43** (app-level size 8058793, source.json SHA `7a8c48338e01b280a448608f48e05dd7b8ed33de`)

## BLOQUEIOS (a publicação parou aqui — nada foi baixado nem publicado)

### 1. URL direta do artefato — RESOLVIDA em 2026-12-08 ~08:22
- URL: `https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/48045640019/artifacts/16160459988`
- Obtida pelo navegador do agente principal na página da run (sessão sugyua ativa, href do link "Download TCIProbe-iOS-unsigned" verificado nos 3 links da seção Artifacts, todos com o mesmo href). Tamanho listado 7,56 MB, digest `sha256:fa686797...`.
- (Uma tentativa de re-obter a URL numa sessão separada às 08:52 falhou com 404 porque aquele navegador estava sem sessão do GitHub — irrelevante, a URL acima já estava confirmada.)

### 2. PC inalcançável por SSH agora (2 tentativas, 08:40)
- `ssh sugya@100.108.92.19` via proxy Tailscale: `tunnel connect failed: Remote end
  closed connection without response` (2x).
- Tailscale diz `Connected` e lista `pc 100.108.92.19` — mas isso é só cadastro,
  não prova que o PC está ligado/acordado. Marcio está no trabalho (08:37);
  o PC de casa provavelmente está desligado ou dormindo.
- **O que falta:** PC ligado (e Tailscale + OpenSSH rodando) na hora do download.
  Sem o PC, não há rota de download: o navegador da nuvem baixa o ZIP mas não
  extrai, e o upload só aceita arquivo vindo do workspace da VM.

## O que já está pronto
- `~/workspace/destinia-diagnostico/b44/` criado.
- `prepare-source-json.py` — testado com sucesso contra o source.json atual
  (SHA `7a8c4833...`): insere a 0.5.7.44 no topo do array `versions` e atualiza
  os 6 campos de destaque do app (`version`, `versionDate`, `versionDescription`,
  `downloadURL`, `size`, `localizedDescription`); o diff mostra SÓ o Destinia,
  0.5.7.43 intacta abaixo. Descrição usada (da tarefa):
  "Build 44 nativa (resto do combate): o que acontece logo depois do golpe —
  efeito, drop e XP — agora é código nativo. Combate da Fase 6 continua desligado."
  Uso: `python3 prepare-source-json.py --in <source.json fresco> --out <saída>
  --ipa-size <bytes> --ipa-sha256 <sha>`. O sha256 NÃO vai ao source.json
  (entradas do Destinia não têm sha256). **Re-buscar o source.json fresco antes
  de aplicar** (o SHA pode mudar se a loja for editada no navegador antes).
- Cópia do source.json atual em `/tmp/source-store.json` (19.470 bytes).

## Retomada (só falta o PC ligar — URL do artefato já em mãos)
- Vigia ativa desde 2026-12-08 ~08:53: cron `destinia-b44-pc-watch`, a cada 30 min, testa o PC por SSH e avisa no chat principal quando ele voltar, removendo-se depois. Não é preciso o Marcio avisar que ligou o PC.
1. Worker no PC (skill `pc_windows_terminal`): `.bat` com o Chrome na URL do
   artefato → tarefa agendada interativa → download do ZIP em
   `C:\Users\sugya\Downloads` → conferir SHA256 do ZIP = `fa686797...` →
   extrair o IPA em `C:\Users\sugya\Downloads\destinia-b44\TCIProbe-unsigned.ipa`
   → anotar tamanho e SHA256 do IPA → apagar tarefa e `.bat`.
2. `scp` do IPA para `~/workspace/destinia-diagnostico/b44/` (dois nomes:
   `TCIProbe-unsigned.ipa` e `TCIProbe-iOS-unsigned.ipa`) → conferir tamanho
   e SHA256 idênticos ao do PC. NUNCA renomear/abrir/editar o IPA no editor web.
3. Upload do IPA pelo navegador (agente principal): `sugyua-store`,
   `downloads/destinia/0.5.7.44/TCIProbe-iOS-unsigned.ipa`.
4. Atualizar o `source.json` (rodar o script com o source.json fresco + tamanho
   real do IPA; ou editar no navegador, como nos builds 39–43 — sem tocar em
   outros apps nem na 0.5.7.43).
5. Verificação fresca (sem confiar em cache): links crus da 0.5.7.44 e da
   0.5.7.43 com HTTP 200 e Content-Length exato; `source.json` com app-level
   0.5.7.44, size correto e ordem das versões.
6. Registros: `FASES-NOTURNO.md`, `PROXIMOS-10-UPDATES.md`, `~/MEMORY.md`
   (linha do Destinia: build 44, tamanho e SHA256 do IPA, run #14) e entrada no
   item acompanhado `goal_5ea3865341ad`.
7. Avisar o Marcio (agente principal): atualizar a fonte na SideStore, instalar
   por cima da 0.5.7.43 sem apagar, cópia do save antes, teste de 10 min lutando
   com críticos.

## Atualização 2026-12-08 ~08:56 — retomada tentada, PC AINDA inalcançável por SSH
- Sonda de túnel (CONNECT via proxy até 100.108.92.19:22) teria aberto em ~1 s às ~08:55, mas 2 tentativas de SSH logo depois falharam igual às 08:40: `tunnel connect failed: Remote end closed connection without response` (exit 255). Tailscale `Connected`, `pc 100.108.92.19` listado.
- Conclusão: o PC continua sem responder ao SSH (provavelmente dormindo/desligado). Nada baixado, nada publicado; loja continua na 0.5.7.43. Vigia `destinia-b44-pc-watch` MANTIDA ativa — não desativar até a publicação concluir.
- Retomada continua parada no passo 1 do pipeline acima.

## Atualização 2026-12-08 08:42 — URL do artefato resolvida
- URL direta do artefato: https://github.com/sugyua/Destinia_iOS_Builds/actions/runs/48045640019/artifacts/16160459988 (ID 16160459988, conferida nos 3 links da seção Artifacts da run #14).
- Bloqueio 1 RESOLVIDO. Falta só o bloqueio 2: PC de casa inalcançável por SSH (provavelmente desligado/dormindo, Marcio no trabalho).
- Quando o PC estiver ligado: retomar do passo 1 (Chrome na URL acima → ZIP → conferir SHA256 fa686797… → extrair IPA em C:\Users\sugya\Downloads\destinia-b44\).

## Atualização 2026-12-08 13:52 — IPA recebido do PC do trabalho, PC de casa não é mais necessário
- Marcio mandou o IPA pelo PC do trabalho (upload no chat): `~/workspace/user/files/TCIProbe-unsigned.ipa`, 8.076.373 bytes, SHA256 `ffb5138c18c2ad174c144f4b7780397e57ce04efff664cac1aaf61e157d51d5d` — verificado pelo agente principal (ZIP válido, Payload/TCIProbe.app, Info.plist 0.5.7.44 / CFBundleVersion 44, eff*.m4a dentro, datas 2026-12-08 08:02/08:03, bate com a run #14).
- Cópias idênticas em `~/workspace/destinia-diagnostico/b44/TCIProbe-unsigned.ipa` e `TCIProbe-iOS-unsigned.ipa` (mesmo SHA256, conferido).
- `source.json` novo PREPARADO em `~/workspace/destinia-diagnostico/b44/source.json.new` (a partir do source.json fresco, SHA `7a8c4833…`, 19.618 bytes): 0.5.7.44 no topo do array versions + 6 campos de destaque (version 0.5.7.44, versionDate 2026-12-08, versionDescription/downloadURL/size 8076373/localizedDescription); diff mostra SÓ o Destinia, 0.5.7.43 intacta abaixo. Descrição: "Build 44 nativa (resto do combate): o que acontece logo depois do golpe — efeito, drop e XP — agora é código nativo. Combate da Fase 6 continua desligado."
- VIGIA LIMPA: hook `destinia-b44-pc-watch` desativado (enabled=false, conferido) e cron `destinia-b44-pc-watch` REMOVIDO (conferido na lista — não aparece mais).
- FALTA (navegador, agente principal): upload do IPA concedido `~/workspace/destinia-diagnostico/b44/TCIProbe-iOS-unsigned.ipa` em `sugyua-store`, `downloads/destinia/0.5.7.44/TCIProbe-iOS-unsigned.ipa`; depois aplicar o `source.json.new` (colar conteúdo integral); verificação fresca dos links crus (44: 8076373; 43: 8058793); registros finais em FASES-NOTURNO.md, PROXIMOS-10-UPDATES.md e MEMORY.md; avisar o Marcio (atualizar fonte na SideStore, instalar por cima da 0.5.7.43 sem apagar, cópia do save antes, teste de 10 min lutando com críticos).

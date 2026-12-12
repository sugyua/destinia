# Destinia iOS build 34 — Telemetria na nuvem não conecta + quedas de FPS no golpe crítico

Data: 07/12/2026 — depois do teste de 10 minutos do Marcio no iPhone
Só leitura. Nada foi publicado no GitHub. Tudo abaixo foi lido no código do build 34
(revisão `f79defbd...` em `sugyua/destinia`, que busca `a679129c...`).

## Teste do Marcio — resultado

- FPS entre 12 e 15 (meta: 16 estáveis).
- Quedas para menos de 1 FPS, com travamentos, principalmente ao acertar golpe crítico.
- Celular esquentou levemente — menos do que carregando, mas Marcio acha que deveria esquentar bem menos.
- Telemetria na nuvem não conectou: nenhum relatório chegou para o GPT ler.

## 1. O que o sistema de nuvem faz hoje

O sistema mora no arquivo `ios/TCIProbe/DestiniaCloudTelemetry.h`. Ele **não** manda saves,
nomes, toques nem dados de conta. Só manda números de desempenho.

O que ele manda, a cada 2 segundos de jogo, numa amostra:
FPS, FPS da tela, tempo do tradutor ARM32 (`arm_ms`), tempo de preparo da imagem,
quadros lentos, temperatura, memória e atrasos. Quando o jogo trava por mais de
0,5 segundo, o vigia de travamento manda também uma amostra de "stall".

Como funciona o envio:
- As amostras ficam guardadas no celular, no máximo 120.
- O envio automático só tenta quando juntar **25 amostras** e tiver passado
  **60 segundos** desde a última tentativa. Ou seja: o primeiro envio só acontece
  depois de uns 50 segundos jogando.
- Quando o app vai para o fundo (botão de início / trocar de app), ele tenta
  enviar o que ficou pendente.
- Se o envio falha, as amostras voltam para a fila e ele tenta de novo sozinho
  durante o jogo. Nada é perdido na hora, mas amostras velhas são descartadas
  quando a fila passa de 120.

## 2. Para onde os relatórios tentam ir

**Não existe um endereço fixo no código.** O endereço e a senha (token) são
digitados no próprio iPhone, uma vez, e ficam guardados no celular.

- Destino permitido: só `https://script.google.com/.../exec` — um app da web
  do Google Apps Script, criado na conta Google do Marcio. Qualquer outro
  endereço é recusado pelo próprio app.
- O que o app manda: um POST em JSON com `token`, `version`, `build`, `session`,
  `batch` e as amostras.
- Para o envio contar como certo, o servidor tem que responder HTTP 200 **e**
  um JSON com `{"ok": true}`. Se responder outra coisa, o app considera falha
  e tenta de novo.
- O código do servidor (Apps Script) **não está no GitHub** — procurei e não
  achei nenhum arquivo dele nos repositórios. Ele vive na conta Google do Marcio,
  por isso não dá para conferir por aqui se ele ainda está publicado.

Como configurar no iPhone (é um gesto escondido, não há botão visível):
pressionar a tela com **2 dedos por 1,5 segundo** abre a janela
"Telemetria privada". Lá dá para colar a URL e o token e tocar
"Testar e ativar", ou escanear um QR Code com os dois, ou colar um JSON
com `{"url": ..., "token": ...}`. O token precisa ter de 32 a 512 caracteres.

## 3. Por que provavelmente não conectou

Em ordem, do mais provável para o menos provável:

### 1. Não estava configurado nesta instalação — o mais provável
Quando o app abre pela primeira vez, o endereço e o token começam vazios.
Nesse caso o código **descarta todas as amostras em silêncio** — nem tenta
enviar, nem mostra erro nenhum na tela. O status inicial é só
"Envio ainda nao testado."

E tem um detalhe que piora: essa configuração fica guardada no celular e
**some quando o app é reinstalado**. O Marcio instalou o build 34 do zero
(no LiveContainer / SideStore). Mesmo que ele já tivesse configurado no
build 32, a configuração não sobrevive à reinstalação. No build 32 o botão
era "Salvar e ativar" (salvava sem testar); no build 34 virou
"Testar e ativar" (só salva se o teste passar).

### 2. Configurou, mas o teste falhou e nada foi salvo
No build 34, se o teste de conexão falha, a configuração **não é salva**.
Então é possível o Marcio ter tentado, visto uma mensagem de erro e o app
ter continuado sem endereço.

### 3. O Apps Script mudou ou saiu do ar
O envio só funciona se o projeto do Apps Script estiver publicado como app
da web, com acesso "Qualquer pessoa", e respondendo `{"ok": true}`.
Se a implantação foi apagada, refeita ou o token mudou, a URL antiga para
de funcionar. O app mostra mensagens diferentes para cada caso:
"Falha de rede" (sem internet), "Servidor retornou HTTP ..." (implantação
ou acesso errado), "Servidor recusou o teste" (token ou propriedades
erradas) e "Resposta inesperada (nao JSON)" (URL errada).

### 4. A versão no envio está desatualizada
O app do build 34 ainda manda `version "0.5.6"` e `build 33` no relatório
(o mesmo erro do texto do relatório local, linha 589 do `main.mm`).
Se o servidor conferir a versão, pode estar recusando por isso.
Não dá para confirmar sem ver o código do servidor.

### O que NÃO é o problema (o código mostra)
- Não é falta de permissão de rede no iOS: o app usa a conexão normal do
  sistema, não precisa de permissão especial, e o endereço é HTTPS.
- Não é endereço local: o código só aceita `script.google.com`, nunca
  endereço de dentro do celular.
- Não é certificado: `script.google.com` tem certificado válido.
- Não é o Wi-Fi do celular por si só: o app tenta de novo sozinho; só
  falharia sempre se a rede estivesse fora durante todo o teste.

## 4. Correção proposta — passo a passo (só proposta)

### Para o Marcio fazer agora, no iPhone (5 minutos)
1. Abrir o jogo e pressionar a tela com **2 dedos por 1,5 segundo**.
   A janela "Telemetria privada" mostra o status atual:
   - "Envio ainda nao testado." = nunca foi configurado neste install.
   - "Desativado." = foi desligado.
   - "Falha de envio..." = configurado, mas falhando.
   - "Conexao confirmada; envio ativo." = funcionando.
2. No computador, abrir o projeto do Apps Script no Google e conferir:
   o app da web está publicado? O acesso é "Qualquer pessoa"? Copiar a
   URL atual terminada em `/exec`.
3. No iPhone, colar a URL e o token (32 caracteres ou mais) e tocar
   **"Testar e ativar"**. Anotar a mensagem que aparecer — ela diz
   exatamente onde parou (rede, HTTP, token ou resposta).
4. Jogar por 2 minutos. O primeiro envio automático só acontece depois
   de uns 50 segundos de jogo. Depois, abrir a janela de telemetria de
   novo e ver se o status mudou para "Ultimo envio confirmado".
5. **Guardar o QR Code / JSON da configuração.** A cada reinstalação do
   app a configuração some e precisa ser feita de novo. Com o QR salvo,
   é só escanear de novo.

### Para o build 35, no código
1. Corrigir a versão no envio: trocar `"0.5.6"` / `build 33` por `0.5.7` /
   `34` em `DestiniaCloudTelemetry.h` (linhas do `payload` no `send` e no
   `testEndpoint`) — e, melhor, gerar isso automático da versão do app,
   para não ficar desatualizado de novo.
2. Mostrar o status da telemetria na tela, sem gesto escondido: hoje só
   quem sabe do gesto de 2 dedos vê o status. Um texto pequeno na tela
   de dados (DADOS) resolveria.
3. Incluir o status da nuvem no relatório local (RELATORIO): hoje o
   relatório exportado não diz se o envio está configurado nem qual foi
   o último erro. Sem isso, não dá para diagnosticar sem o celular.
4. Não mudar o destino: continuar só aceitando `script.google.com/.../exec`
   e token de 32 a 512 caracteres — é a trava de segurança do sistema.

## 5. Resumo curto — golpe crítico derruba o FPS

**O que acontece no golpe crítico:** o jogo usa um efeito de mistura de
tela (`_Grp_drawScreen16` / `_Grp_drawAlpScreen16`, em
`ios/TCIProbe/arm_import_runtime.cpp`, linha 1892) — flash e overlay na
tela inteira. O build 34 já tem aceleração nativa para isso
(`DESTINIA_NATIVE_SCREEN`), e as notas da versão 0.4.1 dizem que ela
tira "1,75 milhão de instruções do emulador" no golpe crítico. Mas as
próprias notas (build 25) avisam: **"Não comprova correção das quedas
durante golpes críticos. Teste em iPhone pendente."** O teste do Marcio
agora prova: a queda continua.

**Por que ainda trava, pelo código:**
- O jogo já roda no limite: 12–15 FPS quer dizer que cada quadro normal
  já usa quase todo o orçamento de 62,5 ms. Qualquer trabalho extra
  estoura o quadro.
- Cada quadro é uma única execução do tradutor ARM32 (`uc_emu_start`,
  `runGameFrame`): se o quadro do crítico demora 1 segundo, o jogo
  inteiro espera 1 segundo — por isso o FPS cai para menos de 1.
  O ritmo nunca "recupera" quadros atrasados acelerando o jogo
  (isso é proposital, para não acelerar o jogo), então o atraso aparece
  inteiro na tela.
- Depois do quadro, o app ainda copia o quadro inteiro (192 KB) e
  converte pixel por pixel de RGB565 para RGBA (96 mil pixels), criando
  um buffer novo de 384 KB a cada quadro (`main.mm`,
  `DestiniaImageFromRGB565`). No crítico a imagem muda em todo quadro,
  então essa conversão roda sempre, sem o pulo de quadros iguais.
- A aceleração nativa do efeito ainda lê e escreve pixel por pixel pela
  memória do emulador e aloca um buffer novo por linha desenhada.

**O que medir antes de mexer (o relatório local já tem isso):**
exportar o RELATORIO no iPhone e olhar `DEEP_SUMMARY` e `DEEP_HISTOGRAM`:
quantos quadros passaram de 250 ms e de 500 ms (`arm_over250`,
`arm_over500`), o `peak_arm_ms` e o `peak_gap_ms`. Se o `arm_ms` dispara
no crítico, o peso está no tradutor; se o `prep_ms` dispara, o peso está
na conversão da imagem. Sem esses números, qualquer correção é chute.

**Correções propostas (depois de medir):**
1. Reusar o buffer RGBA em vez de alocar 384 KB por quadro, e converter
   só a parte da tela que mudou.
2. Fazer a mistura de tela do crítico usar o caminho direto de memória
   (sem ler/escrever pixel por pixel pelo emulador) e sem alocar buffer
   por linha.
3. Se o flash cobrir a tela inteira por vários quadros, reduzir a área
   ou a duração do efeito — sem mudar o ritmo de 16 FPS do jogo.

**Sobre o aquecimento:** o tradutor trabalha sem parar a quase 100% de
CPU, mais a conversão da imagem a cada quadro. Esquentar levemente é
esperado nesse desenho; só deve baixar de verdade quando o custo por
quadro baixar.

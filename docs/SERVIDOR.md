# Destinia — servidor novo da telemetria (Apps Script)

Data: 07/12/2026 — arquivo local para revisão. **Nada foi implantado nem
publicado.** O código novo está em `Codigo.gs`, nesta mesma pasta.

## O que estava quebrado

O projeto "Destinia Telemetria" no Google Apps Script estava com o arquivo
`Código.gs` vazio (só uma função `myFunction` vazia). A implantação existia,
mas não havia nenhum código para receber os relatórios. Por isso o jogo
mostrava "Resposta inesperada (nao JSON)": o servidor não devolvia o JSON
que o jogo espera.

## O que o jogo espera do servidor (lido no código do build 34)

- O jogo só faz POST em JSON para a URL terminada em `/exec`.
- O POST traz: `token`, `version`, `build`, `session`, `batch` e `samples`
  (a lista de amostras). A versão vem como `"0.5.6"` e o build como `33`
  mesmo no app 0.5.7 build 34 — é um texto desatualizado no jogo. O servidor
  novo **aceita qualquer versão** e só grava o que veio.
- Cada amostra comum traz FPS, FPS da tela, tempo do tradutor ARM32
  (`arm_avg_ms`, `arm_peak_ms`), tempo de preparo da imagem (`prep_ms`),
  quadros lentos, temperatura, memória e atrasos. Cada amostra de
  travamento traz `frame`, `active_ms`, `phase` e `thermal`.
- O botão "Testar e ativar" manda o mesmo POST, mas com uma única amostra
  de teste (`phase: -1`). O servidor responde `{"ok": true}` sem gravar nada.
- Para o envio contar como certo, o servidor tem que responder HTTP 200 com
  `{"ok": true}`. Qualquer outra coisa faz o jogo tentar de novo depois.
- O token é conferido pelo servidor: o jogo manda o token, o servidor
  compara com o token guardado nas Propriedades do Script. Token errado =
  `{"ok": false}`.
- O código do jogo **não diz para onde os dados devem ir** (não há planilha
  nem pasta definida lá). A escolha foi deixar configurável: os dados vão
  para uma Planilha Google, cujo ID fica nas Propriedades do Script.

## Para onde vão os dados

Para a Planilha Google que o Marcio escolher (chave `SHEET_ID`):

- Aba **Amostras**: uma linha por amostra de 2 segundos, com data e hora,
  sessão, lote, versão, build, FPS, FPS da tela, tempos do tradutor e da
  imagem, quadros lentos, temperatura, memória e atrasos.
- Aba **Travamentos**: uma linha por travamento detectado, com quadro,
  duração, fase e temperatura.

As abas e o cabeçalho são criados sozinhos na primeira vez que chega um
relatório. É essa planilha que o GPT vai ler.

## O que o Marcio precisa decidir antes de implantar

São só 2 coisas, e as duas são dele — **não mande nenhuma das duas por aqui**:

1. **Qual planilha usar.** Pode criar uma planilha nova no Google
   (sugestão de nome: "Destinia Telemetria") ou usar uma que já existe.
   O que o servidor precisa é só o ID dela: na URL da planilha, é o texto
   entre `/d/` e `/edit`. Exemplo: na URL
   `https://docs.google.com/spreadsheets/d/ABC123XYZ/edit`, o ID é `ABC123XYZ`.
2. **Qual token usar.** É uma senha comprida (de 32 a 512 caracteres) que
   só o jogo e o servidor conhecem. Se já tinha um token antes e lembra
   dele, pode reutilizar. Se não lembra, crie um novo: o arquivo `Codigo.gs`
   tem uma função `gerarToken()` — é só abrir a função no editor, apertar
   Executar e copiar o token do "Registro de execução". Ou use qualquer
   gerador de senhas. Depois o **mesmo** token vai para dois lugares:
   nas Propriedades do Script e no iPhone.

## Passo a passo para implantar

### 1. Colar o código
1. No PC, abra o projeto **Destinia Telemetria** no Apps Script.
2. Clique no arquivo `Código.gs` (menu da esquerda).
3. Apague tudo o que está lá (o `myFunction` vazio).
4. Abra o arquivo `Codigo.gs` desta pasta, copie **todo** o conteúdo e
   cole no lugar.
5. Salve com Ctrl+S (ou no ícone de disquete). Se aparecer algum erro em
   vermelho, não continue — me avise com uma foto do erro.

### 2. Configurar o token e a planilha
1. No Apps Script, clique na engrenagem (⚙️) no menu da esquerda:
   **Configurações do projeto**.
2. Aba **Propriedades do script**, botão **Adicionar propriedade**:
   - Propriedade: `TELEMETRY_TOKEN` — Valor: o token escolhido.
   - Propriedade: `SHEET_ID` — Valor: o ID da planilha.
3. Clique em **Salvar propriedades do script**.

### 3. Criar a implantação nova
Importante: **colar o código não basta**. A implantação antiga (Versão 1)
continua servindo o código vazio até que uma implantação nova seja criada.

1. Clique em **Implantar** (canto superior direito) →
   **Nova implantação**.
2. Clique na engrenagem ao lado de "Selecione o tipo" e escolha
   **App da Web**.
3. **Executar como:** Eu (o seu e-mail).
4. **Quem tem acesso:** Qualquer pessoa.
5. Clique em **Implantar** e autorize se o Google pedir.
6. Copie a URL do **App da Web** que termina em `/exec`. É uma URL nova,
   diferente da antiga — use **esta** no iPhone, não a antiga.

### 4. Testar no navegador (antes do iPhone)
1. Cole a URL `/exec` nova na barra do navegador e abra.
2. Tem que aparecer um texto JSON, parecido com:
   `{"ok":true,"servico":"destinia-telemetria",...}`.
3. Se aparecer a tela de login do Google, a implantação não está pública:
   volte no passo 3 e confira "Qualquer pessoa".

### 5. Testar no iPhone
1. Abra o jogo e pressione a tela com **2 dedos por 1,5 segundo** para
   abrir a janela "Telemetria privada".
2. Cole a URL `/exec` nova e o token, toque em **Testar e ativar**.
3. Tem que aparecer: "Conexao confirmada. O servidor aceitou o relatorio
   de teste. Envio automatico ativado."
4. Jogue por 2 minutos. Depois abra a janela de telemetria de novo: o
   status tem que ter mudado para "Ultimo envio confirmado".
5. Confira na planilha se as abas "Amostras" e "Travamentos" apareceram
   com linhas novas.
6. **Guarde o QR Code / JSON da configuração.** A cada reinstalação do
   jogo a configuração some e precisa ser feita de novo.

## O que NÃO fazer

- **Não cole o token dentro do código.** Token só nas Propriedades do
  Script. Código com token dentro vaza fácil e não dá para trocar sem
  republicar.
- **Não mande o token nem a URL por chat, e-mail ou print.** Quem tiver
  os dois pode mandar relatórios falsos para a sua planilha.
- **Não use a URL terminada em `/dev`.** Só a `/exec` funciona — o jogo
  recusa qualquer outra.
- **Não crie outra implantação por cima da antiga sem copiar a URL nova.**
  Cada implantação nova tem uma URL diferente; o iPhone precisa da atual.

## Se der erro no iPhone, o que significa

| Mensagem no iPhone | O que significa | O que fazer |
|---|---|---|
| "Conexao confirmada..." | Funcionou. | Jogar 2 minutos e conferir a planilha. |
| "Falha de rede (codigo ...)" | Sem internet na hora. | Tentar de novo com Wi-Fi. |
| "Servidor retornou HTTP ..." | Implantação ou acesso errado. | Refazer o passo 3; acesso tem que ser "Qualquer pessoa". |
| "Servidor recusou o teste." | Token errado ou planilha não configurada. | Conferir `TELEMETRY_TOKEN` e `SHEET_ID` nas Propriedades do Script. |
| "Resposta inesperada (nao JSON)." | O servidor devolveu página, não JSON. | Quase sempre é código vazio ou implantação antiga: colar o código de novo e criar implantação nova. |
| "URL invalida..." | URL não termina em `/exec` ou token curto. | Copiar a URL `/exec` nova; token tem que ter 32 caracteres ou mais. |

## Resumo do que falta

- [ ] Marcio escolhe a planilha e anota o ID.
- [ ] Marcio escolhe ou gera o token.
- [ ] Colar o `Codigo.gs` no projeto e salvar.
- [ ] Configurar `TELEMETRY_TOKEN` e `SHEET_ID` nas Propriedades do Script.
- [ ] Criar implantação nova como app da web (Eu / Qualquer pessoa).
- [ ] Testar a URL `/exec` no navegador (tem que mostrar JSON).
- [ ] Testar no iPhone e jogar 2 minutos.
- [ ] Conferir as abas "Amostras" e "Travamentos" na planilha.

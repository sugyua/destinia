# Destinia iOS — Plano simples (só leitura, nada foi publicado no GitHub)

Data: 07/12/2026
Quem pediu: Marcio
Regra de ouro: o jogo foi feito para rodar a **16 quadros por segundo**. Isso é 62,5 milissegundos por quadro. Não tentar 30 ou 60 — isso deixaria o jogo acelerado e pioraria tudo. A meta é 16 estáveis, sem engasgo.

## O que é o Destinia, em poucas palavras

É um jogo de RPG que o Marcio adorava nos Androids antigos. A versão original era para iPhone e Android antigos, com outro tipo de processador (ARM32). Os iPhones novos usam outro processador (ARM64), por isso o jogo antigo não roda mais neles.

O Marcio está refazendo o jogo para voltar a rodar no iPhone, como se fosse um jogo novo lançado hoje.

## Caminho oficial escolhido: o nativo

Ficamos com o caminho **nativo** — o app feito para iPhone, que já está nos builds 31 a 34.

O caminho da web (o app que abre o jogo dentro de uma janelinha de navegador no iPhone) fica de lado. Ele foi um teste, é o mais lento e não é o que o Marcio quer no final.

## Onde o IPA nasce e onde ele fica

O IPA não fica guardado dentro dos repositórios. Ele nasce num computador do GitHub (GitHub Actions) e fica como anexo daquela montagem, na aba Actions.

- Caminho nativo (builds 31 a 34): o arquivo é o `TCIProbe-unsigned.ipa`, e fica disponível por **7 dias**. Passou disso, tem que montar de novo.
- Caminho antigo da web: o arquivo é o `Destinia-iOS-unsigned.ipa`, e fica por **30 dias**.

Para instalar: baixar o ZIP do anexo, tirar o `.ipa` de dentro e importar no **LiveContainer** no iPhone. O IPA vem sem assinatura, por isso precisa do LiveContainer. O iPhone só deixa 3 apps de fora da loja por vez. Usar sempre a mesma conta Apple e não apagar o app antes de atualizar, senão o save pode se perder. Fazer backup do save antes.

## O que cada repositório faz hoje

- **`sugyua/destinia` — o jogo de PC:** é o coração do projeto. É um programa que carrega a biblioteca original do jogo de Android e faz ela rodar com a ajuda de um tradutor. A lógica do jogo continua dentro dessa biblioteca antiga. É aqui que mora o código do iPhone nativo, na pasta `ios/TCIProbe` — mas só em versões antigas guardadas, não na versão principal de hoje (ver abaixo).
- **`sugyua/Destinia_IOS` — o app antigo, público:** é só uma casquinha em Swift, com 3 arquivos. Ela abre o jogo da web dentro de uma janelinha de navegador e cria um servidorzinho só dentro do celular. Não tem lógica de jogo própria. É o caminho da web, que vamos deixar de lado.
- **`sugyua/Destinia_iOS_Builds` — privado, a fábrica de IPAs:** não tem código do jogo. Só tem o README e as receitas de montagem. É ele que manda o GitHub montar o IPA e registra qual versão deu certo.

## O que está quebrado no build 34

O build 34 é o mais recente: versão 0.5.7, de 06/12/2026, com o título "desempenho". Ele foi feito depois de corrigir um erro do compilador.

O que eu encontrei, lendo todos os arquivos:

### 1. O código do iPhone não está na versão principal
A versão principal do `sugyua/destinia` parou em 08/11/2026. A pasta `ios/TCIProbe` não existe nela. O código do iPhone só existe em versões guardadas por número (as revisões fixadas) e em ramos com nomes como `codex/ios-b33-qr-fps`.

Ou seja: se alguém apagar esses ramos, o código some e ninguém acha mais.

### 2. Cada build aponta para um lugar diferente
- Build 29 → ramo `codex/ios-055-freeze-watchdog-b29`, versão 0.5.5
- Build 30 → ramo `codex/ios-055-checkpoint-symbols-20261116`, versão 0.5.5
- Build 31 → ramo `codex/ios-056-deep-telemetry-b31-20261116`, versão 0.5.5
- Build 32 → ramo `codex/ios-b32-telemetria`, versão 0.5.5
- Build 33 → ramo `codex/ios-b33-qr-fps`, versão 0.5.6
- Build 34 → revisão fixada `f79defbd...`, versão 0.5.7, que por dentro busca a revisão `a679129c...` ("corrigir a inicialização do Objective-C++ para o build 34")

O build 34, pelo menos, é o mais seguro nesse ponto: ele aponta para um número fixo, não para um ramo que pode mudar. Mas ainda assim, esse número não está na versão principal.

O arquivo que o build 34 chama é o `ios-device-diagnostics.yml`, na revisão `f79defbd...`. Eu consegui ler esse arquivo. Ele faz, em ordem:
1. Busca o código do Destinia na revisão `a679129c...`
2. Confere a versão do jogo e o Xcode
3. Baixa e monta a biblioteca libffi 3.4.6 para iPhone
4. Baixa e monta o tradutor Unicorn TCI para iPhone (ARM64)
5. Faz um teste simples do tradutor (o resultado tem que ser 42)
6. Lista o que falta ligar no jogo original
7. Roda os testes de ritmo de quadro, de travamento e de telemetria
8. Monta o app TCIProbe, versão 0.5.7, build 34, só em paisagem, para iOS 15 ou mais novo
9. Guarda o `TCIProbe-unsigned.ipa` por 7 dias

### 3. Um texto dentro do app ainda diz "build 33"
No arquivo `ios/TCIProbe/main.mm`, linha 589, o texto do relatório ainda diz "Destinia iOS 0.5.6 diagnostico build 33", mas o app já é 0.5.7 build 34. É só um texto errado, não quebra o jogo, mas confunde na hora de saber qual versão foi testada.

### 4. O build 29 não tem a trava de "só em repositório privado"
Os builds 30 a 34 têm uma trava que só deixa montar se o repositório for privado. O build 29 não tem. É bom padronizar.

### 5. O caminho da web ainda está vivo
O arquivo `private-ios-ipa.yml` ainda monta o IPA da web, só de forma manual. O README diz para não usar, mas ele continua lá e pode confundir. É o que monta o `Destinia-iOS-unsigned.ipa` com 30 dias.

### 6. Nada foi testado de verdade no iPhone ainda
A lista de testes para iPhone 15 Pro Max está toda desmarcada. Velocidade, som, controle e save ainda não foram confirmados no aparelho. Ou seja: o problema de desempenho ainda não foi medido. Não há número de FPS, nem de aquecimento, nem de bateria.

## O que impede 16 quadros estáveis hoje

### No caminho nativo (o oficial, TCIProbe)
O que já existe de bom:
- O ritmo de 16 por segundo já está no código (`frame_pacing.h`): cada quadro tem que durar 62,5 ms, e o código nunca tenta recuperar quadros atrasados acelerando o jogo.
- O build 34 já diminuiu a cópia da imagem de cada quadro e pula quadros iguais (que não mudaram).
- Já existe contador de FPS na tela, medição a cada 2 segundos (FPS, FPS da tela, tempo do tradutor ARM32, tempo de preparo, quadros lentos, temperatura) e um vigia de travamento.

O que ainda pesa:
- O jogo antigo ainda precisa ser traduzido na hora para o processador novo. Esse tradutor gasta tempo em cada quadro e é o principal suspeito da lentidão.
- A imagem do jogo é copiada em RGB565 (2 bytes por ponto) e convertida para mostrar na tela a cada quadro.
- Não dá para saber o quanto pesa cada parte sem medir no iPhone — os números só existem no aparelho.

### No caminho da web (o que vamos deixar de lado)
- O app Swift só abre uma janelinha de navegador, sem controle de ritmo de quadro. Não há trava de 16 por segundo aqui.
- O servidorzinho local (`LoopbackServer.swift`, porta 19406) lê o arquivo do disco toda vez que o navegador pede, sem guardar em memória, e fecha a conexão a cada resposta. Isso deixa o carregamento mais lento.
- Para ler os saves, ele lê todos os arquivos de save e converte tudo de novo, toda vez.
- Não há som nativo nesse caminho.

## A correção proposta, passo a passo (sem aplicar no GitHub ainda)

Nada abaixo foi publicado. É só o plano, para o Marcio aprovar.

### Passo 1 — Escolher um caminho só (já decidido)
- Oficial: nativo, TCIProbe, build 34.
- De lado: web, `Destinia_IOS` e o arquivo `private-ios-ipa.yml`. Não apagar ainda, só não usar.

### Passo 2 — Trazer o código do iPhone para um lugar visível
- Criar um ramo `ios/oficial-build34` no `sugyua/destinia` a partir da revisão `f79defbd...`.
- Trazer a pasta `ios/TCIProbe` e o arquivo `ios-device-diagnostics.yml` para a versão principal (ou para um ramo `ios-main`), para o código não sumir se os ramos `codex/...` forem apagados.
- Depois disso, o build 35 passa a apontar para esse lugar único, e não para 6 lugares diferentes.

### Passo 3 — Trocar os 6 atalhos por 1 só
- Hoje há 6 arquivos: `native-ios-b29.yml` até `native-ios-b34.yml`, cada um apontando para uma revisão diferente.
- Proposta: 1 arquivo só, `native-ios.yml`, que monta sempre a versão oficial. O arquivo pronto para revisão está nesta pasta: `native-ios-oficial-proposto.yml`.
- Manter os arquivos antigos até o novo provar que funciona. Não apagar antes.

### Passo 4 — Corrigir o texto da versão
- Em `ios/TCIProbe/main.mm`, linha 589, trocar "0.5.6 diagnostico build 33" por "0.5.7 build 34" — e, depois, fazer esse texto vir automático da versão do app, para não ficar desatualizado de novo.

### Passo 5 — Padronizar a trava de privado
- Colocar em todos os arquivos a mesma trava: só montar se o repositório for privado. O build 29 hoje não tem.

### Passo 6 — Testar no iPhone antes de mexer em código
Só o Marcio pode fazer isso, no aparelho dele. Quando ele puder:
1. Baixar o `TCIProbe-unsigned.ipa` do build 34 na aba Actions (lembrar: só fica 7 dias).
2. Instalar pelo LiveContainer, sem apagar o app antigo antes.
3. Jogar 10 minutos: 2 minutos no menu, 5 andando pelo mapa, 3 lutando.
4. Anotar: FPS no menu, andando e lutando; se o iPhone esquentou; se o save voltou depois de fechar e abrir o app.
5. Me avisar com esses números. Sem eles, qualquer mudança é chute.

### Passo 7 — Só depois, otimizar o que pesar mais
Com os números do teste, atacar nesta ordem:
1. O tempo do tradutor ARM32 (o número `arm_avg_ms` do relatório).
2. A cópia e a conversão da imagem de cada quadro.
3. O carregamento dos arquivos do jogo.

Nunca subir para 30 ou 60 quadros por segundo. A meta continua 16 estáveis.

## Arquivos prontos nesta pasta

- `PLANO.md` — este plano.
- `native-ios-oficial-proposto.yml` — um único atalho de montagem, pronto para revisão. Não foi enviado ao GitHub. Ele chama a mesma revisão do build 34 (`f79defbd...`), só com nome e comentários claros, e com a trava de privado.

## O que ficou para o Marcio decidir

1. Aprovar o caminho oficial nativo e deixar a web de lado?
2. Aprovar trazer o código do iPhone para um lugar visível e trocar os 6 atalhos por 1 só?
3. Quando ele pode testar o build 34 no iPhone e me passar os números de FPS, calor e save?

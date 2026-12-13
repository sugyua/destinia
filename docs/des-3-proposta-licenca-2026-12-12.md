# DES-3 — Proposta de licença e inventário de terceiros (2026-12-12)

Tarefa do backlog: classificar as pastas de assets (próprio/terceiro/
desconhecido) e **propor** a licença do código próprio. A decisão é do
Marcio; nada foi licenciado por este documento. O inventário completo ficou
em `THIRD_PARTY.md` (atualizado no mesmo PR).

## Fatos conferidos na `main` (b0cb58f)

- Repositório público, sem `LICENSE` (`license: null` na API): hoje vale o
  padrão de direitos autorais sobre o código próprio — ninguém tem permissão
  expressa de copiar, modificar ou redistribuir o host.
- `game/` são 888 dos 1.451 arquivos (53% dos bytes): APK original extraído
  da Everple/GAMEVIL, incluindo `classes.dex`, a biblioteca ARM e o
  certificado `META-INF/CERT.RSA`. Está fora do ZIP curado e dos arquivos
  automáticos de tag (`export-ignore`), mas continua público na árvore e no
  histórico.
- Derivados/desconhecidos: `ios/AppIcons/` (origem não documentada),
  captura de gameplay em `docs/assets/`, vetores de teste gerados do binário
  original e a tradução PT dos textos.
- Dependências são externas (nada vendorizado): SDL2/SDL2_mixer/zlib
  (permissivas) e **Unicorn (GPL-2.0)** — distribuir binário ligado ao
  Unicorn pode impor obrigações copyleft sobre o conjunto; conferir a
  versão e a forma de ligação antes de qualquer release com executável.

## Opções

### A. Manter sem licença, com aviso explícito (recomendada por ora)

Adicionar ao README/`THIRD_PARTY.md` a frase: "código próprio sem licença
concedida; `game/` e derivados pertencem aos detentores originais". É o
estado atual tornado explícito, sem prometer direitos que esbarram no
material de terceiro e sem fechar portas: licenciar depois é fácil,
deslicenciar é impossível para cópias já distribuídas.

### B. MIT só para o código próprio

`LICENSE` MIT com cláusula de escopo nomeando o que **não** cobre (`game/`,
`ios/AppIcons/`, captura, vetores, tradução). Permite reuso do host por
terceiros, mas um `LICENSE` na raiz de um repo que contém o APK original
pode ser lido (por humanos e por scanners automáticos) como se cobrisse
tudo. Só faz sentido se o objetivo for atrair contribuidores/reuso — e
idealmente depois de tirar `game/` da árvore pública.

### C. GPL-2.0-or-later para o código próprio

Alinha o host ao copyleft do Unicorn, simplificando a distribuição de
binário ligado a ele. Em troca, impõe copyleft a qualquer reuso e continua
sem resolver o material de terceiro. Faz sentido se a distribuição de
executável completo virar o caminho principal.

## Recomendação

**Opção A agora**, porque o gargalo jurídico real não é a licença do host —
é `game/` público na árvore. Licenciar o código próprio antes de decidir o
destino de `game/` (manter, mover para fora do repo público ou outra
solução) cria uma aparência de regularidade que o conteúdo não sustenta.
Quando esse destino for decidido, revisitar B × C conforme o objetivo
(reuso permissivo × binário distribuível com Unicorn).

Decisões que ficam com o Marcio: (1) destino de `game/` no repo público;
(2) licença do código próprio (A/B/C); (3) origem dos `AppIcons` — se forem
arte original recortada, registrar isso em `THIRD_PARTY.md`.

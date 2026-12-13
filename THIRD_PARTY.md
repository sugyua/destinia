# Componentes originais e dependências

`AGENTS.md` exige revisão e autorização antes de enviar arquivos originais de
terceiros. Inventário conferido na `main` em 2026-12-12 (DES-3): 1.451 arquivos,
13.818.474 bytes. A proposta de licença do código próprio, ainda **não
decidida**, está em `docs/des-3-proposta-licenca-2026-12-12.md`.

## Classificação da árvore

| Caminho | Arquivos | Bytes | Classificação |
| --- | ---: | ---: | --- |
| `game/` | 888 | 7.343.657 | **Terceiro** — APK original extraído (ver abaixo) |
| `ios/` | 81 | 3.482.141 | Próprio, exceto `AppIcons/` e derivados listados abaixo |
| `docs/` | 141 | 1.347.892 | Próprio, exceto `docs/assets/` (captura do jogo original) |
| `common/` | 77 | 534.282 | Próprio (cabeçalhos chamam APIs de terceiros, sem código vendorizado localizado) |
| `tests/` | 119 | 378.609 | Próprio |
| `.github/` | 34 | 147.931 | Próprio |
| `host_zoom/`, `host/` | 4 | 207.483 | Próprio |
| `scripts/`, `tools/`, `launcher/`, `diagnostico/`, `Claude/` | 48 | 217.429 | Próprio |
| Raiz (README, `.bat`/`.ps1`, metadados) | 22 | 70.989 | Próprio |
| `release/` | 37 | 88.061 | Próprio (notas e manifesto, sem binários) |

Nenhum arquivo `LICENSE`/`COPYING`/`NOTICE` de dependência foi localizado na
árvore: as bibliotecas abaixo são externas, não vendorizadas.

## Dados originais do jogo (terceiro)

A pasta `game/` é o APK original do Destinia Android extraído (jogo da Everple,
publicado pela GAMEVIL, conforme `AGENTS.md`). Contém `classes.dex`,
`lib/armeabi/libdestinia_jni.so`, `resources.arsc`, `AndroidManifest.xml`,
`res/` (52 arquivos), `assets/` (828 arquivos) e `META-INF/` — incluindo
`CERT.RSA`, o certificado de assinatura do APK original. Esses arquivos
**não integram o ZIP curado de fontes** e o `.gitattributes` marca `/game`
como `export-ignore` para os arquivos automáticos de tag, mas eles permanecem
na árvore Git e no histórico, acessíveis no repositório público.

Esta preparação não estabelece autorização de redistribuição desses dados nem
altera sua licença. Antes de publicar uma distribuição completa, revisar a
autorização aplicável. Um arquivo dentro da pasta é próprio:
`game/lib/armeabi/analisar.py` (script de análise).

## Derivados e origem desconhecida

| Caminho | Tamanho | Situação |
| --- | ---: | --- |
| `ios/AppIcons/` (9 PNG) | 1.658.661 | Origem não documentada — presumir derivado da arte original até prova contrária |
| `docs/assets/gameplay-quadro-340.png` | 110.073 | Captura real do motor original (DES-22) — imagem derivada de terceiro |
| `ios/TCIProbe/test_vectors_u3.txt` | 849.650 | Vetores gerados a partir do comportamento do binário original — derivado |
| `ios/TCIProbe/portuguese_text.h` | 67.254 | Tradução PT dos textos originais — obra derivada dos textos de terceiro |

## Bibliotecas do host (externas, não vendorizadas)

| Componente | Uso | Licença típica (conferir na distribuição) |
| --- | --- | --- |
| SDL2 | Janela, framebuffer, entradas e inicialização de áudio | zlib |
| SDL2_mixer | Música e efeitos; dependência opcional | zlib |
| Unicorn | Emulação da CPU ARM | GPL-2.0 (verificar a versão usada e o efeito sobre binários distribuídos) |
| zlib | Descompressão dos sprites originais do Códex | zlib |
| Runtime UCRT64/MinGW e codecs | Dependências do executável e das bibliotecas compiladas | várias |

Nenhuma DLL é incluída no ZIP curado. Dependências externas que exigem
instalação no PC ficam fora do arquivo da release e são informadas na seção
**Dependências** do README. Para um executável futuro, identificar e
documentar as versões e dependências transitivas efetivamente usadas, com
instruções de instalação separada, e revisar as licenças dos componentes
efetivamente distribuídos — em especial a do Unicorn, copyleft, antes de
distribuir binário ligado a ele.

> Nota de atualização (DES-3): a versão anterior deste arquivo citava
> `web/dist/vendor/unicorn_arm.js` e arquivos `ORIGEM.txt`/`UNICORN-LICENSE.txt`/
> `BRIDGE-PATCH.txt`; a versão Web foi removida do repositório (PR #34) e esses
> caminhos não existem mais na `main`.

## Código do host

Não há licença de projeto na árvore (`license: null` na API do GitHub) e
nenhuma foi atribuída sem decisão do autor. Sem licença, valem os direitos
autorais padrão sobre o código próprio — mas isso não cobre nem autoriza os
arquivos de terceiro acima. Opções e recomendação em
`docs/des-3-proposta-licenca-2026-12-12.md`.

## Limite do pacote curado

Os ZIP/TAR automáticos gerados pelo GitHub para uma tag são distintos do ZIP
curado. O `.gitattributes` exclui `game/` (e `Claude/`, relatórios e logs
selecionados) desses arquivos automáticos. Isso não remove arquivos da árvore
Git ou do histórico.

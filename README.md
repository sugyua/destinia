# Destinia

![Gameplay do Destinia: grupo de personagens numa ruína com portal roxo e diálogo do Tamur](docs/assets/gameplay-quadro-340.png)

*Captura real do motor ARM32 original em execução (quadro 340 da navegação
automatizada do workflow `ios-stage-navigation.yml`, 12/12/2026, a partir da
`main` atual; imagem nativa de 400×240 ampliada 2× sem suavização, sem dados
pessoais). Para gerar uma nova: rode esse workflow manualmente e use os
quadros do artefato `Destinia-Stage-Navigation`.*

## Status atual (fonte única)

Esta é a **única seção de versão/status** deste README. Ao publicar uma
versão nova, atualize somente esta tabela (e o arquivo `VERSION`, quando for
o PC); as seções de "Novidade"/"Novidades" abaixo e em
`docs/historico-versoes.md` são histórico por versão e não descrevem o
estado atual. Em caso de divergência entre esta tabela e uma
seção histórica, vale esta tabela e a [página de releases](https://github.com/sugyua/destinia/releases).

| Plataforma | Versão atual | Estado |
| --- | --- | --- |
| PC (Windows) | **0.17.4 Beta** — arquivo `VERSION` = `0.17.4` | Download publicado: [release `v0.17.4-beta`](https://github.com/sugyua/destinia/releases/tag/v0.17.4-beta) (02/11/2026, pacotes de fontes e Windows x64 verificados). A tag `v0.17.4-beta.1` (05/11/2026) não contém arquivos de instalação. Correções posteriores na `main` ainda não fazem parte do download publicado. |
| iOS nativo | **0.5.7, build 47** (fonte canônica na `main`, em [`ios/`](ios/README.md)) | Builds 44–47 ainda não testadas no iPhone; última linha de base medida no aparelho: build 35 (07/12/2026), FPS típico 11,68 e `arm_peak` máximo de 2.324 ms. Meta: 16 fps sustentados (62,5 ms/quadro — o jogo foi feito para 16 FPS; não tentar 30/60). Estado e plano de teste em [`docs/BUILD47-OFICIAL.md`](docs/BUILD47-OFICIAL.md); histórico das builds 35–47 em [`docs/CHANGELOG-35-47.md`](docs/CHANGELOG-35-47.md). A build 44 continua preservada na branch `ios/oficial`. Roda o jogo original ARM32 traduzido, sem WebView. |

- **Motor original × expansões:** o aplicativo roda o motor Android original
  **1.0.6**. Os sistemas de Códex, títulos, Mago, dificuldades, inventário e
  outras expansões do PC **não estão automaticamente ativos** no iOS; veja a
  [matriz de portabilidade](ios/PORTING_0174.md).
- **Beta:** pode apresentar bugs, travamentos e funcionalidades incompletas.
  Faça backup dos saves antes de atualizar. No iOS, depois de instalar ou
  atualizar, reative a telemetria no botão **NUVEM** ("Testar e ativar") e
  faça cópia do save antes de testar build nova.
- **Instalação:** [Instalação e dependências](INSTALL.md) ·
  [Releases e histórico de mudanças](https://github.com/sugyua/destinia/releases).

### Código próprio × assets e código de terceiros

| Origem | O que é |
| --- | --- |
| Código próprio deste projeto | Hosts PC (`host/`, `host_zoom/`, `common/`), port iOS nativo (`ios/`), scripts de compilação/empacotamento (`scripts/`), testes (`tests/`) e a documentação. |
| Jogo original (terceiros) | A pasta `game/` é o APK original do Destinia Android extraído: biblioteca ARM, assets gráficos, áudio e textos originais. Não é código deste projeto, não é um programa para instalar no Windows e não entra no ZIP curado de fontes; os hosts apenas leem esses dados em execução. |
| Dependências externas | SDL2, SDL2_mixer, Unicorn e zlib (ver seção **Dependências**), instaladas separadamente pelo usuário; não acompanham os pacotes da release. |

---

## Novidade 0.17.4 Beta — Sincronização com releases 0.17.x

- Auto-poção usa as poções do inventário e a rotina nativa; falha não recuperável de restauração do atalho é propagada ao tratamento de erro do host.
- O Mago dos Bosses lê o saldo real de ouro. O rastreador de missões no Zoom foi afastado da faixa superior.
- Os resets pagos de atributos e habilidades do Mago ficam temporariamente indisponíveis por segurança e não cobram ouro.
- Esta versão não corrige automaticamente a mana já acima do máximo, nem o crédito de contratos ou recompensas antigas. Barra de abas duplicada e escala de inventário/status continuam em investigação.
- **Quarta classe jogável (Mago):** Investigação e ensaio experimental concluídos como inviáveis na estrutura original da ROM (`libdestinia_jni.so`). O motor ARM possui tabelas estáticas de exatamente três classes (273 bytes para habilidades e 252 bytes para atributos), seletor em módulo 3 e rotinas de renderização rígidas. Qualquer tentativa de estender para uma 4ª classe gera conflitos de layout, corrupção de offsets de memória ou sobreposição artificial no framebuffer. O jogo mantém seu escopo estável com as 3 classes originais.
- A Web não foi alterada nesta entrega de PC.

## Novidade 0.17.3 Beta

- Amplia proporcionalmente o menu principal no modo Zoom e ajusta o clique para a imagem exibida.
- Mantém a câmera e o enquadramento do jogo e dos demais painéis.
- **Auto-poção:** a versão atual pode alterar a mana e consumir itens incorretamente. Desative-a com H a cada inicialização; a correção está em um PR separado.

## Novidade 0.17.2 Beta — Confirmação de saves Web

- Após falha no carregamento inicial, envios de saves ficam desativados até um carregamento confirmado; o progresso permanece em memória e a cópia remota não recebe a sessão iniciada sem confirmação.
- Gravação online só é confirmada após HTTP de sucesso e `ok: true`; erros e confirmações negativas mantêm aviso separado do FPS.
- Carregamento de saves decodifica toda a resposta antes de atualizar os arquivos em memória. Sidecars protegidos são preservados.

## Novidade 0.17.1 Beta — Inicialização segura

- Hosts normal/Zoom encerram com diagnóstico se Unicorn não abrir, mapear uma das cinco regiões essenciais ou instalar hooks de stubs/retorno.
- Save é preparado somente após o boot essencial: falhas de abertura, mapeamento ou hooks essenciais não criam pasta, recuperam journal nem geram backup.
- Cleanup do emulador parcial preservado; endereços ARM, câmera/Zoom, ritmo e formatos de save inalterados.

## Novidade 0.17.0 Beta — Interface original

- Molduras, fontes e cursor originais nas interfaces adicionadas, com cache e composição sem alterar saves.
- Missões mostram título, objetivo e destino também na Web; toque e desenho compartilham a mesma geometria e não cobrem menus originais.
- Catálogo, baú, contratos, arena/refino, inventário e avisos revisados para 400×240 e 800×480; UI externa do navegador segue a paleta original.
- Companheiros usam recursos cosméticos originais pet3/pet14/pet21 e retrato boss8; IDs, nomes e bônus expandidos preservados.

## Histórico de versões

As novidades das versões 0.16.0 e anteriores, o histórico do iOS nativo
(build 20) e a tabela de releases em ordem de lançamento foram movidos
para [`docs/historico-versoes.md`](docs/historico-versoes.md) (DES-13),
sem perda de conteúdo.

## Arquitetura

O host em C++17 executa a biblioteca ARM original do Destinia Android com Unicorn. SDL2 apresenta o framebuffer RGB565 e recebe entradas; SDL2_mixer habilita áudio opcional. A lógica original continua na biblioteca ARM.

| Diretório | Finalidade |
| --- | --- |
| `host` | Host 400×240 |
| `common` | Logs, backups, configuração compartilhada e validação ELF usados pelos dois hosts |
| `host_zoom` | Zoom out 800×480, mapas pequenos centralizados com fundo cinza, tela cheia proporcional com F11, tradução PT e trace de viewport |
| `game` | APK original do Destinia Android extraído; recursos necessários em execução, não incluídos no ZIP curado de fontes |
| `docs` | Decisões e histórico técnico; documentos antigos podem estar desatualizados |
| `release` | Manifesto e notas das versões |
| `scripts` | Compilação, configuração de saves e empacotamento dos fontes revisados |
| `tests` | Testes de distribuição, diagnóstico, suporte, falhas do host e zoom |

O repositório atual não inclui saves pessoais, logs de partidas, relatórios locais ou cópias antigas dos fontes. O `.gitignore` impede o envio acidental desses arquivos. A documentação técnica histórica pode citar arquivos removidos na limpeza; os fontes ativos estão em `host` e `host_zoom`.

## Recursos presentes no código

- Entradas por teclado, mouse e gamepad.
- Saves redirecionados; no Windows, o padrão é `%LOCALAPPDATA%\Destinia\save`.
- Música e efeitos quando compilado com SDL2_mixer.
- HUD de experiência, modo sem janela e capturas BMP.
- Português brasileiro por padrão nos dois hosts, inglês opcional e trace F9 no `host_zoom`.
- Códex dentro do menu do jogo, com retratos, descobertas, contagem de mortes e detalhes de monstros.
- Configuração de UI/controles, áudio, comandos, save compartilhado e modos clássico/expandido.

A presença no código não equivale a validação completa de gameplay. O host_zoom usa framebuffer 800×480 para zoom out, mapas pequenos centralizados, fundo cinza fora dos limites do mapa e UI nativa proporcionalmente menor. Oferece tela cheia com `--fullscreen` e alternância por F11. Em 3440×1440, o jogo ocupa 2400×1440 com barras laterais de 520 pixels. O autor confirmou teste no PC e iPhone; isso não comprova campanha completa. Compras reais e recursos online continuam indisponíveis.

## Dependências

As dependências externas devem ser instaladas separadamente no PC do usuário. **Não serão incluídos no arquivo da release instaladores, ferramentas de compilação ou bibliotecas externas que o usuário precise instalar.**

| Dependência | Quando é necessária |
| --- | --- |
| Windows 64 bits e MSYS2 UCRT64 | Ambiente de execução atualmente esperado pelos launchers; instalação padrão em `C:\msys64` |
| SDL2 e Unicorn para UCRT64 | Execução do host e emulação ARM, com suas dependências transitivas disponíveis no mesmo ambiente |
| zlib para UCRT64 | Leitura dos sprites originais comprimidos das miniaturas do Códex nas compilações atuais da `main` |
| SDL2_mixer e suporte OGG/MP3 | Áudio, quando habilitado na compilação |
| Compilador C++17, CMake ≥ 3.16, Ninja e pkg-config/pkgconf | Somente para quem compilar os fontes |
| Python ≥ 3.10 | Somente para testar ou gerar pacotes |
| Windows PowerShell 5.1 | Inicializadores (validacao de VERSION), diagnóstico e configuradores; normalmente já acompanha o Windows |

Instale o MSYS2 pela [página oficial](https://www.msys2.org/) e use o gerenciador de pacotes desse ambiente. Consulte [INSTALL.md](INSTALL.md) para verificar os pacotes e compilar. O pacote Windows exige também o SDL2_mixer, pois os EXEs são compilados com áudio. Instale seus pacotes e dependências transitivas pelo MSYS2; não copie DLLs avulsas.

A pasta `game` é o APK Android extraído, conforme informado pelo autor. Não é um programa para instalar no Windows: o host lê a biblioteca ARM, os assets e o áudio diretamente dessa pasta. Ter esses dados não substitui as dependências listadas acima.

## Compilar com duplo clique

Abra **Compilar Destinia.bat** para compilar os dois hosts. Depois use **Abrir Destinia.bat** para o normal ou **Abrir Destinia Zoom 800x480.bat** para o zoom. Mantenha o BAT e `scripts/compile_windows.sh` na pasta do projeto. O compilador usa o MSYS2 UCRT64 já instalado em `C:\msys64`; não instala nem baixa dependências. Feche o jogo antes de compilar. As ferramentas necessárias estão na seção Dependências e em INSTALL.md.

O compilador e seus scripts atuais acompanham o [pacote de fontes da release](https://github.com/sugyua/destinia/releases); use sempre os arquivos da mesma versão.

## Desenvolvimento e distribuição

Para testar uma instalação existente, execute **[Testar Destinia.bat](Testar%20Destinia.bat)** na raiz do projeto. Ele verifica a inicialização dos dois hosts, usa cópias dos saves e reúne logs/capturas em `relatorios`. No menu, escolha **1 para o novo teste de câmera do host_zoom** ou **2 para o roteiro geral**. O modo guiado geral acompanha testes de gameplay, salvar/reabrir, câmera, mouse, áudio e controle. Veja o [roteiro completo](diagnostico/COMO_TESTAR.md). Não instala dependências nem altera o código do jogo; testes visuais dependem da sua observação.

O relatório é salvo ao longo da sessão e informa quando está parcial. Após cada execução, o diagnóstico também destaca compras observadas, alterações de cash e a rede aguardando resposta; esses avisos não significam que o problema da loja foi corrigido.

Para esta versão, use o diagnóstico incluído no pacote completo de fontes da mesma versão, com EXEs da mesma versão. Não sobreponha os auxiliares antigos da main: eles podem não incluir as proteções de preferências da 0.6.

Consulte [INSTALL.md](INSTALL.md) para compilar e executar com dados próprios compatíveis. Os launchers existentes continuam voltados ao ambiente de desenvolvimento MSYS2 em `C:\msys64\ucrt64\bin`; não são launchers portáteis.

Para verificar o empacotador, com Python 3.10 ou superior:

```sh
python -m unittest discover -s tests -v
python scripts/package_release.py --out dist/release-0.12.1
```

No Linux, o comando pode ser `python3`. O empacotador cria ZIP e SHA-256, não compila executáveis. Não sobrescreve artefatos existentes. A reprodução byte a byte foi verificada com a mesma versão de Python/zlib; outras versões podem mudar a compressão.

O [manifesto](release/manifest.json) identifica a base e os arquivos da 0.12.1. O workflow Windows compila/testa os EXEs e gera um pacote separado; o empacotador de fontes não compila executáveis. Consulte o [roadmap](docs/ROADMAP.md) para as etapas seguintes.

## Planejamento histórico e propostas

O planejamento histórico, os complementos, as ideias propostas e os
sistemas de loot/economia planejados foram movidos para
[`docs/planejamento-historico.md`](docs/planejamento-historico.md)
(DES-13), sem perda de conteúdo.

## Política de atualização e distribuição

Quando uma correção ou funcionalidade do Destinia estiver **implementada e validada**, ela deverá ser comunicada no README e no CHANGELOG, registrada na [central das IAs](https://github.com/sugyua/ai-progress-shared/issues/4) e publicada como **nova versão em [GitHub Releases](https://github.com/sugyua/destinia/releases)**, com arquivos Windows pertinentes, fontes e checksums. Código experimental em branch ou PR **não é** uma versão jogável publicada. As Releases anteriores permanecem disponíveis; testes automatizados e testes reais são identificados separadamente.

**Estado Web atual:** consulte a versão/revisão e o status de deployment no início deste README; referências antigas abaixo são históricas.

**Correção visual em preparação:** a prévia da décima aba e a mão apontadora do menu estão em [PR #3 (rascunho)](https://github.com/sugyua/destinia/pull/3), **não incluído na 0.9.1 Beta publicada** e não implantado na web. Precisa de testes e release própria antes de ser anunciado como corrigido.

## Publicação

Pacotes oficiais e histórico detalhado ficam em [Releases](https://github.com/sugyua/destinia/releases). A `main` contém os lotes de desenvolvimento indicados acima; a versão0.9 tem o escopo das notas de release e os complementos foram transferidos à 0.9.1 por decisão do autor. O autor confirmou testes da base no PC/iPhone; isso não comprova campanha completa ou validação manual de cada mudança nova.

O ZIP curado não inclui biblioteca original, APK, DEX, assets, áudio, saves ou DLLs de terceiros. Consulte [THIRD_PARTY.md](THIRD_PARTY.md). Não foi definida uma licença para o código do host nesta etapa.

Se quiser ajudar no projeto, entre em contato comigo pelo WhatsApp: [+55 21 97468-6880](https://wa.me/5521974686880).

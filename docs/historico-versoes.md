# Histórico de versões do Destinia

Seções de "Novidade"/"Novidades" movidas do `README.md` na DES-13
(2026-12-12), sem alteração de conteúdo, para o README ficar abaixo de
25 KB. O estado atual fica na seção "Status atual (fonte única)" do
[README](../README.md); em caso de divergência, vale aquela tabela.

## Novidade 0.16.0
- No inventario, abra o painel de filtros e selecione LOTE. Confira a previa antes de confirmar; ate 50 itens elegiveis sao desmontados pelo fluxo ARM original. Itens protegidos e equipados ficam de fora. Esc cancela. F8 executa/confirma em duas etapas.

## Novidade 0.15.0
- Ctrl+F3 mostra PV/PM maximos, ATK, DEF, HIT, EVA, CRI e BLD sem alterar o personagem.

## Novidade 0.14.0
- F12 abre o painel de diagnostico nos hosts normal e Zoom.

## Correções da 0.12.1 Beta

- Atalhos Web F4/F5/F8 encaminhados ao jogo com proteção de repetição e F5 durante pausa.
- Notas atuais obrigatórias no pacote; VERSION, manifesto e documentação alinhados.
- DLLs externas excluídas do novo pacote. Releases anteriores preservadas.
- [Validação e limitações](VERIFICACAO_0.12.1.md) · [Notas](../release/NOTAS_0.12.1.md).

## Novidades da Versão 0.12.0 — Modo Abissal Supremo e Título Senhor do Abismo

- **Modo Abissal Hardcore Completo**:
  - **100% Aura de Elite:** Todos os monstros do mapa passam a nascer compulsoriamente como elites (`monster+0x4c = 1`), transformando toda a campanha no desafio definitivo.
  - **Escalonamento Brutal:** 6.0x de Vida e 6.0x de Dano base em relação ao modo normal.
  - **Zero Bônus de Drop:** Tabela de recompensas e raridades preservadas nos valores idênticos aos da campanha normal, servindo puramente como teste definitivo de teoria de builds e reflexos.
- **Título Lendário "Senhor do Abismo"**:
  - Desbloqueado ao derrotar Diablo (`species 108`) no Modo Abissal.
  - Concede **+150% em todos os status principais** (ATK, DEF, PV, PM).
  - Persistência isolada no sidecar `titles-v1.txt` (PC) e `localStorage` (Web).
- **Aba de Títulos no Mago dos Bosses (5ª Aba: [TITULOS])**:
  - 5 abas integradas ([CHEFES], [TORRE], [MASCOTES], [SANTUARIO], [TITULOS]).
  - Gerenciamento completo de títulos desbloqueados com aplicação imediata dos buffs no herói.

## Histórico — Destinia iOS Nativo (ARM64 / Unicorn TCI) — v0.5.3 (Build 20)

> Seção histórica da build 20, superada pela build atual indicada em **Status atual** no topo deste README. As afirmações de desempenho abaixo descrevem aquela entrega e não a medição atual no aparelho.

- **Port Nativo para iPhone / iOS (IPA)**:
  - Execução do binário Android ARM32 via emulador Unicorn TCI com acelerações nativas C++ para Apple Silicon.
  - **Suporte Completo a Controles Físicos USB-C, Lightning e Bluetooth (v0.5.1 - v0.5.3)**:
    - Integração nativa com `GameController.framework`.
    - Mapeamento idêntico à versão de PC (DualSense): Ataque no `X`, Voltar no `Círculo`, Poções no `L1` (HP) e `R1` (Mana), Menu no `Start`, Salvar no `Select` e Habilidades no `Analógico Direito (RS)`.
    - Ocultação dos botões virtuais da tela (100% transparentes) com bloqueio de toque quando o controle está conectado.
  - **Tradução Completa em Português (PT-BR) (v0.5.0)**:
    - Textos da história, diálogos, itens, monstros, habilidades e menus 100% em português brasileiro, injetados no carregador de assets nativo C++ (`portuguese_text.h`).
  - **Aceleração Nativa C++ para Dano Crítico (_Grp_drawScreen16 e _Grp_drawAlpScreen16)**:
    - Elimina o gargalo crítico de **1,75 milhão de instruções interpretadas por frame**, reduzindo o tempo de renderização de ~168 ms para microssegundos em memória direta.
    - Na época, dano crítico, brilhos e overlays foram relatados a 16 FPS (41,9 ms ARM32); a medição posterior no aparelho (build 35) ficou abaixo da meta — ver **Status atual**.
  - **Pipeline de Gráficos e Cache de Paleta**: Acelerações diretas em memória RAM/Heap para cópia de colunas de sprites, Alpha Row, Dodge16 e FillRect.
  - **Temporização Precisa de 16 Hz**: Agendamento em nanossegundos via GCD e CADisplayLink com tolerância de 0,5 ms.
  - **HUD de Diagnóstico em Tempo Real**: Métricas completas de FPS, tempo de frame, ARM32, memória RAM, temperatura do dispositivo e Top 5 funções ARM32 mais lentas.
  - **Ícones Oficiais do Destinia**: Empacotamento de ícones em todas as resoluções de tela (AppIcon20x20 até 1024x1024) no bundle IPA e Info.plist.

## Novidades da Versão 0.11.0 Beta — Catálogo de Armamentos, Baú Compartilhado e Contratos Offline (Bounties)

- **Catálogo Completo de Equipamentos e Complecionista (F4)**:
  - 48 equipamentos canônicos catalogados: 24 Armas (Espadas, Pistolas/Canhões e Adagas) e 24 Armaduras (Peitorais leves, médios e pesados), distribuídos em 8 patamares por classe (Guerreiro, Atirador e Ladino).
  - 5 patamares de raridade por equipamento (Comum, Mágico, Raro, Épico e Lendário), totalizando 240 entradas colecionáveis.
  - Alternância imediata de categoria entre Armas e Armaduras via tecla `T` ou toque no botão de categoria.
  - Varredura em tempo real do inventário em busca de novas descobertas, com cálculo proporcional de progresso e sinergia com o título `Complecionista` (+100% de atributos principais ao completar).
  - Persistência transacional e segura no sidecar `weapons-catalog-v1.txt` (PC) e `localStorage` (Web).
- **Baú Compartilhado entre Personagens / Shared Stash (F5 / B)**:
  - Capacidade ampliada para 48 slots divididos em 2 páginas de 24 itens, acessível a qualquer momento ou em cidades.
  - Permite transferir armamentos, elmos, armaduras, luvas, botas, acessórios e consumíveis entre todos os saves do jogador.
  - Preservação estrita da integridade: gravações atômicas em `shared-stash-v1.txt` com checksums e backups, sem tocar na estrutura binária dos arquivos `save*.dat` originais.
  - Interface intuitiva com destaque por cor de raridade, navegação por teclado e toque nas duas páginas.
- **Sistema de Bounties / Contratos Offline Repetíveis (F8 / C)**:
  - 3 contratos diários gerados por slot de personagem: Caça a Monstros Comuns (ex: Soldados Imperiais), Caça a Chefes (ex: Diablo) e Desafios de Caça Épica.
  - Contabilização automática e sem overhead de abates através do hook ARM nativo de derrota de monstros.
  - Resgate instantâneo de recompensas com premiações balanceadas em Ouro e Cash offline.
  - Interface com barra de progresso em tempo real, status de resgate e persistência em `bounties-v1.txt` (PC) e `localStorage` (Web).
- **Otimizações Críticas e Performance Web (Mobile / Safari iOS)**:
  - Resolução definitiva de gargalos em navegadores móveis: tabela de busca (LUT) RGB565 -> RGBA32 de 256 KB, acelerando o desenho de quadro para ~0.35ms (ganho de 7x de performance).
  - Pacing do Web Worker acionado diretamente pela janela principal (`nextFrame`), evitando o estrangulamento de segundo plano do Safari (que limitava a 3 FPS). Framerate cravado em 16 FPS.
  - Avanço automático suave pelas telas de apresentação (Everple / Gamevil / Logos) e suporte a toque para pular direto para o menu inicial.
  - 119 testes unitários automatizados passando com 100% de sucesso.

## Novidades da Versão 0.10.3 Beta — Dificuldades Canônicas e Modo Abissal

- **Sistema Canônico de Dificuldades (Normal, Difícil, Pesadelo, Inferno e Abissal)**:
  - Multiplicadores de HP, Dano recebido, XP de abate e Ouro gerado implementados via hooks ARM nos executáveis nativos `destinia_host.exe` e `destinia_host_zoom.exe`.
  - Normal (1.0x), Difícil (1.5x/1.3x), Pesadelo (2.5x/1.8x), Inferno (4.0x/2.5x) e Abissal (6.0x/4.0x).
  - **Modo Abissal com Zero Bônus de Itens**: Taxas, chances, qualidade e integridade do RNG de drops de itens permanecem rigorosamente idênticos aos da campanha original, funcionando como teste supremo de maestria (validado deterministicamente em 256 seeds).
  - Escala proporcional de vida sem empilhar em respawns/reloads e sem reviver monstros mortos.
  - **Congelamento de Tier na Morte (`deadTier`)**: Dificuldade congelada no instante do abate, impedindo exploits de XP/ouro ou obtenção indevida de liberações ao trocar de menu durante animações de morte.
- **Interface e Navegação**:
  - Menu Sistema inclui o botão **Mudar Dificuldade**, permitindo alternar apenas entre os níveis liberados para o personagem.
  - Indicador da dificuldade atual exibido ao lado da classe na tela de Seleção de Personagem (apenas em slots com save).
  - Desbloqueio progressivo: derrotar o Boss Final Diablo (`species 108`) libera o próximo nível de dificuldade no slot correspondente.
- **Persistência Transacional Segura**:
  - Saves binários originais `save*.dat` 100% preservados. Desbloqueios e configurações gravados atomicamente no sidecar `difficulty-unlocks-v1.txt`.
  - Homologado em testes nativos nos dois hosts e auditado pelo Sentinel (Score 10/10).

## Novidades da Versão 0.12.0 — Modo Abissal Supremo e Título Senhor do Abismo

- **Modo Abissal Hardcore Completo**:
  - **100% Aura de Elite:** Todos os monstros do mapa passam a nascer compulsoriamente como elites (`monster+0x4c = 1`), transformando toda a campanha no desafio definitivo.
  - **Escalonamento Brutal:** 6.0x de Vida e 6.0x de Dano base em relação ao modo normal.
  - **Zero Bônus de Drop:** Tabela de recompensas e raridades preservadas nos valores idênticos aos da campanha normal, servindo puramente como teste definitivo de teoria de builds e reflexos.
- **Título Lendário "Senhor do Abismo"**:
  - Desbloqueado ao derrotar Diablo (`species 108`) no Modo Abissal.
  - Concede **+150% em todos os status principais** (ATK, DEF, PV, PM).
  - Persistência isolada no sidecar `titles-v1.txt` (PC) e `localStorage` (Web).
- **Aba de Títulos no Mago dos Bosses (5ª Aba: [TITULOS])**:
  - 5 abas integradas ([CHEFES], [TORRE], [MASCOTES], [SANTUARIO], [TITULOS]).
  - Gerenciamento completo de títulos desbloqueados com aplicação imediata dos buffs no herói.

## Novidades da Versão 0.11.0 — Expansão Completa de Conteúdo, Suporte Integral a Controles USB e QoL

- **Suporte Integral a Controles USB / Gamepads (PC e Web)**:
  - Todas as funcionalidades, telas secundárias e recursos de QoL agora possuem integração nativa e completa com controles USB/gamepads convencionais (Xbox, PlayStation, genéricos D-Input/X-Input):
    - **Guia Visual no Rodapé (OSD)**: Segurar o botão `SELECT` (ou `BACK`) exibe em tempo real uma faixa translúcida no estilo Gamevil indicando todos os atalhos disponíveis.
    - **`R3` (Clique do Analógico Direito)**: Alterna ativação imediata da **Auto-Poção** inteligente.
    - **`L3` (Clique do Analógico Esquerdo)**: Liga/desliga o **Rastreador de Missões (Quest Tracker)** no HUD.
    - **`SELECT + X`**: Abre o **Catálogo Completo de Equipamentos**.
    - **`SELECT + Y`**: Abre o **Baú Compartilhado entre Personagens (Shared Stash)**.
    - **`SELECT + B`**: Abre o **Mural de Contratos / Bounties Diárias**.
    - **`SELECT + A`**: Alterna o **Rastreador de Missões**.
    - **`SELECT + D-Pad Cima`**: Abre o menu do **Mago dos Bosses** (Boss Rush / Torre Abissal / Mascotes / Santuário).
    - **`SELECT + D-Pad Baixo`**: Alterna a **Auto-Poção**.
    - **Toque rápido em `SELECT`**: Executa o Salvamento Rápido nativo (`touch(0, 0, 3)`).
  - **Navegação Integral por D-Pad e Botões nos Menus**:
    - *Catálogo*: Esquerda/Direita para mudar de página, Cima/Baixo/Y para alternar abas de classe, X/A para alternar entre Armas e Armaduras, B/Back para fechar.
    - *Baú Compartilhado*: D-Pad para percorrer os 24 slots da grade, Botão A para transferir/retirar item, X/Y/LB/RB para trocar entre as Páginas 1 e 2, B/Back para fechar.
    - *Mural de Contratos*: D-Pad Cima/Baixo para selecionar contratos, Botão A para resgatar recompensas, B/Back para fechar.
    - *Mago dos Bosses*: D-Pad Cima/Baixo para navegar, LB/RB para trocar de aba, Botão A para confirmar desafio, B/Back para fechar.

- **Catálogo Completo de Equipamentos e Título Complecionista (F4 / Ctrl+W / SELECT+X)**:
  - Expansão do catálogo para 48 equipamentos canônicos (24 armas e 24 armaduras) em 8 patamares por classe (Guerreiro, Atirador, Ladino).
  - Rastreamento de 5 patamares de raridade por item (Comum, Mágico, Raro, Épico e Lendário) em um total de 240 entradas colecionáveis.
  - Sinergia direta com o título `Complecionista`: desbloqueio concede buff épico de +100% em todos os status principais (ATK, DEF, PV, PM).
  - Persistência atômica no sidecar `weapons-catalog-v1.txt` (PC) e `localStorage` (Web).

- **Baú Compartilhado entre Personagens / Shared Stash (F5 / B / SELECT+Y)**:
  - 48 slots divididos em 2 páginas de 24 slots, permitindo compartilhar armas, armaduras e consumíveis entre todos os saves locais com isolamento absoluto em `shared-stash-v1.txt`.

- **Mural de Bounties / Contratos Offline Repetíveis (F8 / C / SELECT+B)**:
  - 3 contratos diários gerados por slot de personagem com contagem nativa via hooks ARM e recompensas balanceadas em Ouro e Cash offline.

- **Rastreador de Missões no HUD / Quest Tracker (Q / L3 / SELECT+A)**:
  - Widget retrátil no canto superior direito do HUD com moldura Gamevil, pergaminho dourado pixel-art e atualização dinâmica da missão ativa e contagem de alvos.

- **Arena Gauntlet / Boss Rush de Sobrevivência (Mago dos Bosses)**:
  - 11ª opção no Mago dos Bosses (`species 999`), desafiando o jogador a derrotar em sequência todos os 10 chefes de Destinia por 10.000 G.

- **Auto-Potion QoL / Consumo Inteligente (H / R3 / SELECT+D-Pad Baixo)**:
  - Monitoramento contínuo de PV (< 35%) e PM (< 25%), consumindo automaticamente com intervalo seguro de cooldown de 60 frames.

- **Reset de Atributos & Habilidades Offline (Santuário do Poder)**:
  - Devolução integral de pontos acumulados por 5.000 G de ouro no Mago dos Bosses e recálculo seguro no motor ARM nativo (`GameUI_calcHeroStat`).

- **Mascotes & Companheiros Canônicos + Torre Abissal (50 Andares)**:
  - 4 mascotes canônicos (Lobo Glacial, Fênix Ígnea, Golem de Pedra, Mini-Diablo) com buffs passivos e sprite com flutuação e sombra suave desenhado ao lado do herói.
  - Torre Abissal de 50 andares com chefes a cada 5 andares e recompensas escalonadas salvas em `abyss-v1.txt`.

- **Ciclo Novo Jogo+ (NG+1 a NG+5)**:
  - Reinício de campanha preservando atributos, nível, mascotes e baú compartilhado com escalonamento de dificuldade e recompensas.

- **Otimização Crítica e Performance Web (Mobile / Safari iOS)**:
  - Framebuffer acelerado via LUT RGB565 -> RGBA32 de 256 KB (~0.35ms de render), 16 FPS contínuos e auto-avanço das telas de logos.

## Novidades da Versão 0.10.2 — Mago dos Bosses Completo nas 5 Cidades e Teleporte Ativo

- **Mago dos Bosses em Todas as 5 Cidades (Safe Zones com Lojas)**: Presente em todos os mapas que cumprem os requisitos estritos de Safe Zone (bloqueio de ataque/dash) e presença simultânea do Ferreiro e do Vendedor de Poções: Acampamento da Resistência (61), Bergheim (62), Acampamento dos Refugiados (63), Fermion (64) e Lagrant (65).
- **Colisão Física e Hitbox Sólida**: Bloqueio sólido de 16x16 integrado à grade nativa do mapa (`curMapData + 0x68`). O jogador colide como em um obstáculo do cenário e não mais atravessa o corpo do Mago.
- **Placa de Nome Nativa por Proximidade**: O letreiro "MAGO DOS BOSSES" só aparece quando o herói está a menos de 48 pixels de distância, renderizado com fundo escuro semitransparente e cantos arredondados no padrão da UI original.
- **Gatilho de Interação e Menu de Teleporte Ativo**: Pressionar Ação adjacente ao NPC abre o menu interativo de seleção de chefes do Boss Rush (`BossRushUI`), permitindo teleporte calibrado em ouro para os 10 chefes de espécie 100 a 109.

## Novidades da Versão 0.10.0 / 0.10.1 — Nível 999, Sets 2–6 Peças, Códex Completo e Fix Web HTTP/Wi-Fi

- **Progressão NV 999 e 14 Patentes**: Núcleo canônico em [`common/progression.h`](../common/progression.h) com aritmética segura em 64 bits (`uint64_t`), sem overflow ARM. Curva original estendida até o cap de 2.035.180.079.455 XP.
- **Sistema de Sets de Equipamento (2 a 6 Peças)**: Bônus progressivos cumulativos para conjuntos temáticos (2, 3, 4, 5 e 6 peças equipadas). Sets concentrados (100% das peças em 1 Boss) e distribuídos (peças divididas entre monstros elites e diferentes chefes).
- **Economia de Cash por Missões Épicas**: Remoção integral de Cash offline passivo. Cash concedido exclusivamente como recompensa de missões de alto risco (marcos de abate de chefes e conjunto de 6 peças), calibrado com a loja original (10 a 25 Cash).
- **Mago dos Bosses (Boss Rush)**: NPC teletransportador em Lagrant com paleta azul/branco/sombra (`mon_6_0`), tabela canônica de teleporte calibrada em ouro (500 a 50.000 de ouro) para os 10 chefes exclusivos (`species 100..109`).
- **Sistema de Títulos & Título Complecionista**: Título concedido ao atingir 100% de descobertas no Códex (73 monstros), conferindo buff épico de +100% em todos os status principais (ATK, DEF, PV, PM).
- **Centralização da Barra de Menu (10 Ícones)**: Recálculo dos offsets em X para acomodar a inclusão do 10º ícone (Códex) com alinhamento visual e hitboxes perfeitas em 400x240 e 800x480.
- **Correção Crítica de Viewport Web 800x480**: Eliminação de duplicação do mapa e recuperação de 7 FPS para os 16 FPS originais via centralização de câmera (`Game+18552/18554`), limpeza de bordas com cinza médio (`0x8410`) e descarte imediato de tiles fora do mapa (`0x4000`/`fastReject`).
- **Saves Nativos 100% Intocados**: Todos os dados estendidos residem em sidecars versionados com CAS (`progression-v1.txt`, `economy-v1.txt`, `titles-v1.txt`).

### Histórico do roadmap (0.10–0.12)

Estado atual: correções 0.12.1 da [Issue #5](https://github.com/sugyua/destinia/issues/5). Demais propostas continuam pendentes; ver [roadmap](ROADMAP.md).

#### Versão 0.10.3 (Histórico entregue — UI de Dificuldade & Polimento da Meta 0.10)

1. **Troca de Dificuldade no Menu Sistema**:
   - Novo botão "Mudar Dificuldade" no menu Sistema.
   - Lista das 5 dificuldades (Normal, Difícil, Pesadelo, Inferno, Abissal).
   - Bloqueio progressivo: apenas libera a próxima dificuldade após derrotar o Boss Final da dificuldade atual. Opções bloqueadas em tom escuro/cinza.
2. **Indicador de Dificuldade na Seleção de Personagem**:
   - Exibição da dificuldade atual do save ao lado do nome da classe (Guerreiro, Atirador, Ladrão) na tela de seleção.
   - Fonte branca nativa da engine; exibido exclusivamente em slots com save existente.
3. **Restrição de Recursos**: 100% de reaproveitamento de molduras, fontes e bitmaps originais do jogo.

#### Versão 0.11.0 (Entregue — Expansão Completa de Conteúdo, QoL & Endgame)
- **Catálogo Completo de Equipamentos e Complecionista (F4 / Ctrl+W)**: 48 equipamentos canônicos (24 armas e 24 armaduras em 8 patamares por classe), 240 entradas colecionáveis por raridade, alternância imediata de categoria (`T`) e sinergia com o título Complecionista (+100% atributos principais).
- **Baú Compartilhado entre Personagens / Shared Stash (F5 / B)**: 48 slots (2 páginas de 24 itens) com persistência isolada em `shared-stash-v1.txt`.
- **Mural de Bounties / Contratos Offline Repetíveis (F8 / C)**: 3 contratos diários por slot de personagem, contagem nativa via hooks ARM e recompensas em Ouro e Cash.
- **Quest Tracker HUD Retrátil (Q / Toque)**: Rastreador no canto superior direito do HUD com moldura Gamevil, pergaminho pixel-art e alternância rápida via tecla `Q`.
- **Boss Rush Gauntlet (Arena de Sobrevivência 10 Chefes)**: 11ª opção no Mago dos Bosses (`species 999`), combate contínuo contra todos os 10 chefes de Destinia.
- **Auto-Potion QoL / Consumo Inteligente (H)**: Monitoramento contínuo de PV (<= 50%) e PM (< 25%), consumo com cooldown de 60 frames e atalho `H` para ativar/desativar. A cura só usa o campo de PV máximo validado; PV cheio ou limite ausente não consome poção.
- **Reset de Atributos e Habilidades Offline (Santuário do Poder)**: Devolução integral de pontos acumulados por 5.000 G no Mago dos Bosses e recálculo ARM (`GameUI_calcHeroStat`).
- **Mascotes & Companheiros Offline (Pets System)**: 4 mascotes (Lobo Glacial, Fênix Ígnea, Golem de Pedra, Mini-Diablo) com buffs passivos, níveis até Lv50 e mascote flutuante renderizado ao lado do herói.
- **Ciclo Novo Jogo+ (NG+1 a NG+5)**: Reinício da campanha preservando nível, equipamentos, baú, títulos e mascotes, com escalonamento de dificuldade e recompensas.
- **Torre Abissal / Masmorra Infinita (50 Andares)**: 50 andares de desafios progressivos no Mago dos Bosses com chefes a cada 5 andares.
- **Otimização Crítica Web (Mobile / Safari iOS)**: LUT RGB565 -> RGBA32 (aceleração de 7x), pacing por `nextFrame` a 16 FPS contínuos e 126 testes aprovados.

#### Versão 0.12.0 (Endgame Extremo — O Modo Abissal Supremo)
- **Modo Abissal Hardcore**:
  - Desafio supremo para heróis no Nível 999 equipados com sets de 6 peças.
  - **100% Aura de Elite:** Todos os monstros do mapa nascem compulsoriamente como monstros Elites.
  - **Escalonamento Brutal:** 5× HP base em relação ao modo normal e aumento substancial da agressividade.
  - **Zero Bônus de Drop:** Tabela de recompensas idêntica às dificuldades padrão (sem facilitação ou aumento de ganhos), servindo puramente como o teste supremo de combate, reflexos e teoria de builds.
- **Título Lendário "Senhor do Abismo"**:
  - Título cosmético e honorífico exclusivo para quem derrotar o Boss Final no Modo Abissal.







## META 0.10 — Frente 1 em preparação

Núcleo canônico disponível em [`common/progression.h`](../common/progression.h): curva de XP até NV999 em u64, 14 patentes, status parametrizados, cinco dificuldades/NG+ configurável e matemática de bônus cumulativos de sets para 2–6 peças, com composição e verificações de overflow/conversões ARM. Persistência separada em `progression-v1.txt`, com validação, lock e compare-and-swap; **nenhum `save*.dat` é alterado pelo módulo**. [Contrato/API, limites e testes](PROGRESSION_CORE.md).

**Barra e Mago Boss Rush:** dez ícones centralizados com hitboxes correspondentes em400×240/800×480; NPC sintético em Lagrant, arte original mon6_0 recolorida em memória e evento diferido para a UI do OpenCodes. [Contrato e testes](BOSS_MAGE.md). Correspondência de Icarus e ligação do opener real da UI ficam explícitas nesse contrato; nenhum save/asset original foi modificado.

Registro histórico da preparação do núcleo na 0.9.9, anterior à integração 0.10 descrita acima; não representa o estado atual. **Web:** módulo atualizado e testado localmente, sem deployment desta revisão. URL existente: https://destinia-web-experimental.leafyheron257.chatgpt.site/; nenhuma versão 0.10 nesse endereço foi confirmada por esta entrega.

## Novidades da Versão 0.9.9 — Filtro Visual, Autoloot e QoL de Inventário

O **filtro visual de drops** destaca equipamentos com as cores do rank, materiais em ciano, ouro em amarelo e itens de missão em laranja. Categorias e rank mínimo de equipamento podem ser ocultados **apenas no desenho**, sem apagar drops ou mudar a coleta manual. A coleta automática de **ouro e materiais de fabricação** tem opções independentes do filtro visual: ouro ativo por padrão, materiais desligados por padrão. Mantém o alcance original (até 19 pixels por eixo), usa as verificações nativas de capacidade e não coleta equipamentos, poções, receitas ou itens de missão. A mochila cheia conserva o material no chão; tentativas malsucedidas têm intervalo para evitar repetição de mensagens.

**Atalhos atuais:** F7 ou P protegem/desprotegem diretamente o equipamento do cursor, sem abrir FILTROS. F6, clique em FILTROS ou X/ação extra abrem o painel. Item/Comparar continuam por clique/controle (RS), sem ocupar F6. Uma bolinha verde no canto superior direito do ícone indica ganho confirmado de FC para aquele slot, respeitando os requisitos do comparador e sem equipar.

**PC:** com o jogo fechado, mescle as chaves abaixo no `config.ini` existente em `%LOCALAPPDATA%\Destinia` (ou o arquivo passado em `--settings`), preservando `save_dir` e as demais preferências. Reinicie para aplicar. Os dois hosts compartilham estas opções; não é preciso alterar o BAT pessoal.

```ini
drops.filtro_visual=1
drops.categorias=31
drops.rank_minimo=0
coleta.ouro=1
coleta.materiais=0
coleta.raio=19
```

`drops.categorias` soma **1 equipamentos + 2 materiais + 4 ouro + 8 missão + 16 outros**; 31 mostra todos e 0 oculta todos quando o filtro está ativo. `drops.rank_minimo` aceita 0–4 e só filtra equipamentos. `coleta.raio` aceita 1–19, nunca amplia a distância nativa. O padrão sem configuração é ouro=1 e materiais=0; opções explícitas anteriores são respeitadas. Use 0 para desativar o autoloot de ouro ou 1 para ativar materiais. Opções são gravadas fora dos `save*.dat`; itens coletados entram na memória do jogo pelo coletor original e serão salvos pelo fluxo normal quando o jogador salvar, sem mudar o formato.

**Web 0.13:** arena e refino publicados no site privado; F12, Ctrl+F3 e lote sao exclusivos dos hosts PC.

## 0.9.8 — Proteção de equipamentos, separação de chefes no Códex e Web Destinia Zoom

- **Favoritar/Proteger equipamentos (Sidecar)**: Proteção persistente de itens por personagem/pool/fingerprint gravada em `inventory-protect-v1.txt` (PC) e `localStorage` (Web). Itens protegidos recebem o indicador visual `[P]` e o botão alternador `PROT/DESPROT` (tecla F7/atalho extra). Venda rápida ou acidental bloqueada nativamente no estado `0x91040004` com guarda ARM de confirmação. Os arquivos `save*.dat` originais permanecem 100% intocados e compatíveis com a sincronização do Google Drive. [Evidências e limites](INVENTORY_PROTECTION.md).
- **Separação de Monstros Comuns vs Chefes/Bosses no Códex**: Classificação nativa da engine (`species >= 100` para Chefes e `species < 100` para Monstros Comuns). Três abas de categoria implementadas no cabeçalho do Códex: `[TODOS]`, `[COMUNS]` e `[CHEFES]`. Grade de 8x4 e paginação recalculadas por categoria, com destaque visual diferenciado para chefes e navegação completa por toque, teclado e controle.
- **Unificação da Versão Web com o Destinia Zoom**: Versão Web migrada para a base e layout do Destinia Zoom (`host_zoom`, 800x480 fixo), eliminando seletores de zoom dinâmico e unificando proporções e renderização entre PC e Web.
- **Testes Automatizados**: Suíte completa de testes no Node.js (testes de runtime, inventário, Códex e novos casos dedicados) e casos de teste nativos em C++ aprovados. Validação física Windows/iPhone pendente.

**Status web 0.9.8:** código web atualizado e testado localmente. URL existente: [teste web privado](https://destinia-web-experimental.leafyheron257.chatgpt.site/). Deployment real no site requer ferramenta externa de deploy configurada com credenciais do serviço de hospedagem.

## Laboratório local de PvP e Leilão

Disponível um [servidor de simulação gratuito e guia de túnel](../tools/network-mock/GUIA_TESTE.md), separado do jogo. **Não habilita o Multi Mode original.** A causa interna do `Codigo de Erro = 15` no Multi Mode (`MMain_run` em `0x104b6` após timeout de 150 quadros em `Comm_flush(cmd=0)`) e o contrato binário `Comm_*` / `Menu_netProc` foram mapeados em [CONTRATO_MULTI_MODE_ARM.md](CONTRATO_MULTI_MODE_ARM.md); a integração do adaptador com o servidor continua pendente. [Estado técnico e próximos passos](MULTI_MODE_REDE.md). Versão e releases do jogo preservadas.

## 0.9.7 — FC e comparador com a interface original

O **FC na aba Status** usa a fonte nativa, sem a faixa azul. No inventário, **Item/Comparar alternam dentro da própria caixa de descrição**, reaproveitando moldura, fonte e cores do jogo. Item preserva a descrição original; Comparar mostra FC atual → previsto e diferenças de ATK/DEF/PV/PM/crítico, com compatibilidade de armas por classe alinhada à tabela nativa `{0, 2, 1}` (`0x40f7c`). Toque nos rótulos, use **F6 livre** ou o **analógico direito** no contexto de equipamentos. Não equipa automaticamente nem altera a fórmula, itens, atributos, gold ou saves.

**Web 0.9.7 publicada**, revisão `3c41f07`, no mesmo link privado e somente100%. Recarregar descarta o progresso temporário.73 testes Node, testes ARM dos dois hosts,7 testes de pacote e Chromium aprovados; validação física Windows/iPhone pendente. [Notas](../release/NOTAS_0.9.7.md) · [Uso e limites](FC.md).

## 0.9.6 — setas originais também selecionam o Códex

Corrige o caminho das **setas desenhadas dentro do jogo**, que ainda voltava de Sistema para Status, pulando o livro. Agora elas selecionam a aba, abrem o Códex e navegam na grade; setas do site, teclado e controle continuam disponíveis. Soltar um toque depois de arrastá-lo para dentro da janela libera o comando. Moldura da 0.9.5, nove abas, itens, atributos, gold e saves preservados; sem F8.

**Web0.9.6 publicada anteriormente**, revisão `69e7a97`, no mesmo link privado/100%. Recarregar descarta o progresso temporário.72Node, ARM dos dois hosts,7pacotes e Chromium com setas internas/site/teclado/controle emulado aprovados; físico pendente. [Notas](../release/NOTAS_0.9.6.md).

## 0.9.5 — livro inteiro dentro da barra

O Códex agora usa a **mesma moldura contínua das nove abas**, reaproveitando o fundo e o fechamento originais. Corrige o corte da parte esquerda do livro e remove a borda que o separava do menu. Mantém posições dos nove ícones e a mão animada, com clique/toque cobrindo o livro inteiro. Setas/controle: Sistema → direita → Ação/A; sem F8. Não altera itens, atributos ou saves.

**Web0.9.5 publicada anteriormente**, revisão `c859306`, no mesmo link privado/100%. Recarregar descarta o progresso temporário. Testes de raster e hitbox,71Node, ARM dos dois hosts e Chromium com setas/controle emulado aprovados; teste físico pendente. [Notas](../release/NOTAS_0.9.5.md).

## 0.9.4 — selecionar o Códex pela página Sistema

Com Sistema aberto, pressione **direita** para selecionar a aba do livro e **Ação/A/Enter** para abrir o Códex. Corrige o caminho que antes ficava no corpo de Sistema e entrava nas configurações ao confirmar. Aplicado aos dois hosts e à web; nove abas anteriores, clique/toque, itens, atributos e saves preservados. Sem F8 e sem mudança de desempenho.

**Web 0.9.4 publicada anteriormente**, revisão `e39b4ff`, mesmo link e acesso privado, somente100%. Recarregar perde o progresso temporário desta sessão. Testes:70Node, ARM dos dois hosts e Chromium com setas do site, teclado e controle emulado aprovados; controle físico Windows/iPhone pendente. [Notas](../release/NOTAS_0.9.4.md).

## 0.9.3 — barra e acesso ao Códex corrigidos

A barra mantém o espaçamento original das nove abas e ganha uma posição para o Códex, sem comprimir ícones. A mão nativa aparece inteira por cima do menu. Clique na última aba para abrir o Códex, inclusive enquanto navega no inventário/equipamento. A seleção por teclado/controle mostra a prévia; clicar nela também funciona. **Sem atalho dedicado F8.** Contadores, seleção, atributos e saves preservados.

**Web0.9.3 publicada anteriormente**, revisão`0da736c`, no link acima, somente100% e com o mesmo acesso privado. [Notas e validação](../release/NOTAS_0.9.3.md). O ZIP Windows preserva `Destinia.exe` e `Destinia Zoom.exe` na raiz. A versão0.9.2 e releases anteriores permanecem disponíveis.

## 0.9.2 — abra direto pelo .exe da raiz

O pacote Windows passa a incluir **`Destinia.exe`** (normal) e **`Destinia Zoom.exe`** (zoom), ambos na **raiz da pasta extraída**, ao lado do `VERSION`. Dê duplo clique no executável desejado, sem abrir um `.bat`. Os dois inicializadores localizam os hosts existentes em `host/build/` e `host_zoom/build/`, configuram o caminho de DLLs MSYS2 UCRT64, conferem a versão instalada e iniciam no diretório correto. **Não mova os hosts** das subpastas. Os `.bat` continuam disponíveis para diagnóstico e configurações.

O ZIP Windows da Release contém os quatro executáveis: os dois lançadores na raiz e os dois hosts nas respectivas subpastas. O ZIP de fontes contém `launcher/main.go` e os scripts de compilação, **não** os executáveis pré-compilados. Não são incluídos dados do jogo ou DLLs externas; veja [INSTALAÇÃO](../INSTALL.md).

**Web 0.13:** arena e refino publicados no site privado; F12, Ctrl+F3 e lote sao exclusivos dos hosts PC.

## 0.9.1 — Códex no menu e filtros de equipamentos

O **Códex ocupa a décima aba da barra original**, usando a moldura, fonte e ícones do jogo, nos dois hosts e na web. Abra Menu e toque no último ícone dourado (pergaminho); selecione um monstro e use **INFO/ação**. SAIR/Voltar retorna à grade/menu, e as outras nove abas continuam disponíveis. Descobertas, retratos frontais, mortes e detalhes por categoria preservados. **Na web, somente100%**, sem seletor75/125 ou reaplicar essa preferência antiga; escalas do PC permanecem independentes. [Uso e limites](CODEX_NATIVO_0.9.1.md).

Painel **dentro do jogo**, na aba de equipamentos, mochila e venda do vendedor local. Abra **FILTROS**, **F6** livre ou **X/ação extra** do controle. Filtre por tipo/rank/faixas de nível e preço; ordene por tipo/rank/nível/preço, crescente ou decrescente. Toque ou navegue com as setas; escolha **VOLTAR AO ITEM SELECIONADO** e confirme equipar/vender na tela original. A visualização não reordena os itens e não escolhe outro automaticamente se o selecionado desaparecer.

**Escopo dos filtros: equipamentos do contexto/bolsa atual.** Consumíveis e itens de missão permanecem na interface original. O ZIP0.9.1 inclui os filtros, que ainda usam seu painel próprio; esta revisão visual muda o Códex. [Uso, controles e limites](INVENTARIO_0.9.1.md). Favoritos, proteções, assistência e reset continuam pendentes; esta release não os declara entregues.

## Novidades da 0.9

- **FC nos status** e comparador de equipamentos próprios no inventário: atual → previsto, ganho/perda e diferenças de ATK/DEF/PV/PM máximos/crítico. Inclui buffs ativos; não diminui ao perder vida atual. [Fórmula e limites](FC.md).
- **PT-BR padrão**; inglês em **Configurar Destinia → 9 — Idioma**, no seletor web ou `--lang en`. Tradução parcial, escolha explícita preservada.
- **Nomes de drops:** segureV (remapeável como `nomes_drops`); web também tem botão. Não altera alcance de coleta ou os itens.
- README enxuto e redundâncias removidas, preservando saves, dados necessários, testes e releases anteriores.

[Notas completas e instalação](RELEASE_0.9.md). As funcionalidades ainda não concluídas estão na **0.9.1**, abaixo; não acompanham a 0.9.

## Correção 0.9 — controles PC (fix1)

- **Web já disponível:** ao usar gamepad reconhecido, oculta automaticamente os botões dentro do jogo e o painel touch do site; ao desconectar, restaura o painel e a preferência anterior, mantendo HUD/menus e teclado. Botão **Tela cheia**; em navegadores sem suporte, **Ampliar tela**, com possíveis barras do Safari. Controle reconhecido pela Gamepad API com mapeamento padrão; diagnóstico no rodapé. Direcional/analógico esquerdo move, A ação, B voltar, X extra, Y menu, ombros/gatilhos ou analógico direito habilidades, Start/Options pausa. Solte os comandos ao reconectar/voltar à aba. Teclado e touch preservados. **USB no iPhone depende do controle/adaptador/Safari e ainda exige teste físico.**
- **PC no ZIP atualizado:** L3 + R3 mostra/oculta controles virtuais e suas áreas de clique durante gameplay, nos dois hosts. Solte ambos para alternar novamente; HUD, menus e entradas físicas permanecem. Reutiliza a opção6 de **Configurar Destinia**, salva separadamente por host e não muda a web. Remapeamentos isolados de L3/R3 disparam ao soltar, para evitar conflito com a combinação. `--no-save-preferences` mantém a alteração só na sessão.
- Baixe o ZIP **windows-x64** da Release corretiva para jogar sem compilar. A Release0.9 original permanece preservada. Histórico da correção preservado; filtros de equipamentos chegam na0.9.1.

**[Prévia técnica da 0.9.1 — fontes e testes](https://github.com/sugyua/destinia/releases/tag/v0.9.1-dev1)**: checkpoint de desenvolvimento, sem novos EXEs ou interface dos filtros. Para jogar no PC, use o ZIP0.9.1 Windows indicado no início.

## Releases em ordem de lançamento

Da mais recente para a mais antiga. As releases anteriores e seus downloads são preservados.

| Release | Lançamento (Brasília) |
| --- | --- |
| [0.17.4 Beta — Sincronização com releases 0.17.x](https://github.com/sugyua/destinia/releases/tag/v0.17.4-beta.1) | 05/11/2026 |
| [0.17.4 Beta PC](https://github.com/sugyua/destinia/releases/tag/v0.17.4-beta) | 02/11/2026 |
| [0.17.3 Beta — PC](https://github.com/sugyua/destinia/releases/tag/v0.17.3-beta) | 01/11/2026 |
| [0.17.2 Beta — confirmação de saves Web](https://github.com/sugyua/destinia/releases/tag/v0.17.2-beta) | 30/10/2026 |
| [0.17.1 Beta — inicialização segura](https://github.com/sugyua/destinia/releases/tag/v0.17.1-beta) | 30/10/2026 |
| [0.17.0 Beta — interface original](https://github.com/sugyua/destinia/releases/tag/v0.17.0-beta) | 30/10/2026 |
| [0.9.9 Beta — QoL, Autoloot, Indicador FC e Atalhos](https://github.com/sugyua/destinia/releases/tag/v0.9.9-beta) | 26/10/2026 |
| [0.9.8 Beta — Proteção de equipamentos e chefes no Códex](https://github.com/sugyua/destinia/releases/tag/v0.9.8-beta) | 26/10/2026 |
| [0.9.7 Beta — FC e comparador nativos](https://github.com/sugyua/destinia/releases/tag/v0.9.7-beta) | 25/10/2026 |
| [0.9.6 Beta — setas nativas do Códex](https://github.com/sugyua/destinia/releases/tag/v0.9.6-beta) | 25/10/2026 |
| [0.9.5 Beta — moldura integrada do Códex](https://github.com/sugyua/destinia/releases/tag/v0.9.5-beta) | 25/10/2026 |
| [0.9.4 Beta — navegação do Códex](https://github.com/sugyua/destinia/releases/tag/v0.9.4-beta) | 25/10/2026 |
| [0.9.3 Beta — barra do Códex corrigida](https://github.com/sugyua/destinia/releases/tag/v0.9.3-beta) | 24/10/2026 |
| [0.9.1 Beta — Códex integrado e filtros](https://github.com/sugyua/destinia/releases/tag/v0.9.1-beta) | 24/10/2026 |
| [0.9.1 dev1 — prévia técnica, somente fontes](https://github.com/sugyua/destinia/releases/tag/v0.9.1-dev1) | 24/10/2026 |
| [0.9 Beta — controles PC, fix1](https://github.com/sugyua/destinia/releases/tag/v0.9-controles-fix1) | 24/10/2026 |
| [0.9 Beta — FC e comparador](https://github.com/sugyua/destinia/releases/tag/v0.9-beta) | 24/10/2026 |
| [0.8 Beta — interface e saves](https://github.com/sugyua/destinia/releases/tag/v0.8-beta) | 24/10/2026 |
| [0.7 Beta — imagens e câmera, fix2](https://github.com/sugyua/destinia/releases/tag/v0.7-codex-imagens-fix2) | 22/10/2026 05:54 |
| [0.7 Beta — correção de abertura, fix1](https://github.com/sugyua/destinia/releases/tag/v0.7-codex-imagens-fix1) | 21/10/2026 18:42 |
| [0.7 Beta — Códex com imagens](https://github.com/sugyua/destinia/releases/tag/v0.7-codex-imagens) | 21/10/2026 18:20 |
| [0.7 Beta — Códex inicial](https://github.com/sugyua/destinia/releases/tag/v0.7-beta) | 21/10/2026 13:34 |
| [0.6 Beta](https://github.com/sugyua/destinia/releases/tag/v0.6-beta) | 21/10/2026 08:55 |
| [0.5 Beta](https://github.com/sugyua/destinia/releases/tag/v0.5-beta) | 21/10/2026 07:56 |
| [0.4 Beta](https://github.com/sugyua/destinia/releases/tag/v0.4-beta) | 21/10/2026 02:53 |
| [0.3 Beta](https://github.com/sugyua/destinia/releases/tag/v0.3-beta) | 20/10/2026 21:18 |
| [0.2 Beta](https://github.com/sugyua/destinia/releases/tag/v0.2-beta) | 20/10/2026 19:35 |

[Ver todas as releases no GitHub](https://github.com/sugyua/destinia/releases)

# Destinia para iOS — emulação ARM32

Este diretório contém o port nativo iOS. A **fonte canônica é a build 47
(0.5.7.47)**, integrada à `main` — ver
[`docs/BUILD47-OFICIAL.md`](../docs/BUILD47-OFICIAL.md) para estado atual,
reconciliação e plano de teste no iPhone. A build 44 continua preservada na
branch `ios/oficial`; o histórico 35–47 está em
[`docs/CHANGELOG-35-47.md`](../docs/CHANGELOG-35-47.md).
As seções abaixo descrevem a base do port (até a v0.5.3) e não foram
reescritas nesta oficialização.

## Versão Atual do Port iOS: v0.5.7 (Build 47)

- **Jogo Android original:** Gamevil/Everple **1.0.6**, package `game.destiniaeng`. A biblioteca `libdestinia_jni.so` e os assets originais são executados na CPU ARM32 via Unicorn TCI com acelerações nativas C++.
- **Projeto expandido Windows:** **0.17.4 Beta**, declarado em [`VERSION`](../VERSION), com mecânicas e interfaces implementadas nos adaptadores `host/`, `host_zoom/`, `web/` e `common/`.
- **Aplicativo iPhone:** Versão **0.5.3 (Build 20)** definida no workflow e Info.plist.

## Acelerações e Recursos Implementados

### 1. Suporte a Controles Físicos USB-C, Lightning e Bluetooth (v0.5.1 - v0.5.3)
- **Integração com `GameController.framework`**: Suporte completo a controles USB-C (DualSense, Xbox, Backbone, Razer Kishi, controles MFi e Bluetooth).
- **Layout Idêntico ao PC (DualSense)**:
  - **Ataque**: `X` (Cruz / Button A)
  - **Voltar / Cancelar**: `Círculo` (Button B)
  - **Poções**: `L1` (HP) e `R1` (Mana/MP)
  - **Menu Principal**: `Start`
  - **Salvar / Opções**: `Select`
  - **Habilidades (4 Slots)**: Analógico Direito (RS) nas direções cardeais (Esquerda, Baixo, Direita, Cima)
- **Ocultação de Controles Virtuais**: Ao conectar o controle físico, os botões virtuais da tela ficam 100% transparentes e a colisão de toque dos botões é suprimida via hooks nativos ARM32 (`virtualControlsDrawHook` e `virtualControlsHitHook`).

### 2. Tradução Completa em Português (PT-BR) (v0.5.0)
- Integração nativa no carregador de assets em C++ (`portuguese_text.h`), traduzindo tabelas binárias `.tdt` e `.gdt` dinamicamente durante as chamadas JNI.
- Textos da história, diálogos, itens, menus e interface 100% em português do Brasil sem afetar a integridade dos saves.

### 3. Aceleração Nativa C++ para Dano Crítico e Overlays (v0.4.1 - v0.4.2)
- **`_Grp_drawScreen16` e `_Grp_drawAlpScreen16`**: Elimina o gargalo crítico de **1,75 milhão de instruções interpretadas por frame**, reduzindo o tempo de renderização de ~168 ms para microssegundos nativos.
- Dano crítico, brilhos e overlays de tela executam a **16 FPS estáveis (41.9 ms ARM32)** sem lag ou travamentos.

### 4. Acelerações Gráficas Nativas Adicionais
- `Grp_drawClipWImageP`: Cache de paleta de sprites e cópia direta.
- `_Grp_drawDodge16`: Mistura de cores nativa em RAM/Direct Heap.
- `ALPHA16` e `AlphaRow`: Cálculo nativo de transparência RGB565.
- `Grp_fillRect`: Preenchimento direto de retângulos em memória.

### 5. Temporização Precisa de 16 Hz
- Agendamento em nanossegundos via GCD / CADisplayLink com tolerância de 0,5 ms.

### 6. Empacotamento e Identidade
- Ícones oficiais integrados ao bundle IPA (`AppIcon20x20` até `1024x1024`).
- Bundle ID canônico: `com.destinia.tcidiagnostic` (preserva saves entre atualizações).

### 7. HUD de Diagnóstico em Tempo Real
- Métricas completas de FPS, tempo de frame, tempo ARM32, memória RAM, temperatura do dispositivo e profiling do Top 5 de funções mais custosas.

## Próximos Passos: Portar Funcionalidades do PC (v0.17.4)

- Integrar os adaptadores `common/` (Códex de Monstros e Itens, Sistema de Dificuldades Canônicas, Catálogo de Armamentos, Mural de Bounties e Modo Sobrevivência/Arena) diretamente no runtime iOS `main.mm` e `elf_probe.cpp`.

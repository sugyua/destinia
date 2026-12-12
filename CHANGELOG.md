> **AVISO: o jogo está em versão Beta e pode apresentar diversos bugs, travamentos e funcionalidades incompletas. Faça backup dos saves antes de atualizar.**

# Histórico de alterações

Histórico em português, da versão mais recente para a mais antiga. Somente alterações efetivas são registradas como novidades.

## 0.17.4 Beta - 02/11/2026

- Auto-poção usa as poções do inventário e a rotina nativa; falha não recuperável de restauração do atalho é propagada ao tratamento de erro do host.
- O Mago dos Bosses lê o saldo real de ouro. O rastreador de missões no Zoom foi afastado da faixa superior; confirme a posição durante uma luta.
- Os resets pagos de atributos e habilidades do Mago ficam temporariamente indisponíveis por segurança e não cobram ouro.
- **Corrigido problema 3 — Mãos duplicadas no inventário (vault Obsidian):**
  - `inventoryIconHook` agora verifica se o ponteiro do ícone já está registrado antes de adicionar ao vetor `inventoryIcons`, evitando que o mesmo ícone de equipamento seja capturado múltiplas vezes em um único frame.
  - Isso elimina a duplicação de pontos de upgrade e mãos sobrepostas na tela do inventário e status.
- **Nova quarta classe — Mago (jobClass 4):**
  - Adicionada classe Mago (ID 4) ao sistema de classes, ao lado de Guerreiro (1), Atirador (2) e Ladino (3).
  - 8 armas e 8 armaduras canônicas adicionadas ao catálogo para o Mago (IDs 4001-4008 e 4101-4108).
  - Nome da classe adicionado ao sistema de textos: "Mago" / "Mage".
  - Função `weaponTypeForJob` atualizada para mapear job 4.
  - Verificação de tipo de arma em `combat_power_host.h` estendida para `type<4`.
  - Testes automatizados atualizados para incluir a quarta classe.
- Esta versão não corrige automaticamente a mana já acima do máximo, nem o crédito de contratos ou recompensas antigas. Barra de abas duplicada e escala de inventário/status continuam em investigação.
- Os testes usam dados sintéticos; campanha completa, controle físico e validação visual em gameplay permanecem pendentes. Faça backup dos saves antes de atualizar.
- A Web não foi alterada nesta entrega de PC.

## Versões anteriores

As 47 seções anteriores foram fatiadas para [`docs/changelog/`](docs/changelog/README.md) (DES-14, 2026-12-12), sem alteração de conteúdo:

- [Versões 0.17.x (anteriores à atual)](docs/changelog/0.17.md) — 4 seções
- [Versões 0.16 a 0.14](docs/changelog/0.16-0.14.md) — 4 seções
- [Versões 0.13 a 0.10](docs/changelog/0.13-0.10.md) — 8 seções
- [Versões 0.9.x e Web](docs/changelog/0.9.md) — 13 seções
- [Versões 0.8, 0.7 e atualizações da época](docs/changelog/0.8-0.7.md) — 11 seções
- [Versões 0.6 à base anterior](docs/changelog/0.6-base.md) — 7 seções

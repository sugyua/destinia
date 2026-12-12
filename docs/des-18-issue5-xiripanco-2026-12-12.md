# DES-18 — O que é a issue #5 "XIRIPANCO" (2026-12-12)

Esclarecimento somente leitura, a partir da issue, do seu único comentário e
do estado atual do repositório. A issue **não** foi fechada nem renomeada:
isso é decisão do Marcio.

## Resposta curta

"XIRIPANCO" é só o título. O corpo da issue
(https://github.com/sugyua/destinia/issues/5, aberta em 2026-10-27) não usa
nem explica a palavra, e busca de código por `XIRIPANCO` em `sugyua/destinia`
retorna 0 arquivos. Ou seja: é um codinome sem registro do significado —
não é um bug, uma feature nem um módulo.

O conteúdo real é um **guarda-chuva de qualidade** gerado de uma inspeção
estática, somente leitura, de um ZIP da versão **0.12.0 Beta** (hosts
C++17/SDL2/Unicorn normal e zoom, `common/`, launcher Go e versão Web de
então). São 10 propostas priorizadas (5× P1, 4× P2, 1× P3), cada uma com
evidência de arquivo/linha, como fazer e como validar, preservando a
biblioteca ARM original e os saves.

## O que já aconteceu com ela

- **Primeiro lote executado no mesmo dia** (comentário 6441759281,
  2026-10-27): a 0.12.1 Beta corrigiu a coerência versão/pacote e os
  atalhos Web F4/F5/F8, com testes Node/pacote/coerência/runtime e release
  publicada. O comentário diz explicitamente: "demais propostas da issue
  permanecem pendentes".
- Desde então a issue não teve nenhum outro comentário nem atualização
  (última atualização: 2026-10-27). Sem labels, sem responsável.

## Estado de cada proposta hoje (conferido em 2026-12-12)

| Proposta | Estado | Evidência |
|---|---|---|
| P1 atalhos Web F4/F5/F8 | Resolvida e depois obsoleta | Corrigida na 0.12.1; a versão Web foi removida do repo em 2026-12 (PR #34) |
| P1 versão/roadmap/pacote coerentes | Resolvida | 0.12.1 + fonte única de status no README (DES-12, PR #46), README/CHANGELOG fatiados (DES-13/14, PRs #47/#48), `test_release_coherence.py` no CI |
| P1 testes Web no CI | Obsoleta na parte Web; restante coberto | Web removida; CI documentado em `docs/ci.md` (DES-7, PR #40) e triggers corrigidos com empacotamento verde (DES-8, PR #42) |
| P1 contratos de save/recuperação | Parcial | Round-trip salvar→fechar→carregar→comparar no CI (DES-11, PR #45) e `docs/SAVES_E_LOGS.md`; casos de falha de disco/permissão e link/reparse não conferidos aqui |
| P1 falhas de inicialização/hooks Unicorn | Não verificado | Nenhum registro posterior na issue; exige leitura atual de `host/main.cpp`/`host_zoom/main.cpp` |
| P2 perfil comparável de performance | Não verificado | Sem registro posterior; medições atuais são do iOS (issue #25), não dos hosts PC |
| P2 segurança de build/distribuição | Parcial | Empacotamento com allowlist segue no CI (DES-8); permissões `contents: write` e pin de Actions por SHA não conferidos aqui |
| P2 reduzir divergência entre hosts | Não verificado | Sem registro posterior |
| P2 acessibilidade da Web | Obsoleta | Versão Web removida (PR #34) |
| P3 fuzz/property em parsers | Não verificado | Inventário de testes (DES-9, PR #43) não lista harness de fuzz |

"Não verificado" aqui significa: nenhum registro na issue nem nas entregas
recentes do ciclo horário confirma ou nega; não é afirmação de que o
problema continua existindo no código atual.

## Sobreposição

A issue #13 ("[Codex] Estabilização do Destinia", 2026-10-31, também aberta
e sem comentários) cobre território parecido (auto-poção, saves,
documentação, CI, paridade). Parte das duas já foi executada pelas tarefas
DES-7 a DES-16 do backlog sem fechar nenhuma das duas.

## Recomendação (decisão do Marcio)

Recomendado: **renomear a #5 para algo descritivo** (ex.: "Guarda-chuva de
qualidade 0.12.0 — itens restantes") e mantê-la aberta só com os itens
"não verificados" acima, ou fechar a #5 e deixar o restante viver na #13
quando ela for quebrada em tarefas atômicas (DES-21). Manter o título
"XIRIPANCO" sem explicação é o que gerou esta tarefa: nenhum agente novo
consegue saber do que se trata sem ler o corpo inteiro.

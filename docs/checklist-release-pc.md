# Checklist de release PC (Windows) — Destinia

DES-19, 2026-12-12. Roteiro para uma terceira pessoa publicar uma versão PC
nova sem depender de memória de quem fez as anteriores. Cada item tem o
critério de **Pronto**: só avance quando ele for verificável (comando, arquivo
ou página), não quando "parecer certo".

Fontes deste roteiro (estado em 2026-12-12, versão publicada `0.17.4`):
`VERSION`, `BUILD_INFO.txt`, `INSTALL.md`, `release/manifest.json`,
`scripts/package_release.py`, `scripts/package_windows.py`,
`.github/workflows/windows-candidate.yml`, `tests/test_release_coherence.py`
e a release `v0.17.4-beta` no GitHub. Se algum arquivo mudar, atualize este
checklist no mesmo PR.

> Convenção: `<v>` é a versão nova sem o sufixo, ex.: `0.17.5`. A tag é
> `v<v>-beta` e os pacotes são `destinia-<v>-beta-windows-x64.zip` e
> `destinia-<v>-beta-source.zip`, cada um com o seu `.sha256`.

## 0. Antes de começar

- [ ] Confirmar com o Marcio o número da versão e o escopo (o que entra).
  **Pronto:** versão `<v>` e lista de mudanças registradas (issue/PR/nota);
  nada de publicar versão que ninguém pediu.
- [ ] `main` verde e sem PR aberto que deva entrar nesta versão.
  **Pronto:** último run de `verify-codex-menu` (jobs `regression-portable` +
  `windows`) e de `windows-candidate` na `main` verdes, ou falha antiga
  conhecida e registrada por escrito na nota da versão.
- [ ] Backup dos saves de teste feito; nenhum teste usa save pessoal.
  **Pronto:** cópia fora da pasta do jogo; testes só com dados sintéticos ou
  cópias (regra já vigente nos testes de round-trip).

## 1. Subir a versão em todos os lugares (mesmo PR)

A coerência é travada por `tests/test_release_coherence.py`: se um lugar
ficar para trás, o teste falha. Atualize **todos** antes de rodar o teste:

- [ ] `VERSION` = `<v>` (só o número, sem `Beta`).
- [ ] `release/manifest.json`: campo `version` = `<v>` e `base_commit` = SHA
  completo (40 hex) do commit-base dos fontes.
- [ ] `README.md`: tabela "Status atual (fonte única)" com `**<v> Beta**` e
  link `/releases/tag/v<v>-beta` nas primeiras 40 linhas. Não crie uma
  segunda seção de status (DES-12).
- [ ] `CHANGELOG.md`: nova seção `## <v> Beta - DD/MM/AAAA` no topo, só com
  mudanças efetivas; limitações conhecidas declaradas, não escondidas.
- [ ] `release/NOTAS_<v>.md` criado (o empacotador Windows exige e falha sem
  ele) e, se houver verificação da versão, `docs/VERIFICACAO_<v>.md`
  (entra no pacote Windows automaticamente se existir).
- [ ] `INSTALL.md`: título `# Instalação e compilação — Destinia <v> Beta`,
  nomes dos dois ZIPs e link da tag atualizados; avisos de versão anterior
  (ex.: tag sem arquivos) removidos ou corrigidos.
- [ ] `BUILD_INFO.txt` da raiz **não** é editado à mão para a release: o
  `package_windows.py` gera o `BUILD_INFO.txt` dentro do ZIP com versão e
  commit de compilação (`GITHUB_SHA`, ou `compilacao-local` fora do CI).
  **Pronto:** ninguém "corrigiu" o da raiz achando que é o do pacote.
- [ ] Rodar a trava de coerência:
  `python -m unittest discover -s tests -p "test_release_coherence.py" -v`
  **Pronto:** exit 0. Se falhar, a mensagem diz qual lugar divergiu.

## 2. Manifesto de fontes (`release/manifest.json`)

O ZIP de fontes contém **somente** os arquivos listados em `files` — arquivo
novo fora da lista simplesmente não vai no pacote, sem erro.

- [ ] Revisar `files`: incluir arquivos novos que devam ir (código, docs,
  scripts, `.bat`/`.ps1` novos) e remover os que saíram do repositório.
  Atenção histórica: o manifesto da 0.17.4 é anterior a vários arquivos
  (ex.: equivalentes `.ps1` da DES-16, docs recentes) — confira a lista
  contra a árvore atual, não confie nela.
- [ ] Nada proibido na lista: `game/`, saves, `build/`, `.exe`, `.dll`,
  `.so`, `.dat`, logs, `.bak` (o `package_release.py` rejeita e aborta).
- [ ] Includes locais de `host/main.cpp` e `host_zoom/main.cpp` todos na
  lista (também travado por `test_release_coherence.py`).
  **Pronto:** teste de coerência verde **depois** da revisão do manifesto.

## 3. Testes antes de empacotar

- [ ] Suíte portátil: `python -m unittest discover -s tests -p "test_*.py" -v`
  **Pronto:** exit 0, ou skips apenas por dependência ausente no ambiente
  (registrar quais). Erro novo = parar, não empacotar.
- [ ] CI do PR de versão verde: `regression-portable` + `windows` (x2) e
  `windows-candidate` de ponta a ponta, incluindo o passo "Empacotar".
  **Pronto:** links dos runs verdes anotados na nota/PR. PR que só mexe em
  `docs/`/`README.md`/`INSTALL.md` não dispara CI — nesse caso o teste
  local do item 1 é a evidência, e isso fica registrado.
- [ ] Conferência manual mínima no Windows (quando houver máquina):
  abrir normal e zoom, carregar save de cópia, salvar e reabrir.
  **Pronto:** resultado registrado com data; se não foi feito, a nota da
  versão diz "campanha manual pendente" (como a 0.17.4 fez), sem fingir.

## 4. Empacotar (dois ZIPs + checksums)

Pré-requisitos: launchers `Destinia.exe` e `Destinia Zoom.exe` compilados
(Go, `launcher/main.go`, com `-X main.hostSubdir=host` / `host_zoom`) e os
dois hosts compilados com áudio (SDL2_mixer presente no CMakeCache). No CI,
o `windows-candidate.yml` já faz isso; localmente, siga o `INSTALL.md`
(MSYS2 UCRT64; nunca misturar DLLs de MINGW64/MSYS).

- [ ] Pacote Windows:
  `python scripts/package_windows.py --out dist --normal host/build/destinia_host.exe --zoom host_zoom/build/destinia_host.exe --launcher-normal Destinia.exe --launcher-zoom "Destinia Zoom.exe"`
  **Pronto:** `dist/destinia-<v>-beta-windows-x64.zip` + `.sha256` criados;
  os 4 EXEs são PE x64 (o script valida); `BUILD_INFO.txt` interno com
  `Versao: <v> Beta` e o commit certo; `LEIA_PRIMEIRO.txt` presente.
- [ ] Pacote de fontes:
  `python scripts/package_release.py --out dist`
  **Pronto:** `dist/destinia-<v>-beta-source.zip` + `.sha256`; dentro dele,
  `SOURCE_BASE.txt` com versão e commit-base; nenhum EXE dentro.
- [ ] Pasta de saída nova/vazia: os scripts recusam sobrescrever artefato
  existente. **Pronto:** se deu "Artefato ja existe", use outra pasta —
  nunca apague checksum para "passar".
- [ ] Conferir conteúdo dos ZIPs (listar, não confiar): sem `game/`, sem
  saves, sem DLLs, sem dados pessoais; notas `release/NOTAS_<v>.md` dentro
  do pacote Windows. Lembrete: a lista `FILES` do `package_windows.py` é
  fixa e antiga (notas velhas entram sempre); arquivo novo de doc só entra
  se for adicionado lá ou for `NOTAS_<v>`/`VERIFICACAO_<v>`.
  **Pronto:** listagem dos dois ZIPs revisada por uma pessoa.

## 5. Smoke test do pacote (como usuário)

- [ ] Extrair o ZIP Windows numa pasta **nova**, conferir o SHA-256 com
  `Get-FileHash destinia-<v>-beta-windows-x64.zip -Algorithm SHA256`.
  **Pronto:** hash igual ao `.sha256` publicado.
- [ ] Colocar `game/` original ao lado de `VERSION`, abrir `Destinia.exe` e
  `Destinia Zoom.exe` da raiz (sem BAT). **Pronto:** ambos abrem, mostram
  `<v> Beta`, carregam save de cópia e salvam sem erro; dependências MSYS2
  UCRT64 instaladas separadamente (SDL2, SDL2_mixer, Unicorn, zlib).
- [ ] Repetir a abertura sem `game/` ou sem dependência só para ver a
  mensagem de erro do launcher. **Pronto:** mensagem clara, sem crash mudo.

## 6. Publicar no GitHub

- [ ] Tag `v<v>-beta` no commit exato que gerou os pacotes.
  **Pronto:** `BUILD_INFO.txt` do ZIP e a tag apontam para o mesmo commit.
- [ ] Release com os 4 arquivos: os dois ZIPs e os dois `.sha256`.
  **Pronto:** página da release lista os 4 assets com tamanho > 0. (Lição
  da `v0.17.4-beta.1`: tag/release sem assets confunde todo mundo — se
  criar uma assim, apague ou avise no README/INSTALL.)
- [ ] Texto da release = `release/NOTAS_<v>.md` + aviso Beta/backup de
  saves + dependências externas (MSYS2 UCRT64, DLLs não incluídas) +
  limitações conhecidas. Marcar como *pre-release* enquanto for Beta
  (a 0.17.4 foi; a 0.17.2 não — padronize em pre-release).
- [ ] Baixar os assets **da página publicada** e repetir o hash.
  **Pronto:** download público íntegro, não só o arquivo local.

## 7. Depois de publicar

- [ ] `README.md` (tabela de status) e `INSTALL.md` com data e link da
  release nova; remover avisos de "main à frente do download" que não
  valham mais. **Pronto:** quem chega pelo README baixa a versão certa.
- [ ] Registrar no hub `ai-progress-shared` (issue #1) o `[CONCLUÍDO]` com
  link da release, runs de CI e o que ficou pendente.
- [ ] Se algo sair errado: não reescrever a tag em silêncio. Publicar
  correção como nova versão (`<v>` seguinte) ou, no mínimo, nota visível na
  release afetada explicando o problema e o caminho de volta (release
  anterior continua disponível para download).

## Armadilhas conhecidas (2026-12-12)

1. Não existe workflow de release parametrizado único: são 16 workflows
   `release-*.yml`/`publish-*.yml` por versão antiga (ver `docs/ci.md`).
   Para versão nova, empacote pelo `windows-candidate` (artefato) ou
   localmente e publique os assets manualmente — não rode um workflow de
   versão antiga esperando que ele saiba a versão nova.
2. O artefato do `windows-candidate` ainda se chama
   `destinia-0.6-beta-windows-x64` (nome fixo no YAML); o ZIP dentro dele é
   que carrega a versão certa. Confira o nome do ZIP, não do artefato.
3. `release/manifest.json` desatualizado não gera erro: só omite arquivos
   novos do ZIP de fontes. O item 2 existe por isso.
4. PR só de documentação não dispara CI; "sem CI" não é "CI verde".
   Registre qual evidência valeu (teste local, run anterior, smoke test).

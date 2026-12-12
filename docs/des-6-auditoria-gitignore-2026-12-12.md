# DES-6 — Auditoria do `.gitignore` contra a árvore real (2026-12-12)

Tarefa do backlog (DES-6, Alta): auditar o `.gitignore` contra a árvore real;
aceite = `git status` limpo após build+teste documentados, ou lista do que
ainda suja. Risco registrado: ignorar arquivo versionado de propósito.

Método: árvore completa da `main` via API (1.425 arquivos, sem truncamento)
confrontada com o `.gitignore` usando o próprio Git
(`git check-ignore --no-index`), mais uma lista de 33 caminhos candidatos de
saída real de build/teste/pacote derivados dos scripts do repositório
(`scripts/compile_windows.sh`, `scripts/package_release.py`,
`tools/network-mock/package.json`, build iOS em `ios/`).

## Achados

1. **Nenhum arquivo versionado casa com o `.gitignore`** (0 de 1.425), antes
   nem depois desta mudança. O risco principal da tarefa não se materializa:
   nada que está no repositório seria escondido pelos padrões novos.
2. **O build documentado já estava coberto**: `host/build/` e
   `host_zoom/build/` (`**/build/`), `Destinia.exe` e `Destinia Zoom.exe` na
   raiz (`*.exe`), DLLs do MSYS2 (`*.dll`), saves, `config.ini`, logs e
   frames de diagnóstico.
3. **Saídas reais que ainda sujariam o `git status`** (21 dos 33 candidatos):
   objetos/bibliotecas/símbolos fora da pasta `build/` (`*.o`, `*.a`,
   `*.lib`, `*.pdb`, `*.ilk`), `CMakeCache.txt`/`.ninja_log` de uma
   configuração CMake fora do padrão, `node_modules/` do mock de rede,
   `.pytest_cache/`, o `.zip` + `.zip.sha256` do `package_release.py` quando
   `--out` aponta para a raiz, artefatos iOS locais (`*.ipa`, `*.app/`,
   `DerivedData/`, `xcuserdata/`, `*.xcuserstate`, `*.dSYM/`) e lixo de
   sistema operacional (`.DS_Store`, `Thumbs.db`, `desktop.ini`).
4. **Higiene**: o arquivo começava com BOM UTF-8 (removido; a primeira linha
   é comentário, então nada mudava na prática) e repete no fim padrões já
   cobertos acima (`host/sonda.txt`, `host_zoom/camera.txt` etc.). As
   repetições foram mantidas — são inofensivas e removê-las não era o escopo.

## Mudança aplicada

Seção nova no fim do `.gitignore` com os padrões do item 3, escopados quando
o padrão genérico seria amplo demais (`/*.zip` e `/*.zip.sha256` só na raiz;
`/launcher/launcher` só o binário Go sem extensão). Validação com
`git check-ignore`: 0 arquivos versionados afetados; dos 33 candidatos,
32 passam a ser ignorados.

## Exceção deliberada

`tools/network-mock/package-lock.json` continua **não** ignorado. Hoje o
mock não tem dependências, então um `npm install` geraria um lockfile quase
vazio que apareceria no `git status`. Recomendação: se um dia o mock ganhar
dependência, versionar o lockfile (prática padrão) em vez de ignorá-lo; até
lá, basta não rodar `npm install` ali ou apagar o arquivo gerado.

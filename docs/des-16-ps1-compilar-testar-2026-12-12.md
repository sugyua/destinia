# DES-16 — Equivalentes .ps1 de Compilar/Testar (2026-12-12)

Novos na raiz, espelhando os `.bat` padronizados na DES-15 (mesmas mensagens,
mesma ordem de checagens e mesmos códigos de saída 0/1/2/propagado):

- `Compilar Destinia.ps1` — sem argumento ou `ambos` compila os dois hosts;
  `host`/`host_zoom` só aquele; opção inválida sai 2 (após as checagens de
  MSYS2 e de `scripts\compile_windows.sh`, como no `.bat`). Chama o mesmo
  `bash.exe` do MSYS2 UCRT64 com o mesmo script via stdin e propaga o código.
- `Testar Destinia.ps1` — sem argumentos, menu 1 (Camera) / 2 (geral), outra
  escolha sai 2; com argumentos, repassa todos ao
  `diagnostico\test_suite.ps1` via `powershell.exe` filho (para parâmetros
  nomeados como `-Mode Camera` chegarem intactos, como o `%*` do `.bat`) e
  propaga o código do diagnóstico.
- Ajuda `/?`, `-h` e `--help` nos dois, saindo 0, sem tocar pré-requisitos.
- A pausa final só acontece em console interativo (no `.bat` o `pause` sempre
  espera); com entrada redirecionada o `.ps1` termina direto, o que permite
  uso em automação sem mudar a saída nem o código.
- `.gitattributes`: os dois `.ps1` com `text eol=crlf`, como os demais `.ps1`
  do projeto.
- `tests/test_ps1_equivalentes.py` trava a equivalência: toda linha `echo`
  sem variável dos `.bat` precisa existir no `.ps1` correspondente, além de
  ajuda, alvos e códigos de saída.

Limite: sem PowerShell no ambiente desta conta, a prova é o teste estático
acima mais o CI do PR; a execução real no Windows do Marcio fecha a conferência.

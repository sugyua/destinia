# Fase 7 — como enviar o ramo ios/f7-single (se a aprovação expirar)

Base: `ios/b35-fase0`, HEAD `7ffa4bbe05fc2fbcb32c666961a7e9a0985f8779`.
Ramo novo: `ios/f7-single` (criar a partir de `ios/b35-fase0`).

## Arquivos prontos

O clone limpo com as alterações está em
`~/workspace/destinia-diagnostico/f7-work/b35-clean/` (HEAD `7ffa4bb`,
só os 6 arquivos abaixo mudados; `git diff --check` limpo, 145
inserções, 0 remoções). Não usar `f2-work/b35/` — aquela árvore tem
modificações não commitadas da Fase 2.

Novos:
- `ios/TCIProbe/destinia_single_mode.h`
- `ios/TCIProbe/destinia_single_mode_test.cpp`

Alterados:
- `ios/TCIProbe/arm_import_runtime.h`
- `ios/TCIProbe/arm_import_runtime.cpp`
- `ios/TCIProbe/elf_probe.cpp`
- `ios/TCIProbe/main.mm`

## Ordem dos commits (4, pequenos e claros)

1. "Fase 7: mapa do login Multi + teste puro (destinia_single_mode.h)"
   — `destinia_single_mode.h` + `destinia_single_mode_test.cpp`
2. "Fase 7: hook que desfaz o login do Multi (Single Mode)"
   — `arm_import_runtime.h` + `arm_import_runtime.cpp`
3. "Fase 7: liga o hook por flag + export do contador"
   — `elf_probe.cpp`
4. "Fase 7: aviso 'So modo individual' + registro no log"
   — `main.mm`

## Enviado ao GitHub (07/12/2026, ~05:30)

Ramo `ios/f7-single` criado a partir de `ios/b35-fase0` (`7ffa4bb`) e
os 4 commits enviados com aprovação concedida (sem expiração desta
vez). HEAD: `775c423b35a56b2c0b624ff32a172d573f607026`. Blobs dos 6
arquivos conferidos por leitura de volta (SHAs iguais ao local).

1. `d5d12f55dc2fa26b4943842d84ac03071bd8aaa9` — mapa + teste puro
2. `a1dc72039c4da5fa96e567326387085867c891a6` — hook no runtime
3. `4e51f24d90c1646ff4387eae8607ff97e398f304` — flag + export
4. `775c423b35a56b2c0b624ff32a172d573f607026` — aviso + log

Obs.: o CLI não deixou arquivo local de registro de sincronização
(`b35-clean.muse-github-snapshot-sync.json` não existe); a prova do
envio são os SHAs acima + os blobs conferidos. Não enviar de novo sem
conferir o HEAD do ramo antes.

## Como enviar (via conector GitHub) — já feito, guardar para referência

1. `create_branch` com `from_branch: ios/b35-fase0`,
   `branch: ios/f7-single` (o parâmetro sha é ignorado).
2. Um `push_files` por commit, com `branch: ios/f7-single` e a
   mensagem acima. Conferir cada push lendo o arquivo de volta
   (blob SHA igual ao local).
3. NÃO tocar em `.github/workflows/` (403 garantido). O diff do
   workflow está em `~/workspace/destinia-diagnostico/f7-workflow-diff.md`
   — colar pelo navegador na integração.

## Verificado localmente (sem Xcode/iPhone)

- `destinia_single_mode_test.cpp` compila com
  `g++ -std=c++17 -O2 -Wall -Wextra -Werror` e PASSA.
- `arm_import_runtime.cpp` e `elf_probe.cpp` passam em `-fsyntax-only`
  com stub do Unicorn (flag =1, =0 e sem flag). O stub estendido está
  em `f7-work/syntaxcheck/stub/` (o stub da Fase 6 não tinha
  `uc_hook_del`, `uc_emu_start` nem os registradores R2–R12/SP/LR/PC).
- `main.mm` (ObjC++/UIKit) NÃO foi verificado por compilador, só
  revisado à mão. O primeiro build no GitHub Actions é o teste de
  compilação de verdade.

## Não feito

- Nada na main. Nenhum número de versão mudado. Nenhum merge de
  outras fases. Nenhuma função `Comm_*` removida.

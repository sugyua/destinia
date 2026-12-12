#!/usr/bin/env python3
"""Checa links relativos de Markdown (DES-13).

Uso: python scripts/check_doc_links.py [arquivo.md ...]
Sem argumentos, checa README.md, docs/historico-versoes.md e
docs/planejamento-historico.md a partir da raiz do repositório.
Sai com código 1 se algum link relativo apontar para caminho inexistente.
Links http(s), âncoras puras (#...) e mailto: são ignorados.
"""
import re
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parent.parent
DEFAULT = ["README.md", "docs/historico-versoes.md",
           "docs/planejamento-historico.md"]
LINK = re.compile(r"\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")


def check(path: Path) -> list[str]:
    errors = []
    text = path.read_text(encoding="utf-8", errors="replace")
    for target in LINK.findall(text):
        if target.startswith(("#", "mailto:")) or "://" in target:
            continue
        rel = unquote(urlsplit(target).path)
        if not rel:
            continue
        if not (path.parent / rel).resolve().exists():
            errors.append(f"{path.relative_to(ROOT)}: link quebrado -> {target}")
    return errors


def main(argv: list[str]) -> int:
    files = [ROOT / a for a in argv] or [ROOT / d for d in DEFAULT]
    errors: list[str] = []
    for f in files:
        if not f.exists():
            errors.append(f"arquivo não encontrado: {f}")
            continue
        errors.extend(check(f))
    if errors:
        print("\n".join(errors))
        return 1
    print(f"OK: links relativos válidos em {len(files)} arquivo(s).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

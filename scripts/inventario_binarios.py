#!/usr/bin/env python3
"""Inventário de arquivos grandes do repositório (DES-5).

Uso:
    python scripts/inventario_binarios.py [raiz] [--limite-mib 1] [--pasta release]

Lista arquivos acima do limite, resume tamanho por pasta de topo e por
extensão e detalha uma pasta arquivo a arquivo. Somente leitura: nunca
apaga, move ou altera nada. Ignora .git/.
"""
import argparse
import collections
import os
import sys


def coletar(raiz):
    arquivos = []
    for dirpath, dirnames, filenames in os.walk(raiz):
        dirnames[:] = [d for d in dirnames if d != ".git"]
        for nome in filenames:
            caminho = os.path.join(dirpath, nome)
            rel = os.path.relpath(caminho, raiz).replace(os.sep, "/")
            arquivos.append((rel, os.path.getsize(caminho)))
    return sorted(arquivos)


def mib(n):
    return f"{n / 1048576:.2f} MiB"


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("raiz", nargs="?", default=".")
    p.add_argument("--limite-mib", type=float, default=1.0)
    p.add_argument("--pasta", default="release")
    args = p.parse_args(argv)

    arquivos = coletar(args.raiz)
    total = sum(t for _, t in arquivos)
    limite = int(args.limite_mib * 1048576)
    grandes = sorted((a for a in arquivos if a[1] > limite),
                       key=lambda a: -a[1])

    print(f"Arquivos: {len(arquivos)} | Total: {total} bytes ({mib(total)})")
    print(f"\n## Arquivos > {args.limite_mib:g} MiB ({len(grandes)})")
    for caminho, tamanho in grandes:
        print(f"- {tamanho} bytes ({mib(tamanho)}) {caminho}")

    for titulo, chave in (
        ("Por pasta de topo",
         lambda c: c.split("/")[0] if "/" in c else "(raiz)"),
        ("Por extensão",
         lambda c: os.path.splitext(c)[1].lower() or "(sem extensão)"),
    ):
        soma, cont = collections.Counter(), collections.Counter()
        for caminho, tamanho in arquivos:
            soma[chave(caminho)] += tamanho
            cont[chave(caminho)] += 1
        print(f"\n## {titulo}")
        for nome, tamanho in soma.most_common():
            print(f"- {nome}: {cont[nome]} arquivos, "
                  f"{tamanho} bytes ({mib(tamanho)})")

    prefixo = args.pasta.strip("/") + "/"
    detalhe = sorted((a for a in arquivos if a[0].startswith(prefixo)),
                      key=lambda a: -a[1])
    print(f"\n## {args.pasta}/ arquivo a arquivo "
          f"({len(detalhe)} arquivos, "
          f"{sum(t for _, t in detalhe)} bytes)")
    for caminho, tamanho in detalhe:
        print(f"- {tamanho} bytes {caminho}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

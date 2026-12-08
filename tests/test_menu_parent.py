#!/usr/bin/env python3
"""Nenhum wxMenuItem com pai nulo.

No wxQt do Android (wxWidgets 3.1.0) o wxMenuItem cria o QAction com
parent->GetHandle(); pai nulo derruba o OpenCPN ao ativar o plugin.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
NULL_PARENT = re.compile(r"\bwxMenuItem\s*\(\s*(?:nullptr|NULL|0)\s*[,)]")


def main() -> int:
    sources = sorted((ROOT / "src").rglob("*.cpp")) + sorted((ROOT / "src").rglob("*.h"))
    if not sources:
        print("nenhum fonte em src/", file=sys.stderr)
        return 1
    bad = []
    for path in sources:
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in NULL_PARENT.finditer(text):
            line = text.count("\n", 0, match.start()) + 1
            bad.append(f"{path.relative_to(ROOT)}:{line}: {match.group(0)}")
    if bad:
        print("wxMenuItem com pai nulo (derruba o OpenCPN no Android):", file=sys.stderr)
        print("\n".join(bad), file=sys.stderr)
        return 1
    # O padrão precisa pegar o defeito original.
    if not NULL_PARENT.search('new wxMenuItem(nullptr, wxID_ANY, _("x"))'):
        print("o padrão não reconhece o defeito original", file=sys.stderr)
        return 1
    print(f"ok: {len(sources)} fontes sem wxMenuItem de pai nulo")
    return 0


if __name__ == "__main__":
    sys.exit(main())

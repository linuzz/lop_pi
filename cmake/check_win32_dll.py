#!/usr/bin/env python3
"""Fail unless lop_pi.dll is a Win32 image linked like OpenCPN 5.12."""

from __future__ import annotations

import subprocess
import sys


REQUIRED = {
    "wxmsw32u_core_vc14x.dll",
    "wxbase32u_vc14x.dll",
    "opencpn.exe",
}
ALLOWED_WX = {
    "wxmsw32u_core_vc14x.dll",
    "wxbase32u_vc14x.dll",
}
FORBIDDEN_NAMES = (
    "wxmsw32u_core_vc14x_x64.dll",
    "wxbase32u_vc14x_x64.dll",
    "vcruntime140_1.dll",
)


def dumpbin(dll: str, flag: str) -> str:
    completed = subprocess.run(
        ["dumpbin", flag, dll],
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    output = (completed.stdout or "") + (completed.stderr or "")
    if completed.returncode != 0:
        raise SystemExit(f"dumpbin {flag} falhou ({completed.returncode}):\n{output}")
    return output


def dependents(text: str) -> list[str]:
    names: list[str] = []
    for raw in text.splitlines():
        line = raw.strip()
        lower = line.lower()
        if lower.endswith(".dll") or lower.endswith(".exe"):
            names.append(line)
    return names


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print("uso: check_win32_dll.py lop_pi.dll", file=sys.stderr)
        return 2
    dll = argv[1]
    headers = dumpbin(dll, "/headers")
    deps_text = dumpbin(dll, "/dependents")
    print(deps_text)
    if "machine (x86)" not in headers:
        raise SystemExit("dumpbin /headers não mostra machine (x86). A DLL não é Win32.")
    if "machine (x64)" in headers:
        raise SystemExit("dumpbin /headers mostra machine (x64).")
    names = dependents(deps_text)
    folded = {name.lower() for name in names}
    print("Dependências:", ", ".join(names))
    missing = sorted(REQUIRED - folded)
    if missing:
        raise SystemExit("faltam dependências do OpenCPN 5.12: " + ", ".join(missing))
    forbidden = sorted(name for name in folded if any(token in name for token in FORBIDDEN_NAMES) or "_x64" in name)
    if forbidden:
        raise SystemExit("dependência incompatível com o OpenCPN Win32: " + ", ".join(forbidden))
    unexpected_wx = sorted(
        name for name in folded if name.startswith("wx") and name not in ALLOWED_WX
    )
    if unexpected_wx:
        raise SystemExit(
            "DLL wxWidgets extra (o OpenCPN 5.12 não é obrigado a fornecê-la): "
            + ", ".join(unexpected_wx)
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

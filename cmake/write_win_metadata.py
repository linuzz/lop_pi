#!/usr/bin/env python3
"""Write Plugin Manager metadata as Windows-1252.

OpenCPN 5.12.4 reads the tarball metadata with pugixml ``load_string()``,
which keeps the file bytes unchanged, and shows ``summary`` / ``description``
with ``wxString(const char*)``. On Windows that constructor uses the ANSI
code page. UTF-8 bytes of Portuguese text are therefore displayed as
mojibake (``posição`` becomes ``posiÃ§Ã£o``) on the usual pt-BR Windows-1252
install. The strings compiled into the DLL stay UTF-8 and are decoded with
``wxString::FromUTF8``.
"""

from __future__ import annotations

import pathlib
import sys

# Release that holds the tarball. CI passes .../download/pr-<N> for a pull
# request build; the default is the `latest` release of main.
DEFAULT_BASE_URL = "https://github.com/linuzz/lop_pi/releases/download/latest"


def to_windows_1252(utf8_text: str, base_url: str = DEFAULT_BASE_URL) -> bytes:
    if 'encoding="UTF-8"' not in utf8_text:
        raise SystemExit("metadata UTF-8 de origem sem encoding=\"UTF-8\"")
    text = utf8_text.replace('encoding="UTF-8"', 'encoding="windows-1252"', 1)
    try:
        data = text.encode("cp1252")
    except UnicodeEncodeError as exc:
        raise SystemExit(f"metadata tem caractere fora do Windows-1252: {exc}") from exc
    if b"\xc3\xa9" in data or b"\xc3\xa1" in data or b"\xc3\xa3" in data:
        raise SystemExit("metadata ainda contém bytes UTF-8 de acentos")
    required = (
        b"<target>msvc-wx32</target>",
        b"<target-version>10</target-version>",
        b"<target-arch>x86</target-arch>",
        b"<tarball-url>" + base_url.rstrip("/").encode("ascii") + b"/lop_pi-",
        b"_msvc-wx32-10-x86.tar.gz</tarball-url>",
        "posição".encode("cp1252"),
        "navegação estimada".encode("cp1252"),
        "próprio navio".encode("cp1252"),
    )
    missing = [item for item in required if item not in data]
    if missing:
        raise SystemExit("metadata sem os campos exigidos pelo OpenCPN 5.12: " + repr(missing))
    return data


def main(argv: list[str]) -> int:
    if len(argv) not in (3, 4):
        print("uso: write_win_metadata.py metadata.utf8.xml metadata.xml [base-url]", file=sys.stderr)
        return 2
    source = pathlib.Path(argv[1])
    destination = pathlib.Path(argv[2])
    base_url = argv[3] if len(argv) == 4 else DEFAULT_BASE_URL
    destination.write_bytes(to_windows_1252(source.read_text(encoding="utf-8"), base_url))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

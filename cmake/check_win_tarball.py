#!/usr/bin/env python3
"""Check the Plugin Manager tarball layout and Windows-1252 metadata."""

from __future__ import annotations

import argparse
import re
import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from write_win_metadata import DEFAULT_BASE_URL, to_windows_1252  # noqa: E402

# lop_pi-<X.Y.Z>[.pr<N>.<run> | .b<run>]_msvc-wx32-10-x86.tar.gz
NAME_RE = re.compile(r"^lop_pi-(\d+\.\d+\.\d+)(?:\.pr(\d+)\.(\d+)|\.b\d+)?_msvc-wx32-10-x86\.tar\.gz$")



def expected_version(name: str) -> str:
    match = NAME_RE.match(name)
    if match is None:
        raise SystemExit("nome fora do padrão: lop_pi-<versão>[.pr<N>.<run>|.b<run>]_msvc-wx32-10-x86.tar.gz")
    if match.group(2):
        return f"{match.group(1)}+pr{match.group(2)}.{match.group(3)}"
    return match.group(1)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="check_win_tarball.py")
    parser.add_argument("--base-url", default=DEFAULT_BASE_URL, help="release esperada no tarball-url")
    parser.add_argument("--version", help="versão esperada (padrão: a do nome do arquivo)")
    parser.add_argument("tarball")
    args = parser.parse_args(argv[1:])
    archive_path = Path(args.tarball)
    version = args.version or expected_version(archive_path.name)
    with tarfile.open(archive_path, "r:gz") as archive:
        names = [name.replace("\\", "/") for name in archive.getnames()]
        metadata_names = [name for name in names if name.endswith("/metadata.xml")]
        if len(metadata_names) != 1:
            raise SystemExit(f"metadata.xml inesperado: {metadata_names}")
        metadata_name = metadata_names[0]
        top = metadata_name.split("/")[0]
        expected = {
            f"{top}/metadata.xml",
            f"{top}/plugins/lop_pi.dll",
            f"{top}/plugins/lop_pi/data/toolbar.svg",
            f"{top}/plugins/lop_pi/data/toolbar_rollover.svg",
            f"{top}/plugins/lop_pi/data/toolbar_toggled.svg",
            f"{top}/share/locale/pt_BR/LC_MESSAGES/opencpn-lop_pi.mo",
            f"{top}/share/locale/pt/LC_MESSAGES/opencpn-lop_pi.mo",
        }
        missing = sorted(expected - set(names))
        if missing:
            raise SystemExit("tarball sem: " + ", ".join(missing) + "\nconteúdo:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(other.startswith(name.rstrip("/") + "/") for other in names)

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            raise SystemExit("entradas fora do layout do Plugin Manager: " + ", ".join(stray))
        def member(name: str) -> bytes:
            extracted_member = archive.extractfile(name)
            if extracted_member is None:
                raise SystemExit(f"não foi possível ler {name}")
            return extracted_member.read()

        for language in ("pt_BR", "pt"):
            catalog = member(f"{top}/share/locale/{language}/LC_MESSAGES/opencpn-lop_pi.mo")
            if catalog[:4] not in (b"\xde\x12\x04\x95", b"\x95\x12\x04\xde"):
                raise SystemExit(f"catálogo {language} não é um .mo gettext")
            if "Linhas de posição e navegação estimada do próprio navio".encode("utf-8") not in catalog:
                raise SystemExit(f"catálogo {language} sem o resumo do plugin")

        extracted = archive.extractfile(metadata_name)
        if extracted is None:
            raise SystemExit("não foi possível ler metadata.xml")
        payload = extracted.read()
    # The packaged file is Windows-1252. Re-encoding the same text must match.
    text = payload.decode("cp1252")
    if to_windows_1252(text.replace('encoding="windows-1252"', 'encoding="UTF-8"', 1), args.base_url) != payload:
        raise SystemExit("metadata.xml do tarball não é Windows-1252 estável")
    expected_url = args.base_url.rstrip("/") + "/" + archive_path.name
    if f"<tarball-url>{expected_url}</tarball-url>" not in text:
        raise SystemExit("tarball-url não aponta para " + expected_url)
    if f"<version>{version}</version>" not in text:
        raise SystemExit(f"metadata.xml: <version> não é {version}")
    print("tarball ok:", archive_path.name)
    for name in sorted(expected):
        print(" ", name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

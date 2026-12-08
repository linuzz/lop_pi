#!/usr/bin/env python3
"""Check the Linux Plugin Manager tarball: UTF-8 metadata, .so and data."""

from __future__ import annotations

import argparse
import re
import struct
import subprocess
import sys
import tarfile
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

NAME_RE = re.compile(
    r"^lop_pi-(?P<version>\d+\.\d+\.\d+)"
    r"(?:\.pr(?P<pr>\d+)\.(?P<run>\d+)|\.b\d+)?"
    r"_(?P<target>.+)-(?P<target_version>\d+(?:\.\d+)?)-(?P<arch>[A-Za-z0-9_]+)\.tar\.gz$"
)
# Release that holds the tarball; CI passes .../download/pr-<N> for a pull request.
DEFAULT_BASE_URL = "https://github.com/linuzz/lop_pi/releases/download/latest"
EM_X86_64 = 62
EM_AARCH64 = 183
ET_DYN = 3



def fail(message: str) -> None:
    raise SystemExit(message)


def normalize(name: str) -> str:
    name = name.replace("\\", "/")
    while name.startswith("./"):
        name = name[2:]
    return name


def member(archive: tarfile.TarFile, name: str) -> bytes:
    extracted = archive.extractfile(name)
    if extracted is None:
        fail(f"não foi possível ler {name}")
    return extracted.read()


def text_of(root: ET.Element, tag: str) -> str:
    element = root.find(tag)
    if element is None or element.text is None or not element.text.strip():
        fail(f"metadata.xml sem <{tag}>")
    return element.text.strip()


def expected_machine(target: str, arch: str) -> int:
    if target == "android-arm64" or arch == "arm64":
        return EM_AARCH64
    return EM_X86_64


def check_elf(data: bytes, machine_expected: int) -> None:
    if len(data) < 20 or data[:4] != b"\x7fELF":
        fail("liblop_pi.so não é ELF")
    if data[4] != 2 or data[5] != 1:
        fail("liblop_pi.so não é ELF64 little-endian")
    if data[16] != ET_DYN:
        fail("liblop_pi.so não é um objeto compartilhado")
    machine = struct.unpack_from("<H", data, 18)[0]
    if machine != machine_expected:
        fail(f"liblop_pi.so tem e_machine={machine}, esperado {machine_expected}")


def defined_symbols(data: bytes) -> set[str]:
    with tempfile.NamedTemporaryFile(suffix=".so") as temporary:
        temporary.write(data)
        temporary.flush()
        completed = subprocess.run(
            ["nm", "-D", "--defined-only", temporary.name],
            check=False,
            capture_output=True,
            text=True,
        )
        if completed.returncode != 0:
            fail("nm -D falhou:\n" + (completed.stderr or completed.stdout))
    names: set[str] = set()
    for line in completed.stdout.splitlines():
        parts = line.split()
        if parts:
            names.add(parts[-1])
    return names


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        prog="check_linux_tarball.py",
        usage="%(prog)s [--base-url URL] [--version V] lop_pi-<versão>_<alvo>-<versão-do-alvo>-<arch>.tar.gz",
    )
    parser.add_argument("--base-url", default=DEFAULT_BASE_URL, help="release esperada no tarball-url")
    parser.add_argument("--version", help="versão esperada (padrão: a do nome do arquivo)")
    parser.add_argument("tarball")
    args = parser.parse_args(argv[1:])
    archive_path = Path(args.tarball)
    match = NAME_RE.match(archive_path.name)
    if match is None:
        fail(
            "nome fora do padrão do Plugin Manager: "
            "lop_pi-<versão>_<alvo>-<versão-do-alvo>-<arch>.tar.gz"
        )
    version = match.group("version")
    if match.group("pr"):
        version += f"+pr{match.group('pr')}.{match.group('run')}"
    if args.version:
        version = args.version
    target = match.group("target")
    target_version = match.group("target_version")
    arch = match.group("arch")
    stem = archive_path.name[: -len(".tar.gz")]

    with tarfile.open(archive_path, "r:gz") as archive:
        names = [normalize(name) for name in archive.getnames()]
        metadata_names = [name for name in names if name.endswith("/metadata.xml")]
        if len(metadata_names) != 1:
            fail(f"metadata.xml inesperado: {metadata_names}")
        metadata_name = metadata_names[0]
        top = metadata_name.split("/")[0]
        if top != stem:
            fail(f"diretório raiz {top!r} não é o nome do arquivo {stem!r}")
        if metadata_name != f"{top}/metadata.xml":
            fail(f"metadata.xml não está na raiz do pacote: {metadata_name}")

        library = f"{top}/lib/opencpn/liblop_pi.so"
        expected = {
            f"{top}/metadata.xml",
            library,
            f"{top}/share/opencpn/plugins/lop_pi/data/toolbar.svg",
            f"{top}/share/opencpn/plugins/lop_pi/data/toolbar_rollover.svg",
            f"{top}/share/opencpn/plugins/lop_pi/data/toolbar_toggled.svg",
            f"{top}/share/locale/pt_BR/LC_MESSAGES/opencpn-lop_pi.mo",
            f"{top}/share/locale/pt/LC_MESSAGES/opencpn-lop_pi.mo",
        }
        missing = sorted(expected - set(names))
        if missing:
            fail("tarball sem: " + ", ".join(missing) + "\nconteúdo:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(
                other.startswith(name.rstrip("/") + "/") for other in names
            )

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            fail("entradas fora do layout do Plugin Manager: " + ", ".join(stray))

        for language in ("pt_BR", "pt"):
            catalog = member(
                archive, f"{top}/share/locale/{language}/LC_MESSAGES/opencpn-lop_pi.mo"
            )
            if catalog[:4] not in (b"\xde\x12\x04\x95", b"\x95\x12\x04\xde"):
                fail(f"catálogo {language} não é um .mo gettext")
            if "Linhas de posição e navegação estimada do próprio navio".encode("utf-8") not in catalog:
                fail(f"catálogo {language} sem o resumo do plugin")

        for svg_name in (
            "toolbar.svg",
            "toolbar_rollover.svg",
            "toolbar_toggled.svg",
        ):
            svg = member(archive, f"{top}/share/opencpn/plugins/lop_pi/data/{svg_name}")
            if b"<svg" not in svg or b"</svg>" not in svg:
                fail(f"{svg_name} não é um SVG")


        library_bytes = member(archive, library)
        check_elf(library_bytes, expected_machine(target, arch))
        symbols = defined_symbols(library_bytes)
        missing_symbols = sorted({"create_pi", "destroy_pi"} - symbols)
        if missing_symbols:
            fail("liblop_pi.so sem símbolo exportado: " + ", ".join(missing_symbols))

        payload = member(archive, metadata_name)

    try:
        text = payload.decode("utf-8")
    except UnicodeDecodeError as exc:
        fail(f"metadata.xml não é UTF-8: {exc}")
    if 'encoding="UTF-8"' not in text.split(">", 1)[0]:
        fail('metadata.xml não declara encoding="UTF-8"')
    if "windows-1252" in text.lower():
        fail("metadata.xml Linux não pode estar em Windows-1252")
    if "posição".encode("utf-8") not in payload:
        fail("metadata.xml perdeu o resumo em UTF-8")
    if b"\xc3\xa7" not in payload:
        fail("metadata.xml não contém o ç de posição em UTF-8")

    try:
        root = ET.fromstring(payload)
    except ET.ParseError as exc:
        fail(f"metadata.xml inválido: {exc}")
    if text_of(root, "name") != "LOP":
        fail("metadata.xml: <name> não é LOP")
    if text_of(root, "version") != version:
        fail(f"metadata.xml: <version> {text_of(root, 'version')!r} não é {version}")
    if text_of(root, "target") != target:
        fail(f"metadata.xml: <target> {text_of(root, 'target')!r} não é {target}")
    if text_of(root, "target-version") != target_version:
        fail(
            "metadata.xml: <target-version> "
            f"{text_of(root, 'target-version')!r} não é {target_version}"
        )
    if text_of(root, "target-arch") != arch:
        fail(f"metadata.xml: <target-arch> {text_of(root, 'target-arch')!r} não é {arch}")
    if text_of(root, "api-version") != "1.18":
        fail("metadata.xml: <api-version> não é 1.18")
    expected_url = args.base_url.rstrip("/") + "/" + archive_path.name
    if text_of(root, "tarball-url") != expected_url:
        fail("tarball-url não aponta para " + expected_url)
    if "Linhas de posição e navegação estimada do próprio navio" not in text_of(root, "summary"):
        fail("metadata.xml sem o resumo em português")

    kind = "android" if target == "android-arm64" else "linux"
    print(f"tarball {kind} ok:", archive_path.name)
    for name in sorted(expected):
        print(" ", name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

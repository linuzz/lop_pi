#!/usr/bin/env python3
"""Compile a gettext .po catalog to .mo.

Uses msgfmt when it is on PATH. Otherwise writes the .mo itself, so the
Windows Actions runner can build the catalog without a gettext package.
The same translations are installed for pt_BR and for pt.
"""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import sys
from pathlib import Path


def unescape(text: str) -> str:
    out: list[str] = []
    index = 0
    while index < len(text):
        if text[index] == "\\" and index + 1 < len(text):
            code = text[index + 1]
            out.append({"n": "\n", "t": "\t", "r": "\r", '"': '"', "\\": "\\"}.get(code, code))
            index += 2
            continue
        out.append(text[index])
        index += 1
    return "".join(out)


def unquote(token: str) -> str:
    token = token.strip()
    if len(token) < 2 or token[0] != '"' or token[-1] != '"':
        raise ValueError(f"string gettext inválida: {token}")
    return unescape(token[1:-1])


def parse_po(text: str) -> list[tuple[str, str]]:
    entries: list[tuple[str, str]] = []
    msgid: str | None = None
    msgstr: str | None = None
    mode: str | None = None

    def flush() -> None:
        nonlocal msgid, msgstr, mode
        if msgid is not None and msgstr is not None:
            entries.append((msgid, msgstr))
        msgid = None
        msgstr = None
        mode = None

    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("msgid "):
            flush()
            mode = "id"
            msgid = unquote(line[len("msgid ") :])
            msgstr = None
            continue
        if line.startswith("msgstr "):
            if msgid is None:
                raise ValueError("msgstr sem msgid")
            mode = "str"
            msgstr = unquote(line[len("msgstr ") :])
            continue
        if line.startswith('"') and mode == "id" and msgid is not None:
            msgid += unquote(line)
            continue
        if line.startswith('"') and mode == "str" and msgstr is not None:
            msgstr += unquote(line)
            continue
        raise ValueError(f"linha gettext não reconhecida: {line}")
    flush()
    if not entries or entries[0][0] != "":
        raise ValueError("o catálogo precisa do cabeçalho msgid \"\"")
    return entries


def write_mo(entries: list[tuple[str, str]], destination: Path) -> None:
    encoded = [(msgid.encode("utf-8"), msgstr.encode("utf-8")) for msgid, msgstr in entries]
    encoded.sort(key=lambda pair: pair[0])
    count = len(encoded)
    original_table = 28
    translation_table = original_table + 8 * count
    cursor = translation_table + 8 * count
    original_meta: list[tuple[int, int]] = []
    translation_meta: list[tuple[int, int]] = []
    blob = bytearray()
    for msgid, _msgstr in encoded:
        original_meta.append((len(msgid), cursor))
        blob += msgid + b"\x00"
        cursor += len(msgid) + 1
    for _msgid, msgstr in encoded:
        translation_meta.append((len(msgstr), cursor))
        blob += msgstr + b"\x00"
        cursor += len(msgstr) + 1
    payload = bytearray(struct.pack("<7I", 0x950412DE, 0, count, original_table, translation_table, 0, 0))
    for length, offset in original_meta:
        payload += struct.pack("<II", length, offset)
    for length, offset in translation_meta:
        payload += struct.pack("<II", length, offset)
    payload += blob
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(payload)


def read_mo(payload: bytes) -> dict[str, str]:
    if len(payload) < 28:
        raise ValueError("arquivo .mo curto demais")
    magic = struct.unpack("<I", payload[:4])[0]
    if magic == 0x950412DE:
        endian = "<"
    elif magic == 0xDE120495:
        endian = ">"
    else:
        raise ValueError(f"magic .mo inesperado: {magic:#x}")
    _revision, count, original_table, translation_table = struct.unpack(endian + "4I", payload[4:20])
    catalog: dict[str, str] = {}
    for index in range(count):
        length, offset = struct.unpack(endian + "II", payload[original_table + 8 * index : original_table + 8 * index + 8])
        msgid = payload[offset : offset + length].decode("utf-8")
        length, offset = struct.unpack(
            endian + "II", payload[translation_table + 8 * index : translation_table + 8 * index + 8]
        )
        msgstr = payload[offset : offset + length].decode("utf-8")
        catalog[msgid] = msgstr
    return catalog


def compile_catalog(po_path: Path, out_root: Path, catalog: str, force_python: bool = False) -> tuple[Path, Path]:
    entries = parse_po(po_path.read_text(encoding="utf-8"))
    pt_br = out_root / "pt_BR" / "LC_MESSAGES" / f"{catalog}.mo"
    pt = out_root / "pt" / "LC_MESSAGES" / f"{catalog}.mo"
    pt_br.parent.mkdir(parents=True, exist_ok=True)
    pt.parent.mkdir(parents=True, exist_ok=True)
    msgfmt = None if force_python else shutil.which("msgfmt")
    if msgfmt:
        subprocess.run([msgfmt, "-c", "-o", str(pt_br), str(po_path)], check=True)
    else:
        write_mo(entries, pt_br)
    shutil.copyfile(pt_br, pt)
    loaded = read_mo(pt_br.read_bytes())
    header = loaded.get("")
    if not header or "charset=UTF-8" not in header:
        raise SystemExit("cabeçalho .mo sem charset UTF-8")
    for msgid, msgstr in entries:
        if not msgid:
            continue
        if loaded.get(msgid) != msgstr:
            raise SystemExit(f"o .mo não devolveu a tradução de {msgid!r}")
    if read_mo(pt.read_bytes()) != loaded:
        raise SystemExit("o catálogo pt divergiu de pt_BR")
    return pt_br, pt


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Compila po/pt_BR.po para pt_BR e pt.")
    parser.add_argument("--po", type=Path, required=True)
    parser.add_argument("--catalog", required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--python", action="store_true", help="Não usa msgfmt, mesmo que exista.")
    args = parser.parse_args(argv)
    pt_br, pt = compile_catalog(args.po, args.out, args.catalog, force_python=args.python)
    tool = "python" if args.python or shutil.which("msgfmt") is None else "msgfmt"
    print(f"catalog {args.catalog} via {tool}")
    print(pt_br)
    print(pt)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

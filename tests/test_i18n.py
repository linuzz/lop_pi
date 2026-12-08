#!/usr/bin/env python3
"""Catalog, compiled .mo, and the English-decimal display rule."""

from __future__ import annotations

import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from compile_po import compile_catalog, parse_po, read_mo  # noqa: E402

CATALOG = "opencpn-lop_pi"
SOURCES = sorted((ROOT / "src").glob("*.cpp"))


def unescape_c(text: str) -> str:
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


def extract_msgids(source: str) -> list[str]:
    found: list[str] = []
    index = 0
    while True:
        start = source.find('_(', index)
        if start < 0:
            break
        if start > 0 and (source[start - 1].isalnum() or source[start - 1] == "_"):
            index = start + 2
            continue
        cursor = start + 2
        parts: list[str] = []
        while True:
            while cursor < len(source) and source[cursor] in " \t\r\n":
                cursor += 1
            if cursor >= len(source) or source[cursor] != '"':
                break
            cursor += 1
            chunk: list[str] = []
            while cursor < len(source):
                if source[cursor] == "\\":
                    chunk.append(source[cursor : cursor + 2])
                    cursor += 2
                    continue
                if source[cursor] == '"':
                    cursor += 1
                    break
                chunk.append(source[cursor])
                cursor += 1
            parts.append(unescape_c("".join(chunk)))
        while cursor < len(source) and source[cursor] in " \t\r\n":
            cursor += 1
        if parts and cursor < len(source) and source[cursor] == ")":
            found.append("".join(parts))
            index = cursor + 1
        else:
            index = start + 2
    return found


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(message)


def main() -> int:
    msgids: list[str] = []
    for path in SOURCES:
        msgids.extend(extract_msgids(path.read_text(encoding="utf-8")))
    require(msgids, "nenhuma string _() encontrada")
    unique = set(msgids)
    po_path = ROOT / "po" / "pt_BR.po"
    entries = parse_po(po_path.read_text(encoding="utf-8"))
    catalog = {msgid: msgstr for msgid, msgstr in entries if msgid}
    require(set(catalog) == unique, "o .po e as strings _() divergiram:\n"
            + "\n".join(sorted(set(catalog) ^ unique)))
    for msgid, msgstr in catalog.items():
        require(msgstr.strip() != "", f"tradução vazia: {msgid}")

    def translated(msgid: str) -> str:
        require(msgid in catalog, f"faltou a chave {msgid!r}")
        return catalog[msgid]

    def one(prefix: str) -> str:
        matches = [msgstr for msgid, msgstr in catalog.items() if msgid.startswith(prefix)]
        require(len(matches) == 1, f"chave ambígua ou ausente: {prefix!r}")
        return matches[0]

    require(translated("LOP") == "LOP", "GetCommonName deixou de ser LOP")
    require("%s" in translated(
        "Version %s. OpenCPN API 1.18. On Windows, the DLL is Win32 for official OpenCPN 5.12."
    ), "a versão traduzida perdeu %s")
    long_pt = one("Dead-reckons own ship")
    require("Sobrepor GPS" in long_pt and "borda amarela" in long_pt, "descrição longa sem o aviso da sobreposição")
    # "Override GPS" is one term: the checkbox, the descriptions and the
    # border label must use the same Portuguese words.
    for msgid, msgstr in catalog.items():
        if "Override GPS" in msgid:
            require("Sobrepor GPS" in msgstr, f"Override GPS traduzido de outro jeito em {msgid[:80]!r}")
    # wxString::Format placeholders survive the translation.
    for msgid, msgstr in catalog.items():
        for token in ("%s", "%d"):
            require(msgid.count(token) == msgstr.count(token), f"{token} perdido em {msgid[:80]!r}")
    require(translated("Set here") == "Marcar aqui", "Marcar aqui (citado na dica)")
    require("Marcar aqui" in translated("No position yet: wait for the GPS, tap Set here or type a position."),
            "a dica cita o botão com outro nome")

    pi = (ROOT / "src" / "lop_pi.cpp").read_text(encoding="utf-8")
    require("AddLocaleCatalog" in pi and CATALOG in (ROOT / "src" / "lop_i18n.h").read_text(encoding="utf-8"),
            "catálogo opencpn-lop_pi")
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = re.search(r"project\(lop_pi VERSION (\d+)\.(\d+)\.(\d+) ", cmake)
    require(version is not None, "CMake sem a versão do projeto")
    major, minor, patch = version.groups()
    require(f"GetPlugInVersionMajor() {{ return {major}; }}" in pi, "major da versão")
    require(f"GetPlugInVersionMinor() {{ return {minor}; }}" in pi, "minor da versão")
    require(f"GetPlugInVersionPatch() {{ return {patch}; }}" in pi, "patch da versão")
    require("share/locale/pt_BR/LC_MESSAGES" in cmake and "share/locale/pt/LC_MESSAGES" in cmake,
            "o pacote não instala o locale")

    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        compile_catalog(po_path, root, CATALOG, force_python=True)
        for language in ("pt_BR", "pt"):
            mo = root / language / "LC_MESSAGES" / f"{CATALOG}.mo"
            loaded = read_mo(mo.read_bytes())
            require(loaded.get("Lines of position and dead reckoning for own ship")
                    == "Linhas de posição e navegação estimada do próprio navio", f".mo {language}")
        msgfmt = shutil.which("msgfmt")
        if msgfmt:
            msgfmt_root = root / "msgfmt"
            subprocess.run(
                [msgfmt, "-c", "-o", str(msgfmt_root.with_suffix(".mo")), str(po_path)],
                check=True,
            )
            compiled = read_mo(msgfmt_root.with_suffix(".mo").read_bytes())
            require(compiled.get("LOP") == "LOP", "msgfmt")
            require(compiled.get("") and "charset=UTF-8" in compiled[""], "msgfmt sem charset UTF-8")

    print(f"i18n ok: {len(unique)} strings, catálogo {CATALOG}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

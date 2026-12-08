#!/usr/bin/env python3
"""The packaged metadata must survive OpenCPN 5.12's Latin-1 display path."""

from __future__ import annotations

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from write_win_metadata import to_windows_1252  # noqa: E402

SUMMARY = "Linhas de posição e navegação estimada do próprio navio"


def check_toolbar() -> None:
    pi = (ROOT / "src" / "lop_pi.cpp").read_text(encoding="utf-8")
    if "ToolbarSvgFile(normal_state.c_str())" not in pi or "LOP_VERSION" not in pi:
        raise SystemExit("o nome do SVG normal não muda com a versão")
    if 'std::string(palette.infix) + "normal"' not in pi:
        raise SystemExit("o estado normal saiu do nome versionado do SVG")
    if "SetToolbarToolBitmapsSVG" not in pi or '"dusk_"' not in pi or '"night_"' not in pi:
        raise SystemExit("trocar o esquema reutilizaria o PNG cacheado pelo caminho")
    if '"#191919"' not in pi or '"#141414"' not in pi:
        raise SystemExit("a chapa não acompanha crepúsculo e noite")
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = cmake.split("project(lop_pi VERSION ", 1)[1].split(" ", 1)[0]
    rc = (ROOT / "src" / "lop_pi.rc").read_text(encoding="utf-8")
    if f'VALUE "FileVersion", "{version}"' not in rc or version.replace(".", ",") + ",0" not in rc:
        raise SystemExit(f"lop_pi.rc não está na {version}")
    if "toolbar_rollover.svg" not in cmake or "toolbar_toggled.svg" not in cmake:
        raise SystemExit("o tarball não empacota os três estados do ícone")
    for name, plate, glyph in (
        ("toolbar.svg", "#282828", "#B4B4B4"),
        ("toolbar_rollover.svg", "#282828", "#FFFFFF"),
        ("toolbar_toggled.svg", "#898989", "#FFFFFF"),
    ):
        svg = (ROOT / "data" / name).read_text(encoding="utf-8")
        if f'<rect x="-1" y="-1" width="34" height="34" fill="{plate}"/>' not in svg:
            raise SystemExit(f"{name}: chapa opaca {plate} ausente")
        if f'fill="{glyph}"' not in svg:
            raise SystemExit(f"{name}: desenho {glyph} ausente")
        for banned in ("stroke", "<text", "<style", "style=", "Gradient", "<filter", "<mask", "clipPath", "<use"):
            if banned in svg:
                raise SystemExit(f"{name}: {banned} não é seguro no nanosvg")


def main() -> int:
    template = (ROOT / "cmake" / "metadata.xml.in").read_text(encoding="utf-8")
    rendered = (
        template.replace("@LOP_PKG_VERSION@", "1.0.18")
        .replace("@LOP_TARGET@", "msvc-wx32")
        .replace("@LOP_TARGET_VERSION@", "10")
        .replace("@LOP_TARGET_ARCH@", "x86")
        .replace(
            "@LOP_TARBALL_URL@",
            "https://github.com/linuzz/lop_pi/releases/download/latest/"
            "lop_pi-1.0.18_msvc-wx32-10-x86.tar.gz",
        )
    )
    # English summary and description in plain ASCII: no encoding can garble
    # them (the catalog page showed "posiÃ§Ã£o" for the Portuguese text).
    if not rendered.isascii():
        raise SystemExit("metadata.xml.in tem texto fora do ASCII")
    if "<summary>Lines of position and dead reckoning for own ship</summary>" not in rendered:
        raise SystemExit("resumo do metadata não está em inglês")
    # The Windows-1252 conversion still works for non-ASCII text.
    rendered = rendered.replace("<summary>Lines of position and dead reckoning for own ship</summary>", "<summary>" + SUMMARY + "</summary>")
    packaged = to_windows_1252(rendered)
    # What the user saw: UTF-8 bytes interpreted as Windows-1252.
    mojibake = SUMMARY.encode("utf-8").decode("cp1252")
    shown = packaged.decode("cp1252")
    if mojibake in shown:
        raise SystemExit("o metadata empacotado ainda produz mojibake")
    if SUMMARY not in shown:
        raise SystemExit("o resumo em Windows-1252 não volta ao português")
    if "encoding=\"windows-1252\"" not in shown:
        raise SystemExit("falta a declaração windows-1252")
    if "ção".encode("utf-8") in packaged:
        raise SystemExit("ção ainda está em UTF-8 no arquivo empacotado")
    check_toolbar()
    print("metadata windows-1252 ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

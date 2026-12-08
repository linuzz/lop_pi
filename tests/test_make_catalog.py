#!/usr/bin/env python3
"""ci/make_catalog.py monta o catálogo do OpenCPN a partir dos tarballs."""

from __future__ import annotations

import contextlib
import datetime
import hashlib
import io
import pathlib
import re
import sys
import tarfile
import tempfile
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "ci"))
import make_catalog  # noqa: E402

SUMMARY = "Linhas de posição e navegação estimada do próprio navio"
BASE_URL = "https://github.com/linuzz/lop_pi/releases/download"
TARGETS = [
    ("msvc-wx32", "10", "x86"),
    ("ubuntu-x86_64", "24.04", "x86_64"),
    ("flatpak-x86_64", "25.08", "x86_64"),
    ("android-arm64", "16", "arm64"),
]


def metadata_xml(version, target, tv, arch, url, encoding="UTF-8", drop=None) -> str:
    fields = [
        ("name", "LOP"),
        ("version", version),
        ("release", "1"),
        ("summary", SUMMARY),
        ("api-version", "1.18"),
        ("open-source", "yes"),
        ("author", "LOP"),
        ("source", "lop_pi"),
        ("info-url", "https://github.com/linuzz/lop_pi"),
        ("description", "Navegação estimada do próprio navio, com Sobrepor GPS opcional."),
        ("target", target),
        ("target-version", tv),
        ("target-arch", arch),
        ("tarball-url", url),
    ]
    lines = [f'<?xml version="1.0" encoding="{encoding}"?>', '<plugin version="1">']
    lines += [f"  <{k}>{v}</{k}>" for k, v in fields if k != drop]
    lines.append("</plugin>")
    return "\n".join(lines) + "\n"


def make_tar(directory, target, *, version="1.0.12", file_suffix=".b7", url_dir="latest",
             file_name=None, url_name=None, xml=None, with_meta=True, drop=None):
    t, tv, arch = target
    name = file_name or f"lop_pi-{version.split('+')[0]}{file_suffix}_{t}-{tv}-{arch}.tar.gz"
    url = f"{BASE_URL}/{url_dir}/{url_name or name}"
    is_win = t == "msvc-wx32"
    if xml is None:
        xml = metadata_xml(version, t, tv, arch, url,
                           "windows-1252" if is_win else "UTF-8", drop)
    data = xml.encode("cp1252" if is_win else "utf-8")
    path = pathlib.Path(directory) / name
    with tarfile.open(path, "w:gz") as tar:
        if with_meta:
            info = tarfile.TarInfo("lop_pi/metadata.xml")
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
        dummy = b"dummy"
        info = tarfile.TarInfo("lop_pi/dummy.txt")
        info.size = len(dummy)
        tar.addfile(info, io.BytesIO(dummy))
    return path


def make_set(directory, pr=None):
    paths = []
    for target in TARGETS:
        if pr is None:
            paths.append(make_tar(directory, target))
        else:
            paths.append(make_tar(
                directory, target, version=f"1.0.13+pr{pr}.5", file_suffix=f".pr{pr}.5",
                url_dir=f"pr-{pr}"))
    return [str(p) for p in paths]


def run(args):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = make_catalog.main(args)
    return code, out.getvalue(), err.getvalue()


def parse(path):
    return ET.parse(path).getroot()


def check_win1252_to_utf8(tmp) -> None:
    d = pathlib.Path(tmp, "enc")
    d.mkdir()
    out = d / "c.xml"
    code, _, err = run(["--output", str(out), "--date", "2026-01-02", *make_set(d)])
    if code != 0:
        raise SystemExit(f"falhou com código {code}: {err}")
    data = out.read_bytes()
    if "posição".encode("utf-8") not in data:
        raise SystemExit("o catálogo perdeu os acentos do Win32")
    if not data.startswith(b'<?xml version="1.0" encoding="UTF-8"?>'):
        raise SystemExit("a declaração do catálogo não é UTF-8")
    if b"\xe9" in data.replace("é".encode("utf-8"), b""):
        raise SystemExit("sobrou um byte Windows-1252 no catálogo")
    if not data.endswith(b"</plugins>\n"):
        raise SystemExit("falta a quebra de linha final")
    ET.fromstring(data)


def check_order_and_fields(tmp) -> None:
    d = pathlib.Path(tmp, "order")
    d.mkdir()
    out = d / "c.xml"
    main_paths = make_set(d)
    pr_paths = make_set(d, 22)
    code, _, err = run(["--output", str(out), "--date", "2026-01-02", *reversed(pr_paths), *main_paths])
    if code != 0:
        raise SystemExit(f"falhou com código {code}: {err}")
    root = parse(out)
    if root[0].tag != "version" or root[0].text != "0.0.1" or root[1].text != "2026-01-02":
        raise SystemExit("cabeçalho do catálogo errado")
    plugins = root.findall("plugin")
    if len(plugins) != 8:
        raise SystemExit(f"esperava 8 entradas, achei {len(plugins)}")
    versions = [p.findtext("version") for p in plugins]
    if versions != ["1.0.12"] * 4 + ["1.0.13+pr22.5"] * 4:
        raise SystemExit(f"ordem errada: {versions}")
    targets = [p.findtext("target") for p in plugins[:4]]
    if targets != sorted(targets):
        raise SystemExit(f"alvos fora de ordem: {targets}")
    for plugin in plugins:
        t = plugin.findtext("target")
        spec = next(x for x in TARGETS if x[0] == t)
        pr = plugin.findtext("version").startswith("1.0.13")
        fname = (f"lop_pi-1.0.13.pr22.5_{t}-{spec[1]}-{spec[2]}.tar.gz" if pr
                 else f"lop_pi-1.0.12.b7_{t}-{spec[1]}-{spec[2]}.tar.gz")
        expect = {
            "name": "LOP",
            "target": t,
            "target-version": spec[1],
            "target-arch": spec[2],
            "api-version": "1.18",
            "tarball-url": f"{BASE_URL}/{'pr-22' if pr else 'latest'}/{fname}",
        }
        for tag, value in expect.items():
            if plugin.findtext(tag) != value:
                raise SystemExit(f"{t}: {tag} = {plugin.findtext(tag)!r}, esperava {value!r}")
        if plugin[-1].tag != "target-checksum":
            raise SystemExit("target-checksum deve ser o último filho")
        if plugin.findtext("summary") != SUMMARY:
            raise SystemExit("o resumo mudou")


def check_checksum(tmp) -> None:
    d = pathlib.Path(tmp, "sha")
    d.mkdir()
    out = d / "c.xml"
    paths = make_set(d)
    code, _, err = run(["--output", str(out), *paths])
    if code != 0:
        raise SystemExit(f"falhou com código {code}: {err}")
    expected = {
        hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest() for p in paths
    }
    got = {p.findtext("target-checksum") for p in parse(out).findall("plugin")}
    if got != {f"sha256:{h}" for h in expected}:
        raise SystemExit("o sha256 do catálogo não bate com o arquivo")
    for value in got:
        if not re.fullmatch(r"sha256:[0-9a-f]{64}", value):
            raise SystemExit(f"checksum mal formado: {value}")


def count(out) -> int:
    return len(parse(out).findall("plugin"))


def check_prune(tmp) -> None:
    d = pathlib.Path(tmp, "prune")
    d.mkdir()
    out = d / "c.xml"
    base = make_set(d) + make_set(d, 22)
    code, stdout, err = run(["--output", str(out), "--open-prs", "", *base])
    if code != 0 or count(out) != 4:
        raise SystemExit(f"--open-prs vazio deveria deixar 4 entradas ({code}, {err})")
    if stdout.count("descartado") != 4:
        raise SystemExit("deveria imprimir uma linha por entrada descartada")
    code, _, err = run(["--output", str(out), "--open-prs", "22", *base])
    if code != 0 or count(out) != 8:
        raise SystemExit(f"--open-prs 22 deveria deixar 8 entradas ({code}, {err})")
    code, _, err = run(["--output", str(out), *base])
    if code != 0 or count(out) != 8:
        raise SystemExit("sem --open-prs nada deve ser descartado")
    both = base + make_set(d, 23)
    code, _, err = run(["--output", str(out), "--open-prs", "22,23", *both])
    if code != 0 or count(out) != 12:
        raise SystemExit(f"22,23 deveria manter 12 entradas ({code}, {err})")
    versions = [p.findtext("version") for p in parse(out).findall("plugin")]
    if versions[-1] != "1.0.13+pr23.5":
        raise SystemExit(f"PR 23 deveria vir por último: {versions}")
    code, _, err = run(["--output", str(out), "--open-prs", "23", *both])
    if code != 0 or count(out) != 8:
        raise SystemExit("--open-prs 23 deveria descartar o PR 22")
    if any("pr22" in p.findtext("version") for p in parse(out).findall("plugin")):
        raise SystemExit("o PR 22 continuou no catálogo")


def expect_fail(tmp, label, paths) -> None:
    out = pathlib.Path(tmp, "fail-out.xml")
    out.write_bytes(b"anterior")
    code, _, err = run(["--output", str(out), *map(str, paths)])
    if code != 1:
        raise SystemExit(f"{label}: esperava código 1, veio {code}")
    if not err.startswith("erro:"):
        raise SystemExit(f"{label}: faltou a mensagem 'erro:' no stderr")
    if out.read_bytes() != b"anterior":
        raise SystemExit(f"{label}: o arquivo de saída foi alterado")
    if pathlib.Path(str(out) + ".tmp").exists():
        raise SystemExit(f"{label}: sobrou o arquivo .tmp")


def check_name_failures(tmp) -> None:
    d = pathlib.Path(tmp, "names")
    d.mkdir()
    t = TARGETS[1]
    sub = d / "a"
    sub.mkdir()
    cases = {
        "PR com .b5": make_tar(sub, t, version="1.0.13+pr22.5",
                               file_suffix=".b5", url_dir="pr-22"),
    }
    sub = d / "b"
    sub.mkdir()
    cases["main com .pr22.5"] = make_tar(sub, t, file_suffix=".pr22.5")
    sub = d / "c"
    sub.mkdir()
    cases["+ no nome"] = make_tar(
        sub, t, version="1.0.13+pr22.5", file_suffix="+pr22.5", url_dir="pr-22")
    sub = d / "d"
    sub.mkdir()
    good = "lop_pi-1.0.12.b7_ubuntu-x86_64-24.04-x86_64.tar.gz"
    cases["url com outro nome"] = make_tar(sub, t, url_name="outro.tar.gz")
    del good
    for i, version in enumerate(("1.0", "1.0.12-pr22")):
        sub = d / f"v{i}"
        sub.mkdir()
        name = f"lop_pi-{version}_{t[0]}-{t[1]}-{t[2]}.tar.gz"
        cases[f"versão {version}"] = make_tar(sub, t, version=version, file_name=name)
    sub = d / "http"
    sub.mkdir()
    xml = metadata_xml("1.0.12", *t[:1], t[1], t[2],
                       "http://x/lop_pi-1.0.12.b7_ubuntu-x86_64-24.04-x86_64.tar.gz")
    cases["url sem https"] = make_tar(sub, t, xml=xml)
    for label, path in cases.items():
        expect_fail(tmp, label, [path])


def check_bad_tarballs(tmp) -> None:
    d = pathlib.Path(tmp, "bad")
    d.mkdir()
    t = TARGETS[1]
    for i, kwargs in enumerate((
        {"with_meta": False},
        {"xml": "<plugin><name>x</plugin>"},
        {"drop": "target"},
    )):
        sub = d / str(i)
        sub.mkdir()
        expect_fail(tmp, f"tarball ruim {kwargs}", [make_tar(sub, t, **kwargs)])


def check_duplicates(tmp) -> None:
    d = pathlib.Path(tmp, "dup")
    d.mkdir()
    t = TARGETS[1]
    first = make_tar(d, t)
    expect_fail(tmp, "mesmo tarball duas vezes", [first, first])
    other = d / "o"
    other.mkdir()
    second = make_tar(other, t, file_suffix=".b8")
    # Mesma chave de metadata (name, version, release, target, target-version),
    # mas outro arquivo: o nome do arquivo difere só no sufixo de build.
    xml = metadata_xml("1.0.12", *t[:1], t[1], t[2],
                       f"{BASE_URL}/latest/{second.name}")
    second = make_tar(other, t, file_suffix=".b8", xml=xml)
    expect_fail(tmp, "dois arquivos, mesma chave", [first, second])


def check_default_date(tmp) -> None:
    d = pathlib.Path(tmp, "date")
    d.mkdir()
    out = d / "c.xml"
    before = datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    code, _, err = run(["--output", str(out), *make_set(d)])
    after = datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    if code != 0:
        raise SystemExit(f"falhou com código {code}: {err}")
    date = parse(out).findtext("date")
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", date or "") or date not in (before, after):
        raise SystemExit(f"data padrão errada: {date!r}")


def check_end_to_end(tmp) -> None:
    d = pathlib.Path(tmp, "e2e")
    d.mkdir()
    out = d / "ocpn-plugins.xml"
    code, stdout, err = run(["--output", str(out), "--date", "2026-03-04", *make_set(d)])
    if code != 0:
        raise SystemExit(f"falhou com código {code}: {err}")
    if not out.exists() or count(out) != 4:
        raise SystemExit("o catálogo não foi gravado")
    if pathlib.Path(str(out) + ".tmp").exists():
        raise SystemExit("sobrou o arquivo .tmp")
    if len(stdout.strip().splitlines()) != 4:
        raise SystemExit("deveria imprimir uma linha por entrada")


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        for check in (
            check_win1252_to_utf8,
            check_order_and_fields,
            check_checksum,
            check_prune,
            check_name_failures,
            check_bad_tarballs,
            check_duplicates,
            check_default_date,
            check_end_to_end,
        ):
            check(tmp)
    print("make_catalog ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

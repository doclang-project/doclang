"""Exercise an installed wheel from an empty directory without the build environment."""

from __future__ import annotations

import argparse
import ctypes
import importlib.util
import json
import os
import platform
import shutil
import subprocess
import sys
import sysconfig
import tempfile
from importlib.metadata import distribution
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXTRAS = {"base": "", "cli": "cli", "saxon": "schematron-saxon", "both": "cli,schematron-saxon"}


def check_metadata() -> None:
    dist = distribution("doclang")
    requires = dist.requires or []
    for name, extra in (("typer", "cli"), ("saxonche", "schematron-saxon")):
        requirements = [r for r in requires if r.lower().startswith(name)]
        assert len(requirements) == 1, requirements
        marker = requirements[0].partition(";")[2].replace('"', "'").replace(" ", "")
        assert marker == f"extra=='{extra}'", requirements
    assert any(r.startswith("lxml") and ";" not in r for r in requires), requires
    assert not any(r.startswith("pandas") for r in requires)
    files = {item.as_posix() for item in dist.files or []}
    license = next(name for name in files if name.endswith("/licenses/THIRD_PARTY_NOTICES.md"))
    notices = Path(dist.locate_file(license)).read_text(encoding="utf-8")
    for component in ("LibXml2", "pugixml", "miniz", "nanobind", "robin-map"):
        assert component in notices, component
    assert not [item for item in files if item.endswith((".hpp", ".h", ".pc", ".cmake", ".lib", ".a"))]


def check_exports(library: Path) -> None:
    inspector = shutil.which("dumpbin" if os.name == "nt" else "nm")
    assert inspector, "Install dumpbin or nm to check the packaged exports"
    subprocess.run(
        [
            "cmake",
            f"-DHEADER={Path('doclang.h').resolve()}",
            f"-DLIBRARY={library}",
            f"-DINSPECTOR={inspector}",
            f"-DPLATFORM={platform.system()}",
            f"-DUSE_DUMPBIN={int(os.name == 'nt')}",
            "-P",
            "exports.cmake",
        ],
        check=True,
    )


def check_loader() -> str:
    import doclang._native as native

    extension = Path(native.__file__).resolve()
    assert extension.is_relative_to(Path(sysconfig.get_path("platlib")).resolve()), extension
    assert hasattr(native.DoclangDocument.at, "__nb_signature__")
    pattern = (
        "doclang*.dll" if os.name == "nt" else "libdoclang*.dylib" if sys.platform == "darwin" else "libdoclang*.so*"
    )
    candidates = list(extension.parent.glob(pattern))
    assert len(candidates) == 1, candidates
    library = candidates[0]
    check_exports(library)
    handle = ctypes.CDLL(str(library))
    handle.dclg_abi_version.restype = ctypes.c_uint32
    assert handle.dclg_abi_version() == 0
    if sys.platform == "darwin":
        deps = subprocess.check_output(["otool", "-L", extension, library], text=True)
        assert "@loader_path/" in deps.split(str(library) + ":")[0], deps
        for line in deps.splitlines():
            if line.startswith("\t") and line.strip().split()[0] != f"@rpath/{library.name}":
                assert line.strip().startswith(("@loader_path/", "/usr/lib/", "/System/Library/")), line
    elif sys.platform.startswith("linux"):
        deps = "".join(subprocess.check_output(["ldd", path], text=True) for path in (extension, library))
        assert "not found" not in deps, deps
        assert any("libdoclang" in line and str(library.parent) in line for line in deps.splitlines()), deps
    else:
        # Import above must succeed before this explicit library load, even on Windows.
        deps = library.name
    assert "libpugixml" not in deps and "libminiz." not in deps, deps
    return deps


def check_native() -> None:
    from doclang import DoclangTextNode, DocLangXDocument

    doc = DocLangXDocument()
    assert doc.read_bytes(Path("annotations.dclx").read_bytes())
    for name in ("properties", "entities", "instances", "relations"):
        rows = getattr(doc, name)()
        assert isinstance(rows, list) and rows and isinstance(rows[0], dict)
        assert getattr(doc, "query_" + name)() == rows
    clean = DocLangXDocument()
    assert clean.read_xml(Path("sample.dclg").read_text(encoding="utf-8"))
    inserted = clean.append_child("/doclang[1]", DoclangTextNode("installed ✓"))
    report = clean.validate()
    assert report.ok(), report.first_error()
    assert clean.write("roundtrip.dclx"), clean.last_error()
    reopened = DocLangXDocument()
    assert reopened.read("roundtrip.dclx"), reopened.last_error()
    assert reopened.at(xpath=inserted) == "installed ✓"
    assert reopened.validate().ok()

    # Every installed extras combination must be able to edit the main document.
    sections = DocLangXDocument(
        "<doclang version='0.12'><heading>A</heading><text>one</text><text>two</text>"
        "<heading level='3'>B</heading></doclang>"
    )
    paths = [f"/doclang[1]/text[{i}]" for i in (1, 2)]
    assert sections.connect(paths).thread_id == 1
    group = sections.group_range(*paths)
    assert sections.set_nested().changed and sections.is_nested()
    assert sections.structure().sections[1].explicit_parent_xpath == "/doclang[1]/heading[1]"
    assert sections.set_flat().changed and sections.is_flat()
    assert sections.ungroup(group.group_paths[0]).changed
    assert [target.xpath for target in sections.thread_info(1).members] == paths


def check_optional(extras: str) -> None:
    import doclang
    from doclang.schematron import SchematronBackendNotFound

    cli = "cli" in extras
    saxon = "schematron-saxon" in extras
    for name, expected in (("typer", cli), ("saxonche", saxon), ("pandas", False)):
        assert (importlib.util.find_spec(name) is not None) == expected, name
    assert "typer" not in sys.modules
    path = Path("sample.dclg")
    doclang.validate(path, xsd_only=True)
    if saxon:
        doclang.validate(path, schematron_only=True)
    else:
        try:
            doclang.validate(path, schematron_only=True)
        except SchematronBackendNotFound as error:
            assert "doclang[schematron-saxon]" in str(error)
        else:
            raise AssertionError("missing Schematron backend went undetected")

    binary = Path(sysconfig.get_path("scripts")) / ("doclang.exe" if os.name == "nt" else "doclang")
    help_result = subprocess.run([binary, "--help"], capture_output=True, text=True)
    if cli:
        assert help_result.returncode == 0, help_result.stderr
        subprocess.run([binary, "validate", path, "--xsd-only"], check=True)
        if saxon:
            subprocess.run([binary, "validate", path], check=True)
    else:
        assert help_result.returncode != 0
        assert "pip install 'doclang[cli]'" in help_result.stderr, help_result.stderr
        assert "Traceback" not in help_result.stderr


def smoke(case: str) -> None:
    check_metadata()
    dependencies = check_loader()
    check_native()
    check_optional(EXTRAS[case])
    print(f"{case}: nanobind {sys.version.split()[0]} passed\n{dependencies}")


def matrix(wheel: Path, report: Path) -> None:
    wheel = wheel.resolve(strict=True)
    report = report.resolve()
    report.parent.mkdir(parents=True, exist_ok=True)
    results: list[dict[str, str]] = []
    for case, extras in EXTRAS.items():
        with tempfile.TemporaryDirectory() as folder:
            work = Path(folder)
            env = work / "env"
            python = env / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
            requirement = f"doclang[{extras}]" if extras else "doclang"
            subprocess.run(["uv", "venv", "--python", sys.executable, str(env)], cwd=work, check=True)
            subprocess.run(
                ["uv", "pip", "install", "--python", str(python), f"{requirement} @ {wheel.as_uri()}"],
                cwd=work,
                check=True,
            )
            for source in (
                "tests/install/sample.dclg",
                "tests/conformance/annotations.dclx",
                "include/doclang.h",
                "tests/c/exports.cmake",
            ):
                shutil.copyfile(ROOT / source, work / Path(source).name)
            shutil.copyfile(__file__, work / "check_wheel.py")
            clean = os.environ.copy()
            clean["PYTHONUTF8"] = "1"
            for key in (
                "PYTHONPATH",
                "PYTHONHOME",
                "VIRTUAL_ENV",
                "LD_LIBRARY_PATH",
                "DYLD_LIBRARY_PATH",
                "DYLD_FALLBACK_LIBRARY_PATH",
                "DYLD_INSERT_LIBRARIES",
                "LD_PRELOAD",
                "CMAKE_PREFIX_PATH",
                "DOCLANG_LIB_DIR",
            ):
                clean.pop(key, None)
            cmd = [str(python), "-I", "-X", "utf8", "check_wheel.py", "--case", case]
            test = subprocess.run(cmd, cwd=work, env=clean, capture_output=True, encoding="utf-8")
            print(test.stdout, test.stderr, flush=True)
            results.append(
                {
                    "case": case,
                    "extras": extras,
                    "wheel": wheel.name,
                    "result": "passed" if test.returncode == 0 else "failed",
                    "output": test.stdout + test.stderr,
                }
            )
            report.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    if any(row["result"] != "passed" for row in results):
        raise SystemExit("Installed wheel checks failed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=EXTRAS, default="base")
    parser.add_argument("--wheel", type=Path)
    parser.add_argument("--report", type=Path, default=Path("wheel-results.json"))
    args = parser.parse_args()
    if args.wheel:
        matrix(args.wheel, args.report)
    else:
        smoke(args.case)

"""Compare the installed C headers with checked-in Rust declarations on the host."""

import difflib
import os
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BINDINGS = ROOT / "doclang-sys/src/bindings.rs"


def probes() -> tuple[str, str]:
    declarations = BINDINGS.read_text(encoding="utf-8")
    c = ["#include <doclang.h>", "#include <stdio.h>", "int main(void) {"]
    rs = [
        "#![allow(dead_code, non_camel_case_types, non_snake_case, non_upper_case_globals)]",
        f'include!(r#"{BINDINGS}"#);',
        "use std::mem::{align_of, offset_of, size_of};",
        "fn main() {",
    ]

    def emit(label: str, expr: str, rust: str) -> None:
        c.append(f'printf("{label} %llu\\n", (unsigned long long)({expr}));')
        rs.append(f'println!("{label} {{}}", {rust});')

    for name in re.findall(r"pub const (DCLG_\w+):", declarations):
        emit(name, name, name)
    for name, target in re.findall(r"pub type (dcl[gx]_\w+) = (\w+);", declarations):
        if target.startswith(("dclg_", "dclx_")):
            continue  # aliases to opaque handles have no size
        emit(name, f"sizeof({name})", f"size_of::<{name}>()")
        emit(name + ".align", f"_Alignof({name})", f"align_of::<{name}>()")
    for name, fields in re.findall(r"pub struct (dcl[gx]_\w+) \{([^}]+)\}", declarations):
        if "_unused" in fields:
            continue  # opaque types have no public C layout
        emit(name, f"sizeof({name})", f"size_of::<{name}>()")
        emit(name + ".align", f"_Alignof({name})", f"align_of::<{name}>()")
        for field in re.findall(r"pub (\w+):", fields):
            c_field = field.removesuffix("_")
            emit(f"{name}.{c_field}", f"offsetof({name}, {c_field})", f"offset_of!({name}, {field})")
    return "\n".join([*c, "return 0; }"]), "\n".join([*rs, "}"])


def main() -> None:
    include = Path(os.environ["DOCLANG_INCLUDE_DIR"]).resolve(strict=True)
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        c, rs = probes()
        (work / "probe.c").write_text(c, encoding="utf-8")
        (work / "probe.rs").write_text(rs, encoding="utf-8")
        suffix = ".exe" if os.name == "nt" else ""
        c_exe = work / ("c_probe" + suffix)
        rs_exe = work / ("rs_probe" + suffix)
        if os.name == "nt":
            cmd = ["cl", "/nologo", "/std:c11", f"/I{include}", "probe.c", f"/Fe:{c_exe}"]
        else:
            cmd = [os.environ.get("CC", "cc"), "-std=c11", f"-I{include}", "probe.c", "-o", str(c_exe)]
        subprocess.run(cmd, cwd=work, check=True)
        subprocess.run(["rustc", "--edition=2021", "probe.rs", "-o", rs_exe], cwd=work, check=True)
        expected = subprocess.check_output([c_exe], text=True).splitlines(keepends=True)
        actual = subprocess.check_output([rs_exe], text=True).splitlines(keepends=True)
        if not expected:
            raise SystemExit("No ABI declarations found")
        if expected != actual:
            raise SystemExit("".join(difflib.unified_diff(expected, actual, "C", "Rust")))
        print(f"Matched {len(expected)} ABI checks.")


if __name__ == "__main__":
    main()

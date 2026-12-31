"""Verify the nanobind wheel's runtime API and the maintained Python type overlay."""

import argparse
import ast
import csv
import difflib
import sys
import tempfile
from pathlib import Path

from doclang import _native

ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "docs/api/nanobind.pyi.txt"
PUBLIC = ROOT / "doclang/_native.pyi"


def signatures(tree: ast.Module) -> dict[str, set[tuple[str, ...]]]:
    """Collapse overloads by keyword layout, retaining every distinct call shape."""
    result: dict[str, set[tuple[str, ...]]] = {}

    def visit(body: list[ast.stmt], prefix: str = "") -> None:
        for node in body:
            if isinstance(node, ast.ClassDef):
                if not node.name.startswith("_"):
                    result[node.name] = set()
                    visit(node.body, node.name + ".")
            elif isinstance(node, ast.FunctionDef):
                if node.name.startswith("_") and node.name not in {"__init__", "__iter__", "_schematron_errors_xml"}:
                    continue
                if any(isinstance(d, ast.Attribute) and d.attr == "setter" for d in node.decorator_list):
                    continue
                args = node.args
                names = [a.arg for a in args.posonlyargs + args.args if a.arg != "self"]
                names.extend("*" + a.arg for a in args.kwonlyargs)
                if names == ["arg"]:
                    names = ["value"]  # positional vocabulary overloads
                if prefix.endswith("Document.") and node.name == "__init__" and not names:
                    # The public stub combines the unloaded and XML constructors.
                    continue
                if prefix.endswith("Node.") and node.name == "element" and names == ["tag"]:
                    names = ["name"]  # enum and text overloads share a union in the public stub
                result.setdefault(prefix + node.name, set()).add(tuple(names))
            elif prefix and isinstance(node, ast.Assign | ast.AnnAssign):
                target = node.targets[0] if isinstance(node, ast.Assign) else node.target
                result.setdefault(prefix + ast.unparse(target), set()).add(())

    visit(tree.body)
    return result


def check_public(generated: str) -> None:
    maintained = ast.parse(PUBLIC.read_text(encoding="utf-8"))
    expected = signatures(maintained)
    actual = signatures(ast.parse(generated))
    differences = {
        key: (expected.get(key), actual.get(key))
        for key in expected.keys() | actual.keys()
        if expected.get(key) != actual.get(key)
    }
    if differences:
        raise SystemExit(f"Review native signature changes: {differences}")
    for key in expected:
        owner, _, name = key.rpartition(".")
        obj = getattr(_native, owner) if owner else _native
        if not hasattr(obj, name):
            raise SystemExit(f"Missing runtime export {key}")

    # These dictionaries have a stronger contract than stubgen's list/dict.
    dclx = next(c for c in maintained.body if isinstance(c, ast.ClassDef) and c.name.endswith("XDocument"))
    records = {
        "properties": "PropertyRecord",
        "entities": "EntityRecord",
        "instances": "InstanceRecord",
        "relations": "RelationRecord",
    }
    annotations = {"validate_dclx": "DclxReport", "iter_nodes": "list[DoclangNodeRecord]"}
    for method, record in records.items():
        annotations[method] = annotations["query_" + method] = f"list[{record}]"
    for cls in maintained.body:
        if not isinstance(cls, ast.ClassDef) or cls.name not in {dclx.name, "DoclangDocument"}:
            continue
        for fn in cls.body:
            if isinstance(fn, ast.FunctionDef) and fn.name in annotations:
                required = annotations.pop(fn.name)
                if fn.returns is None or ast.unparse(fn.returns) != required:
                    raise SystemExit(f"{fn.name} must return {required}")
    if annotations:
        raise SystemExit(f"Missing typed methods: {sorted(annotations)}")


def ledger_signatures(source: str) -> dict[str, str]:
    """Compare every overload, including parameter modes, against the reviewed inventory."""
    signatures: dict[str, list[str]] = {}

    def collect(body: list[ast.stmt], prefix: str = "") -> None:
        for node in body:
            if isinstance(node, ast.ClassDef):
                collect(node.body, node.name + ".")
                if any(ast.unparse(base) in {"Enum", "enum.Enum"} for base in node.bases):
                    for name in ("__init__", "__eq__", "__ne__", "__hash__", "__repr__", "__str__", "name", "value"):
                        # Two vocabularies define an actual member called "value".
                        signatures.setdefault(node.name + "." + name, ["Enum protocol"])
            elif isinstance(node, ast.FunctionDef):
                signature = f"{node.name}({ast.unparse(node.args)})"
                if node.returns is not None:
                    signature += f" -> {ast.unparse(node.returns)}"
                if any(isinstance(d, ast.Name) and d.id == "property" for d in node.decorator_list):
                    signature = "property " + signature
                signatures.setdefault(prefix + node.name, []).append(signature)
            elif prefix and isinstance(node, ast.AnnAssign):
                signatures[prefix + ast.unparse(node.target)] = [ast.unparse(node.annotation)]
            elif prefix and isinstance(node, ast.Assign):
                value = ast.unparse(node.value)
                signatures[prefix + ast.unparse(node.targets[0])] = [
                    "declared enum member" if value == "..." else "enum=" + value
                ]

    collect(ast.parse(source).body)
    return {key: " | ".join(items) for key, items in signatures.items()}


def check_ledger(generated: str) -> None:
    """The TSV is independently reviewed. Never invent test references on --update."""
    runtime = ledger_signatures(generated)
    overlay = ledger_signatures(PUBLIC.read_text(encoding="utf-8"))
    with SNAPSHOT.with_name("native-api.tsv").open(encoding="utf-8") as stream:
        rows = {row["operation"]: row for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)}
    if rows.keys() != runtime.keys():
        raise SystemExit(f"Review missing or obsolete ledger rows: {sorted(rows.keys() ^ runtime.keys())}")
    for key, signature in runtime.items():
        row = rows[key]
        expected = (signature, overlay.get(key, "runtime only"), "internal" if key.startswith("_") else "yes")
        if (row["runtime"], row["stub"], row["package_export"]) != expected:
            raise SystemExit(f"Review inventory for {key}: expected {expected}")


def main() -> None:
    from nanobind import stubgen  # type: ignore[import-untyped]

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true", help="refresh the reviewed nanobind snapshot")
    options = parser.parse_args()
    if not hasattr(_native.DoclangDocument.at, "__nb_signature__"):
        raise SystemExit("Install the nanobind wheel before checking stubs.")
    with tempfile.TemporaryDirectory() as directory:
        target = Path(directory) / "_native.pyi"
        stubgen.main(["-q", "-P", "-m", _native.__name__, "-o", str(target)])
        generated = target.read_text(encoding="utf-8")
    check_public(generated)
    if options.update:
        SNAPSHOT.write_text(generated, encoding="utf-8")
    previous = SNAPSHOT.read_text(encoding="utf-8")
    if previous != generated:
        sys.stdout.writelines(difflib.unified_diff(previous.splitlines(True), generated.splitlines(True)))
        raise SystemExit("Review the generated API, then rerun with --update.")
    check_ledger(generated)


if __name__ == "__main__":
    main()

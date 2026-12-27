"""Compare stable values and pytest results from two isolated wheel installations."""

import argparse
import difflib
import json
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def snapshot(destination: Path) -> None:
    from doclang import DoclangDocument, DoclangTextNode, DocLangXDocument, ElementTag, xml_name

    doc = DoclangDocument.empty()
    doc.append_child("/doclang[1]", DoclangTextNode("É🙂"))
    package = DocLangXDocument(doc, source=b"\0\xff", source_mimetype="application/pdf")
    copy = DocLangXDocument()
    assert copy.read_bytes(package.write_bytes())
    source = copy.get_source()
    assert source is not None
    annotations = DocLangXDocument()
    assert annotations.read_bytes((ROOT / "tests/conformance/annotations.dclx").read_bytes())
    values = {
        "version": repr(doc.version()),
        "elements": {name: (int(tag), xml_name(tag)) for name, tag in ElementTag.__members__.items()},
        "text": doc.at(xpath="/doclang[1]/text[1]"),
        "nodes": doc.iter_nodes(),
        "items": list(doc.iterate_items()),
        "validation": doc.is_valid(),
        "source": (source[0].hex(), source[1]),
        "paths": sorted(copy.archive_paths()),
        "overview": annotations.overview(),
        "package": annotations.validate_package(),
        "properties": annotations.properties(),
        "instances": annotations.instances(),
        "entities": annotations.entities(),
        "relations": annotations.relations(),
        "hash": package.hash("é🙂"),
    }
    # Keep dictionary order and full integer precision. ZIP metadata varies by build time.
    destination.write_text(json.dumps(values, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def outcomes(report: Path) -> dict[str, str]:
    result = {}
    for test in ET.parse(report).iter("testcase"):
        name = f"{test.attrib['classname']}::{test.attrib['name']}"
        if name in result:
            raise ValueError(f"Duplicate test ID {name}")
        result[name] = "passed"
        for tag in ("failure", "skipped", "error"):
            issue = test.find(tag)
            if issue is not None:
                message = issue.get("message") or tag
                result[name] = "skipped" if tag == "skipped" else message.splitlines()[0]
    if not result:
        raise ValueError(f"Empty report {report}")
    return result


def compare(folder: Path) -> None:
    baseline, candidate = (outcomes(folder / f"{tag}.xml") for tag in ("pybind11", "nanobind"))
    known = (ROOT / "docs/api/native.md").read_text(encoding="utf-8")
    for test, status in baseline.items():
        if status not in {"passed", "skipped"} and test.split("::")[1] not in known:
            raise SystemExit(f"Unexpected baseline failure {test}: {status}")
    if baseline != candidate:
        raise SystemExit(
            {
                key: (baseline.get(key), candidate.get(key))
                for key in baseline.keys() | candidate.keys()
                if baseline.get(key) != candidate.get(key)
            }
        )
    old, new = [(folder / f"{tag}.json").read_text(encoding="utf-8") for tag in ("pybind11", "nanobind")]
    if old != new:
        raise SystemExit("".join(difflib.unified_diff(old.splitlines(True), new.splitlines(True))))
    print(f"Compared {len(baseline)} test outcomes and the normalized API snapshots.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--snapshot", type=Path)
    parser.add_argument("--compare", type=Path)
    args = parser.parse_args()
    if args.snapshot:
        snapshot(args.snapshot)
    elif args.compare:
        compare(args.compare)
    else:
        parser.error("select --snapshot or --compare")

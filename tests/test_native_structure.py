"""Shared witnesses for structural editing, including independent file validation."""

from pathlib import Path
from xml.etree import ElementTree

import pytest

from doclang import DoclangDocument, ValidationError, validate

HERE = Path(__file__).parent / "conformance"
CASES = {
    name: (f'<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.12">{body}</doclang>', expected)
    for name, body, expected in (
        line.split("\t") for line in (HERE / "structure.tsv").read_text(encoding="utf-8").splitlines()[1:]
    )
}
ROOT = "/doclang[1]"


def fixture(name: str) -> str:
    return CASES[name][0]


@pytest.mark.parametrize("name", CASES)
def test_structure_fixtures(name: str, tmp_path: Path) -> None:
    xml, expected = CASES[name]
    path = tmp_path / f"{name}.dclg"
    path.write_text(xml, encoding="utf-8")
    report = DoclangDocument(xml).validate()
    if expected == "valid":
        assert report.ok(), report.first_error()
        validate(path)
    else:
        assert [e["assertion"] for e in report.schematron_errors] == [expected]
        with pytest.raises(ValidationError) as exc:
            validate(path)
        assert exc.value.schematron_errors


def test_section_witnesses() -> None:
    for name in ("flat", "nested"):
        root = ElementTree.fromstring(fixture(name))
        headings = root.findall(".//{*}heading")
        assert [(node.text, node.get("level")) for node in headings] == [
            ("Methods", "1"),
            ("Sampling", "3"),
            ("Results", "1"),
        ]
        assert (headings[1] in headings[0]) == (name == "nested")
        assert [item.tail for item in root.findall(".//{*}ldiv")] == ["Morning", "Evening"]
        assert [node.text for node in root.findall(".//{*}text")] == ["We sampled twice."]

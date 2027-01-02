"""Shared witnesses for structural editing, including independent file validation."""

from pathlib import Path
from xml.etree import ElementTree

import pytest

from doclang import DoclangDocument, DoclangXDocument, ThreadTarget, ValidationError, validate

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


def test_thread_inventory() -> None:
    doc = DoclangDocument(fixture("threads"))
    assert doc.thread_ids() == [8]
    info = doc.thread_info(8)
    assert info.members == [ThreadTarget(f"{ROOT}/text[{i}]") for i in [1, 2]]
    assert info.thread_id == 8 and info.host == "text"
    assert [t.xpath for t in info.incoming] == [f"{ROOT}/text[4]"]
    assert not info.incoming[0].is_virtual
    assert (info.first_page, info.last_page, info.diagnostic) == (1, 1, "")
    assert doc.read_xml(fixture("virtual"))
    assert doc.thread_ids() == [2, 3, 4]
    assert len(info.members) == 2
    assert [doc.thread_info(i).host for i in (2, 3, 4)] == ["list-item", "table-cell", "turn"]
    assert doc.thread_info(2).members == [ThreadTarget(f"{ROOT}/list[1]/ldiv[1]", is_virtual=True)]
    assert doc.thread_info(4).members[0].xpath.endswith("/voice[1]")
    assert DoclangXDocument(fixture("continued")).thread_info(1).last_page == 3
    with pytest.raises(IndexError):
        doc.thread_info(1)
    with pytest.raises(ValueError):
        doc.thread_info(0)
    with pytest.raises(TypeError):
        doc.thread_info(True)
    assert DoclangDocument(fixture("dangling")).thread_info(1).diagnostic
    assert DoclangDocument(fixture("mixed")).thread_info(1).diagnostic


def test_thread_spelling_and_custom() -> None:
    big = 2**100
    doc = DoclangDocument(
        '<doclang version="0.12"><text><thread thread_id="+08"/>A</text>'
        f'<text><thread thread_id="{big}"/>B</text><text><thread thread_id="10"/>C</text>'
        '<text><xref thread_id="08"/>D</text><text><custom><text><thread thread_id="1"/>hidden</text></custom></text></doclang>'
    )
    assert doc.thread_ids() == [8, 10, big]
    assert doc.thread_info(str(big)).thread_id == big
    assert len(doc.thread_info("08").incoming) == 1
    assert 1 not in [t.thread_id for t in doc.document_index().threads()]
    assert doc.read_xml(doc.xml().replace('version="0.12"', 'version="0.11"'))
    assert "ambiguous" in doc.thread_info(8).diagnostic

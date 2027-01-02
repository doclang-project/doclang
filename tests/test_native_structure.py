"""Shared witnesses for structural editing, including independent file validation."""

from pathlib import Path
from urllib.parse import quote
from xml.etree import ElementTree

import pytest

from doclang import DoclangDocument, DoclangXDocument, DocLangXDocumentRole, ThreadTarget, ValidationError, validate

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


A, B, C, D, E = [f"{ROOT}/text[{i}]" for i in range(1, 6)]


def test_connect_threads() -> None:
    doc = DoclangDocument(fixture("threads"))
    original, rev = doc.xml_bytes(), doc.revision()
    index = doc.document_index()
    cursor = doc.iter_elements()
    preview = doc.connect([C, B, A], preview=True, keep_inverse=True)
    assert preview.changed and preview.preview and not preview.has_inverse
    assert preview.thread_id == 8 and preview.inserted_paths == [C + "/thread[1]"]
    assert preview.revision_before == preview.revision_after == rev
    assert doc.xml_bytes() == original and next(cursor).tag == "doclang"
    with pytest.raises(ValueError, match="stale"):
        doc.connect([A, C], expected_revision=rev + 1)
    result = doc.connect([C, A, B, C], expected_revision=rev, keep_inverse=True)
    assert result.changed and result.has_inverse and not result.preview
    assert result.revision_after == rev + 1 and result.thread_id == 8
    assert result.translate(C) == C and not result.removed_paths
    assert not result.group_paths and not result.affected_parts
    assert doc.thread_id(C) == 8 and index.at(C).thread_id is None
    with pytest.raises(RuntimeError):
        next(cursor)
    assert not doc.connect([C, A, B, C]).changed
    assert doc.revision() == rev + 1
    with pytest.raises(ValueError):
        DoclangDocument(fixture("threads")).undo(result)
    doc.undo(result)
    assert doc.xml_bytes() == original
    with pytest.raises(ValueError):
        doc.undo(result)
    assert result.translate(A) == A


def test_merge_and_retarget() -> None:
    doc = DoclangDocument(fixture("merge"))
    rev = doc.revision()
    conflict = doc.connect([C, A, C])
    assert conflict.conflict and not conflict.changed and conflict.affected_ids == [8, 12]
    assert [t.xpath for t in conflict.members] == [A, B, C, D]
    assert conflict.incoming == [ThreadTarget(E)]
    with pytest.raises(ValueError):
        doc.connect([A, C], merge_into=22)
    assert doc.revision() == rev
    report = doc.connect([C, A], merge_into=8)
    assert report.changed and not report.conflict
    assert doc.thread_ids() == [8] and doc.thread_id(D) == 8
    assert doc.thread_info(8).incoming == [ThreadTarget(E)]
    assert doc.thread_id(E) is None
    assert doc.delete_thread(8).conflict
    assert doc.set_thread_id(C, 12).changed
    assert doc.thread_info(12).members == [ThreadTarget(C)]
    assert doc.set_xref(E, 12).changed
    assert doc.clear_thread(C).incoming == [ThreadTarget(E)]
    assert doc.set_thread_id(C, 8).conflict
    with pytest.raises(ValueError):
        doc.rename_thread(8, 12)
    assert doc.rename_thread(12, 2**64).changed
    assert doc.thread_info(2**64).incoming == [ThreadTarget(E)]
    assert doc.clear_xref(E).changed and not doc.clear_xref(E).changed
    result = doc.delete_thread(2**64)
    assert result.translate(C + "/thread[1]") is None
    assert doc.at(xpath=C) == "C" and doc.thread_ids() == [8]


def test_thread_boundaries() -> None:
    doc = DoclangDocument(fixture("virtual"))
    original = doc.xml_bytes()
    for key in (2, 3, 4):
        item = doc.thread_info(key).members[0]
        assert doc.clear_thread(item).translate(item) == item.xpath
        assert doc.set_thread_id(item, key).changed
    assert doc.xml_bytes() == original
    with pytest.raises(ValueError, match="incompatible"):
        doc.connect([doc.thread_info(2).members[0], doc.thread_info(3).members[0]])
    with pytest.raises(ValueError):
        doc.connect([ThreadTarget(f"{ROOT}/list[1]", True), f"{ROOT}/table[1]"])
    xml = '<d:doclang xmlns:d="https://www.doclang.ai/ns/v0" version="0.12"><d:text/><d:text><d:label value="ok"/><d:href uri="a"/>A</d:text><d:text><d:thread thread_id="1"/>B</d:text></d:doclang>'
    doc = DoclangDocument(xml)
    assert doc.connect([B, A]).thread_id == 2
    assert '<d:label value="ok"/><d:thread thread_id="2"/><d:href' in doc.xml()
    assert doc.validate().ok()
    before = doc.xml()
    with pytest.raises(ValueError, match="href"):
        doc.set_xref(B, 2)
    with pytest.raises(ValueError):
        doc.connect([A, A])
    with pytest.raises(IndexError):
        doc.set_xref(A, 99)
    assert doc.xml() == before
    for case in ("dangling", "mixed"):
        with pytest.raises(ValueError):
            DoclangDocument(fixture(case)).clear_thread(A)


def test_thread_validation_and_encoding() -> None:
    doc = DoclangDocument(fixture("threads"))
    oversized = 2**100
    probe = DoclangDocument(fixture("threads").replace('thread_id="8"', f'thread_id="{oversized}"'))
    before, rev = doc.xml_bytes(), doc.revision()
    # XML Schema implementations can have different decimal precision limits.
    if probe.validate().ok():
        assert doc.rename_thread(8, oversized).changed
        assert doc.thread_ids() == [oversized]
    else:
        with pytest.raises(ValueError, match="invalid structural edit"):
            doc.rename_thread(8, oversized)
        assert (doc.xml_bytes(), doc.revision()) == (before, rev)
    data = fixture("threads").encode("utf-16")
    assert doc.read_xml_bytes(data)
    with pytest.raises(ValueError, match="UTF-8"):
        doc.connect([A, C])
    result = doc.connect([A, C], exact=False, keep_inverse=True)
    assert result.changed and doc.thread_id(C) == 8
    doc.undo(result)
    assert doc.xml_bytes() == data


TOC = DocLangXDocumentRole.TABLE_OF_CONTENTS
SUMMARY = DocLangXDocumentRole.SUMMARY


def annotate(doc: DoclangXDocument, xpath: str) -> None:
    href = "#" + quote(xpath, safe="")
    toc = DoclangDocument(f'<doclang version="0.12"><heading level="4"><href uri="{href}"/>Curated</heading></doclang>')
    assert doc.set(TOC, toc)
    doc.set_properties([{"type": "topic", "label": "label", "xpath": xpath, "confidence": 0.25}])
    doc.set_instances(
        [
            {
                "type": "token",
                "subtype": "term",
                "xpath": xpath,
                "conf": 0.5,
                "ehash": 2**60 + 1,
                "ihash": 2**61 + 3,
                "char_i": 0,
                "char_j": 0,
                "name": "name",
                "original": "",
            }
        ]
    )


def toc_xml(doc: DoclangXDocument) -> str:
    toc = doc.get(TOC)
    assert toc is not None
    return toc.xml()


def test_archive_translation_and_undo() -> None:
    doc = DoclangXDocument(
        '<doclang version="0.12"><list><ldiv/><thread thread_id="1"/>A<ldiv/><thread thread_id="2"/>B</list></doclang>'
    )
    before, after = (f"{ROOT}/list[1]/thread[{i}]" for i in (2, 1))
    target = doc.thread_info(1).members[0]
    annotate(doc, before)
    original = doc.xml_bytes(), doc.properties(), doc.instances(), toc_xml(doc)
    preview = doc.clear_thread(target, preview=True)
    assert preview.translate(before) == after
    assert original == (doc.xml_bytes(), doc.properties(), doc.instances(), toc_xml(doc))
    edit = doc.clear_thread(target, keep_inverse=True)
    assert edit.affected_parts == [
        "document.xml",
        "annotations/properties.csv",
        "annotations/instances.csv",
        "annotations/toc.dclg",
    ]
    assert not doc.annotations_stale() and not doc.sidecars_stale()
    copy = DoclangXDocument()
    assert copy.read_bytes(doc.write_bytes())
    assert copy.properties() == [dict(original[1][0], xpath=after)]
    assert copy.instances() == [dict(original[2][0], xpath=after)]
    assert toc_xml(copy) == original[3].replace(quote(before, safe=""), quote(after, safe=""))
    doc.undo(edit)
    assert original == (doc.xml_bytes(), doc.properties(), doc.instances(), toc_xml(doc))
    assert not doc.annotations_stale() and not doc.sidecars_stale()


@pytest.mark.parametrize("part", ["properties", "instances", "toc"])
def test_archive_inverse_detects_independent_changes(part: str) -> None:
    doc = DoclangXDocument(fixture("threads"))
    annotate(doc, A)
    edit = doc.connect([A, C], keep_inverse=True)
    if part == "properties":
        doc.set_properties(doc.properties())
    elif part == "instances":
        doc.set_instances(doc.instances())
    else:
        assert doc.create_toc(force=True)
    with pytest.raises(ValueError, match="independent"):
        doc.undo(edit)
    assert doc.thread_id(C) == 8


def test_archive_rejected_edit_preserves_state() -> None:
    doc = DoclangXDocument(fixture("threads"))
    annotate(doc, A + "/thread[1]")
    before = doc.xml_bytes(), doc.revision(), doc.properties(), doc.instances(), toc_xml(doc)
    with pytest.raises(ValueError, match=r"properties\.csv row 1"):
        doc.clear_thread(A)
    assert before == (doc.xml_bytes(), doc.revision(), doc.properties(), doc.instances(), toc_xml(doc))
    doc.set_label(C, "body")
    with pytest.raises(ValueError, match="stale"):
        doc.connect([A, C])
    assert doc.annotations_stale() and doc.sidecars_stale()
    assert doc.thread_id(C) is None


def test_archive_review_scope() -> None:
    doc = DoclangXDocument(fixture("threads"))
    annotate(doc, B)
    assert doc.set(SUMMARY, DoclangDocument(fixture("flat")))
    doc.set_entities([{"type": "term", "subtype": "name", "name": "A", "ehash": 1, "count": 1}])
    edit = doc.connect([A, C], keep_inverse=True)
    assert doc.annotations_stale() and doc.sidecars_stale()
    assert edit.affected_parts == ["document.xml"]
    doc.undo(edit)
    assert not doc.annotations_stale() and not doc.sidecars_stale()


G = ROOT + "/group[1]"
H = ROOT + "/heading[1]"


def test_group_range() -> None:
    doc = DoclangDocument(fixture("pages"))
    original = doc.xml_bytes()
    edit = doc.group_range(A, B)
    assert edit.group_paths == [G, ROOT + "/group[2]"] and edit.thread_id == 1
    assert doc.xml() == fixture("continued")
    assert edit.translate(C) == A
    assert edit.translate(B) == ROOT + "/group[2]/text[1]"
    with pytest.raises(ValueError, match="protected"):
        doc.ungroup(G)
    assert doc.ungroup(G, whole_thread=True).changed
    assert doc.xml_bytes() == original
    assert doc.group_range(A, A).group_paths == [G]
    doc.group_range(G, G)
    assert doc.ungroup(G).changed
    assert doc.ungroup(G).changed
    assert doc.xml_bytes() == original


def test_group_archive_follows_identity() -> None:
    doc = DoclangXDocument(fixture("curated"))
    annotate(doc, H)
    doc.append_property({"type": "token", "xpath": B, "label": "later", "confidence": 1.0})
    doc.set_source(b"%PDF-1.7\n\0", "application/pdf", name="paper.pdf")
    xml, old_toc = doc.xml_bytes(), toc_xml(doc)
    report = doc.group_range(H, A, keep_inverse=True)
    moved = G + "/heading[1]"
    assert doc.at(xpath=H) == "B" and doc.at(xpath=moved) == "A"
    assert report.translate(H) == moved and report.translate(B) == A
    assert [row["xpath"] for row in doc.properties()] == [moved, A]
    assert doc.instances()[0]["xpath"] == moved
    restored = DoclangXDocument()
    assert restored.read_bytes(doc.write_updated_bytes(verify=True))
    assert restored.instances() == doc.instances() and restored.properties() == doc.properties()
    assert restored.get_source() == doc.get_source()
    assert toc_xml(restored) == old_toc.replace(quote(H, safe=""), quote(moved, safe=""))
    doc.undo(report)
    assert doc.xml_bytes() == xml and toc_xml(doc) == old_toc


@pytest.mark.parametrize(
    ("host", "opening", "closing", "anchor"),
    [
        ("table", "<fcel/>", "<nl/>", "fcel"),
        ("list", "<ldiv/>", "", "ldiv"),
        ("track", "<bdiv/><voice>A</voice>", "", "voice"),
    ],
)
def test_group_virtual_blocks(host: str, opening: str, closing: str, anchor: str) -> None:
    parent = f"{ROOT}/{host}[1]"
    item = f"{parent}/{anchor}[1]"
    a, b = parent + "/text[1]", parent + "/text[2]"
    body = f"<{host}>{opening}<text>one</text> <!-- note --><?x y?><text>two</text>{closing}</{host}>"
    doc = DoclangDocument(f"<doclang version='0.12'>{body}</doclang>")
    original = doc.xml_bytes()
    edit = doc.group_range(a, b)
    index = doc.document_index()
    assert edit.translate(ThreadTarget(item, True)) == item
    assert index.item_text(item) == "onetwo"
    assert doc.at(xpath=parent) == "onetwo"
    assert index.at(parent + "/group[1]/text[2]").container_xpath == item
    if host == "table":
        cell = index.table_at(parent).cells()[0]
        assert cell.text == "one\ntwo"
        assert cell.components == [edit.translate(a), edit.translate(b)]
    doc.ungroup(edit.group_paths[0])
    assert doc.xml_bytes() == original


def test_group_range_rejections() -> None:
    doc = DoclangDocument(fixture("pages"))
    rev = doc.revision()
    for a, b in [(B, A), (ROOT, A), (A, ROOT + "/page_break[1]")]:
        with pytest.raises(ValueError):
            doc.group_range(a, b)
    assert doc.revision() == rev
    for gap in ("some raw text", "<ldiv/>", "<bold>part</bold>"):
        doc = DoclangDocument(
            f"<doclang version='0.12'><list><ldiv/><text>1</text>{gap}<text>2</text></list></doclang>"
        )
        before = doc.xml_bytes()
        with pytest.raises(ValueError):
            doc.group_range(ROOT + "/list[1]/text[1]", ROOT + "/list[1]/text[2]")
        assert doc.xml_bytes() == before
    doc = DoclangDocument(
        "<doclang version='0.12'><text>1</text><group xmlns:x='urn:example'><text>2</text></group></doclang>"
    )
    with pytest.raises(ValueError, match="Smallest complete range"):
        doc.group_range(A, G + "/text[1]")
    with pytest.raises(ValueError, match="namespace"):
        doc.ungroup(G)
    doc = DoclangDocument(fixture("continued"))
    assert doc.set_xref(A, 1).changed
    assert doc.ungroup(G, whole_thread=True).conflict
    assert len(doc.thread_info(1).members) == 2


@pytest.mark.parametrize("version", ["0.7", "0.8", "0.9", "0.10", "0.11", "0.12"])
def test_section_structure(version: str) -> None:
    full = "Methods\nWe sampled twice.\nSampling\nMorning\nEvening\nResults"
    for name in ("flat", "nested"):
        doc = DoclangXDocument(fixture(name).replace('version="0.12"', f'version="{version}"'))
        assert doc.validate().ok()
        assert doc.is_flat() == (name == "flat")
        assert doc.is_nested() == (name == "nested")
        info = doc.structure()
        assert info.is_flat == doc.is_flat() and info.is_nested == doc.is_nested()
        assert (info.section_count, info.max_depth) == (3, 2)
        entry = info.sections[1]
        assert (entry.level, entry.has_level, entry.depth, entry.page) == (3, True, 2, 1)
        assert entry.parent_xpath == H and entry.explicit_parent_xpath == (H if name == "nested" else "")
        assert not entry.implicit_reason and not entry.diagnostic
        assert doc.at(xpath=ROOT) == full
        assert [s.xpath for s in info.sections] == [h.xpath for h in doc.headings()]
        assert doc.headings() == doc.document_index().headings()
        assert [h.label for h in doc.headings()] == ["Methods", "Sampling", "Results"]
        assert doc.at(xpath=H) == next(doc.iterate_items())[1]["text"] == "Methods"
        assert doc.create_toc()
        toc = doc.get(TOC)
        assert toc is not None
        assert [h.label for h in toc.headings()] == ["Methods", "Sampling", "Results"]
        assert [node[0].get("uri") for node in ElementTree.fromstring(toc.xml())] == [h.target for h in doc.headings()]


def test_rich_section_readings() -> None:
    doc = DoclangXDocument(fixture("rich"))
    info = doc.structure()
    assert not info.is_flat and not info.is_nested
    assert info.max_depth == 3
    sub = H + "/heading[1]"
    assert [s.parent_xpath for s in info.sections] == ["", H, sub, H, ""]
    assert [s.has_level for s in info.sections] == [False, True, True, True, False]
    index = doc.document_index()
    assert doc.headings() == index.headings()
    assert [h.label for h in doc.headings()] == ["See link and x", "Sub", "Deep", "Peer", "End"]
    assert doc.headings(with_nested=True) == index.headings(with_nested=True)
    assert [h.label for h in doc.headings(with_nested=True)][3] == "Image"
    entry = index.at(H)
    assert entry.text == doc.at(xpath=H) == "See link and x"
    assert index.span_matches(H, 4, 8, "link")
    assert [(r.xpath, r.start, r.end) for r in entry.runs] == [
        (H, 0, 4),
        (H + "/text[1]", 4, 8),
        (H, 8, 13),
        (H + "/formula[1]", 13, 14),
    ]
    assert doc.at(xpath=H + "/text[2]") == "Paragraph"
    assert doc.create_toc()
    toc = doc.get(TOC)
    assert toc is not None and [h.label for h in toc.headings()] == [h.label for h in doc.headings()]


def test_section_boundaries() -> None:
    for body in ("", "<text>preamble</text>", "<heading>A</heading><heading>B</heading>"):
        doc = DoclangDocument(f"<doclang>{body}</doclang>")
        assert doc.is_flat() and doc.is_nested()
    doc = DoclangDocument(fixture("scopes"))
    info = doc.structure()
    assert info.is_flat and info.is_nested
    assert [s.page for s in info.sections] == [1, 3, 3, 3]
    assert [s.implicit_reason for s in info.sections] == ["", "page", "surface", "group"]
    doc = DoclangDocument(fixture("protected"))
    assert doc.structure().section_count == 2 and doc.is_flat() and doc.is_nested()
    doc = DoclangDocument(fixture("conflict"))
    entry = doc.structure().sections[1]
    assert entry.explicit_parent_xpath == H and not entry.parent_xpath
    assert "disagrees" in entry.diagnostic and not doc.is_flat() and not doc.is_nested()
    doc = DoclangDocument("<doclang><heading>A<list><ldiv/>One</list>Tail</heading></doclang>")
    assert "ambiguous" in doc.structure().sections[0].diagnostic


def test_section_scope_uses_body_only() -> None:
    doc = DoclangDocument(
        '<doclang version="0.12"><head><title>Book</title></head>'
        '<heading level="2">A</heading><heading><layer value="background"/>Mark</heading>'
        "<field_region><field_heading>Form</field_heading></field_region>"
        '<heading><layer value="furniture"/>Header</heading>'
        '<heading level="3">B</heading></doclang>'
    )
    assert doc.structure().section_count == 2
    assert [h.label for h in doc.headings()] == ["Book", "A", "B"]
    for source in (doc, doc.document_index()):
        outline = source.headings(with_fields=True, with_furniture=True)
        assert [h.label for h in outline] == ["Book", "A", "Mark", "Form", "Header", "B"]
        assert not outline[1].parent_xpath and outline[-1].parent_xpath == H


@pytest.mark.parametrize("version", ["0.7", "0.8", "0.9", "0.10", "0.11", "0.12"])
def test_section_conversions(version: str) -> None:
    flat, nested = (fixture(key).replace('version="0.12"', f'version="{version}"') for key in ("flat", "nested"))
    doc = DoclangDocument(flat)
    before = doc.revision()
    second = ROOT + "/heading[2]"
    child = H + "/heading[1]"
    preview = doc.set_nested(preview=True)
    assert preview.changed and preview.preview and not preview.has_inverse
    assert preview.translate(second) == child and doc.revision() == before and doc.xml() == flat
    report = doc.set_nested(keep_inverse=True, expected_revision=before)
    assert doc.xml() == nested and doc.is_nested() and not doc.is_flat()
    assert report.revision_after == before + 1 and not doc.set_nested().changed
    assert not report.inserted_paths and not report.removed_paths
    assert doc.at(xpath=second) == "Results" and doc.at(xpath=child) == "Sampling"
    item = ROOT + "/list[1]/ldiv[2]"
    assert report.translate(ThreadTarget(item, is_virtual=True)) == child + "/list[1]/ldiv[2]"
    with pytest.raises(ValueError, match="stale"):
        doc.set_flat(expected_revision=before)
    reopened = DoclangDocument(doc.xml())
    result = reopened.set_flat(keep_inverse=True)
    assert result.translate(child) == second and result.changed
    assert reopened.xml() == flat and reopened.is_flat() and not reopened.set_flat().changed
    reopened.undo(result)
    assert reopened.xml() == nested
    doc.undo(report)
    assert doc.xml() == flat


def test_sections_archive_round_trip() -> None:
    doc = DoclangXDocument(fixture("flat"))
    second = ROOT + "/heading[2]"
    child = H + "/heading[1]"
    annotate(doc, second)
    instances = doc.instances()
    instances[0]["char_i"] = 1
    instances[0]["char_j"] = 4
    instances[0]["original"] = "amp"
    doc.set_instances(instances)
    original = (doc.properties(), doc.instances(), toc_xml(doc))
    doc.set_source(b"%PDF-1.7\n\0", "application/pdf", name="paper.pdf")
    edit = doc.set_nested(keep_inverse=True)
    assert doc.at(xpath=second) == "Results" and doc.at(xpath=child) == "Sampling"
    assert not doc.annotations_stale() and not doc.sidecars_stale()
    assert doc.properties() == [dict(original[0][0], xpath=child)]
    assert doc.instances() == [dict(original[1][0], xpath=child)]
    assert toc_xml(doc) == original[2].replace(quote(second, safe=""), quote(child, safe=""))
    assert not doc.set_nested().changed and not doc.annotations_stale() and not doc.sidecars_stale()
    opened = DoclangXDocument()
    assert opened.read_bytes(doc.write_updated_bytes(verify=True))
    assert opened.xml() == fixture("nested")
    assert (opened.properties(), opened.instances(), toc_xml(opened)) == (
        doc.properties(),
        doc.instances(),
        toc_xml(doc),
    )
    assert opened.set_flat().translate(child) == second
    copy = DoclangXDocument()
    assert copy.read_bytes(opened.write_updated_bytes(verify=True))
    assert copy.xml() == fixture("flat") and copy.get_source() == doc.get_source()
    assert (copy.properties(), copy.instances(), toc_xml(copy)) == original
    doc.undo(edit)
    assert (doc.properties(), doc.instances(), toc_xml(doc)) == original


def test_sections_preserve_subtrees_and_pages() -> None:
    blocks = (
        "<group><text>G</text><group><picture><caption>Map</caption></picture></group></group>"
        "<list><ldiv/>Item<list><ldiv/>Nested</list></list>"
        "<field_region><field_item><key>K</key><value>V</value></field_item></field_region>"
        "<table><fcel/><heading>Cell</heading><nl/></table>"
    )
    front = '<text>Preamble</text><heading><thread thread_id="8"/>A</heading>'
    body = (
        front + "<!--first--><?note keep?>" + blocks + '<heading level="+03">B</heading><heading level="4">C</heading>'
        '<heading level="3">D</heading><page_break/><page_break/><text>Start</text>'
        '<heading level="4">E</heading><heading level="6">F</heading>'
    )
    doc = DoclangDocument(f'<doclang version="0.12">{body}</doclang>')
    views = doc.document_index()
    old = doc.xml()
    with pytest.raises(ValueError, match="page"):
        doc.set_nested(strict=True)
    assert doc.xml() == old
    edit = doc.set_nested()
    assert edit.changed and doc.is_nested() and doc.thread_ids() == [8]
    assert blocks in doc.xml() and "<!--first--><?note keep?>" in doc.xml()
    assert "<page_break/><page_break/><text>Start</text>" in doc.xml()
    assert 'level="+03"' in doc.xml() and doc.at(xpath=A) == "Preamble"
    assert [h.label for h in doc.headings()] == list("ABCDEF")
    assert [h.depth for h in doc.headings()] == [1, 2, 3, 2, 3, 4]
    assert [s.implicit_reason for s in doc.structure().sections] == ["", "", "", "", "page", ""]
    assert views.at(H).text == "A" and doc.thread_id(H) == 8
    assert edit.translate(G) == H + "/group[1]"
    reopened = DoclangDocument(doc.xml())
    assert not reopened.set_nested().changed and reopened.set_flat().changed
    assert blocks in reopened.xml() and reopened.at(xpath=ROOT) == DoclangDocument(old).at(xpath=ROOT)
    assert reopened.thread_ids() == [8] and reopened.is_flat()


def test_sections_inside_protected_scopes() -> None:
    doc = DoclangDocument(
        '<doclang version="0.12"><heading>A</heading>'
        '<group><heading level="2">B</heading><text>t</text><heading level="3">C</heading></group>'
        '<surface><heading level="2">D</heading><heading level="3">E</heading></surface></doclang>'
    )
    old = doc.xml()
    assert doc.set_nested().changed
    b = H + "/group[1]/heading[1]"
    d = H + "/surface[1]/heading[1]"
    assert [s.implicit_reason for s in doc.structure().sections] == ["", "group", "", "surface", ""]
    assert doc.at(xpath=b) == "B" and doc.at(xpath=b + "/heading[1]") == "C"
    assert doc.at(xpath=d) == "D" and doc.at(xpath=d + "/heading[1]") == "E"
    assert doc.set_flat().changed and doc.xml() == old
    doc = DoclangDocument(
        '<doclang version="0.12"><group><layer value="furniture"/>'
        '<heading><layer value="body"/>A</heading><text>F</text>'
        '<heading level="2"><layer value="body"/>B</heading></group></doclang>'
    )
    assert doc.structure().sections[1].implicit_reason == "layer"
    assert not doc.set_nested().changed
    with pytest.raises(ValueError, match="layer"):
        doc.set_nested(strict=True)


def test_section_conflicts_and_repair() -> None:
    doc = DoclangDocument(fixture("nested"))
    doc.set_heading_level(H + "/heading[1]", 1)
    conflict, rev = doc.xml(), doc.revision()
    assert doc.structure().sections[1].diagnostic
    for operation in (doc.set_nested, doc.set_flat):
        with pytest.raises(ValueError, match="disagrees"):
            operation()
        assert doc.xml() == conflict and doc.revision() == rev
    doc.set_nested(repair=True)
    assert doc.is_flat() and doc.is_nested()
    assert [h.depth for h in doc.headings()] == [1, 1, 1]
    doc = DoclangDocument(fixture("conflict"))
    assert doc.set_flat(repair=True).changed
    assert [h.label for h in doc.headings()] == ["A", "B"]
    doc = DoclangDocument(fixture("rich"))
    assert doc.set_nested().changed
    outline = doc.headings()
    assert [h.depth for h in outline] == [1, 2, 3, 2, 1]
    assert outline[3].parent_xpath == H
    assert doc.set_flat().changed
    assert doc.at(xpath=H) == "See link and x" and doc.at(xpath=A) == "Paragraph"


@pytest.mark.parametrize(
    "block",
    [
        "<text><href uri='a'/>Linked paragraph</text>",
        "<formula>x</formula>",
        "<code>pass</code>",
    ],
)
def test_section_ambiguous_title_is_atomic(block: str) -> None:
    doc = DoclangXDocument(
        "<doclang version='0.12'><heading>A</heading>" + block + "<heading level='2'>B</heading></doclang>"
    )
    annotate(doc, H)
    initial = doc.xml_bytes(), doc.revision(), doc.properties(), toc_xml(doc)
    for preview in (True, False):
        with pytest.raises(ValueError, match=r"ambiguous.*heading\[1\]"):
            doc.set_nested(preview=preview, repair=True)
        assert initial == (doc.xml_bytes(), doc.revision(), doc.properties(), toc_xml(doc))


def test_section_encoding_and_namespaces() -> None:
    xml = (
        '<d:doclang xmlns:d="https://www.doclang.ai/ns/v0" version="0.12">'
        '<d:heading>A</d:heading><d:text>a</d:text><d:heading level="2">B</d:heading></d:doclang>'
    )
    doc = DoclangDocument(xml)
    assert doc.set_nested().changed and "<d:heading>A<d:text>a</d:text>" in doc.xml()
    assert doc.set_flat().changed and doc.xml() == xml
    doc = DoclangDocument('<doclang><heading xmlns:x="urn:local">A</heading><heading level="2">B</heading></doclang>')
    original = doc.xml()
    with pytest.raises(ValueError, match="namespace"):
        doc.set_nested()
    assert doc.xml() == original
    doc = DoclangDocument("<doclang><heading/><heading level='2'/></doclang>")
    edit = doc.set_nested(keep_inverse=True)
    assert doc.xml() == "<doclang><heading><heading level='2'/></heading></doclang>"
    doc.undo(edit)
    assert doc.xml() == "<doclang><heading/><heading level='2'/></doclang>"


@pytest.mark.parametrize("body", ["", "<text>P</text>", "<heading>A</heading><text>P</text><heading>B</heading>"])
def test_no_subsections_no_change(body: str) -> None:
    doc = DoclangDocument(f"<doclang>{body}</doclang>")
    before = doc.xml_bytes(), doc.revision()
    assert doc.is_nested() and doc.is_flat() and not doc.set_nested().changed and not doc.set_flat().changed
    assert (doc.xml_bytes(), doc.revision()) == before

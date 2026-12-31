"""Independent semantic-index expectations across edits, filters and saves."""

from pathlib import Path
from xml.etree import ElementTree as ET

import pytest

from doclang import Description, DoclangDocument, DoclangXDocument, DocLangXDocumentRole, HeadingLevel

ROOT = "/doclang[1]"
H = ROOT + "/heading[1]"
NS = "https://www.doclang.ai/ns/v0"
TOC = DocLangXDocumentRole.TABLE_OF_CONTENTS
HERE = Path(__file__).parent / "conformance"


def cases(name):
    return [row.split("\t") for row in (HERE / name).read_text(encoding="utf-8").splitlines()[1:]]


def decode(text):
    return text.replace("\\n", "\n").replace("\\r", "\r").replace("\\t", "\t")


@pytest.mark.parametrize("case,body,reading,owners", cases("readings.tsv"))
def test_owner_round_trip(case, body, reading, owners):
    xml = f'<doclang version="0.12"><heading>{decode(body)}</heading></doclang>'
    doc = DoclangXDocument(xml)
    expected = decode(reading)

    def check():
        index = doc.document_index()
        heading = index.at(H)
        assert heading == next(doc.iter_elements(tag="heading"))
        assert index.complete and not index.diagnostics and index.bytes > 0
        assert index.span_matches(H, 0, len(expected), expected)
        assert heading.text == expected and heading.length == len(expected)
        actual = []
        for run in heading.runs:
            name = "self" if run.xpath == H else index.at(run.xpath).tag
            actual.append(f"{name}:{run.start}-{run.end}")
        assert ",".join(actual) == owners

    check()
    edit = doc.apply_edits([HeadingLevel(H, 3)], keep_inverse=True)
    check()
    doc.undo(edit)
    assert doc.xml() == xml
    check()
    doc.set_label(H, "academic")
    check()
    doc.set_label(H, None)
    check()
    for _ in range(2):
        data = doc.write_bytes()
        assert doc.read_bytes(data)
        check()


@pytest.mark.parametrize("host,body,first,second", cases("virtual.tsv"))
def test_virtual_blocks(host, body, first, second):
    xml = f"<{host}>{body}</{host}>"
    if host == "tabular":
        xml = f'<picture class="chart">{xml}</picture>'
    doc = DoclangDocument(f"<doclang>{xml}</doclang>")
    index = doc.document_index()
    records = list(index.iter_elements())
    assert records == list(doc.iter_elements())
    virtual = [e for e in records if e.is_virtual]
    assert [e.text for e in virtual] == [first, second]
    assert [e.description for e in virtual] == ["First", "Second"]
    assert [e.ordinal for e in virtual] == [1, 2]
    assert all(index.at(e.parent_xpath).description is None for e in virtual)
    for entry in virtual:
        assert entry == index.at(entry.xpath, is_virtual=True)
        assert entry.kind == {"list": "list_item", "track": "turn"}.get(host, "cell")
        assert entry.tag == "text" and entry.parent_xpath == entry.container_xpath
        assert not index.at(entry.xpath).is_virtual
        assert entry.byte_range is not None
        start, stop = entry.byte_range
        raw = doc.xml().encode()[start:stop]
        assert raw.startswith(("<" + index.at(entry.xpath).tag).encode())
        assert entry.description.encode() in raw
        assert index.span_matches(entry.xpath, 0, 1, entry.text, is_virtual=True)
        desc = next(index.iter_elements(container=entry.xpath, tag="description"))
        assert desc.container_virtual and desc.text == entry.description
    if host == "list":
        assert [e.marker for e in virtual] == ["i", "ii"]
    if host == "track":
        assert [e.marker for e in virtual] == ["X", "Y"]


GAPS = ["", " ", "\t", "\n", "\r\n    ", "\n<!--x-->\n", "\n<?note x?>\n"]


@pytest.mark.parametrize("version", ["0.11", "0.12"])
@pytest.mark.parametrize("gap", GAPS)
def test_structured_cell_whitespace(version, gap):
    parts = ["<text>[</text>", '<text><href uri="https://example.org/"/>Map</text>', "<text>]</text>"]
    table = ROOT + "/table[1]"
    doc = DoclangDocument(f'<doclang version="{version}"><table><fcel/>{gap.join(parts)}<nl/></table></doclang>')
    assert doc.validate().ok()
    index = doc.document_index()
    cell = index.table_at(table).cell_at(0, 0)
    assert index.item_text(cell.xpath) == "[Map]"
    assert doc.at(xpath=table, mode="text") == "[Map]"
    assert index.at(cell.xpath, is_virtual=True).text == ""
    assert [index.at(p).text for p in cell.components] == ["[", "Map", "]"]
    assert cell.text == "[\nMap\n]"


@pytest.mark.parametrize("version", ["0.11", "0.12"])
@pytest.mark.parametrize("host", ["table", "index", "tabular", "list", "track"])
@pytest.mark.parametrize("gap", GAPS)
def test_structured_items(version, host, gap):
    first = f"<text>A </text>{gap}<text> B</text>"
    second = f"<bold>C </bold>{gap}<italic> D</italic>"
    if host == "list":
        body = f"<ldiv>{gap}<marker>1.</marker></ldiv>{first}<ldiv/>{second}"
    elif host == "track":
        body = f'<bdiv/><seconds value="1"/><chapter>Title</chapter>{first}<bdiv/><voice>S</voice>{second}'
    else:
        body = f"<ched/>{first}<fcel/>{second}<nl/>"
    xml = f"<{host}>{body}</{host}>"
    if host == "tabular":
        xml = f'<picture class="chart">{xml}</picture>'
    doc = DoclangDocument(f'<doclang version="{version}">{xml}</doclang>')
    assert doc.validate().ok()
    index = doc.document_index()
    parent = next(index.iter_elements(tag=host)).xpath
    items = [e for e in index.iter_elements() if e.is_virtual]
    assert [index.item_text(e.xpath) for e in items] == ["AB", "C D"]
    assert [e.text for e in items] == ["", "C D"]
    assert [(r.xpath, r.start, r.end) for r in items[1].runs] == [
        (parent + "/bold[1]", 0, 2),
        (parent + "/italic[1]", 2, 3),
    ]
    assert doc.at(xpath=parent, mode="text") == "AB\nC D"
    if host == "list":
        assert [it["text"] for _, it, _, _ in doc.iterate_items(xpath=parent)] == ["AB", "C D"]


@pytest.mark.parametrize(
    "body,expected",
    [
        ("<text>A</text> <text>B</text>", "AB"),
        ("<text>A</text> <!--x--> <?p x?> <text>B</text>", "AB"),
        ("<text>A<content>  </content></text>\n<text>B</text>", "A  B"),
        ("<text>A</text> <text/> <text>B</text>", "AB"),
        ("<bold>A</bold><italic>B</italic>", "AB"),
        ("<bold>A</bold>\n <italic>B</italic>", "A B"),
        ("A<content>  </content>B", "A  B"),
        ("<text>\u00a0e\u0301</text> <text><content><![CDATA[ \t< > ]]></content></text>", "\u00a0e\u0301 \t< > "),
        ("Rate <formula>x</formula> today", "Rate x today"),
        ("A<formula>n</formula>B", "AnB"),
        ("<formula>x</formula> <code>y</code>", "xy"),
        ("<formula>x</formula> <!--x--> <code>y</code> units", "x y units"),
        ("<code>y</code> <?p x?> <bold>units</bold>", "y units"),
        ("<text>A</text> <formula>x</formula> <text>B</text>", "AxB"),
        ("<text>A <bold>B </bold> C</text> <text> D</text>", "A B CD"),
    ],
)
def test_virtual_segments(body, expected):
    doc = DoclangDocument(f'<doclang version="0.12"><table><fcel/>{body}<nl/></table></doclang>')
    parent = ROOT + "/table[1]"
    assert doc.document_index().item_text(parent + "/fcel[1]") == expected
    assert doc.at(xpath=parent) == expected


def test_structured_edit_save_undo(tmp_path):
    original = (HERE / "structured.dclg").read_bytes()
    doc = DoclangXDocument()
    assert doc.read_xml_bytes(original)
    assert doc.validate().ok()

    def check(index):
        assert [index.item_text(e.xpath) for e in index.iter_elements() if e.is_virtual] == [
            "[Map]",
            "[Map]",
            "NorthSea",
            "A B",
            "FirstSecond",
            "OneTwo",
            "ThreeFour",
        ]

    snapshot = doc.document_index()
    check(snapshot)
    edit = doc.apply_edits([HeadingLevel(H, 3)], keep_inverse=True)
    check(doc.document_index())
    markup = tmp_path / "edit.dclg"
    markup.write_bytes(doc.xml_bytes())
    plain = DoclangDocument()
    assert plain.read_xml_bytes(markup.read_bytes())
    check(plain.document_index())

    archive = tmp_path / "edit.dclx"
    assert doc.write(str(archive))
    reopened = DoclangXDocument()
    assert reopened.read(str(archive))
    check(reopened.document_index())
    doc.undo(edit)
    assert doc.xml_bytes() == original
    check(doc.document_index())
    check(snapshot)


def test_item_text_with_formulas():
    doc = DoclangXDocument((HERE / "items.dclg").read_text(encoding="utf-8"))
    assert doc.validate().ok()
    index = doc.document_index()
    parent = ROOT + "/list[1]"
    items = list(index.iter_elements(kind="list_item"))
    paths = [r.xpath for r in items]
    expected = ["See x2 now", "A+B", "Here", ""]
    assert [index.item_text(xpath=p) for p in paths] == expected
    assert [it["text"] for _, it, _, _ in doc.iterate_items(xpath=parent)] == expected
    assert doc.at(xpath=parent) == "\n".join(expected[:-1])
    assert index.item_text("/d:doclang/d:list[1]/d:ldiv[1]") == expected[0]
    assert [r.text for r in items] == ["See now", "+", "Here", ""]
    assert items == list(doc.iter_elements(kind="list_item"))
    first = items[0]
    assert first.marker == "1." and first.description == "First" and first.length == 7
    assert index.span_matches(first.xpath, 4, 7, "now", is_virtual=True)
    assert [(r.start, r.end) for r in first.runs] == [(0, 7)]
    formula = index.at(parent + "/formula[1]")
    assert formula.text == "x2" and formula.container_virtual and formula.container_xpath == first.xpath
    assert index.span_matches(formula.xpath, 1, 2, "2")
    assert index.item_text(ROOT + "/table[1]/fcel[1]") == "ABC"
    assert index.item_text(ROOT + "/track[1]/voice[1]") == "Try y next"
    for bad in (parent, formula.xpath, parent + "/ldiv[5]"):
        with pytest.raises(IndexError):
            index.item_text(bad)
    with pytest.raises(ValueError):
        doc.document_index(max_bytes=index.bytes - 1)
    doc.delete(formula.xpath)
    assert doc.document_index().item_text(first.xpath) == "See now"
    assert doc.read_bytes(doc.write_updated_bytes())
    assert doc.document_index().item_text(first.xpath) == "See now"
    del doc
    assert index.item_text(first.xpath) == "See x2 now"


def test_item_text_keeps_literal_whitespace_and_nested_formula_markup():
    doc = DoclangDocument(
        "<doclang><list><ldiv/><bold>Área</bold> <!--ignored-->"
        "<formula><description>skip</description>π<superscript>2</superscript></formula>"
        "<content>  m</content><ldiv/>x<formula>y</formula>z</list></doclang>"
    )
    index = doc.document_index()
    first, second = index.iter_elements(kind="list_item")
    assert index.item_text(first.xpath) == "Área π2  m"
    assert index.item_text(second.xpath) == "xyz"
    assert first.text == "Área   m" and second.text == "xz"
    assert [r.text for r in index.iter_elements(tag="formula")] == ["π2", "y"]


def test_shared_index():
    doc = DoclangDocument((HERE / "index.dclg").read_text(encoding="utf-8"))
    assert doc.validate().ok(), doc.validate().first_error()
    index = doc.document_index()
    assert index.thread_at("text", 8).text == "alpha\nbeta"
    assert index.headings(with_tables=True)[1].label == "Results"
    cell = index.at(ROOT + "/surface[1]/table[1]/fcel[1]", is_virtual=True)
    assert cell.text == "42" and cell.description == "Sample"
    assert cell.locations[0] == -2 and cell.resolutions[0] == 512
    (turn,) = index.iter_elements(kind="turn", page=2)
    assert turn.marker == "Narrator" and turn.text == "Hello"


def test_position_and_scope():
    pre = f"\ufeff<d:doclang xmlns:d='{NS}' version='0.12'><d:head><d:default_resolution width='200'/></d:head>\r\n"
    content = (
        "<d:text><d:label value='paper'/><d:thread thread_id='17'/><d:layer value='furniture'/>"
        "<d:location value='10' resolution='20'/><d:location value='5'/><d:location value='110'/><d:location value='90'/>"
        "<d:caption>One</d:caption><d:caption>Two</d:caption><d:description>A</d:description>"
        "🚀 e\u0301 <d:bold>β</d:bold></d:text>"
    )
    prefix = pre + "<d:page_break/><d:surface><!-- > -->"
    doc = DoclangDocument(
        prefix + content + "<d:picture><d:src uri='media/a%20b.png'/></d:picture></d:surface></d:doclang>"
    )
    ix = doc.document_index()
    s = ROOT + "/surface[1]"
    t = s + "/text[1]"
    row = ix.at("/d:doclang/d:surface[1]/d:text[1]")
    assert row.parent_xpath == row.container_xpath == row.surface_xpath == s
    assert row.page == row.last_page == 2 and ix.at(ROOT).last_page == 2
    assert row.byte_range == (len(prefix.encode()), len((prefix + content).encode()))
    assert row.text == "🚀 e\u0301 β" and row.length == 6 and not row.truncated
    assert row.head == doc.element_head(t)
    assert row.label == "paper" and row.has_label and row.has_layer and row.thread_id == 17
    assert row.description == "A" and row.furniture and row.content_layer == "furniture"
    assert row.captions == [t + "/caption[1]", t + "/caption[2]"]
    assert row.locations == [10, 5, 110, 90] and row.resolutions == [20, 512, 200, 512]
    assert row.bbox == doc.bounding_box(t) == ((100, 5), (110, 90))
    assert ix.at(s + "/picture[1]").source_uri == "media/a%20b.png"
    assert ix.span_matches(t, 2, 4, "e\u0301") and not ix.span_matches(t, 2, 4, "é")
    assert ix.span_matches(t, 6, 6, "")
    with pytest.raises(IndexError):
        ix.span_matches(t, 1, 7, "x")
    assert list(ix.iter_elements(page=2, within=s, tag="text")) == [row]
    assert list(doc.iter_elements(page=1, kind="component")) == []
    assert not list(ix.iter_elements(tag="missing"))
    with pytest.raises(ValueError):
        ix.iter_elements(page=0)
    with pytest.raises(IndexError):
        ix.at(s + "/picture[3]")


def test_limits_and_resume():
    prefix = "🚀" * 65537
    doc = DoclangDocument(
        "<doclang><heading>" + prefix + "<bold>A</bold></heading>" + "<text>same</text>" * 1501 + "</doclang>"
    )
    with pytest.raises(ValueError, match="element limit"):
        doc.document_index(max_elements=20)
    with pytest.raises(ValueError, match="byte limit"):
        doc.document_index(max_bytes=32)
    index = doc.document_index()
    assert index.complete and index.count == 1504
    assert index.at(H).text == prefix + "A"
    for owner in (doc, index):
        assert len(list(owner.iter_elements(tag="text"))) == 1501
        it = owner.iter_elements(kind="component", limit=1, max_text_chars=3)
        assert iter(it) is it
        (first,) = list(it)
        assert first.text == "🚀" * 3 and first.truncated and first.length == 65538
        assert len(first.runs) == 1 and first.runs[0].end == 3
        state = it.status()
        assert state.text_truncated and state.traversal_truncated and not state.complete
        assert state.revision == index.revision and state.document_id == index.document_id
        assert state.next_start == 3 and state.emitted == 1 and not state.diagnostic
        other = owner.iter_elements(kind="component", start=state.next_start, limit=3, max_text_chars=3)
        it.resume(3)
        assert list(other) == list(it)
        assert it.status().traversal_truncated
        it.resume(2000)
        assert len(list(it)) == 1498 and it.status().complete and not it.status().traversal_truncated
        assert it.status().text_truncated
        with pytest.raises(ValueError):
            it.resume(1)
        empty = owner.iter_elements(limit=0)
        assert not list(empty) and empty.status().traversal_truncated
        empty.resume(1)
        assert next(empty).order == 0
    for options in (dict(max_elements=index.count - 1), dict(max_bytes=index.bytes - 1)):
        with pytest.raises(ValueError):
            doc.document_index(**options)
    assert doc.document_index(max_elements=index.count, max_bytes=index.bytes).complete


def test_snapshot_and_reload():
    xml = "<doclang><heading>one</heading></doclang>"
    doc = DoclangXDocument(xml)
    index = doc.document_index()
    row = index.at(H)
    assert row.heading_level == 1 and not row.has_level and not row.diagnostic
    doc.set_part_bytes("extra.bin", b"x", "application/octet-stream")
    assert doc.document_index().revision == index.revision
    assert doc.create_toc()
    assert doc.revision() == index.revision
    live = doc.iter_elements()
    old = index.iter_elements()
    with pytest.raises(ValueError):
        doc.apply_edits([Description(H, "hello"), HeadingLevel(H, 0)])
    assert doc.document_index().revision == index.revision and next(live).tag == "doclang"
    doc.set_heading_level(H, 3)
    with pytest.raises(RuntimeError, match="changed"):
        next(live)
    next_index = doc.document_index()
    assert next_index.revision == index.revision + 1 and next_index.at(H).heading_level == 3
    assert next_index.document_id == index.document_id
    assert doc.read_xml("<doclang><heading>two</heading></doclang>")
    after = doc.document_index()
    assert after.revision > next_index.revision and after.at(H).text == "two"
    other = DoclangDocument(xml)
    assert other.document_index().document_id != index.document_id
    direct = other.iter_elements()
    del other, doc
    assert list(old) == list(direct) and index.at(H) == row and next_index.at(H).has_level
    with pytest.raises(AttributeError):
        setattr(row, "tag", "changed")


def test_threads():
    xml = (
        "<doclang><text><thread thread_id='13'/>A</text><page_break/><text>B</text>"
        "<text><thread thread_id='13'/>C</text><list><ldiv/><thread thread_id='5'/>one<ldiv/><thread thread_id='5'/>two</list></doclang>"
    )
    index = DoclangDocument(xml).document_index()
    first, second = index.threads()
    assert index.thread_at("text", 13) == first and first.consistent
    assert first.host == "text" and first.text == "A\nC" and first.thread_id == 13
    assert (first.first_page, first.last_page) == (1, 2)
    assert [(f.xpath, f.page, f.is_virtual) for f in first.fragments] == [
        (ROOT + "/text[1]", 1, False),
        (ROOT + "/text[3]", 2, False),
    ]
    assert all(index.at(f.xpath).order == f.order for f in first.fragments)
    assert second.host == "list-item" and second.text == "one\ntwo" and second.fragments[1].is_virtual
    with pytest.raises(IndexError):
        index.thread_at("picture", 13)
    bad = DoclangDocument(xml.replace("thread_id='5'", "thread_id='13'")).document_index()
    assert not bad.complete and "mixes host types" in bad.diagnostics[0]
    assert all(not thread.consistent for thread in bad.threads())


@pytest.mark.parametrize("version", ["0.7", "0.8", "0.9", "0.10", "0.11", "0.12"])
def test_outline_and_toc(version):
    doc = DoclangXDocument(
        f"<doclang version='{version}'><head><title>Book</title></head><heading>One</heading>"
        "<group><heading level='3'>Hi <bold>two</bold></heading></group><heading><layer value='furniture'/>Skip</heading>"
        "<field_region><field_heading level='2'>Scope</field_heading></field_region><page_break/>"
        "<table><caption>A</caption><caption>B</caption><fcel/><caption>C</caption>cell 1<fcel/>cell 2<nl/></table>"
        "<picture><caption>Diagram</caption></picture></doclang>"
    )
    index = doc.document_index()
    headings = doc.headings()
    assert headings == index.headings() and len(headings) == 3
    assert headings[0].tag == "title" and headings[0].label == "Book"
    nested = headings[2]
    assert nested.level == 3 and nested.has_level and nested.depth == 2 and nested.parent_xpath == H
    assert nested.label == "Hi two" and nested.page == 1 and nested.xpath == ROOT + "/group[1]/heading[1]"
    assert headings[1].target == "#%2Fdoclang%5B1%5D%2Fheading%5B1%5D"
    assert len(list(index.iter_elements(kind="cell"))) == 2
    assert [e.label for e in doc.headings(with_fields=True, with_furniture=True)] == [
        "Book",
        "One",
        "Hi two",
        "Skip",
        "Scope",
    ]
    assert doc.get(TOC) is None
    assert doc.create_toc(with_tables=True, with_pictures=True)
    toc = doc.get(TOC)
    assert toc is not None and str(toc.version()) == version
    expected = doc.headings(with_tables=True, with_pictures=True)
    assert expected == index.headings(with_tables=True, with_pictures=True)
    assert [e.label for e in expected] == ["Book", "One", "Hi two", "A\nB", "Diagram"]
    assert [node[0].attrib["uri"] for node in ET.fromstring(toc.xml())] == [entry.target for entry in expected]
    assert [entry.label for entry in toc.headings()] == [entry.label for entry in expected]
    assert not doc.create_toc()
    doc.set_heading_level(H, 4)
    assert doc.sidecars_stale() and doc.create_toc(force=True) and not doc.sidecars_stale()
    assert doc.headings()[1].target == headings[1].target and doc.headings()[1].level == 4


def test_nested_outline():
    doc = DoclangXDocument((HERE / "outline.dclg").read_text(encoding="utf-8"))
    assert doc.validate().ok()
    index = doc.document_index()
    body = doc.headings()
    assert index.headings() == body
    assert [(h.label, h.level, h.depth, h.parent_xpath) for h in body] == [
        ("A", 2, 1, ""),
        ("B", 3, 2, H),
        ("C", 4, 3, ROOT + "/heading[2]"),
        ("D", 3, 2, H),
    ]
    assert body[-1].page == 2
    all_entries = doc.headings(with_nested=True)
    assert all_entries == index.headings(with_nested=True)
    assert [h.label for h in all_entries[1:5]] == ["Inside picture", "Inside cell", "Inside list", "Inside text"]
    assert all((h.level, h.depth, h.parent_xpath) == (1, 2, H) for h in all_entries[1:5])
    assert all_entries[:1] + all_entries[5:] == body
    assert [h.label for h in doc.headings(with_tables=True, with_pictures=True)] == [
        "A",
        "Sketch",
        "Table",
        "B",
        "C",
        "D",
    ]
    assert doc.create_toc()
    default = doc.get(TOC)
    assert [(h.label, h.level) for h in default.headings()] == [(h.label, h.level) for h in body]
    assert not doc.create_toc(with_nested=True)
    assert doc.get(TOC).xml() == default.xml()
    assert doc.create_toc(True, True, True, with_nested=True)
    selected = doc.headings(with_tables=True, with_pictures=True, with_nested=True)
    assert selected == index.headings(with_tables=True, with_pictures=True, with_nested=True)
    copy = DoclangXDocument()
    assert copy.read_bytes(doc.write_bytes())
    toc = copy.get(TOC)
    assert [n[0].attrib["uri"] for n in ET.fromstring(toc.xml())] == [h.target for h in selected]
    assert [(h.label, h.level, h.depth) for h in toc.headings()] == [(h.label, h.depth, h.depth) for h in selected]
    assert copy.headings() == body
    doc.delete(ROOT + "/picture[1]")
    assert doc.sidecars_stale()
    assert index.headings(with_nested=True) == all_entries
    assert doc.create_toc(force=True)
    assert not doc.sidecars_stale()


@pytest.mark.parametrize("version", ["0.11", "0.12"])
def test_nested_heading_scope(version):
    doc = DoclangXDocument(
        f'<doclang version="{version}"><picture><heading>First</heading></picture>'
        '<heading level="2">A</heading><picture><heading level="1">Inside</heading></picture>'
        '<heading level="3">B</heading><field_region><field_heading>Form</field_heading></field_region>'
        '<picture><heading><layer value="furniture"/>Mark</heading></picture></doclang>'
    )
    for source in (doc, doc.document_index()):
        body = source.headings()
        assert [h.label for h in body] == ["A", "B"]
        assert body[1].parent_xpath == H
        entries = source.headings(with_nested=True)
        assert [h.label for h in entries] == ["First", "A", "Inside", "B"]
        assert not entries[0].parent_xpath and entries[0].depth == 1
        assert entries[1] == body[0] and entries[3] == body[1]
        assert [h.label for h in source.headings(with_fields=True, with_furniture=True)] == ["A", "B", "Form"]
        assert [h.label for h in source.headings(with_nested=True, with_fields=True, with_furniture=True)] == [
            "First",
            "A",
            "Inside",
            "B",
            "Form",
            "Mark",
        ]


def test_curated_links():
    doc = DoclangXDocument("<doclang><heading>A</heading><heading>B</heading></doclang>")
    first, second = doc.headings()
    custom = f'<doclang><!--curated--><heading><href uri="{second.target}"/>B</heading><heading><href uri="{first.target}"/>A</heading></doclang>'
    assert doc.set(TOC, DoclangDocument(custom))
    for uri in (
        "",
        "/doclang[1]",
        "#/doclang[1]",
        "#%ZZ",
        "#%2Fheading%5B1%5D",
        "#%2Fdoclang%5B1%5D%2Ftext%28%29%5B1%5D",
    ):
        assert not doc.set(TOC, DoclangDocument(custom.replace(second.target, uri)))
    assert not doc.create_toc()
    assert doc.get(TOC).xml() == custom

"""Head boundaries, byte preservation and atomicity on the installed SDK."""

import random
from xml.etree import ElementTree as ET

import pytest

from doclang import Description, DoclangDocument, DoclangXDocument, HeadingLevel, Label, canonical_path

ROOT = "/doclang[1]"
H = ROOT + "/heading[1]"
P = ROOT + "/picture[1]"
NS = "https://www.doclang.ai/ns/v0"


def test_exact_batch():
    prefix = '\ufeff<?xml version="1.0" encoding="utf-8"?>\r\n' + f"<d:doclang xmlns:d='{NS}' version='0.12'>\r\n"
    heading = "<d:heading level  = '1'><!-- > --><d:bold>É &amp; A</d:bold><?keep a?><![CDATA[ & B]]></d:heading>"
    pic = "<d:picture class='chart'><d:caption>One</d:caption>\r\n<d:caption>Two</d:caption>"
    tail = "<d:summary>S</d:summary><d:src uri='a>b?c=&amp;d'/><d:tabular/></d:picture>\r\n</d:doclang>"
    original = prefix + heading + pic + tail
    doc = DoclangDocument(original)
    assert doc.xml() == original
    assert doc.heading_level(H) == 1 and doc.element_head(H)["has_level"]
    assert doc.element_head(P) == dict(
        heading_level=None,
        has_level=False,
        description=None,
        label="undefined",
        has_label=False,
        thread_id=None,
        content_layer="body",
        has_layer=False,
        source_uri="a>b?c=&d",
    )
    revision = doc.revision()
    old = doc.node_at(H)
    cursor = doc.iterate_items()
    batch = [HeadingLevel(H, 3), Description(P, "A & B"), Label("/d:doclang/d:picture[1]", "site:chart")]
    assert (batch[0].xpath, batch[0].property, batch[0].value) == (H, "heading_level", "3")
    result = doc.apply_edits(batch, expected_revision=revision, keep_inverse=True)
    assert result.revision_before == revision and result.revision_after == doc.revision() == revision + 1
    assert result.has_inverse and not result.annotations_stale and not result.sidecars_stale
    assert result.changes == [
        {"xpath": H, "property": "heading_level", "before": "1", "after": "3"},
        {"xpath": P, "property": "description", "before": None, "after": "A & B"},
        {"xpath": P, "property": "label", "before": None, "after": "site:chart"},
    ]
    assert doc.xml() == (
        prefix
        + heading.replace("'1'", "'3'")
        + pic.replace("chart'>", """chart'><d:label value="site:chart"/>""")
        + "<d:description>A &amp; B</d:description>"
        + tail
    )
    assert doc.at(xpath=H, mode="text") == "É & A & B"
    assert doc.description(P) == "A & B" and doc.label(P) == "site:chart" and doc.has_label(P)
    assert doc.source_uri(P) == "a>b?c=&d" and 'level="1"' in old.to_xml()
    with pytest.raises(RuntimeError):
        next(cursor)
    same = doc.apply_edits(batch, keep_inverse=True)
    assert not same.changes and not same.has_inverse and doc.revision() == revision + 1
    with pytest.raises(ValueError, match="inverse"):
        doc.undo(same)
    with pytest.raises(ValueError, match="stale"):
        doc.apply_edits(batch, expected_revision=revision)
    other = DoclangDocument(original)
    other.apply_edits(batch)
    with pytest.raises(ValueError, match="different document"):
        other.undo(result)
    doc.undo(result)
    assert doc.xml() == original and doc.revision() == revision + 2
    with pytest.raises(ValueError, match="stale"):
        doc.undo(result)
    result.changes.clear()
    assert len(result.changes) == 3


@pytest.mark.parametrize(
    "name,delimiter,terminator",
    [
        ("table", "<fcel/>", "<nl/>"),
        ("index", "<fcel/>", "<nl/>"),
        ("list", "<ldiv/>", ""),
        ("track", "<bdiv/>", ""),
    ],
)
def test_virtual_heads(name, delimiter, terminator):
    body = (
        delimiter
        + "<label value='a'/><description>First</description>A"
        + delimiter
        + "<description>Second</description>B"
        + terminator
    )
    original = f"<doclang><{name}><!--head-->{body}</{name}></doclang>"
    doc = DoclangDocument(original)
    path = f"{ROOT}/{name}[1]"
    assert doc.description(path) is None and doc.label(path) == "undefined" and not doc.has_label(path)
    doc.apply_edits([Description(path, "Host"), Label(path, "outer")])
    assert doc.description(path) == "Host" and doc.label(path) == "outer"
    assert doc.xml() == original.replace(
        "<!--head-->", '<label value="outer"/><description>Host</description><!--head-->'
    )
    doc.apply_edits([Label(path, None), Description(path, None)])
    assert doc.xml() == original


@pytest.mark.parametrize("text", ["", " ", "  A  B\n", "x\ty", "a\r\nb", "x &lt; < \"' ]]>", "É 🚀 e\u0301\xa0", "\r"])
def test_value_round_trip(text):
    original = f"<d:doclang xmlns:d='{NS}' version='0.12'><d:picture /></d:doclang>"
    doc = DoclangDocument(original)
    result = doc.apply_edits([Description(P, text), Label(P, text)], keep_inverse=True)
    assert doc.description(P) == text and doc.label(P) == text and doc.has_label(P)
    assert doc.validate().ok(), doc.validate().first_error()
    assert doc.xml().index("<d:label") < doc.xml().index("<d:description")
    restored = DoclangDocument(doc.xml())
    assert restored.description(P) == text and restored.label(P) == text
    restored.set_label(P, None)
    restored.set_description(P, None)
    assert restored.description(P) is None and restored.label(P) == "undefined" and not restored.has_label(P)
    doc.undo(result)
    assert doc.xml() == original


def test_head_defaults_and_scope():
    doc = DoclangDocument(
        "<doclang><heading/><field_region><group><field_heading/></group></field_region>"
        "<picture><label/><thread thread_id='3'/><layer value='furniture'/><src uri='p'/><tabular/></picture></doclang>"
    )
    field = ROOT + "/field_region[1]/group[1]/field_heading[1]"
    assert doc.heading_level(H) == doc.heading_level(field) == 1 and not doc.element_head(H)["has_level"]
    assert doc.thread_id(P) == 3 and doc.content_layer(P) == "furniture" and doc.source_uri(P) == "p"
    assert doc.has_label(P) and doc.label(P) == "undefined"
    rev = doc.revision()
    doc.apply_edits([HeadingLevel(H, 4), Label(H, "title"), Description(H, ""), HeadingLevel(field, 2)])
    assert doc.revision() == rev + 1 and doc.heading_level(field) == 2 and doc.heading_level(H) == 4
    doc.set_heading_level(field, 5)
    assert doc.heading_level(field) == 5
    with pytest.raises(ValueError):
        doc.heading_level(P)
    with pytest.raises(ValueError):
        DoclangDocument("<doclang><field_heading/></doclang>").set_heading_level(ROOT + "/field_heading[1]", 2)
    with pytest.raises(ValueError):
        doc.set_description(P + "/tabular[1]", "wrong")
    with pytest.raises(ValueError):
        DoclangDocument("<doclang version='0.7'><track/></doclang>").set_label(ROOT + "/track[1]", "wrong")


def test_label_preserves_chart_data():
    original = "<doclang><picture class='chart'><label value='a' /><src uri='p'/><tabular><fcel/>1<nl/></tabular></picture></doclang>"
    doc = DoclangDocument(original)
    doc.set_label(P, "custom'")
    assert doc.xml() == original.replace("value='a'", "value='custom&apos;'")
    doc.set_label(P, None)
    assert doc.xml() == original.replace("<label value='a' />", "")


@pytest.mark.parametrize(
    "path",
    [
        "",
        "/",
        "/doclang",
        "/doclang[0]",
        "/doclang[2]",
        "/doclang[1]//picture[1]",
        "/d:doclang/d:picture[0]",
        "/d:doclang/d:picture[+1]",
        "/doclang[1]/picture[1]/",
        "/d:doclang/d:picture[18446744073709551616]",
        "/d:doclang/picture[1]",
        "/x:doclang/x:picture[1]",
        "/doclang[1]/text()[1]",
        "/doclang[1]/unknown[1]",
        "/d:doclang/d:picture[@class='chart']",
    ],
)
def test_reject_path(path):
    with pytest.raises(ValueError):
        canonical_path(path)


def test_docling_paths():
    assert canonical_path("/d:doclang/d:picture[03]") == ROOT + "/picture[3]"
    assert canonical_path("/d:doclang[1]/d:picture[1]") == canonical_path(P) == P
    doc = DoclangXDocument("<doclang><picture/></doclang>")
    doc.append_property(dict(type="figure", label="custom", confidence=1.0, xpath="/d:doclang/d:picture[1]"))
    restored = DoclangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert restored.properties()[0]["xpath"] == P


@pytest.mark.parametrize(
    "bad",
    [
        Label("/d:doclang/d:picture[1]", "dup"),
        Description(P, "invalid\x00"),
        Description(P, "\x01"),
        Description(P, "\uffff"),
        HeadingLevel(P, 1),
        HeadingLevel(H, 0),
        Label(ROOT + "/text[8]", "absent"),
    ],
)
def test_review_and_atomicity(bad):
    original = "<doclang><heading>Top</heading><picture/></doclang>"
    doc = DoclangXDocument(original)
    doc.append_property(dict(type="figure", label="custom", confidence=1.0, xpath=P))
    assert doc.create_toc()
    rev = doc.revision()
    cursor = doc.iterate_items()
    with pytest.raises((ValueError, IndexError)) as error:
        doc.apply_edits([Label(P, "new"), bad])
    assert "edit 1 at " + bad.xpath in str(error.value)
    assert not doc.annotations_stale() and not doc.sidecars_stale() and doc.xml() == original
    assert not doc.apply_edits([]).changes and doc.revision() == rev and next(cursor)
    report = doc.apply_edits([Label(P, "new")], keep_inverse=True)
    assert report.annotations_stale and report.sidecars_stale
    with pytest.raises(ValueError):
        doc.write_updated_bytes()
    doc.undo(report)
    assert doc.xml() == original and doc.annotations_stale() and doc.sidecars_stale()


def test_patch_rejects_ambiguous_heads():
    doc = DoclangDocument("<doclang><picture><label/><label/></picture></doclang>")
    with pytest.raises(ValueError, match="ambiguous"):
        doc.set_label(P, None)
    xml = '<?xml version="1.0" encoding="iso-8859-1"?><doclang><picture/></doclang>'
    doc = DoclangDocument(xml)
    with pytest.raises(ValueError, match="UTF-8"):
        doc.set_label(P, "new")
    assert doc.xml() == xml
    result = doc.apply_edits([Label(P, "new")], exact=False, keep_inverse=True)
    assert doc.label(P) == "new" and "UTF-8" in doc.xml()
    doc.undo(result)
    assert doc.xml() == xml


def test_chunk_independent_reading():
    randomizer = random.Random(5781)
    raw = " \t A B   C \nD\r\n É & 🚀\xa0E  "
    for _ in range(80):
        # XML CRLF is a single line end when together and collapses to one space when split.
        parts = []
        remaining = raw
        while remaining:
            stop = randomizer.randint(1, 5)
            chunk, remaining = remaining[:stop], remaining[stop:]
            value = chunk.replace("&", "&amp;") if randomizer.getrandbits(1) else "<![CDATA[" + chunk + "]]>"
            parts.append(randomizer.choice(["{}", "<bold>{}</bold>", "<italic>{}</italic>"]).format(value))
        xml = "<doclang><heading>" + "".join(parts) + "</heading></doclang>"
        ET.fromstring(xml)
        doc = DoclangDocument(xml)
        report = doc.apply_edits([HeadingLevel(H, 2), Label(H, "third_party")], keep_inverse=True)
        assert doc.at(xpath=H, mode="text") == "A B C D É & 🚀\xa0E"
        doc.undo(report)
        assert doc.xml() == xml

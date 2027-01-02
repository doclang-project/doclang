"""Corner order, coordinate scales and transactional geometry edits."""

from math import cos, radians, sin
from pathlib import Path

import pytest

from doclang import DoclangDocument, DoclangTextNode, DoclangXDocument, Quad

ROOT = "/doclang[1]"
T = ROOT + "/text[1]"
BOX = ROOT + "/text[2]"
PLAIN = ROOT + "/text[3]"
XML = (Path(__file__).parent / "conformance/quad.dclg").read_text(encoding="utf-8")
ROTATED = ((42, 10), (50, 18), (32, 36), (24, 28))
OFF_PAGE = ((110, 210), (-2, 210), (-2, 1), (110, 1))


def test_quad_round_trip():
    doc = DoclangDocument(XML)
    assert doc.validate().ok()
    assert doc.quad(xpath=T) == doc.quad("/d:doclang/d:text[1]") == ROTATED
    assert doc.bounding_box(T) == ((24, 10), (50, 36))
    assert doc.quad(BOX) is None and doc.quad(PLAIN) is None
    assert [doc.quad(path) for path, *_ in doc.iterate_items()] == [None, ROTATED, None, None]
    old = doc.document_index()
    rev = doc.revision()
    doc.set_quad(T, ROTATED)
    doc.set_quad(BOX, None)
    doc.set_quad(PLAIN, None)
    assert doc.xml() == XML and doc.revision() == rev
    doc.set_quad(xpath=BOX, points=ROTATED)
    assert old.at(BOX).locations == [1, 2, 3, 4]
    assert doc.quad(BOX) == ROTATED and doc.revision() == rev + 1
    assert doc.document_index().at(BOX).resolutions == [100, 200] * 4
    doc.set_quad(PLAIN, OFF_PAGE)
    assert doc.quad(PLAIN) == OFF_PAGE and doc.bounding_box(PLAIN) == ((-2, 1), (110, 210))
    texts = [(item["text"], bbox) for _, item, _, bbox in doc.iterate_items() if item["name"] == "text"]
    assert texts == [("Rotated", [24, 10, 50, 36]), ("Box", [24, 10, 50, 36]), ("Plain", [-2, 1, 110, 210])]
    assert doc.validate().ok()
    copy = DoclangDocument(doc.xml())
    assert copy.quad(PLAIN) == OFF_PAGE
    copy.set_quad(PLAIN, None)
    assert copy.quad(PLAIN) is None and copy.bounding_box(PLAIN) is None
    assert copy.at(xpath=PLAIN) == "Plain" and copy.validate().ok()


def test_quad_normalizes_each_coordinate_and_keeps_resolutions():
    doc = DoclangDocument(XML)
    # In raw coordinates the top edge runs from right to left. Normalized
    # against the per-coordinate scales, the four corners form a rectangle.
    points = ((100, 10), (80, 10), (80, 80), (10, 80))
    scales = ((1000, 100), (100, 100), (100, 100), (100, 100))
    doc.set_quad(PLAIN, points, resolutions=scales)
    assert doc.quad(PLAIN) == points and doc.validate().ok()
    assert doc.bounding_box(PLAIN) == ((10, 10), (80, 80))
    moved = ((120, 10), (80, 10), (80, 80), (10, 80))
    doc.set_quad(PLAIN, moved)
    assert doc.quad(PLAIN) == moved and doc.validate().ok()
    assert doc.document_index().at(PLAIN).resolutions == [1000, 100] + [100] * 6
    original = doc.xml()
    with pytest.raises(ValueError, match="convex"):
        doc.set_quad(PLAIN, moved, resolutions=((100, 100),) * 4)
    assert doc.xml() == original
    doc.set_quad(PLAIN, moved, resolutions=((600, 200), (100, 200), (100, 200), (100, 200)))
    assert doc.quad(PLAIN) == moved
    assert doc.document_index().at(PLAIN).resolutions == [600, 200] + [100, 200] * 3


def test_quad_keeps_integer_precision_and_order_after_node_edits() -> None:
    doc = DoclangDocument.empty()
    path = doc.append_child(ROOT, DoclangTextNode("New"))
    # A corner outside the page with an odd coordinate beyond binary64 precision.
    x = (1 << 53) + 1
    wide: Quad = ((-x, -3), (x, 2), (x, 7), (-x, 8))
    doc.set_quad(path, wide)
    assert doc.quad(path) == wide
    node = doc.node_at(path)
    node.set_text("Changed")
    doc.replace(path, node)
    assert doc.at(xpath=path) == "Changed" and doc.quad(path) == wide
    doc.set_quad(path, ROTATED)
    assert doc.quad(path) == ROTATED and doc.validate().ok()


def test_quad_preserves_reading_order_at_every_rotation():
    doc = DoclangDocument(XML)
    factors = ((1, 2), (3, 1), (1, 3), (2, 1))
    scales = tuple((100 * x, 200 * y) for x, y in factors)
    for angle in range(360):
        c, s = cos(radians(angle)), sin(radians(angle))
        points = [
            (round(50 + x * c - y * s), round(100 + x * s + y * c))
            for x, y in ((-65, -10), (65, -10), (65, 10), (-65, 10))
        ]
        raw = tuple((x * a, y * b) for (x, y), (a, b) in zip(points, factors, strict=True))
        doc.set_quad(PLAIN, raw, resolutions=scales)
        assert doc.quad(PLAIN) == raw
        xs, ys = zip(*points, strict=True)
        assert doc.bounding_box(PLAIN) == ((min(xs), min(ys)), (max(xs), max(ys)))
        assert DoclangDocument(doc.xml()).quad(PLAIN) == raw
        before = doc.revision()
        with pytest.raises(ValueError, match="convex"):
            doc.set_quad(PLAIN, raw[::-1], resolutions=scales[::-1])
        assert doc.revision() == before and doc.quad(PLAIN) == raw


def test_quad_non_utf8_read_and_exact_edit():
    data = ('<?xml version="1.0" encoding="UTF-16"?>' + XML).encode("utf-16")
    doc = DoclangDocument()
    assert doc.read_xml_bytes(data) and doc.quad(T) == ROTATED
    rev = doc.revision()
    with pytest.raises(ValueError, match="UTF-8"):
        doc.set_quad(T, OFF_PAGE)
    assert doc.revision() == rev and doc.xml_bytes() == data


def test_quad_malformed_input_reports_a_geometry_error():
    for bad in ("1.5", "++2", "+-1", "999999999999999999999", "NaN", ""):
        xml = XML.replace('value="42"', f'value="{bad}"')
        doc = DoclangDocument(xml)
        with pytest.raises(ValueError, match="integer"):
            doc.quad(T)
        assert doc.xml() == xml
    malformed = DoclangDocument(XML.replace('value="42"', 'value="42" resolution="0"'))
    with pytest.raises(ValueError, match="resolution"):
        malformed.quad(T)
    crossed = DoclangDocument(XML.replace('value="42"', 'value="99"'))
    with pytest.raises(ValueError, match="convex"):
        crossed.quad(T)


def test_quad_edits_only_the_location_block():
    start = """<d:doclang xmlns:d="https://www.doclang.ai/ns/v0" version='0.12'>
  <d:text><d:label value='rotated'/><d:layer value='body'/>"""
    end = """<!-- here --><d:caption>Cap</d:caption><d:description>Note</d:description>A &amp; B</d:text>
  <d:picture />
</d:doclang>"""
    doc = DoclangDocument(start + end)
    doc.set_quad(T, ROTATED)
    assert doc.xml().startswith(start + "<d:location ") and doc.xml().endswith(end)
    assert doc.validate().ok()
    doc.set_quad(T, None)
    assert doc.xml() == start + end
    picture = ROOT + "/picture[1]"
    doc.set_quad(picture, OFF_PAGE)
    assert doc.quad(picture) == OFF_PAGE and doc.validate().ok()
    xml = XML.replace('value="42"', "value=' +0042 '").replace(
        '<location value="10"/>', '<!--keep--><location value="10"/><?keep me?>'
    )
    doc = DoclangDocument(xml)
    assert doc.quad(T) == ROTATED
    doc.set_quad(T, ROTATED)
    assert doc.xml() == xml
    doc.set_quad(T, OFF_PAGE)
    assert "<!--keep-->" in doc.xml() and "<?keep me?>" in doc.xml()
    doc.set_quad(T, None)
    assert "<!--keep-->" in doc.xml() and "<?keep me?>" in doc.xml()


@pytest.mark.parametrize(
    "bad",
    [
        ((1, 1), (1, 2), (2, 2), (2, 1)),  # counterclockwise
        ((1, 1), (2, 2), (1, 2), (2, 1)),  # crossed
        ((1, 1), (2, 1), (3, 1), (1, 2)),  # collinear
        ((1, 1), (2, 1), (2, 1), (1, 2)),  # repeated
        ((1, 1), (5, 1), (2, 2), (1, 5)),  # concave
    ],
)
def test_invalid_quad_is_atomic(bad):
    doc = DoclangDocument(XML)
    rev = doc.revision()
    with pytest.raises(ValueError, match="convex"):
        doc.set_quad(T, bad)
    assert doc.xml() == XML and doc.revision() == rev and doc.quad(T) == ROTATED


def test_quad_rejects_invalid_input():
    doc = DoclangDocument(XML)
    for scale in (0, -1):
        with pytest.raises(ValueError):
            doc.set_quad(T, ROTATED, resolutions=((100, 200), (100, scale), (100, 200), (100, 200)))
    with pytest.raises(ValueError):
        doc.set_quad(T, None, resolutions=ROTATED)
    with pytest.raises(IndexError):
        doc.set_quad(ROOT + "/text[4]", ROTATED)
    with pytest.raises(ValueError):
        doc.set_quad(ROOT, ROTATED)
    for bad in ([], [1, 2, 3, 4], [(1, 2)] * 3, [(1, 2)] * 5, [(1.2, 3)] * 4, [(2**70, 3)] * 4):
        with pytest.raises(TypeError):
            doc.set_quad(T, bad)
    assert doc.xml() == XML
    for xml in (
        '<doclang version="0.11"><text>X</text></doclang>',
        '<doclang><text><location value="1"/>X</text></doclang>',
        "<doclang><text><layer/><label/>X</text></doclang>",
        '<doclang><head><default_resolution width="0"/></head><text>X</text></doclang>',
    ):
        doc = DoclangDocument(xml)
        with pytest.raises(ValueError):
            doc.set_quad(T, ROTATED)
        assert doc.xml() == xml


def test_quad_dclx_review_and_snapshot():
    doc = DoclangXDocument('<doclang version="0.12"><heading>Title</heading><text>Body</text></doclang>')
    doc.append_property(dict(type="tag", label="custom", confidence=1.0, xpath=T))
    assert doc.create_toc()
    rev, before, live = doc.revision(), doc.document_index(), doc.iter_elements()
    with pytest.raises(ValueError):
        doc.set_quad(T, ((1, 2),) * 4)
    doc.set_quad(T, None)
    assert doc.revision() == rev and next(live).tag == "doclang"
    assert not doc.annotations_stale() and not doc.sidecars_stale()
    doc.set_quad(T, ROTATED)
    assert doc.revision() == rev + 1 and before.at(T).locations == []
    assert doc.document_index().at(T).locations == [42, 10, 50, 18, 32, 36, 24, 28]
    with pytest.raises(RuntimeError, match="changed"):
        next(live)
    assert doc.annotations_stale() and doc.sidecars_stale()
    with pytest.raises(ValueError):
        doc.write_updated_bytes()
    copy = DoclangXDocument()
    assert copy.read_bytes(doc.write_updated_bytes(allow_stale_annotations=True, allow_stale_sidecars=True))
    assert copy.quad(T) == ROTATED and copy.bounding_box(T) == ((24, 10), (50, 36))

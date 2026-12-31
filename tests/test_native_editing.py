"""Authoring and editing behavior of the native DocLang API."""

from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile

import pytest

from doclang import (
    DoclangDocument,
    DoclangFieldItemNode,
    DoclangFootnoteNode,
    DoclangFormulaNode,
    DoclangHeadingNode,
    DoclangListNode,
    DoclangNode,
    DoclangPictureNode,
    DoclangTableNode,
    DoclangTextNode,
    DocLangXDocument,
    InsertionSite,
)


def test_explicit_child_and_sibling_edits_are_live():
    doc = DoclangDocument.empty()
    first = DoclangTextNode("First & second")
    assert doc.append_child("/doclang[1]", first) == "/doclang[1]/text[1]"
    assert doc.insert_after("/doclang[1]/text[1]", DoclangTextNode("Third")) == ("/doclang[1]/text[2]")
    doc.prepend_child("/doclang[1]", DoclangTextNode("Zero"))
    assert [row["text"] for row in doc] == ["Zero", "First & second", "Third"]
    doc.delete("/doclang[1]/text[2]")
    assert [row["text"] for row in doc] == ["Zero", "Third"]
    assert "First &amp; second" not in doc.xml()
    assert doc.is_valid() == (True, "")
    assert "First &amp; second" in first.to_xml()


@pytest.mark.parametrize("factory", [DoclangTextNode, DoclangHeadingNode, DoclangFootnoteNode, DoclangFormulaNode])
def test_authored_text_survives_literal_edits_and_archive_reload(factory):
    value = " A \t B\n Café\r"
    node = factory(value)
    doc = DoclangDocument.empty()
    path = doc.append_child("/doclang[1]", node)
    assert doc.at(xpath=path, mode="text") == value
    assert doc.validate().ok()
    node.set_text("plain")
    assert "<content>" not in node.to_xml()
    node.set_text(value)
    node.append_text("  End ")
    with pytest.raises(ValueError):
        node.set_text("bad\x01")
    doc.replace(path, node)
    archive = DocLangXDocument(doc.xml())
    for _ in range(2):
        assert archive.read_bytes(archive.write_bytes())
        assert archive.at(xpath=path, mode="text") == value + "  End "
        assert archive.validate_archive().ok()


def test_literal_text_and_caption_ownership():
    literal = DoclangNode.element("content")
    literal.set_text(" x  y ")
    assert literal.to_xml() == "<content> x  y </content>"
    for tag in ("redaction", "checkbox"):
        target = DoclangNode.element(tag)
        with pytest.raises(ValueError):
            target.append_text(" x  y ")
        assert target.to_xml() == f"<{tag}/>"
    items = DoclangListNode()
    items.append_item_text(" last ")
    items.insert_item_text(0, " A  B\r")
    before = items.to_xml()
    assert "<ldiv/><content> A  B&#13;</content><ldiv/><content> last </content>" in before
    with pytest.raises(ValueError):
        items.insert_item_text(0, "bad\x01")
    assert items.to_xml() == before
    assert items.is_valid()[0]
    table = DoclangTableNode(1, 1)
    table.append_to_cell(0, 0, DoclangNode.from_xml("<caption>Cell</caption>"))
    table.set_caption("  Whole ")
    before = table.to_xml()
    assert "<caption><content>  Whole </content></caption><fcel/><caption>Cell</caption>" in before
    with pytest.raises(ValueError):
        table.set_caption("bad\x01")
    assert table.to_xml() == before
    assert table.is_valid()[0]


@pytest.mark.parametrize(
    ("uri", "expected"),
    [
        ("dir/naïve ?z=q a#fr ag", "dir/na%C3%AFve%20?z=q%20a#fr%20ag"),
        ("dir/a%20b & c%#.png", "dir/a%20b%20&%20c%25#.png"),
        ("http://[::1]/x y#ok", "http://[::1]/x%20y#ok"),
        ("data:image/png;base64,Aa+/=", "data:image/png;base64,Aa+/="),
        ("#/doclang[1]/text[1]", "#/doclang%5B1%5D/text%5B1%5D"),
    ],
)
def test_new_iris_are_encoded_without_rewriting_imported_spelling(uri, expected):
    picture = DoclangPictureNode(uri)
    assert ET.fromstring(picture.to_xml())[0].attrib["uri"] == expected
    for tag in ("href", "src"):
        node = DoclangNode.from_xml(f'<{tag} uri="old spelling"/>')
        assert 'uri="old spelling"' in node.to_xml()
        node.set_attribute("uri", uri)
        before = node.to_xml()
        assert ET.fromstring(before).attrib["uri"] == expected
        for bad in ("https://[broken/path", "http://host:abc/", "bad\x01"):
            with pytest.raises(ValueError):
                node.set_attribute("uri", bad)
        for name in ("1name", "a:b:c", 'name="bad"'):
            with pytest.raises(ValueError):
                node.set_attribute(name, "bad")
            with pytest.raises(ValueError):
                DoclangNode.element(name)
        assert node.to_xml() == before


def test_empty_parent_and_failed_edits():
    parent = DoclangNode.element("group")
    parent.append_child(DoclangTextNode("A"))
    parent.prepend_child(DoclangTextNode("B"))
    assert parent.to_xml().index("B") < parent.to_xml().index("A")
    doc = DoclangDocument.empty()
    before = doc.xml()
    with pytest.raises((ValueError, IndexError)):
        doc.insert_before("/doclang[1]", parent)
    with pytest.raises((ValueError, IndexError)):
        doc.delete("/doclang[1]")
    assert doc.xml() == before
    assert not hasattr(DoclangNode.element("text"), "is_valid")


def test_detached_nodes_are_copied_and_iterators_reject_edits():
    node = DoclangTextNode("original")
    first = DoclangDocument.empty()
    second = DoclangDocument.empty()
    first.append_child("/doclang[1]", node)
    second.append_child("/doclang[1]", node)
    node.append_text(" detached")
    assert first.at(xpath="/doclang[1]/text[1]") == "original"
    assert second.at(xpath="/doclang[1]/text[1]") == "original"
    iterator = iter(first)
    first.append_child("/doclang[1]", DoclangTextNode("next"))
    with pytest.raises(RuntimeError, match="changed during iteration"):
        next(iterator)


def test_replace_detached_element():
    doc = DoclangDocument.empty()
    path = doc.append_child("/doclang[1]", DoclangHeadingNode("First", 1))
    original = doc.xml()
    cursor = iter(doc)
    node = doc.node_at(xpath=path)
    node.set_attribute("level", "2")
    node.set_text("Costs < 5 & café")
    site = InsertionSite.replace(xpath=path)
    assert node.validate_in(doc, site).ok()
    assert node.is_valid_in(doc, site) == (True, "")
    node.set_attribute("unsupported", "yes")
    assert not node.validate_in(doc, site).ok()
    node.remove_attribute("unsupported")
    assert doc.xml() == original
    assert doc.replace(xpath=path, node=node) == path
    with pytest.raises(RuntimeError, match="changed during iteration"):
        next(cursor)
    node.set_text("Detached")
    assert doc.at(xpath=path) == "Costs < 5 & café"
    assert 'level="2"' in doc.at(xpath=path, mode="doclang")
    assert DoclangDocument(doc.xml()).at(xpath=path) == "Costs < 5 & café"


def test_replace_nested_element_keeps_position_and_reindexes_siblings():
    doc = DoclangDocument(
        '<doclang><group><text>before</text><heading level="1">Read <bold>this</bold>!</heading>'
        '<text>after</text><heading level="1">Next</heading></group></doclang>'
    )
    group = "/doclang[1]/group[1]"
    path = group + "/heading[1]"
    heading = doc.node_at(path)
    heading.set_attribute("level", "3")
    original = heading.to_xml()
    with pytest.raises(ValueError, match="inline"):
        heading.set_text("would lose formatting")
    assert heading.to_xml() == original
    assert doc.replace(path, heading) == path
    assert '<heading level="3">Read <bold>this</bold>!</heading>' in doc.xml()
    assert doc.replace(path, DoclangTextNode("instead")) == group + "/text[2]"
    assert [doc.at(xpath=f"{group}/text[{i}]") for i in (1, 2, 3)] == ["before", "instead", "after"]
    assert doc.at(xpath=path) == "Next"


def test_set_text_preserves_metadata_and_replaces_all_character_data():
    node = DoclangNode.from_xml('<text class="note"><label>id</label>A<![CDATA[B]]>C</text>')
    node.set_text("new & improved")
    assert 'class="note"' in node.to_xml()
    assert "<label>id</label>new &amp; improved</text>" in node.to_xml()
    node.set_text("")
    assert "<label>id</label>" in node.to_xml()
    assert "improved" not in node.to_xml()
    with pytest.raises(ValueError):
        node.set_text("a\0b")
    with pytest.raises(ValueError, match="structural"):
        DoclangNode.from_xml("<group><text>child</text></group>").set_text("x")


def test_failed_replacements_preserve_cursor_and_xml():
    doc = DoclangDocument.empty()
    path = doc.append_child("/doclang[1]", DoclangTextNode("first"))
    original = doc.xml()
    cursor = iter(doc)
    node = DoclangTextNode("replacement")
    for target in ("/doclang[1]", path + "/text()[1]", "/doclang[1]/text[2]", "bad"):
        with pytest.raises((ValueError, IndexError)):
            doc.node_at(target)
        with pytest.raises((ValueError, IndexError)):
            doc.replace(target, node)
        assert not node.validate_in(doc, InsertionSite.replace(target)).ok()
    assert doc.xml() == original
    assert next(cursor)["text"] == "first"


def test_document_setters_keep_heading_and_picture_content():
    doc = DoclangDocument.empty()
    h = doc.append_child("/doclang[1]", DoclangNode.from_xml('<heading level="1">See <bold>this</bold></heading>'))
    p = doc.append_child(
        "/doclang[1]",
        DoclangNode.from_xml(
            "<picture><caption>Chart</caption><summary>Summary</summary><custom/>"
            '<src uri="plot.svg"/><text>Visible</text></picture>'
        ),
    )
    before = doc.at(xpath=h, mode="doclang")
    doc.set_heading_level(xpath=h, level=3)
    doc.set_description(xpath=p, text="Sales & costs")
    doc.set_picture_classification(xpath=p, picture_class="chart", label="bar_chart")
    doc.set_picture_classification(p, "chart")  # Preserve the subclass.
    table = DoclangTableNode(1, 1)
    table.set_cell(0, 0, DoclangTextNode("42"))
    doc.set_picture_tabular(xpath=p, table=table)
    table.clear_cell(0, 0)
    assert doc.validate().ok()
    assert 'level="1"' in before
    assert doc.at(xpath=h, mode="doclang") == before.replace('level="1"', 'level="3"')
    picture = ET.fromstring(doc.at(xpath=p, mode="doclang"))
    assert [c.tag for c in picture] == [
        "label",
        "caption",
        "description",
        "summary",
        "custom",
        "src",
        "tabular",
        "text",
    ]
    assert picture[0].get("value") == "bar_chart"
    assert picture[2].text == "Sales & costs"
    assert picture[5].get("uri") == "plot.svg" and "42" in "".join(picture[6].itertext())
    assert picture[7].text == "Visible"
    doc.set_picture_tabular(p, None)
    doc.set_picture_classification(p, "undefined", "photograph")
    assert 'value="photograph"' in doc.xml()
    doc.set_picture_classification(p, "undefined", "")
    doc.set_description(p, None)
    assert all(tag not in doc.xml() for tag in ("<tabular", "<description", "<label"))
    assert doc.validate().ok()


def test_description_stops_at_cell_or_item_metadata():
    doc = DoclangDocument.empty()
    table = doc.append_child(
        "/doclang[1]",
        DoclangNode.from_xml(
            "<table>\n  <caption>Title</caption>\n  <summary>Totals</summary>\n"
            "  <fcel/><description>Cell</description>First<nl/></table>"
        ),
    )
    items = doc.append_child(
        "/doclang[1]", DoclangNode.from_xml("<list><ldiv/><description>Item</description>One</list>")
    )
    for path, inner in ((table, "Cell"), (items, "Item")):
        doc.set_description(path, "Draft")
        doc.set_description(path, "Reviewed")
        fragment = doc.at(xpath=path, mode="doclang")
        assert [d.text for d in ET.fromstring(fragment).findall("description")] == ["Reviewed", inner]
        doc.set_description(path, None)
        doc.set_description(path, None)
        assert doc.at(xpath=path + "/description[1]", mode="text") == inner
    doc.set_description(table, "Table metadata")
    pic = doc.append_child("/doclang[1]", DoclangPictureNode())
    doc.set_description(pic, "Image metadata")
    doc.set_picture_tabular(pic, doc.node_at(table))
    doc.set_picture_tabular(pic, doc.node_at(table))
    fragment = doc.at(xpath=pic, mode="doclang")
    assert '<picture class="chart">' in fragment
    assert fragment.count("<tabular>") == 1 and fragment.index("Image metadata") < fragment.index("<tabular>")
    assert "Cell" in fragment and "First" in fragment
    assert all(value not in fragment for value in ("Title", "Totals", "Table metadata"))
    assert doc.validate().ok()


def test_description_distinguishes_empty_text_from_removal():
    doc = DoclangDocument.empty()
    path = doc.append_child("/doclang[1]", DoclangTextNode("Body"))
    doc.set_description(path, "")
    assert doc.node_at(path + "/description[1]").name() == "description"
    doc.set_description(path, "Derived <description>")
    assert doc.at(xpath=path + "/description[1]", mode="text") == "Derived <description>"
    doc.set_description(path, None)
    assert doc.at(xpath=path) == "Body"
    assert "<description" not in doc.xml()


def test_detached_picture_keeps_all_metadata_before_src_and_tabular():
    picture = DoclangPictureNode()
    picture.set_caption("Chart")
    picture.append_child(DoclangNode.from_xml("<description>Derived</description>"))
    picture.append_child(DoclangNode.from_xml("<summary>Short</summary>"))
    picture.append_child(DoclangTextNode("Body"))
    picture.set_tabular(DoclangTableNode(1, 1))
    picture.set_src("plot.svg")
    assert picture.is_valid() == (True, "")
    assert [child.tag for child in ET.fromstring(picture.to_xml())] == [
        "caption",
        "description",
        "summary",
        "src",
        "tabular",
        "text",
    ]


def test_list_item_ranges_and_table_grid():
    items = DoclangListNode()
    items.append_item_text("tail")
    items.insert_item(0, DoclangTextNode("head"))
    items.append_to_item(0, DoclangPictureNode("image.png"))
    assert items.item_count() == 2
    assert items.is_valid() == (True, "")
    items.delete_item(0)
    assert items.item_count() == 1
    assert "head" not in items.to_xml()
    assert items.is_valid() == (True, "")

    table = DoclangTableNode(2, 2)
    for text in ("first", "second", "third"):
        table.append_to_cell(0, 0, DoclangTextNode(text))
    table.set_cell(0, 1, DoclangPictureNode("plot.png"))
    table.set_caption("Results")
    assert table.is_valid() == (True, "")
    table.insert_row(1)
    table.insert_column(1)
    assert (table.row_count(), table.column_count()) == (3, 3)
    assert table.is_valid() == (True, "")
    table.delete_row(1)
    table.delete_column(1)
    assert (table.row_count(), table.column_count()) == (2, 2)
    assert table.to_xml().count("<text>") == 3
    assert "<picture>" in table.to_xml()
    assert table.is_valid() == (True, "")
    before = table.to_xml()
    with pytest.raises(IndexError):
        table.insert_column(3)
    assert table.to_xml() == before


def test_picture_tabular_and_validation_scopes():
    table = DoclangTableNode(1, 2)
    table.set_cell(0, 0, DoclangTextNode("value"))
    caption = DoclangNode.element("caption")
    caption.append_text("Cell caption")
    table.append_to_cell(0, 1, caption)
    picture = DoclangPictureNode()
    picture.append_child(DoclangNode.element("label"))
    picture.set_caption("Chart")
    picture.set_src("chart.png")
    picture.set_tabular(table)
    assert picture.is_valid() == (True, "")
    assert "Cell caption" in picture.to_xml()
    assert picture.to_xml().index("<label") < picture.to_xml().index("<src")
    assert picture.to_xml().index("<src") < picture.to_xml().index("<tabular")

    doc = DoclangDocument.empty()
    item = DoclangFieldItemNode()
    assert item.validate_local().scope == "local"
    assert item.is_valid() == (True, "")
    site = InsertionSite.append_child("/doclang[1]")
    assert item.validate_in(doc, site).scope == "contextual"
    assert item.is_valid_in(doc, site)[0] is False
    assert picture.is_valid_in(doc, site) == (True, "")
    assert doc.is_valid() == (True, "")
    doc.append_child("/doclang[1]", picture)
    assert doc.is_valid() == (True, "")


def test_local_xsd_errors_and_contextual_checks_do_not_mutate_inputs():
    node = DoclangTextNode("x")
    node.set_attribute("unsupported", "yes")
    report = node.validate_local()
    assert report.scope == "local"
    assert report.xsd_errors
    assert node.is_valid()[0] is False
    doc = DoclangDocument.empty()
    before = doc.xml()
    node_before = node.to_xml()
    assert node.is_valid_in(doc, InsertionSite.append_child("/doclang[1]"))[0] is False
    assert doc.xml() == before
    assert node.to_xml() == node_before


def test_dclx_write_uses_edited_xml(tmp_path):
    path = tmp_path / "edited.dclx"
    doc = DocLangXDocument()
    assert doc.read_xml(DoclangDocument.empty().xml())
    doc.append_child("/doclang[1]", DoclangTextNode("New text"))
    assert doc.write(str(path))
    with ZipFile(path) as archive:
        assert b"New text" in archive.read("document.xml")


def test_dclx_annotation_paths_require_explicit_review_after_edit(tmp_path):
    source = tmp_path / "source.dclx"
    output = tmp_path / "output.dclx"
    with ZipFile(source, "w", ZIP_DEFLATED) as archive:
        archive.writestr("document.xml", DoclangDocument.empty().xml())
        archive.writestr(
            "annotations/properties.csv",
            "type,xpath,label,confidence\nname,/doclang[1]/text[1],example,1\n",
        )
    doc = DocLangXDocument()
    assert doc.read(str(source))
    doc.append_child("/doclang[1]", DoclangTextNode("New text"))
    assert doc.annotations_stale()
    assert not doc.write(str(output))
    assert "annotation XPath" in doc.last_error()
    assert doc.write(str(output), allow_stale_annotations=True)
    assert not doc.annotations_stale()
    with ZipFile(output) as archive:
        assert b"New text" in archive.read("document.xml")

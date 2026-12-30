"""Authoring and editing behavior of the native DocLang API."""

from zipfile import ZIP_DEFLATED, ZipFile

import pytest

from doclang import (
    DoclangDocument,
    DoclangFieldItemNode,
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

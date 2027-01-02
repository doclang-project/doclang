"""Compatibility checks for the SDK-backed Python extension."""

import ast
import csv
import json
import operator
from pathlib import Path

import pytest

import doclang
from doclang import (
    AttributeName,
    DoclangDocument,
    DoclangNode,
    DoclangTextNode,
    DoclangVersion,
    DocLangXDocument,
    ElementTag,
    element_tag_from_string,
    xml_name,
)
from doclang import _native as native

ROOT = Path(__file__).resolve().parents[1]


def test_native_snapshot():
    """Preserve the last matching outputs, including record order and full-width hashes."""
    doc = DoclangDocument.empty()
    doc.append_child("/doclang[1]", DoclangTextNode("É🙂"))
    dclx = DocLangXDocument(doc, source=b"\0\xff", source_mimetype="application/pdf")
    copy = DocLangXDocument()
    assert copy.read_bytes(dclx.write_bytes())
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
        "dclx": annotations.validate_dclx(),
        "properties": annotations.properties(),
        "instances": annotations.instances(),
        "entities": annotations.entities(),
        "relations": annotations.relations(),
        "hash": dclx.hash("é🙂"),
    }
    expected = (ROOT / "tests/conformance/python-api.json").read_text(encoding="utf-8")
    assert json.dumps(values, ensure_ascii=False, indent=2) + "\n" == expected


def test_native_operation_ledger():
    tests = {
        f"{path.stem}::{node.name}"
        for path in (ROOT / "tests").glob("test_*.py")
        for node in ast.parse(path.read_text(encoding="utf-8")).body
        if isinstance(node, ast.FunctionDef) and node.name.startswith("test_")
    }
    seen = set()
    with (ROOT / "docs/api/native-api.tsv").open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE):
            assert row["test"] in tests, row
            assert row["operation"] not in seen, row
            seen.add(row["operation"])
            owner, _, name = row["operation"].rpartition(".")
            obj = getattr(native, owner) if owner else native
            if row["runtime"].startswith("enum="):
                assert int(getattr(obj, name)) == int(row["runtime"].removeprefix("enum=")), row
            elif name in {"name", "value"} and hasattr(obj, "__members__"):
                # Enum descriptors can live on the member instead of its class.
                assert hasattr(next(iter(obj.__members__.values())), name)
            else:
                assert hasattr(obj, name), row
            if row["package_export"] == "yes":
                symbol = owner or name
                assert getattr(doclang, symbol) is getattr(native, symbol)
    for group in (ElementTag, AttributeName, doclang.OtslToken, doclang.DocLangXDocumentRole):
        assert {f"{group.__name__}.{name}" for name in group.__members__} <= seen


@pytest.mark.parametrize("group", [ElementTag, AttributeName, doclang.OtslToken, doclang.DocLangXDocumentRole])
def test_enum_protocols(group):
    first, second = list(group)[:2]
    assert first != second
    by_member = {item: key for key, item in group.__members__.items()}
    assert len(by_member) == len(group)
    for name, member in group.__members__.items():
        assert member.name == by_member[member] == name
        assert member == group[name] and group(int(member)) is member
        assert int(member) == operator.index(member)
        assert name in str(member) and name in repr(member)
        if "value" not in group.__members__:
            assert member.value == int(member)


@pytest.mark.parametrize(
    ("constructor", "tag"),
    [
        (doclang.DoclangTextNode, "text"),
        (doclang.DoclangFormulaNode, "formula"),
        (doclang.DoclangHeadingNode, "heading"),
        (doclang.DoclangFootnoteNode, "footnote"),
        (doclang.DoclangFieldRegionNode, "field_region"),
        (doclang.DoclangFieldItemNode, "field_item"),
        (doclang.DoclangListNode, "list"),
        (doclang.DoclangPictureNode, "picture"),
        (lambda: doclang.DoclangTableNode(1, 1), "table"),
    ],
)
def test_typed_node_validation(constructor, tag):
    node = constructor()
    assert node.name() == tag
    assert node.is_valid() == (True, "")
    local = node.validate_local()
    assert local.ok() and local.scope == "local" and not local.first_error()
    doc = DoclangDocument('<doclang version="0.12"><heading>Title</heading></doclang>')
    heading = "/doclang[1]/heading[1]"
    before = doc.xml()
    for site in (
        doclang.InsertionSite.before(heading),
        doclang.InsertionSite.after(heading),
        doclang.InsertionSite.append_child("/doclang[1]"),
        doclang.InsertionSite.prepend_child("/doclang[1]"),
    ):
        checked = node.validate_in(doc, site)
        assert checked.scope == "contextual"
        assert checked.ok() == (tag != "field_item")
        assert node.is_valid_in(doc, site) == (checked.ok(), checked.first_error())
    assert doc.xml() == before


def test_detached_operations():
    group = DoclangNode.from_xml("<group><text>middle</text></group>")
    child = "/group[1]/text[1]"
    group.insert_after(child, DoclangTextNode("last"))
    group.insert_before(child, DoclangTextNode("first"))
    assert group.to_xml() == "<group><text>first</text><text>middle</text><text>last</text></group>"
    heading = DoclangNode.from_xml('<heading level="2">Title</heading>')
    for attr in ("level", AttributeName.level):
        heading.set_attribute(attr, "3")
        assert 'level="3"' in heading.to_xml()
        heading.remove_attribute(attr)
        assert heading.to_xml() == "<heading>Title</heading>"
    items = doclang.DoclangListNode()
    items.append_item(DoclangTextNode("last"))
    items.insert_item_text(0, "first")
    assert items.item_count() == 2 and items.to_xml().index("first") < items.to_xml().index("last")
    table = doclang.DoclangTableNode(1, 1)
    table.set_cell(0, 0, DoclangTextNode("temporary"))
    table.clear_cell(0, 0)
    assert "temporary" not in table.to_xml() and table.validate_local().ok()


def test_index_value_equality():
    xml = (ROOT / "tests/conformance/index.dclg").read_text(encoding="utf-8")
    index = DoclangDocument(xml).document_index()
    a, b = index.at("/doclang[1]/text[1]"), index.at("/doclang[1]/text[2]")
    assert a == index.at(a.xpath) and a != b
    assert a.runs[0] == index.at(a.xpath).runs[0]
    assert index.headings()[0] == index.headings(with_tables=True)[0]
    thread = index.thread_at("text", 8)
    assert thread == index.threads()[0]
    assert thread.fragments[0] == index.threads()[0].fragments[0] and thread.fragments[0] != thread.fragments[1]
    grid = index.table_at("/doclang[1]/surface[1]/table[1]")
    assert grid.cell_at(0, 0) == grid.cells()[0] and grid.cell_at(0, 0) != grid.cell_at(0, 1)
    cursor = index.iter_elements()
    before = cursor.status()
    assert before == cursor.status()
    next(cursor)
    assert before != cursor.status()


def test_versions_and_argument_modes():
    version = DoclangVersion(major=1, minor=2)
    assert version == DoclangVersion.parse(value="1.2")
    assert version != DoclangVersion(major=1, minor=1)
    assert version > DoclangVersion(1, 1)
    assert DoclangVersion(1, 1) < version <= DoclangVersion(1, 2)
    assert version >= DoclangVersion(1, 2)
    assert (version.major, version.minor, str(version), repr(version)) == (1, 2, "1.2", "DoclangVersion('1.2')")
    assert native._hash("é🙂") == DocLangXDocument.hash("é🙂") == 12178341415860859851
    assert element_tag_from_string("text") == ElementTag.text
    assert ElementTag.text != int(ElementTag.text)
    assert native.xml_name(AttributeName.class_) == "class"
    with pytest.raises(TypeError):
        native.xml_name(value=ElementTag.text)  # type: ignore[call-overload]
    with pytest.raises(TypeError):
        DoclangDocument.empty().at("/doclang[1]")
    with pytest.raises(TypeError):
        DoclangVersion(2**32, 1)
    with pytest.raises(TypeError):
        DoclangDocument.empty().iter_nodes(limit=-1)
    assert DoclangNode.element(tag=ElementTag.text).name() == "text"


def test_iterator_snapshot_and_exhaustion():
    doc = DoclangDocument.empty()
    doc.append_child("/doclang[1]", DoclangTextNode("é🙂"))
    cursor = doc.iterate_items(xpath=None)
    del doc
    assert iter(cursor) is cursor
    assert next(cursor)[1]["text"] == "é🙂"
    for _ in range(2):
        with pytest.raises(StopIteration):
            next(cursor)


def test_binding_validation():
    doc = DoclangDocument("<doclang><unknown/></doclang>")
    assert doc.validate(xsd_only=True, schematron_only=True).ok()
    assert doc.is_valid(xsd_only=True, schematron_only=True) == (True, "")
    for xml in ("<bad>", b"<bad>"):
        with pytest.raises(ValueError, match="parse"):
            native._schematron_errors_xml(xml)


def test_constructor_and_binary_roundtrip():
    doc = DoclangDocument.empty()
    dclx = DocLangXDocument(dclg=doc, source=None, source_mimetype=None)
    assert isinstance(dclx, DoclangDocument)
    assert dclx.get_source() is None
    dclx.set_source(b"\0\xff", "application/pdf")
    restored = DocLangXDocument()
    assert restored.read_bytes(dclx.write_bytes())
    assert restored.get_source() == (b"\0\xff", "application/pdf")
    assert restored.get_part_bytes("absent") is None
    with pytest.raises(TypeError):
        restored.set_source("text", "application/pdf")  # type: ignore[arg-type]


def test_annotation_cases():
    with (ROOT / "tests/conformance/cases.tsv").open(encoding="utf-8") as stream:
        cases = [
            row
            for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
            if row["id"].startswith("annotations.")
        ]
    assert cases
    for case in cases:
        dclx = DocLangXDocument()
        assert dclx.read(str(ROOT / case["fixture"]))
        result = getattr(dclx, case["operation"])(**json.loads(case["arguments"]))
        expected = json.loads(case["expected"])
        if isinstance(result, tuple):
            result = list(result)
        assert result == expected, case["id"]
        if result and isinstance(result[0], dict):
            assert list(result[0]) == list(expected[0])
            for name, value in result[0].items():
                assert type(value) is type(expected[0][name])

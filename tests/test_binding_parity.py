"""Compatibility checks for the SDK-backed Python extension."""

import csv
import json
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
    expected = (ROOT / "tests/conformance/python-api.json").read_text(encoding="utf-8")
    assert json.dumps(values, ensure_ascii=False, indent=2) + "\n" == expected


def test_native_operation_ledger():
    with (ROOT / "docs/api/native-api.tsv").open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE):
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


def test_versions_and_argument_modes():
    version = DoclangVersion(major=1, minor=2)
    assert version == DoclangVersion.parse(value="1.2")
    assert version != DoclangVersion(major=1, minor=1)
    assert version > DoclangVersion(1, 1)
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
    package = DocLangXDocument(dclg=doc, source=None, source_mimetype=None)
    assert isinstance(package, DoclangDocument)
    assert package.get_source() is None
    package.set_source(b"\0\xff", "application/pdf")
    restored = DocLangXDocument()
    assert restored.read_bytes(package.write_bytes())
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
        package = DocLangXDocument()
        assert package.read(str(ROOT / case["fixture"]))
        result = getattr(package, case["operation"])(**json.loads(case["arguments"]))
        expected = json.loads(case["expected"])
        if isinstance(result, tuple):
            result = list(result)
        assert result == expected, case["id"]
        if result and isinstance(result[0], dict):
            assert list(result[0]) == list(expected[0])
            for name, value in result[0].items():
                assert type(value) is type(expected[0][name])

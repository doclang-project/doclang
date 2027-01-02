"""Targeted coverage for every native Schematron assertion."""

from collections import Counter
from pathlib import Path
from xml.etree import ElementTree

import pytest

from doclang import DoclangDocument, DocLangXDocument, ValidationError, validate_document
from doclang._native import _schematron_errors_xml

_NAMESPACE = 'xmlns="https://www.doclang.ai/ns/v0"'
_VALID_DIR = Path(__file__).parent / "data" / "valid"
_SCHEMA = Path(__file__).parent.parent / "doclang" / "doclang.sch"
pytestmark = pytest.mark.validation


def _xml(body):
    return f"<doclang {_NAMESPACE}>{body}</doclang>"


# Replay the same assertion pairs as the C++ engine, SDK and Rust consumer.
_MATRIX = Path(__file__).parent / "conformance" / "validation.tsv"
_ASSERTIONS = [row.split("\t") for row in _MATRIX.read_text(encoding="utf-8").splitlines()[1:]]


def test_native_matrix_covers_every_schema_assertion():
    schema = ElementTree.parse(_SCHEMA)
    patterns = schema.findall(".//{http://purl.oclc.org/dsdl/schematron}pattern")
    counts = {
        pattern.attrib["id"]: len(pattern.findall(".//{http://purl.oclc.org/dsdl/schematron}assert"))
        for pattern in patterns
    }
    grouped = {
        "location-resolution": "location-block",
        "location-block-size": "location-block",
        "location-block-order": "location-block",
        "location-block-convexity": "location-block",
        "hint-region": "field-structure-placement",
        "field-heading-region": "field-structure-placement",
        "field-item-region": "field-structure-placement",
        "key-field-item": "field-structure-placement",
        "value-field-item": "field-structure-placement",
        "field-item-own-key": "field-structure-placement",
        "picture-tabular-chart": "picture-body",
        "picture-src-first": "picture-body",
        "picture-tabular-after-src": "picture-body",
    }
    assert Counter(grouped.get(rule, rule) for rule, _, _ in _ASSERTIONS) == counts


@pytest.mark.parametrize(("assertion", "valid_body", "invalid_body"), _ASSERTIONS)
def test_native_assertion_has_passing_and_failing_case(assertion, valid_body, invalid_body):
    assert not any(issue["assertion"] == assertion for issue in _schematron_errors_xml(_xml(valid_body)))
    issues = _schematron_errors_xml(_xml(invalid_body))
    assert any(issue["assertion"] == assertion for issue in issues)
    assert all(issue["location"] and issue["message"] for issue in issues)


@pytest.mark.parametrize("path", sorted(_VALID_DIR.glob("*.dclg")), ids=lambda path: path.stem)
def test_existing_valid_fixtures_pass_native_rules(path):
    allow_empty = path.stem in {"ok_no_namespace", "doclang_example"}
    assert _schematron_errors_xml(path.read_text(), allow_empty) == []


@pytest.mark.parametrize("name", ["surface", "text"])
def test_head_hosts_reject_late_properties(name):
    issues = _schematron_errors_xml(_xml(f"<{name}>Body<label/></{name}>"))
    assert [issue["assertion"] for issue in issues] == ["element-head-placement"]


def test_location_runs_restart_after_a_separator():
    box = '<location value="-1"/><location value="0"/><location value="12"/><location value="5"/>'
    short = '<location value="1"/><location value="2"/>'
    assert _schematron_errors_xml(_xml(f"<list><ldiv/>{box}One<ldiv/>{box}Two</list>")) == []
    errors = _schematron_errors_xml(_xml(f"<list><ldiv/>{short}One<ldiv/>{short}Two</list>"))
    assert [e["assertion"] for e in errors] == ["location-block-size", "location-block-size"]


@pytest.mark.parametrize(
    "path", sorted((_VALID_DIR.parent / "invalid").glob("*_location_*.dclg")), ids=lambda p: p.stem
)
def test_invalid_location_fixtures(path):
    issues = _schematron_errors_xml(path.read_text(encoding="utf-8"))
    assert any(issue["assertion"].startswith("location-block-") for issue in issues)


def test_native_rules_resolve_prefixed_and_optional_empty_namespaces():
    prefixed = '<dl:doclang xmlns:dl="https://www.doclang.ai/ns/v0"><dl:text>Body<dl:label/></dl:text></dl:doclang>'
    empty = "<doclang><text>Body<label/></text></doclang>"
    assert [issue["assertion"] for issue in _schematron_errors_xml(prefixed)] == ["element-head-placement"]
    assert _schematron_errors_xml(empty) == _schematron_errors_xml(prefixed)
    assert [issue["assertion"] for issue in _schematron_errors_xml(empty, True)] == ["element-head-placement"]


@pytest.mark.parametrize(
    "declaration",
    ["<!DOCTYPE doclang>", '<!DOCTYPE doclang [<!ENTITY probe "expanded">]>'],
)
def test_native_validation_rejects_dtd_and_entities(declaration):
    document = DoclangDocument(
        f'{declaration}<doclang xmlns="https://www.doclang.ai/ns/v0"><text>Body</text></doclang>'
    )
    assert document.valid()
    assert document.is_valid()[0] is False
    assert document.is_valid(schematron_only=True)[0] is False
    assert "DTD declarations and entity references" in document.is_valid()[1]


@pytest.mark.parametrize("document_type", [DoclangDocument, DocLangXDocument])
def test_document_validation_is_explicit(document_type):
    doc = document_type(_xml("<text>Body<label/></text>")) if document_type is DoclangDocument else document_type()
    if document_type is DocLangXDocument:
        assert doc.read_xml(_xml("<text>Body<label/></text>"))
    assert doc.valid()
    assert [issue["assertion"] for issue in doc.schematron_errors()] == ["element-head-placement"]


@pytest.mark.parametrize("document_type", [DoclangDocument, DocLangXDocument])
def test_validate_document_checks_in_memory_xml(document_type):
    valid_xml = _xml("<text>Body</text>")
    invalid_xml = _xml('<heading level="0">Bad</heading><text><xref thread_id="1"/>Body</text>')
    if document_type is DoclangDocument:
        doc = document_type(valid_xml)
    else:
        doc = document_type()
        assert doc.read_xml(valid_xml)

    assert validate_document(doc) is None
    assert doc.read_xml(invalid_xml)
    with pytest.raises(ValidationError) as caught:
        validate_document(doc)
    assert caught.value.xsd_errors
    assert [issue["assertion"] for issue in caught.value.schematron_errors] == ["xref-thread-defined"]

    with pytest.raises(ValidationError) as caught:
        validate_document(doc, schematron_only=True)
    assert not caught.value.xsd_errors
    assert caught.value.schematron_errors

    with pytest.raises(ValidationError) as caught:
        validate_document(doc, xsd_only=True)
    assert caught.value.xsd_errors
    assert not caught.value.schematron_errors

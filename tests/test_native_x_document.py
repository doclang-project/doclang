"""DCLX coverage for the simplified native annotation records."""

import csv
import io
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

import pytest

from doclang import (
    ArchiveLimits,
    DoclangDocument,
    DoclangTextNode,
    DocLangXDocument,
    DoclangXDocument,
    DocLangXDocumentRole,
    pack,
)

R = DocLangXDocumentRole
ROLES = (R.SUMMARY, R.TABLE_OF_CONTENTS, R.CONCEPTS, R.REFERENCES)


def _document(xml: str) -> DoclangDocument:
    return DoclangDocument(xml)


TOC = '<doclang><heading><href uri="#%2Fdoclang%5B1%5D%2Fheading%5B1%5D"/>Title</heading></doclang>'


def _csv(*rows):
    output = io.StringIO()
    writer = csv.writer(output)
    writer.writerows(rows)
    return output.getvalue()


def _create_dclx(path):
    ehash = DocLangXDocument.hash("FeSe")
    with ZipFile(path, "w", ZIP_DEFLATED) as archive:
        archive.writestr(
            "document.xml",
            '<doclang version="0.7"><text>FeSe is a material.</text>'
            "<table><fcel/>A<lcel/>B<nl/><fcel/>C</table></doclang>",
        )
        archive.writestr(
            "annotations/properties.csv",
            _csv(
                ("type", "xpath", "label", "confidence"),
                ("language", "/doclang[1]/text[1]", "en", "0.99"),
            ),
        )
        archive.writestr(
            "annotations/instances.csv",
            _csv(
                ("type", "subtype", "xpath", "conf", "ehash", "ihash", "char_i", "char_j", "name", "original"),
                ("term", "", "/doclang[1]/text[1]", "1", str(ehash), "123", "0", "4", "FeSe", "FeSe"),
            ),
        )
        archive.writestr(
            "annotations/relations.csv",
            _csv(("name", "conf", "hash_i", "hash_j"), ("contains", "0.8", str(ehash), "42")),
        )
        archive.writestr("annotations/edges.csv", "legacy graph edges")
        archive.writestr("assets/keep.bin", b"opaque payload")


def test_dclx_tables_queries_and_round_trip(tmp_path):
    assert DoclangXDocument is DocLangXDocument
    source = tmp_path / "source.dclx"
    output = tmp_path / "output.dclx"
    _create_dclx(source)

    doc = DocLangXDocument()
    assert isinstance(doc, DoclangDocument)
    assert doc.read(str(source))
    assert doc.valid() and doc.has_archive() and doc.has_annotations()
    assert doc.source_path() == str(source)
    assert "assets/keep.bin" in doc.archive_paths()
    assert "annotations/edges.csv" not in doc.annotation_paths()
    assert doc.overview()["entities"] == 1  # derived from instances.csv
    assert "edges" not in doc.overview()

    properties = doc.properties()
    instances = doc.instances()
    entities = doc.entities()
    relations = doc.relations()
    assert properties == [
        {"type": "language", "xpath": "/doclang[1]/text[1]", "label": "en", "confidence": pytest.approx(0.99)}
    ]
    assert list(properties[0]) == ["type", "xpath", "label", "confidence"]
    assert list(instances[0]) == [
        "type",
        "subtype",
        "xpath",
        "conf",
        "ehash",
        "ihash",
        "char_i",
        "char_j",
        "name",
        "original",
    ]
    assert list(entities[0]) == ["type", "subtype", "name", "ehash", "count"]
    assert list(relations[0]) == ["name", "conf", "hash_i", "hash_j"]
    assert entities[0]["ehash"] == instances[0]["ehash"] == DocLangXDocument.hash("FeSe")
    assert entities[0]["count"] == 1
    assert instances[0]["xpath"] == "/doclang[1]/text[1]"
    assert relations[0]["conf"] == pytest.approx(0.8)
    assert doc.query_relations(hash_i=relations[0]["hash_i"]) == relations
    assert doc.query_properties() == properties
    assert doc.query_entities() == entities
    assert doc.query_instances() == instances
    assert len(doc.query_properties(type="language", xpath="/doclang[1]/text[1]")) == 1
    assert len(doc.query_entities(name_contains="Fe", min_count=1)) == 1
    assert len(doc.query_instances(entity_hash=DocLangXDocument.hash("FeSe"))) == 1
    assert doc.query_instances(name="missing") == []
    assert len(doc.query_relations(name_contains="contain", hash_j=42)) == 1
    assert doc.query_relations(min_conf=0.9) == []

    assert doc.table_coordinates("/doclang[1]/table[1]/text()[1]") == (0, 0)
    assert doc.table_coordinates("/doclang[1]/table[1]/text()[2]") == (0, 1)
    assert doc.table_coordinates("/doclang[1]/table[1]/text()[3]") == (1, 0)
    assert doc.table_coordinates("/doclang[1]/text[1]") is None
    assert doc.table_coordinates("/doclang[1]/missing[1]") is None
    assert "not found" in doc.last_error()

    assert doc.write(str(output))
    with ZipFile(output) as archive:
        assert archive.read("assets/keep.bin") == b"opaque payload"
        assert "annotations/edges.csv" not in archive.namelist()
        assert archive.read("annotations/entities.csv").startswith(b"type,subtype,name,ehash,count")
        assert archive.read("annotations/instances.csv").startswith(b"type,subtype,xpath,conf,ehash")

    restored = DocLangXDocument()
    assert restored.read(str(output))
    assert restored.at(xpath="/doclang[1]/text[1]") == "FeSe is a material."
    assert restored.overview()["entities"] == 1
    assert len(restored.query_instances(name="FeSe")) == 1


def test_sidecars_clear_and_plain_xml_replaces_dclx_state(tmp_path):
    output = tmp_path / "sidecars.dclx"
    doc = DocLangXDocument()
    assert doc.read_xml('<doclang version="0.7"><text>Body</text></doclang>')
    assert doc.set(R.REFERENCES, _document("<doclang><text>Reference</text></doclang>"))
    assert doc.set(R.SUMMARY, _document("<doclang><text>Summary</text></doclang>"))
    assert doc.set(
        R.TABLE_OF_CONTENTS,
        _document('<doclang><heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>Body</heading></doclang>'),
    )
    assert doc.set(R.CONCEPTS, _document("<doclang><heading>FeSe</heading></doclang>"))
    assert doc.write(str(output))

    restored = DocLangXDocument()
    assert restored.read(str(output))
    assert restored.get(R.REFERENCES).at(xpath="/doclang[1]/text[1]") == "Reference"
    assert isinstance(restored.get(R.SUMMARY), DoclangDocument)
    assert restored.get(R.SUMMARY).at(xpath="/doclang[1]/text[1]") == "Summary"
    detached = restored.get(R.SUMMARY)
    assert detached.read_xml("<doclang><text>Changed locally</text></doclang>")
    assert restored.get(R.SUMMARY).at(xpath="/doclang[1]/text[1]") == "Summary"
    assert "<heading>" in restored.get(R.TABLE_OF_CONTENTS).xml()
    assert "<heading>FeSe</heading>" in restored.get(R.CONCEPTS).xml()

    assert not restored.set(R.TABLE_OF_CONTENTS, _document("<doclang><text>Bad</text></doclang>"))
    assert "must contain headings" in restored.last_error()
    assert restored.get(R.TABLE_OF_CONTENTS) is not None
    for role in ROLES:
        restored.clear(role)
    assert all(restored.get(role) is None for role in ROLES)

    assert restored.read_xml("<doclang><text>Replacement</text></doclang>")
    assert restored.valid() and not restored.has_archive() and not restored.has_annotations()
    assert restored.source_path() == ""
    assert restored.overview()["instances"] == 0


def test_typed_roles_reject_invalid_doclang_and_obsolete_parts():
    doc = DocLangXDocument()
    assert doc.read_xml("<doclang><text>Body</text></doclang>")
    assert not doc.set(R.SUMMARY, _document("<doclang><toc/></doclang>"))
    assert "summary.dclg" in doc.last_error()

    for path, xml in (
        ("annotations/references.bib", "@article{old}"),
        ("annotations/document_reference.bib", "@article{old}"),
        ("annotations/toc.dclg", "<doclang><toc/></doclang>"),
        ("annotations/concepts.dclg", "<doclang><concepts/></doclang>"),
    ):
        buffer = io.BytesIO()
        with ZipFile(buffer, "w", ZIP_DEFLATED) as archive:
            archive.writestr("document.xml", "<doclang><heading>Title</heading></doclang>")
            archive.writestr(path, xml)
        restored = DocLangXDocument()
        assert not restored.read_bytes(buffer.getvalue())
        assert path in restored.last_error()


def test_byte_round_trip_custom_parts_and_opc():
    doc = DocLangXDocument()
    assert doc.read_xml('<doclang version="0.7"><heading>Title</heading><text>Body</text></doclang>')
    doc.set_part_bytes("context/provenance.json", b'{"source":"test"}', "application/json")
    doc.set_part_text("assets/note.txt", "caf\u00e9", "text/plain")
    assert doc.set(R.SUMMARY, _document("<doclang><text>Summary</text></doclang>"))
    assert doc.set(R.TABLE_OF_CONTENTS, _document(TOC))
    data = doc.write_bytes()
    with ZipFile(io.BytesIO(data)) as archive:
        assert archive.read("context/provenance.json") == b'{"source":"test"}'
        assert b"application/json" in archive.read("[Content_Types].xml")
        assert b"document.xml" in archive.read("_rels/.rels")

    restored = DocLangXDocument()
    assert restored.read_bytes(data)
    assert restored.get_part_text("assets/note.txt") == "caf\u00e9"
    assert restored.get_part_bytes("context/provenance.json") == b'{"source":"test"}'
    assert restored.validate_package()["ok"]
    restored.remove_part("assets/note.txt")
    assert restored.get_part_text("assets/note.txt") is None
    with pytest.raises(ValueError, match="reserved"):
        restored.set_part_text("document.xml", "bad", "application/xml")


def test_archive_rejects_bad_paths_duplicates_and_limits():
    def package(*parts):
        buffer = io.BytesIO()
        with ZipFile(buffer, "w", ZIP_DEFLATED) as archive:
            archive.writestr("document.xml", "<doclang><text>Body</text></doclang>")
            for path, value in parts:
                archive.writestr(path, value)
        return buffer.getvalue()

    for path in ("../outside", "/absolute", "a/../b", "a\\b"):
        doc = DocLangXDocument()
        assert not doc.read_bytes(package((path, b"x")))
    doc = DocLangXDocument()
    assert not doc.read_bytes(package(("document.xml", b"duplicate")))
    assert "duplicate" in doc.last_error()
    bounds = ArchiveLimits()
    bounds.max_entry_bytes = 10
    assert not DocLangXDocument().read_bytes(package(("assets/large", b"01234567890")), bounds)
    ratio_bounds = ArchiveLimits()
    ratio_bounds.max_compression_ratio = 2
    assert not DocLangXDocument().read_bytes(package(("assets/repetitive", b"x" * 1000)), ratio_bounds)


def test_sidecar_staleness_and_structured_nodes():
    doc = DocLangXDocument()
    assert doc.read_xml('<doclang version="0.7"><heading>Title</heading><text>Body</text></doclang>')
    assert not doc.set(
        R.TABLE_OF_CONTENTS,
        _document('<doclang><heading><href uri="#%2Fdoclang%5B1%5D%2Fmissing%5B1%5D"/>Bad</heading></doclang>'),
    )
    assert doc.set(R.TABLE_OF_CONTENTS, _document(TOC))
    nodes = doc.iter_nodes("/doclang[1]", limit=3)
    assert [item["name"] for item in nodes] == ["doclang", "heading", "text"]
    assert nodes[1]["xpath"] == "/doclang[1]/heading[1]"
    assert nodes[1]["page"] == 1
    assert len(doc.iter_nodes(limit=2)) == 2
    doc.append_child("/doclang[1]", DoclangTextNode("Extra"))
    assert doc.sidecars_stale()
    with pytest.raises(ValueError, match="sidecars"):
        doc.write_bytes()
    assert doc.set(R.TABLE_OF_CONTENTS, _document(TOC))
    assert not doc.sidecars_stale()
    assert doc.write_bytes()


def test_package_validation_reports_bad_metadata_and_source_refs():
    buffer = io.BytesIO()
    with ZipFile(buffer, "w", ZIP_DEFLATED) as archive:
        archive.writestr(
            "document.xml",
            '<doclang version="0.7"><picture><src uri="assets/missing.png"/></picture></doclang>',
        )
        archive.writestr("[Content_Types].xml", "<Types></Types>")
        archive.writestr("_rels/.rels", "<Relationships></Relationships>")
    doc = DocLangXDocument()
    assert doc.read_bytes(buffer.getvalue())
    codes = {item["code"] for item in doc.validate_package()["errors"]}
    assert {
        "invalid_document_type",
        "invalid_relationship_type",
        "document_relation_count",
        "missing_source_part",
    } <= codes
    doc.set_part_bytes("assets/missing.png", b"image", "image/png")
    restored = DocLangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert restored.validate_package()["ok"]


def test_package_validation_checks_page_alignment():
    doc = DocLangXDocument()
    assert doc.read_xml('<doclang version="0.7"><text>One page</text></doclang>')
    doc.set_part_bytes("pages/2.png", b"image", "image/png")
    restored = DocLangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert "invalid_media_index" in {issue["code"] for issue in restored.validate_package()["errors"]}


def test_native_round_trip_of_python_packed_media(tmp_path):
    demo = Path(__file__).resolve().parents[1] / "examples" / "archive-demo"
    source = pack(demo / "document.xml", output=tmp_path / "source.dclx", pages=demo / "pages", audio=demo / "audio")
    doc = DocLangXDocument()
    assert doc.read(str(source))
    assert doc.validate_package()["ok"]
    restored = DocLangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert restored.validate_package()["ok"]
    assert restored.get_part_bytes("pages/1.png") == (demo / "pages" / "1.png").read_bytes()
    assert restored.get_part_bytes("audio/1.wav") == (demo / "audio" / "1.wav").read_bytes()


@pytest.mark.parametrize(
    ("plural", "singular", "field", "replacement"),
    [
        ("properties", "property", "label", 'é, "quoted"\n材料'),
        ("instances", "instance", "ihash", 2**64 - 2),
        ("entities", "entity", "count", 2**32 - 1),
        ("relations", "relation", "hash_i", 2**64 - 1),
    ],
)
def test_annotation_edits(plural, singular, field, replacement):
    sample = DocLangXDocument()
    assert sample.read(str(Path(__file__).parent / "conformance" / "annotations.dclx"))
    row = getattr(sample, plural)()[0]
    doc = DocLangXDocument(sample.xml())
    read = getattr(doc, plural)
    write = getattr(doc, "set_" + plural)
    append = getattr(doc, "append_" + singular)
    update = getattr(doc, "update_" + singular)
    delete = getattr(doc, "delete_" + singular)

    write([row])
    append(row)
    before = read()
    revised = {**row, field: replacement}
    update(1, revised)
    delete(0)
    assert before == [row, row]
    assert read() == [revised]
    with pytest.raises(IndexError):
        delete(1)
    with pytest.raises(IndexError):
        update(1, row)
    with pytest.raises(KeyError):
        write([row, {}])
    with pytest.raises(TypeError):
        append({**row, field: None})
    with pytest.raises(ValueError):
        append({**row, "unknown": 1})
    assert read() == [revised]
    restored = DocLangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert getattr(restored, plural)() == [revised]
    write([])
    assert read() == []


def test_annotation_validation_and_review():
    doc = DocLangXDocument()
    assert doc.read(str(Path(__file__).parent / "conformance" / "annotations.dclx"))
    previous = doc.properties()
    with pytest.raises(ValueError):
        doc.set_properties([previous[0], {**previous[1], "confidence": float("inf")}])
    assert doc.properties() == previous
    with pytest.raises(ValueError):
        doc.append_instance({**doc.instances()[0], "char_j": 0, "char_i": 1})
    with pytest.raises(TypeError):
        doc.append_relation({**doc.relations()[0], "hash_j": -1})
    assert doc.set(R.SUMMARY, DoclangDocument("<doclang><text>Before</text></doclang>"))
    doc.append_child("/doclang[1]", DoclangTextNode("After"))
    doc.set_properties(doc.properties())
    doc.set_entities([])
    doc.set_instances(doc.instances())
    assert doc.annotations_stale()
    doc.set_relations([])
    assert not doc.annotations_stale() and doc.sidecars_stale()
    doc.clear(R.SUMMARY)
    restored = DocLangXDocument()
    assert restored.read_bytes(doc.write_bytes())
    assert restored.entities() == [] and restored.instances() == doc.instances()

"""Specification witnesses independent of schema extraction or serializer snapshots."""

import re
from io import BytesIO
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile

import pytest

from doclang import (
    DoclangDocument,
    DoclangNode,
    DoclangVersion,
    DoclangXDocument,
    DocLangXDocumentRole,
    HeadingLevel,
    Label,
    element_tag_from_string,
    validate_xml,
    xml_name,
)

HERE = Path(__file__).parent / "conformance"
NS = "https://www.doclang.ai/ns/v0"
OPC = "http://schemas.openxmlformats.org/package/2006/"
ROLES = "http://doclang.ai/ns/package/2026/relationships/"
PDF = b"%PDF-1.7\n\x00"
SAMPLE = '<doclang version="0.11"><heading level="2">Results</heading><text><bold>A</bold><italic>B</italic></text></doclang>'
ROOT = "/doclang[1]"


def rows(name):
    return [line.split("\t") for line in (HERE / name).read_text(encoding="utf-8").splitlines()[1:]]


LANGUAGE = rows("language.tsv")
READINGS = rows("readings.tsv")


def test_conformance_register_references() -> None:
    repo = HERE.parents[1]
    guide = repo / "docs/api/native-conformance.md"
    matrix = guide.read_text(encoding="utf-8")
    witnesses = set(re.findall(r"`([a-z][a-z0-9_-]+)`", matrix))
    # Every normative assertion, context and reading must have an entry. The
    # schema-to-assertion check lives in test_native_validation.py.
    for table in ("validation.tsv", "contexts.tsv", "readings.tsv", "virtual.tsv"):
        assert {case[0] for case in rows(table)} <= witnesses, table
    named_tests = {name for name in witnesses if name.startswith("test_")}
    assert named_tests
    definitions: set[str] = set()
    for target in set(re.findall(r"\]\(([^)#]+)(?:#[^)]+)?\)", matrix)):
        if target.startswith("https://"):
            continue
        path = guide.parent / target
        assert path.exists(), target
        if path.suffix == ".py":
            definitions.update(re.findall(r"^def (test_\w+)\(", path.read_text(encoding="utf-8"), re.MULTILINE))
    assert named_tests <= definitions


def test_annex_a_inventory():
    repo = HERE.parents[1]
    spec = (repo / "spec.md").read_text(encoding="utf-8").split("### Annex B (normative)")[0]
    tags = re.findall(r"^##### `<(\w+)>`", spec, re.MULTILINE)
    assert tags == [row[0] for row in LANGUAGE]
    matrix = (repo / "docs/api/native-conformance.md").read_text(encoding="utf-8")
    for name in tags:
        assert xml_name(element_tag_from_string(name)) == name
        assert f"| [`{name}`]" in matrix


@pytest.mark.parametrize("tag,positive,negative", LANGUAGE, ids=[x[0] for x in LANGUAGE])
@pytest.mark.parametrize("good", [True, False], ids=["positive", "negative"])
def test_annex_a(tag, positive, negative, good):
    xml = f'<doclang xmlns="{NS}" version="0.12">{positive if good else negative}</doclang>'
    report = DoclangDocument(xml).validate()
    assert report.ok() == good, report.first_error()


CONTEXTS = rows("contexts.tsv")


@pytest.mark.parametrize("case,positive,negative", CONTEXTS, ids=[x[0] for x in CONTEXTS])
def test_contexts(case, positive, negative):
    for expected, body in [(True, positive), (False, negative)]:
        doc = DoclangDocument(f'<doclang version="0.12">{body}</doclang>')
        report = doc.validate()
        assert report.loaded and report.complete
        assert report.ok() == expected, (case, report.issues)


@pytest.mark.validation
@pytest.mark.parametrize("case,positive,negative", CONTEXTS, ids=[x[0] for x in CONTEXTS])
def test_contexts_public_validator(tmp_path, case, positive, negative):
    from doclang import ValidationError, validate

    target = tmp_path / f"{case}.dclg"
    for expected, body in [(True, positive), (False, negative)]:
        target.write_text(f'<doclang xmlns="{NS}" version="0.12">{body}</doclang>', encoding="utf-8")
        if expected:
            validate(target)
        else:
            with pytest.raises(ValidationError):
                validate(target)


def decode(value):
    return value.replace(r"\n", "\n").replace(r"\t", "\t").replace(r"\r", "\r")


@pytest.mark.parametrize("case,body,reading,owners", READINGS, ids=[x[0] for x in READINGS])
def test_golden_intervals(case, body, reading, owners):
    ET.fromstring("<text>" + decode(body) + "</text>")
    end = 0
    for run in owners.split(","):
        _, bounds = run.split(":")
        start, stop = map(int, bounds.split("-"))
        assert start == end and stop > start
        end = stop
    assert end == len(decode(reading))


def source_fixture():
    output = BytesIO()
    with ZipFile(output, "w", compression=ZIP_DEFLATED) as z:
        z.writestr("document.xml", SAMPLE)
        z.writestr("source.pdf", PDF)
        z.writestr(
            "_rels/.rels",
            f'<Relationships xmlns="{OPC}relationships"><Relationship Id="doc" Type="{ROLES}document" Target="document.xml"/><Relationship Id="orig" Type="{ROLES}source" Target="/source.pdf"/></Relationships>',
        )
        z.writestr(
            "[Content_Types].xml",
            f'<Types xmlns="{OPC}content-types"><Default Extension="pdf" ContentType="application/pdf"/><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Override PartName="/document.xml" ContentType="application/vnd.doclang.document+xml"/></Types>',
        )
    return output.getvalue()


@pytest.mark.parametrize("edited,archive", [(False, False), (False, True), (True, False), (True, True)])
def test_tight_save(edited, archive):
    doc = DoclangXDocument(SAMPLE)
    if edited:
        doc.set_heading_level(ROOT + "/heading[1]", 3)
    xml = doc.xml()
    if archive:
        with ZipFile(BytesIO(doc.write_bytes())) as z:
            xml = z.read("document.xml").decode()
    root = ET.fromstring(xml)
    assert root[0].get("level") == ("3" if edited else "2")
    assert root[1][0].tail is None


def test_source_default():
    doc = DoclangXDocument()
    assert doc.read_bytes(source_fixture())
    assert doc.get_source() == (PDF, "application/pdf")


def test_sparse_preservation():
    original = source_fixture()
    doc = DoclangXDocument()
    assert doc.read_bytes(original)
    with ZipFile(BytesIO(original)) as before, ZipFile(BytesIO(doc.write_bytes())) as after:
        assert after.namelist() == before.namelist()
        for member in before.namelist():
            assert before.read(member) == after.read(member)


@pytest.mark.parametrize("encoding", ["UTF-16", "ISO-8859-1", "UTF-8"])
def test_xml_bytes(encoding):
    source = (
        f'<?xml version="1.0" encoding="{encoding}"?><!--keep--><?note test?>'
        '<doclang version="0.12"><heading>Caf<![CDATA[é]]><content>&#13;</content></heading></doclang>'
    )
    data = (HERE / "utf16.dclg").read_bytes() if encoding == "UTF-16" else source.encode(encoding)
    assert data.decode(encoding) == source
    heading = ROOT + "/heading[1]"
    assert validate_xml(data).ok()
    doc = DoclangDocument()
    assert doc.read_xml_bytes(data)
    assert doc.xml_bytes() == data
    assert "".join(ET.fromstring(doc.node_at(heading).to_xml()).itertext()) == "Café\r"
    docx = DoclangXDocument(doc)
    assert docx.read_bytes(docx.write_updated_bytes())
    assert docx.xml_bytes() == data
    assert docx.document_index().at(heading).text == "Café\r"
    if encoding != "UTF-8":
        with pytest.raises(ValueError, match="UTF-8"):
            docx.set_heading_level(heading, 3)
        assert docx.xml_bytes() == data
    report = docx.apply_edits([HeadingLevel(heading, 3)], exact=False, keep_inverse=True)
    assert docx.at(xpath=heading, mode="text") == "Café\r"
    assert "<!--keep--><?note test?>" in docx.xml() and 'encoding="UTF-8"' in docx.xml()
    assert docx.validate().ok()
    docx.undo(report)
    assert docx.xml_bytes() == data


def test_unknown_encoding_and_entity_reference():
    doc = DoclangDocument()
    assert not doc.read_xml_bytes(b'<?xml version="1.0" encoding="unknown-codec"?><doclang/>')
    assert not doc.read_xml_bytes(
        b'<!DOCTYPE doclang [<!ENTITY ext SYSTEM "urn:never">]><doclang><text>&ext;</text></doclang>'
    )
    assert not doc.valid()


def test_comprehensive_merged_table():
    doc = DoclangDocument((HERE.parent / "data/valid/ok_comprehensive.dclg").read_text(encoding="utf-8"))
    table = doc.document_index().table_at(ROOT + "/table[4]")
    assert table.complete, table.diagnostics
    assert table.cell_at(1, 1).text == "A"
    assert table.cell_at(2, 2).text == "G"


def test_version_selection():
    assert DoclangDocument("<doclang/>").version() is None
    assert str(DoclangDocument.empty().version()) == "0.12"
    assert DoclangDocument("<doclang/>").validate().ok()


def test_old_surface():
    assert not DoclangDocument(f'<doclang xmlns="{NS}" version="0.7"><surface/></doclang>').validate().ok()


@pytest.mark.parametrize("values", [(-12, 40, 512, 256), (8, 2, 100, 2, 100, 80, 8, 80)])
def test_positions(values):
    locations = "".join(f'<location value="{v}"/>' for v in values)
    doc = DoclangDocument(f'<doclang xmlns="{NS}" version="0.12"><text>{locations}X</text></doclang>')
    assert doc.validate().ok()
    assert doc.bounding_box(ROOT + "/text[1]") is not None
    assert doc.bounding_box(ROOT + "/text[1]") == (
        (min(values[::2]), min(values[1::2])),
        (max(values[::2]), max(values[1::2])),
    )


@pytest.mark.parametrize("case,body,reading,owners", READINGS, ids=[x[0] for x in READINGS])
def test_reading_routes(case, body, reading, owners):
    body, expected = decode(body), decode(reading)
    xml = f'<doclang version="0.12"><heading>Change</heading><heading>{body}</heading></doclang>'
    doc = DoclangXDocument(xml)
    assert doc.xml() == xml
    heading = ROOT + "/heading[2]"
    inverse = doc.apply_edits([HeadingLevel(heading, 2), Label(heading, "custom")], keep_inverse=True)
    assert doc.at(xpath=heading, mode="text") == expected
    doc.undo(inverse)
    assert doc.xml() == xml
    for edit in ("clean", "level", "set", "clear"):
        if edit == "level":
            doc.set_heading_level(ROOT + "/heading[1]", 3)
        if edit == "set":
            doc.set_description(ROOT + "/heading[1]", "Note")
        if edit == "clear":
            doc.set_description(ROOT + "/heading[1]", None)
        assert doc.at(xpath=heading, mode="text") == expected
        assert DoclangDocument(doc.xml()).at(xpath=heading, mode="text") == expected
        fragment = DoclangNode.from_xml(doc.node_at(heading).to_xml())
        separate = DoclangDocument.empty()
        path = separate.append_child(ROOT, fragment)
        assert separate.at(xpath=path, mode="text") == expected
        loaded = DoclangXDocument(doc.xml())
        assert loaded.create_toc()
        for _ in range(2):
            saved = loaded.write_bytes()
            assert loaded.read_bytes(saved)
            assert loaded.at(xpath=heading, mode="text") == expected
            toc = loaded.get(DocLangXDocumentRole.TABLE_OF_CONTENTS)
            assert toc is not None and toc.at(xpath=heading, mode="text") == expected
            assert toc.validate().ok()
        if case == "comment":
            assert "<!--c--><?note x?>" in loaded.xml()


@pytest.mark.parametrize("host,body,first,second", rows("virtual.tsv"))
def test_virtual_readings(host, body, first, second):
    value = f"<{host}>{body}</{host}>"
    path = ROOT
    if host == "tabular":
        value = f'<picture class="chart">{value}</picture>'
        path += "/picture[1]"
    doc = DoclangDocument(f"<doclang>{value}</doclang>")
    assert doc.at(xpath=path + f"/{host}[1]", mode="text") == first + "\n" + second


def test_equivalent_splits():
    import random

    rng = random.Random(189)
    source = " \tA  é🚀\n\u00a0 B  "
    for _ in range(75):
        parts = []
        for char in source:
            parts.append(rng.choice([char, f"<![CDATA[{char}]]>", f"<bold>{char}</bold>", f"<!--x-->{char}"]))
        doc = DoclangDocument("<doclang><text>" + "".join(parts) + "</text></doclang>")
        assert doc.at(xpath=ROOT + "/text[1]") == "A é🚀 \u00a0 B"


def test_version_reports():
    for minor in range(7, 13):
        v = "0." + str(minor)
        doc = DoclangDocument.empty(v)
        assert doc.version() == DoclangVersion(0, minor)
        report = doc.validate()
        assert report.loaded and report.complete and report.xsd_checked and report.rules_checked
        assert report.declared_version == report.effective_version == v and report.requested_version is None
        assert report.ok() and report.issues == []
    with pytest.raises(ValueError, match="unsupported"):
        DoclangDocument.empty("0.19")
    doc = DoclangDocument("<doclang><heading>A</heading></doclang>")
    assert doc.validate().issues[0]["code"] == "version.missing"
    doc.set_heading_level(ROOT + "/heading[1]", 2)
    assert ET.fromstring(doc.xml()).get("version") is None
    assert not validate_xml(b"<doclang>").loaded
    assert not validate_xml(b'<doclang version="1.2.3"/>').ok()
    unknown = b'<doclang version="0.25"/>'
    report = validate_xml(unknown)
    assert report.loaded and not report.complete and not report.ok()
    assert report.issues[0]["code"] == "version.unsupported"
    fallback = validate_xml(unknown, strict=False)
    assert not fallback.complete and fallback.issues[0]["severity"] == "warning"
    older = DoclangDocument('<doclang version="0.9"><surface/></doclang>')
    assert not older.validate().ok()
    report = older.validate(spec_version="0.12")
    assert report.ok() and report.declared_version == "0.9"
    assert report.requested_version == report.effective_version == "0.12"
    assert str(older.version()) == "0.9"
    versions = (
        '<doclang version="0.10"><track><bdiv/><seconds value="2"/><chapter>A</chapter>'
        '<bdiv/><seconds value="1"/><chapter>B</chapter></track></doclang>'
    )
    timed = DoclangDocument(versions)
    assert {v["code"] for v in timed.validate().issues} >= {
        "track-cue-block-sequence",
        "track-chapter-strictly-increasing",
    }
    assert timed.validate(spec_version="0.12").ok()
    bad = validate_xml(b'<doclang version="0.12"><heading level="0"/><text><xref thread_id="17"/></text></doclang>')
    assert not bad.ok() and bad.complete
    assert {issue["phase"] for issue in bad.issues} == {"xsd", "semantic"}
    assert all(x["xpath"].startswith("/doclang[1]/") and x["message"] for x in bad.issues)


def test_namespace_and_encoding():
    doc = DoclangDocument(f'<d:doclang xmlns:d="{NS}"><d:heading>A</d:heading></d:doclang>')
    assert doc.validate().ok()
    doc.set_heading_level(ROOT + "/heading[1]", 3)
    assert DoclangDocument(doc.xml()).at(xpath=ROOT + "/heading[1]") == "A"
    for bad in (b'<doclang xmlns="urn:other"/>', b'<doclang><text xmlns="urn:other"/></doclang>'):
        assert not validate_xml(bad).ok()
    assert validate_xml("<doclang><text>🚀</text></doclang>".encode("utf-16")).ok()
    assert not validate_xml(b"<doclang>" + b"<text>" * 270 + b"</text>" * 270 + b"</doclang>").loaded


@pytest.mark.parametrize("minor", range(7, 13))
def test_version_differential(tmp_path, minor):
    from doclang import ValidationError, validate

    for body in ("<text>OK</text>", '<heading level="0"/>', "<surface/>"):
        xml = f'<doclang xmlns="{NS}" version="0.{minor}">{body}</doclang>'
        target = tmp_path / "sample.dclg"
        target.write_text(xml, encoding="utf-8")
        try:
            validate(target, xsd_only=True, strict_declared_version=True)
            valid = True
        except ValidationError:
            valid = False
        assert DoclangDocument(xml).validate(xsd_only=True).ok() == valid


def test_cross_version_location():
    doc = DoclangDocument(
        f'<doclang xmlns="{NS}" version="0.11"><text><location value="-1"/><location value="0"/><location value="600"/><location value="1"/></text></doclang>'
    )
    assert "location-value-range" in {v["code"] for v in doc.validate().issues}
    assert doc.validate(spec_version="0.12").ok()
    doc = DoclangDocument(
        '<doclang><head><default_resolution width="200"/></head><text><location value="10" resolution="20"/><location value="5"/><location value="110"/><location value="90"/></text></doclang>'
    )
    assert doc.bounding_box(ROOT + "/text[1]") == ((100, 5), (110, 90))
    assert doc.validate().ok()
    assert not DoclangDocument(doc.xml().replace('value="110"', 'value="80"')).validate().ok()

"""Specification witnesses independent of schema extraction or serializer snapshots."""

import re
from io import BytesIO
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile

import pytest

from doclang import DoclangDocument, DoclangXDocument, element_tag_from_string, xml_name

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
    if (
        (good and tag in {"marker", "hint"}) or (not good and tag in {"field_region", "formula", "code"})
    ) and report.ok() != good:
        pytest.xfail("review step 2 — schema disagrees with the Annex A content model")
    assert report.ok() == good, report.first_error()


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
    if root[1][0].tail and (edited or archive):
        pytest.xfail("review step 2 — writer splits adjacent formatting")
    assert root[1][0].tail is None


@pytest.mark.xfail(strict=True, reason="review step 3 — relationship source with default MIME")
def test_source_default():
    doc = DoclangXDocument()
    assert doc.read_bytes(source_fixture())
    assert doc.get_source() == (PDF, "application/pdf")


@pytest.mark.xfail(strict=True, reason="review step 4 — optional CSVs and declarations")
def test_sparse_preservation():
    original = source_fixture()
    doc = DoclangXDocument()
    assert doc.read_bytes(original)
    with ZipFile(BytesIO(original)) as before, ZipFile(BytesIO(doc.write_bytes())) as after:
        assert after.namelist() == before.namelist()
        for member in before.namelist():
            assert before.read(member) == after.read(member)


@pytest.mark.xfail(strict=True, reason="review step 2 — unspecified, producer and effective versions")
def test_version_selection():
    assert DoclangDocument("<doclang/>").version() is None
    assert str(DoclangDocument.empty().version()) == "0.12"
    assert DoclangDocument("<doclang/>").validate().ok()


@pytest.mark.xfail(strict=True, reason="review step 2 — declared version schema selection")
def test_old_surface():
    assert not DoclangDocument(f'<doclang xmlns="{NS}" version="0.7"><surface/></doclang>').validate().ok()


@pytest.mark.parametrize("values", [(-12, 40, 512, 256), (8, 2, 100, 2, 100, 80, 8, 80)])
@pytest.mark.xfail(strict=True, reason="review step 2 — signed locations and derived quad bounds")
def test_positions(values):
    locations = "".join(f'<location value="{v}"/>' for v in values)
    doc = DoclangDocument(f'<doclang xmlns="{NS}" version="0.12"><text>{locations}X</text></doclang>')
    assert doc.validate().ok()
    assert doc.bounding_box(ROOT + "/text[1]") is not None

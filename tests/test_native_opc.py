"""Independent OPC producer and cross-checks against the public Python packer."""

import warnings
from io import BytesIO
from pathlib import Path
from struct import unpack_from
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo
from zlib import crc32

import pytest

from doclang import ArchiveLimits, DoclangDocument, DoclangXDocument, PackagingError, ValidationError, pack, validate
from doclang import DocLangXDocumentRole as Role

FIXTURE = Path(__file__).parent / "conformance" / "original.dclx"
TYPES = "[Content_Types].xml"
RELS = "_rels/.rels"
ORIGINAL = "assets/paper 1.pdf"
META = "info/origin.xml"
NAME = "Étude 1.pdf"
PAYLOAD = b"%PDF-1.7\nA\0\xffB\r\n"
OPC = "http://schemas.openxmlformats.org/package/2006/"
ROLES = "http://doclang.ai/ns/package/2026/relationships/"
NS = "http://doclang.ai/ns/package/2026/source-metadata"
XML = '<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.12"><heading>Example</heading></doclang>'
H = "/doclang[1]/heading[1]"


def parts():
    return {
        "document.xml": XML,
        ORIGINAL: PAYLOAD,
        TYPES: f"""<t:Types xmlns:t="{OPC}content-types">
        <t:Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
        <t:Override PartName="/document.xml" ContentType="application/vnd.doclang.document+xml"/>
        <t:Default Extension="PDF" ContentType="application/pdf"/>
        <t:Default Extension="abc" ContentType="application/vnd.my-extension"/>
        <t:Override PartName="/{META}" ContentType="application/vnd.doclang.source-metadata+xml"/>
        </t:Types>""",
        META: f'<m:source xmlns:m="{NS}" name="{NAME}"><extra xmlns="urn:extra">opaque</extra></m:source>',
        RELS: f"""<r:Relationships xmlns:r="{OPC}relationships">
        <r:Relationship Id="main" Type="{ROLES}document" Target="/document.xml"/>
        <r:Relationship Id="rId1" Type="urn:extension" Target="other.abc"/>
        <r:Relationship Id="orig" Type="{ROLES}source" Target="/assets/paper%201.pdf"/>
        <r:Relationship Id="meta" Type="{ROLES}source-metadata" Target="{META}"/>
        </r:Relationships>""",
        "other.abc": b"\x00\x01\x02",
    }


def archive(values):
    data = BytesIO()
    with ZipFile(data, "w") as z:
        z.comment = b"archive note"
        for i, (name, payload) in enumerate(values.items()):
            info = ZipInfo(name, (2020, 12, 30, 15, 22, i * 2))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            info.comment = f"member {i}".encode()
            info.extra = b"\xfe\xca\x02\x00ok"
            info.compress_type = ZIP_STORED if name == "other.abc" else ZIP_DEFLATED
            z.writestr(info, payload)
    return data.getvalue()


def test_original(tmp_path):
    doc = DoclangXDocument()
    assert doc.read(str(FIXTURE)), doc.last_error()
    assert Path(doc.source_path()) == FIXTURE
    with ZipFile(FIXTURE) as z:
        assert {p: z.read(p) for p in z.namelist()} == {
            k: v.encode() if isinstance(v, str) else v for k, v in parts().items()
        }
        size = z.getinfo(ORIGINAL).compress_size
    expected = {
        "part_path": ORIGINAL,
        "mimetype": "application/pdf",
        "size": len(PAYLOAD),
        "name": NAME,
        "metadata_path": META,
        "compressed_size": size,
        "crc32": crc32(PAYLOAD),
        "compression_method": 8,
    }
    assert doc.source_info() == expected
    assert doc.part_info(ORIGINAL)["size"] == len(PAYLOAD)
    assert doc.part_info("other.abc")["mimetype"] == "application/vnd.my-extension"
    assert doc.part_info("missing") is None
    assert doc.resolve_src("assets/./paper%201.pdf?x#p2") == ORIGINAL
    assert doc.resolve_src("file:///etc/data") is None
    assert doc.resolve_src("https://example.org") is None
    assert doc.resolve_src("absent.png") is None
    with pytest.raises(ValueError):
        doc.resolve_src("../unsafe")
    output = tmp_path / "chosen"
    doc.extract_source(str(output))
    assert output.read_bytes() == PAYLOAD
    output.write_bytes(b"preserve")
    with pytest.raises((ValueError, RuntimeError)):
        doc.extract_source(str(output))
    assert output.read_bytes() == b"preserve"
    assert doc.get_source() == (PAYLOAD, "application/pdf")
    assert doc.validate_dclx()["ok"], doc.validate_dclx()
    for path in (ORIGINAL, META):
        with pytest.raises(ValueError):
            doc.set_part_bytes(path, b"bad", "text/plain")
        with pytest.raises(ValueError):
            doc.remove_part(path)
    doc.set_heading_level(H, 3)
    saved = tmp_path / "copy.dclx"
    assert doc.write(str(saved))
    validate(saved)
    with ZipFile(saved) as z:
        assert z.read(ORIGINAL) == PAYLOAD
        assert z.read(META) == parts()[META].encode()
        assert z.read(RELS) == parts()[RELS].encode()
        assert b"application/octet-stream" not in z.read(TYPES)
    doc.clear_source()
    assert doc.source_info() is None
    report = doc.validate_dclx()
    assert report["ok"] and {w["path"] for w in report["warnings"]} == {ORIGINAL, META}
    assert doc.get_part_bytes(ORIGINAL) == PAYLOAD
    doc.bind_source(ORIGINAL, name=NAME)
    assert doc.get_source() == (PAYLOAD, "application/pdf")
    with ZipFile(BytesIO(doc.write_bytes())) as z:
        ids = {e.attrib["Id"]: e.attrib["Target"] for e in ET.fromstring(z.read(RELS))}
        assert ids["main"] == "/document.xml" and ids["rId1"] == "other.abc"
        assert len(ids) == 4


@pytest.mark.parametrize(
    ("name", "mime", "part"),
    [
        ("Révision.PDF", "application/pdf", "source.pdf"),
        ("test.html", "text/html", "source.html"),
        ("archive.tar.gz", "application/gzip", "source.tar.gz"),
        ("no-extension", "application/x-unknown", "source"),
        ("x.rels", "text/plain", "source"),
        ("file.ogg", "video/ogg", "source.ogg"),
        (None, "application/octet-stream", "source"),
    ],
)
@pytest.mark.parametrize("payload", [b"", PAYLOAD])
def test_interop(tmp_path, name, mime, part, payload):
    xml = tmp_path / "input.dclg"
    xml.write_text(XML, encoding="utf-8")
    packed = tmp_path / "python.dclx"
    pack(xml, output=packed, source=payload, source_name=name, source_mimetype=mime)
    src = DoclangXDocument()
    assert src.read(str(packed)), src.last_error()
    for i, doc in enumerate([src, DoclangXDocument(XML, source=payload, source_name=name, source_mimetype=mime)]):
        assert doc.get_source() == (payload, mime)
        assert doc.source_info()["name"] == name
        assert doc.source_info()["part_path"] == part
        assert doc.source_info()["size"] == len(payload)
        doc.set_heading_level(H, 2)
        saved = tmp_path / f"native-{i}.dclx"
        assert doc.write(str(saved)), doc.last_error()
        validate(saved)
        with ZipFile(saved) as z:
            assert z.read(part) == payload
            assert ET.fromstring(z.read("document.xml"))[0].attrib["level"] == "2"
            assert (
                next(e for e in ET.fromstring(z.read(RELS)) if e.attrib["Type"] == ROLES + "source").attrib["Target"]
                == part
            )
            if name is not None:
                assert ET.fromstring(z.read("source-metadata.xml")).attrib["name"] == name
        assert doc.read(str(saved))
        dest = tmp_path / f"extracted-{i}"
        doc.extract_source(str(dest))
        assert dest.read_bytes() == payload


def test_pack_escapes_shared_source_target_and_override(tmp_path):
    xml = tmp_path / "input.dclg"
    xml.write_text(XML, encoding="utf-8")
    path = tmp_path / "original.pdf"
    path.write_bytes(PAYLOAD)
    packed = tmp_path / "python.dclx"
    mime = "application/vnd.acme"
    part = "assets/my report% 1.pdf"
    target = "assets/my%20report%25%201.pdf"
    pack(xml, output=packed, assets={"my report% 1.pdf": path}, source=path, source_mimetype=mime)
    with ZipFile(packed) as z:
        assert z.read(part) == PAYLOAD
        assert "source.pdf" not in z.namelist()
        assert any(e.get("Target") == target for e in ET.fromstring(z.read(RELS)))
        assert any(
            e.get("PartName") == "/" + target and e.get("ContentType") == mime for e in ET.fromstring(z.read(TYPES))
        )
    validate(packed)
    doc = DoclangXDocument()
    assert doc.read(str(packed)), doc.last_error()
    assert doc.validate_archive().ok()
    assert doc.resolve_src(target) == doc.source_info()["part_path"] == part
    assert doc.get_source() == (PAYLOAD, mime)


def test_override_and_unknown_name():
    data = parts()
    data[TYPES] = (
        data[TYPES]
        .replace("application/pdf", "text/plain")
        .replace("</t:Types>", '<t:Override PartName="/assets/paper%201.pdf" ContentType="application/pdf"/></t:Types>')
    )
    data[META] = data[META].replace(f' name="{NAME}"', "")
    doc = DoclangXDocument()
    assert doc.read_bytes(archive(data)), doc.last_error()
    assert doc.source_info()["name"] is None
    assert doc.get_source() == (PAYLOAD, "application/pdf")
    assert doc.read_bytes(doc.write_bytes())
    assert doc.get_source() == (PAYLOAD, "application/pdf")
    assert doc.get_part_bytes(META) == data[META].encode()


@pytest.mark.parametrize(
    ("path", "old", "new", "message"),
    [
        (RELS, "/assets/paper%201.pdf", "missing", "invalid_source_target"),
        (RELS, "/assets/paper%201.pdf", "../assets/paper%201.pdf", "invalid_source_target"),
        (RELS, "/assets/paper%201.pdf", "%2e%2e/assets/paper%201.pdf", "invalid_source_target"),
        (RELS, "/assets/paper%201.pdf", "assets%2Fpaper%201.pdf", "invalid_source_target"),
        (RELS, "/assets/paper%201.pdf", "https://example.org/assets/paper%201.pdf", "invalid_source_target"),
        (RELS, 'Id="orig"', 'Id="orig" TargetMode="External"', "invalid_source_target"),
        (RELS, 'Id="orig"', 'Id="main"', "relationship_id"),
        (RELS, 'Type="urn:extension"', f'Type="{ROLES}source"', "duplicate_source_role"),
        (RELS, 'Type="urn:extension"', f'Type="{ROLES}source-metadata"', "duplicate_source_role"),
        (RELS, 'Type="urn:extension"', f'Type="{ROLES}document"', "document_relation_count"),
        (RELS, 'Type="' + ROLES + 'source"', 'Type="urn:other"', "orphan_source_metadata"),
        (META, NS, "urn:incorrect", "invalid_source_metadata_root"),
        (META, NAME, "../outside", "invalid source display name"),
        (TYPES, "application/vnd.doclang.source-metadata+xml", "application/xml", "invalid_source_metadata_type"),
        (TYPES, 'Extension="PDF"', 'Extension="other"', "invalid_source_type"),
    ],
)
def test_broken_relationships(tmp_path, path, old, new, message):
    data = parts()
    data[path] = data[path].replace(old, new)
    broken = tmp_path / "invalid.dclx"
    broken.write_bytes(archive(data))
    doc = DoclangXDocument()
    assert not doc.read(str(broken))
    assert message in doc.last_error()
    assert list(tmp_path.iterdir()) == [broken]
    with pytest.raises(ValidationError):
        validate(broken)


def test_ambiguous_targets_and_silent_aliases():
    data = parts()
    data["assets/paper%201.pdf"] = b"alias"
    doc = DoclangXDocument()
    assert not doc.read_bytes(archive(data))
    assert "ambiguous" in doc.last_error()
    assert doc.read(str(FIXTURE))
    for name in ("assets/paper%201.pdf", "assets/PAPER 1.pdf", "DOCUMENT.XML"):
        with pytest.raises(ValueError):
            doc.set_part_bytes(name, b"alias", "application/pdf")
        assert doc.get_source() == (PAYLOAD, "application/pdf")


def test_shared_source(tmp_path):
    xml = tmp_path / "source.dclg"
    xml.write_text(XML.replace("<heading>Example</heading>", "<track/>"), encoding="utf-8")
    sound = tmp_path / "a.mp3"
    sound.write_bytes(PAYLOAD)
    path = tmp_path / "media.dclx"
    pack(xml, output=path, source=sound, audio={1: sound}, source_name="episode.mp3")
    doc = DoclangXDocument()
    assert doc.read(str(path)), doc.last_error()
    assert doc.source_info()["part_path"] == "audio/1.mp3"
    doc.clear_source()
    assert doc.get_source() is None and doc.get_part_bytes("audio/1.mp3") == PAYLOAD
    doc.bind_source("audio/1.mp3", name="episode.mp3")
    doc.set_source(b"replacement", "text/plain")
    assert doc.get_part_bytes("audio/1.mp3") == PAYLOAD
    doc.bind_source("audio/1.mp3", name="episode.mp3")
    assert doc.read_xml(XML)
    assert doc.source_info()["part_path"] == "source.mp3"
    assert doc.source_info()["name"] == "episode.mp3"
    assert doc.get_part_bytes("audio/1.mp3") is None
    assert doc.get_source() == (PAYLOAD, "audio/mpeg")


def test_extraction_error_discards_staging(tmp_path):
    # Metadata access must not eagerly inflate the corrupt member.
    data = bytearray(FIXTURE.read_bytes())
    offset = data.index(ORIGINAL.encode(), data.index(b"PK\x01\x02")) - 46
    assert data[offset : offset + 4] == b"PK\x01\x02"
    data[offset + 16] ^= 1
    with ZipFile(FIXTURE) as source:
        data[source.getinfo(ORIGINAL).header_offset + 14] ^= 1
    doc = DoclangXDocument()
    assert doc.read_bytes(bytes(data)), doc.last_error()
    assert doc.source_info()["size"] == len(PAYLOAD)
    with pytest.raises((ValueError, RuntimeError)):
        doc.extract_source(str(tmp_path / "output"))
    assert list(tmp_path.iterdir()) == []
    with pytest.raises((ValueError, RuntimeError)):
        doc.get_source()
    with pytest.raises((ValueError, RuntimeError)):
        doc.get_part_bytes(ORIGINAL)
    # Raw mode never inflates the corrupt member, and makes no claim about its CRC.
    with ZipFile(BytesIO(doc.write_updated_bytes())) as copied:
        assert copied.testzip() == ORIGINAL
    with pytest.raises(ValueError, match="CRC"):
        doc.write_updated_bytes(verify=True)
    with pytest.raises(ValueError, match="CRC"):
        doc.write_updated(str(tmp_path / "bad.dclx"), verify=True)
    assert list(tmp_path.iterdir()) == []


def test_explicit_source_binding_and_sparse_pages():
    doc = DoclangXDocument(XML)
    for path in ("pages/10.png", "pages/2.jpg", "assets/é.txt", "source/document"):
        doc.set_part_bytes(path, b"data", "image/png" if path.endswith("png") else "text/plain")
    assert doc.page_images() == ["pages/2.jpg", "pages/10.png"]
    assert doc.source_info() is None
    doc.bind_source("assets/é.txt")
    assert doc.get_source() == (b"data", "text/plain")
    assert doc.resolve_src("/assets/%C3%A9.txt") == "assets/é.txt"
    with pytest.raises(ValueError):
        doc.bind_source("assets/missing")
    assert doc.source_info()["part_path"] == "assets/é.txt"
    doc.clear_source()
    assert doc.get_part_bytes("assets/é.txt") == b"data"


@pytest.mark.parametrize(
    ("path", "code"),
    [
        ("pages/4.png", "invalid_media_index"),
        ("pages/1.gif", "invalid_media_index"),
        ("pages/2.jpg", "duplicate_media"),
        ("audio/3.mp3", "invalid_media_index"),
        ("audio/2.ogg", "duplicate_media"),
        ("video/0.webm", "invalid_media_index"),
    ],
)
def test_media_positions_and_relative_references(tmp_path, path, code):
    # Both modalities may be present for the second (nested) track.
    base = XML.replace(
        "<heading>Example</heading>",
        '<page_break/><track><bdiv/><track><bdiv/>hi</track></track><page_break/><picture><src uri="assets/paper%201.pdf"/></picture>',
    )
    data = parts()
    data["document.xml"] = base
    types = {
        "mp3": "audio/mpeg",
        "ogg": "audio/ogg",
        "png": "image/png",
        "jpg": "image/jpeg",
        "webm": "video/webm",
        "gif": "image/gif",
    }
    data[TYPES] = data[TYPES].replace(
        "</t:Types>",
        "".join(f'<t:Default Extension="{k}" ContentType="{v}"/>' for k, v in types.items()) + "</t:Types>",
    )
    data.update({"audio/2.mp3": b"audio", "video/2.webm": b"video", "pages/2.png": b"raster"})
    file = tmp_path / "media.dclx"
    file.write_bytes(archive(data))
    doc = DoclangXDocument()
    assert doc.read(str(file)), doc.last_error()
    assert doc.validate_dclx()["ok"], doc.validate_dclx()
    validate(file)
    assert doc.page_images() == ["pages/2.png"]
    data[path] = b"bad"
    file = tmp_path / "bad.dclx"
    file.write_bytes(archive(data))
    assert doc.read(str(file)), doc.last_error()
    assert code in {err["code"] for err in doc.validate_dclx()["errors"]}
    with pytest.raises(ValidationError):
        validate(file)


def member_record(data, info):
    offset = info.header_offset
    name, extra = unpack_from("<HH", data, offset + 26)
    return data[offset : offset + 30 + name + extra + info.compress_size]


def assert_preserved(before, after, changed):
    with ZipFile(BytesIO(before)) as a, ZipFile(BytesIO(after)) as b:
        assert b.testzip() is None and b.comment == a.comment
        assert a.namelist() == b.namelist()
        for old, new in zip(a.infolist(), b.infolist()):
            for field in [
                "filename",
                "date_time",
                "comment",
                "create_system",
                "external_attr",
                "internal_attr",
                "extra",
                "compress_type",
            ]:
                assert getattr(old, field) == getattr(new, field), (old.filename, field)
            if old.filename not in changed:
                assert member_record(before, old) == member_record(after, new)
                assert a.read(old) == b.read(new)
                assert old.CRC == new.CRC
            else:
                assert a.read(old) != b.read(new)


def test_copy_and_retry(tmp_path):
    original = FIXTURE.read_bytes()
    doc = DoclangXDocument()
    assert doc.read(str(FIXTURE))
    assert doc.write_updated_bytes() == original
    doc.set_heading_level(H, 4)
    path = tmp_path / "saved.dclx"
    path.write_bytes(b"existing")
    for destination in (path, tmp_path / "missing" / "folder" / "x.dclx", FIXTURE):
        with pytest.raises(ValueError):
            doc.write_updated(str(destination))
    assert path.read_bytes() == b"existing"
    assert FIXTURE.read_bytes() == original
    assert list(tmp_path.iterdir()) == [path]
    out = tmp_path / "archive.dclx"
    doc.write_updated(str(out), verify=True)
    edited = out.read_bytes()
    assert_preserved(original, edited, {"document.xml"})
    assert edited == doc.write_updated_bytes() == doc.write_bytes()
    for _ in range(2):
        assert doc.read_bytes(edited)
        assert doc.write_updated_bytes(verify=True) == edited
        assert doc.get_source() == (PAYLOAD, "application/pdf")
        assert doc.at(xpath=H, mode="text") == "Example"


@pytest.mark.parametrize("seekable", [True, False])
@pytest.mark.parametrize("force_zip64", [True, False])
def test_stream_descriptors_and_zip64(seekable, force_zip64):
    class Sequential(BytesIO):
        def seek(self, *args, **kwargs):
            raise OSError("not seekable")

    stream = BytesIO() if seekable else Sequential()
    with ZipFile(stream, "w", ZIP_DEFLATED) as z:
        z.comment = b"footer"
        z.writestr("assets/", b"")
        for path, content in parts().items():
            with z.open(path, "w", force_zip64=force_zip64) as dst:
                dst.write(content.encode() if isinstance(content, str) else content)
    data = stream.getvalue()
    doc = DoclangXDocument()
    assert doc.read_bytes(data), doc.last_error()
    assert data == doc.write_updated_bytes()
    doc.set_heading_level(H, 2)
    updated = doc.write_updated_bytes(verify=True)
    assert_preserved(data, updated, {"document.xml"})
    assert doc.read_bytes(updated), doc.last_error()


def test_changed_part_set_and_csv_states(tmp_path):
    table = "annotations/properties.csv"
    entities = "annotations/entities.csv"
    header = b"type,xpath,label,confidence"
    data = parts()
    data[TYPES] = data[TYPES].replace(
        "</t:Types>",
        '<t:Default Extension="csv" ContentType="text/csv"/><t:Default Extension="bib" ContentType="application/x-bibtex"/></t:Types>',
    )
    data[table] = header + b"\r\n"
    data["annotations/instances.csv"] = (
        b"type,subtype,xpath,conf,ehash,ihash,char_i,char_j,name,original\ntype,sub,/doclang[1]/heading[1],1,7,9,0,7,Example,Example\n"
    )
    data["annotations/edges.csv"] = b"\x00legacy"
    data["annotations/references.bib"] = b"unrecognized"
    data["annotations/other.abc"] = b"unrecognized"
    doc = DoclangXDocument()
    original = archive(data)
    assert doc.read_bytes(original), doc.last_error()
    assert doc.entities()[0]["name"] == "Example"
    assert doc.properties() == []
    assert doc.write_updated_bytes() == original
    doc.set_entities([])
    doc.set_properties([{"type": "lang", "xpath": H, "label": "en", "confidence": 1.0}])
    doc.remove_part("annotations/other.abc")
    doc.set_part_bytes("annotations/edges.csv", b"edited", "text/csv")
    doc.set_part_text("vendor/extra.txt", "hello", "text/plain")
    updated = doc.write_updated_bytes()
    with ZipFile(BytesIO(updated)) as z:
        assert z.read(entities).splitlines() == [b"type,subtype,name,ehash,count"]
        assert b",en," in z.read(table)
        assert z.read("annotations/references.bib") == b"unrecognized"
        assert "annotations/other.abc" not in z.namelist()
        assert z.read("annotations/edges.csv") == b"edited"
        assert z.read("vendor/extra.txt") == b"hello"
        assert z.read(RELS) == data[RELS].encode()
    assert doc.read_bytes(updated)
    assert doc.entities() == []
    doc.remove_part(entities)
    doc.remove_part(table)
    doc.remove_part("vendor/extra.txt")
    saved = tmp_path / "sparse.dclx"
    doc.write_updated(str(saved))
    with ZipFile(saved) as z:
        assert entities not in z.namelist() and table not in z.namelist()
        assert b"vendor/extra.txt" not in z.read(TYPES)
    assert doc.read(str(saved))
    assert doc.entities()[0]["ehash"] == 7


@pytest.mark.parametrize(
    "csv",
    [
        b"",
        b"wrong,header",
        b"type,xpath,label,confidence\nvalue,only",
        b'type,xpath,label,confidence\n"unclosed',
        b'type,xpath,label,confidence\na,b,c,1"2"',
        b'type,xpath,label,confidence\n"quoted"x,b,c,1',
    ],
)
def test_invalid_optional_table(csv):
    data = parts()
    data["annotations/properties.csv"] = csv
    doc = DoclangXDocument()
    assert not doc.read_bytes(archive(data))
    assert "properties.csv" in doc.last_error()


TOC = XML.replace("Example", '<href uri="#%2Fdoclang%5B1%5D%2Fheading%5B1%5D"/>Example')
SIDECAR_MIME = "application/vnd.doclang.document+xml"
PROPERTIES = 'type,xpath,label,confidence\r\nlang,/doclang[1]/heading[1],"a, ""b""\r\nc",1.25\r\n'
INSTANCES = "type,subtype,xpath,conf,ehash,ihash,char_i,char_j,name,original\nperson,,/doclang[1]/heading[1],5,5,6,0,7,Example,Example"
ENTITIES = "type,subtype,name,ehash,count\nperson,,Example,5,1"
RELATIONS = "name,conf,hash_i,hash_j\n"
ANNOTATIONS = {
    "properties.csv": PROPERTIES,
    "instances.csv": INSTANCES,
    "entities.csv": ENTITIES,
    "relations.csv": RELATIONS,
    "summary.dclg": XML.replace("0.12", "0.9"),
    "concepts.dclg": XML,
    "references.dclg": XML,
    "toc.dclg": TOC,
}


def annotated_parts(**annotations):
    data = parts()
    data[TYPES] = data[TYPES].replace(
        "</t:Types>",
        '<t:Default Extension="csv" ContentType="text/csv"/>'
        f'<t:Default Extension="dclg" ContentType="{SIDECAR_MIME}"/></t:Types>',
    )
    data.update({f"annotations/{name}": content for name, content in annotations.items()})
    return data


def test_imported_absolute_paths_keep_their_spelling_until_rewritten(tmp_path):
    path = "/d:doclang/d:heading[01]"
    data = annotated_parts(**{"properties.csv": PROPERTIES.replace(H, path)})
    file = tmp_path / "paths.dclx"
    original = archive(data)
    file.write_bytes(original)
    validate(file)
    doc = DoclangXDocument()
    assert doc.read_bytes(original), doc.last_error()
    assert doc.properties()[0]["xpath"] == path
    assert doc.write_updated_bytes() == original
    doc.set_properties(doc.properties())
    assert doc.properties()[0]["xpath"] == H
    copy = DoclangXDocument()
    assert copy.read_bytes(doc.write_updated_bytes())
    assert copy.properties() == doc.properties()


def test_annex_b_optional_parts(tmp_path):
    data = annotated_parts(**ANNOTATIONS)
    data["governance/policy.abc"] = b"arbitrary"
    original = archive(data)
    path = tmp_path / "annotated.dclx"
    path.write_bytes(original)
    with warnings.catch_warnings():
        warnings.simplefilter("error", UserWarning)
        validate(path, spec_version="0.12")
    doc = DoclangXDocument()
    assert doc.read(str(path)), doc.last_error()
    assert doc.properties()[0]["label"] == 'a, "b"\r\nc'
    assert doc.validate_dclx() == {"ok": True, "errors": [], "warnings": []}
    assert doc.write_updated_bytes() == original


@pytest.mark.parametrize(
    ("filename", "value"),
    [
        ("properties.csv", PROPERTIES.replace(H, "heading[1]")),
        ("instances.csv", INSTANCES.replace(H, "")),
        ("instances.csv", INSTANCES.replace(H, "//heading[1]")),
        ("properties.csv", PROPERTIES.replace(H, H + "/")),
        ("properties.csv", PROPERTIES.replace("label,confidence", "confidence,label")),
        ("properties.csv", PROPERTIES.replace("1.25", "inf")),
        ("properties.csv", PROPERTIES + 'x,y,"unclosed'),
        ("instances.csv", INSTANCES.replace("0,7", "8,7")),
        ("instances.csv", INSTANCES.replace("5,6,0", "18446744073709551616,6,0")),
        ("entities.csv", ENTITIES.replace("ehash", "EHASH")),
        ("relations.csv", RELATIONS + "related,0.8,5"),
        ("summary.dclg", XML.replace("<heading>", '<heading level="0">')),
        ("references.dclg", "<wrong/>"),
        ("concepts.dclg", XML.replace("heading", "bogus")),
        ("toc.dclg", XML),
        ("toc.dclg", TOC.replace("heading%5B1", "heading%5B2")),
        ("toc.dclg", TOC.replace("%2F", "/")),
        ("toc.dclg", TOC.replace("<heading>", "<text>").replace("</heading>", "</text>")),
    ],
)
def test_annex_b_invalid_annotation(tmp_path, filename, value):
    path = tmp_path / "invalid.dclx"
    path.write_bytes(archive(annotated_parts(**{filename: value})))
    with pytest.raises(ValidationError) as exc:
        validate(path)
    assert {e["location"] for e in exc.value.archive_errors} == {f"annotations/{filename}"}
    assert not exc.value.xsd_errors and not exc.value.schematron_errors
    validate(path, xsd_only=True)
    doc = DoclangXDocument()
    assert not doc.read(str(path))
    assert filename in doc.last_error()
    assert not doc.valid() and not doc.has_archive()
    failed = doc.validate_archive()
    assert not failed.ok() and not failed.loaded and not failed.complete
    assert failed.issues[0]["phase"] == "load" and filename in failed.first_error()


@pytest.mark.parametrize("filename", ANNOTATIONS)
def test_annex_b_overrides_take_precedence(tmp_path, filename):
    data = annotated_parts(**{filename: ANNOTATIONS[filename]})
    part = f"annotations/{filename}"
    data[TYPES] = data[TYPES].replace(
        "</t:Types>", f'<t:Override PartName="/{part}" ContentType="text/plain"/></t:Types>'
    )
    path = tmp_path / "invalid.dclx"
    path.write_bytes(archive(data))
    with pytest.raises(ValidationError) as exc:
        validate(path)
    assert [e["location"] for e in exc.value.archive_errors] == [part]
    doc = DoclangXDocument()
    assert doc.read(str(path)), doc.last_error()
    assert [e["path"] for e in doc.validate_dclx()["errors"]] == [part]


def test_markup_excludes_custom_payload(tmp_path):
    data = parts()
    data["document.xml"] = XML.replace(
        "<heading>Example</heading>",
        '<text><custom><data xmlns="urn:vendor"><track/><page_break/><src uri="missing.abc"/></data></custom>Hi</text>',
    )
    data["assets/raw%20part.abc"] = b"ok"
    data[RELS] = data[RELS].replace(
        "</r:Relationships>",
        '<r:Relationship Id="extra" Type="urn:extra" Target="assets/raw%20part.abc"/></r:Relationships>',
    )
    path = tmp_path / "custom.dclx"
    path.write_bytes(archive(data))
    with warnings.catch_warnings():
        warnings.simplefilter("error", UserWarning)
        validate(path)
    doc = DoclangXDocument()
    assert doc.read_bytes(path.read_bytes())
    report = doc.validate_dclx()
    assert report["ok"] and not report["warnings"], report
    data[TYPES] = data[TYPES].replace("</t:Types>", '<t:Default Extension="png" ContentType="image/png"/></t:Types>')
    data["pages/2.png"] = data["audio/1.abc"] = b"unexpected"
    path.write_bytes(archive(data))
    with pytest.raises(ValidationError) as exc:
        validate(path)
    expected = {"pages/2.png", "audio/1.abc"}
    assert {e["location"] for e in exc.value.archive_errors} == expected
    assert doc.read_bytes(path.read_bytes())
    assert {e["path"] for e in doc.validate_dclx()["errors"]} == expected


@pytest.mark.parametrize("name", ["DOCUMENT.XML", "assets/./other.abc", "a//b.abc", "C:/path.abc"])
def test_unsafe_or_ambiguous_part_names(tmp_path, name):
    data = archive({**parts(), name: b""})
    path = tmp_path / "bad.dclx"
    path.write_bytes(data)
    with pytest.raises(PackagingError):
        validate(path)
    assert not DoclangXDocument().read_bytes(data)


def test_declared_sidecar_version_and_custom_backend(tmp_path):
    seen = []

    class Backend:
        def validate(self, xml_path, *, schema_path, allow_empty_namespace=False):
            seen.append((xml_path, schema_path, allow_empty_namespace))
            return []

    data = annotated_parts(**{"summary.dclg": ANNOTATIONS["summary.dclg"], "toc.dclg": TOC})
    path = tmp_path / "documents.dclx"
    path.write_bytes(archive(data))
    validate(path, schematron=Backend(), spec_version="0.12")
    assert [entry.name for entry, _, _ in seen] == ["document.xml", "summary.dclg", "toc.dclg"]
    assert seen[0][1] == seen[2][1] != seen[1][1]
    assert all(allow and not entry.exists() for entry, _, allow in seen)
    data["annotations/summary.dclg"] = XML.replace("0.12", "0.99")
    path.write_bytes(archive(data))
    with pytest.raises(ValidationError) as exc:
        validate(path, strict_declared_version=True)
    assert [e["location"] for e in exc.value.archive_errors] == ["annotations/summary.dclg"]


def test_failed_load_prevents_save_and_allows_retry(tmp_path):
    doc = DoclangXDocument(XML)
    bad = parts()
    bad[RELS] = bad[RELS].replace("assets/paper%201.pdf", "missing.pdf")
    for payload in (b"bad", archive(bad), archive(annotated_parts(**{"entities.csv": "bad"}))):
        assert not doc.read_bytes(payload)
        assert not doc.valid() and not doc.has_archive()
        assert not doc.validate_archive().loaded
        for save in (doc.write_bytes, doc.write_updated_bytes):
            with pytest.raises(ValueError, match="loaded main document"):
                save()
        output = tmp_path / "empty.dclx"
        assert not doc.write(str(output))
        with pytest.raises((RuntimeError, ValueError)):
            doc.write_updated(str(output))
        assert not output.exists()
        assert doc.read(str(FIXTURE))
        assert doc.validate_archive().ok() and doc.write_updated_bytes() == FIXTURE.read_bytes()


def test_archive_diagnostics():
    doc = DoclangXDocument()
    assert doc.read(str(FIXTURE.with_name("diagnostics.dclg")))
    first = doc.validate_archive()
    assert first.loaded and first.complete and not first.ok() and first.scope == "archive"
    assert first.xsd_checked and first.rules_checked and len(first.xsd_errors) == 2
    assert doc.read(str(FIXTURE))
    assert doc.validate_archive().ok()
    doc.clear_source()
    warnings = doc.validate_archive()
    assert warnings.ok() and len(warnings.issues) == 2
    assert all(i["severity"] == "warning" and i["code"] == "unreferenced_part" for i in warnings.issues)
    del doc
    assert len(first.issues) == 4
    assert all(
        i["severity"] == "error" and i["spec_version"] == "0.12" and i["part"] == "document.xml" for i in first.issues
    )
    assert {i["xpath"] for i in first.issues if i["phase"] == "xsd"} == {H, "/doclang[1]/heading[2]"}
    assert {i["code"]: i["xpath"] for i in first.issues if i["phase"] == "archive"} == {
        "missing_source_part": "/doclang[1]/picture[1]/src[1]",
        "invalid_source_uri": "/doclang[1]/picture[2]/src[1]",
    }


def test_archive_diagnostic_scope():
    doc = DoclangXDocument(XML)
    assert doc.set(Role.SUMMARY, DoclangDocument("<doclang><text>Summary</text></doclang>"))
    report = doc.validate_archive(spec_version="0.11")
    assert report.ok() and report.effective_version == "0.11"
    assert {(i["code"], i["part"], i["spec_version"]) for i in report.issues} == {
        ("version.override", "document.xml", "0.11"),
        ("version.missing", "annotations/summary.dclg", "0.12"),
    }
    doc.set_heading_level(H, 2)
    assert "stale_sidecars" in {i["code"] for i in doc.validate_archive().issues}
    future = DoclangXDocument(XML.replace("0.12", "0.99"))
    assert not future.validate_archive().ok()
    fallback = future.validate_archive(strict=False)
    assert fallback.ok() and not fallback.complete and fallback.effective_version == "0.12"


def test_missing_src_before_first_save():
    doc = DoclangXDocument(
        XML.replace("<heading>Example</heading>", '<picture><src uri="assets/missing.png"/></picture>')
    )
    for candidate in (doc, DoclangXDocument()):
        if candidate is not doc:
            assert candidate.read_bytes(doc.write_bytes())
        assert candidate.resolve_src("#self") == candidate.resolve_src("document.xml") == "document.xml"
        assert [e["code"] for e in candidate.validate_dclx()["errors"]] == ["missing_source_part"]
    doc.set_part_bytes("assets/missing.png", b"payload", "image/png")
    assert doc.validate_dclx()["ok"]


@pytest.mark.parametrize("field", ["max_archive_bytes", "max_entry_bytes", "max_total_bytes"])
def test_limits_before_standalone_allocation(tmp_path, field):
    doc = DoclangXDocument()
    path = tmp_path / "small.dclg"
    path.write_bytes(XML.encode())
    limits = ArchiveLimits()
    setattr(limits, field, len(XML) - 1)
    assert not doc.read(str(path), limits)
    assert "limit" in doc.last_error()
    setattr(limits, field, len(XML))
    assert doc.read(str(path), limits)


def test_failed_save_keeps_review_and_dangling_toc(tmp_path):
    doc = DoclangXDocument(XML)
    doc.set_properties([{"type": "lang", "xpath": H, "label": "en", "confidence": 1.0}])
    assert doc.set(Role.SUMMARY, DoclangDocument(XML))
    assert doc.create_toc()
    doc.set_heading_level(H, 2)
    assert doc.annotations_stale() and doc.sidecars_stale()
    assert doc.create_toc(force=True)
    assert doc.sidecars_stale()
    with pytest.raises(ValueError):
        doc.write_updated_bytes()
    with pytest.raises(ValueError):
        doc.write_updated(str(tmp_path), allow_stale_annotations=True, allow_stale_sidecars=True)
    assert doc.annotations_stale() and doc.sidecars_stale()
    doc.write_updated(str(tmp_path / "reviewed.dclx"), allow_stale_annotations=True, allow_stale_sidecars=True)
    assert not doc.annotations_stale() and not doc.sidecars_stale()
    doc.delete(H)
    with pytest.raises(ValueError, match="does not resolve"):
        doc.write_updated_bytes(allow_stale_annotations=True, allow_stale_sidecars=True)


@pytest.mark.parametrize(
    "field", ["max_archive_bytes", "max_entries", "max_entry_bytes", "max_total_bytes", "max_compression_ratio"]
)
def test_limits(tmp_path, field):
    doc = DoclangXDocument()
    limits = ArchiveLimits()
    setattr(limits, field, 1)
    assert not doc.read(str(FIXTURE), limits)
    assert not doc.read_bytes(FIXTURE.read_bytes(), limits)


@pytest.mark.parametrize(("field", "mask"), [(8, 1), (10, 0x40)])
def test_unsupported_flags_and_methods(field, mask):
    data = bytearray(FIXTURE.read_bytes())
    offset = data.index(ORIGINAL.encode(), data.index(b"PK\x01\x02")) - 46
    data[offset + field] |= mask
    doc = DoclangXDocument()
    assert not doc.read_bytes(bytes(data))
    assert "unsupported" in doc.last_error()

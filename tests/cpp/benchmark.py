"""Drive the native benchmark with deterministic files and reject incorrect outputs."""

import argparse
import json
import random
import struct
import subprocess
import tempfile
from pathlib import Path
from xml.etree import ElementTree
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

OPC = "http://schemas.openxmlformats.org/package/2006/"
ROLES = "http://doclang.ai/ns/package/2026/relationships/"
TYPES = f"""<Types xmlns="{OPC}content-types">
  <Default Extension="bin" ContentType="application/octet-stream"/>
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Override PartName="/document.xml" ContentType="application/vnd.doclang.document+xml"/>
</Types>"""
RELS = f"""<Relationships xmlns="{OPC}relationships">
  <Relationship Id="doc" Type="{ROLES}document" Target="document.xml"/>
  <Relationship Id="original" Type="{ROLES}source" Target="/source.bin"/>
  <Relationship Id="preview" Type="urn:example:preview" Target="preview.bin"/>
</Relationships>"""


def check(ok: bool, reason: str) -> None:
    if not ok:
        raise ValueError(reason)


def markup(table: bool, count: int, edits: int = 0, *, located: bool = False) -> bytes:
    # Build the expected output separately from the C++ planner. Exercise
    # quoting, ignored comments and adjacent formatting on every target.
    changed = {i * count // edits for i in range(1, edits + 1)}
    locations = "".join(f'<location value="{n}"/>' for n in (1, 2, 3, 4)) if located else ""
    chunks = ['<doclang version="0.12">\r\n']
    if table:
        chunks.append("<table>")
    for i in range(1, count + 1):
        if table:
            chunks.append("<fcel/>")
        label = "reviewed" if i in changed else "initial"
        chunks.append(f"<text><label value='{label}'/>{locations}<!--keep--><bold>A</bold><italic>B</italic>{i}</text>")
        if table and i % 20 == 0:
            chunks.append("<nl/>")
        chunks.append("\r\n")
    if table:
        chunks.append("</table>")
    chunks.append("</doclang>")
    return "".join(chunks).encode()


def member(name: str) -> ZipInfo:
    info = ZipInfo(name, (2025, 12, 24, 12, 0, 0))
    info.compress_type = ZIP_DEFLATED
    info.create_system = 3
    info.external_attr = 0o100644 << 16
    info.extra = b"\xfe\xca\x02\x00ok"
    info.comment = f"preserve {name}".encode()
    return info


def make_archive(path: Path, xml: bytes, mb: int) -> None:
    rng = random.Random(189)
    with ZipFile(path, "x") as archive:
        archive.comment = b"DocLang preserving save"
        archive.writestr(member("document.xml"), xml)
        archive.writestr(member("_rels/.rels"), RELS)
        archive.writestr(member("[Content_Types].xml"), TYPES)
        archive.writestr(member("preview.bin"), b"P" + rng.randbytes(262143))
        with archive.open(member("source.bin"), "w") as stream:
            for _ in range(mb):
                stream.write(rng.randbytes(1_000_000))


def local_size(stream, item: ZipInfo) -> int:
    stream.seek(item.header_offset + 26)
    name, extra = struct.unpack("<HH", stream.read(4))
    return 30 + name + extra + item.compress_size


def check_archive(original: Path, output: Path, expected: bytes) -> int:
    with ZipFile(original) as source, ZipFile(output) as saved, original.open("rb") as left, output.open("rb") as right:
        check(source.namelist() == saved.namelist() and source.comment == saved.comment, "ZIP manifest")
        for a, b in zip(source.infolist(), saved.infolist()):
            for attr in (
                "date_time",
                "compress_type",
                "flag_bits",
                "external_attr",
                "internal_attr",
                "comment",
                "extra",
            ):
                check(getattr(a, attr) == getattr(b, attr), f"{a.filename} changed {attr}")
            if a.filename == "document.xml":
                check(saved.read(a.filename) == expected, "DCLX XML differs from the independently generated output")
                continue
            size = local_size(left, a)
            check(size == local_size(right, b) and a.CRC == b.CRC and a.file_size == b.file_size, a.filename)
            left.seek(a.header_offset)
            right.seek(b.header_offset)
            while size:
                n = min(1_048_576, size)
                chunk = left.read(n)
                check(len(chunk) == n and chunk == right.read(n), f"changed compressed record {a.filename}")
                size -= n
        return source.getinfo("source.bin").compress_size


def check_counts(row, zipped: bool, verify: bool, nodes: int) -> None:
    check(row["walks"] == 1 and row["visited"] == nodes, "expected one complete resolution traversal")
    check(row["other_reads"] == 0, "validation or indexing expanded an extra member")
    if zipped:
        check(row["open_reads"] == 3 and row["selected_reads"] == 1, "unexpected ZIP reads")
        check(row["save_reads"] == int(verify), "unexpected inflation on save")
        check(row["encoded"] == 1 and row["copied"] == 4, "unexpected member rewrite")
        check(row["verified"] == (4 if verify else 0), "integrity policy")


def structural_markup(count: int, edits: int = 0) -> bytes:
    """Construct flat input or the expected nested output independently."""
    chosen = {i * count // edits for i in range(1, edits + 1)}
    pages = []
    for i in range(1, count + 1):
        thread = '<thread thread_id="1"/>' if i in chosen else ""
        a, b = f"<text>{thread}A{i}</text>", f"<text>B{i}</text>"
        if edits:
            pages.append(f'<heading>M{a}<heading level="3">S{b}</heading></heading>')
        else:
            pages.append(f'<heading>M</heading>{a}<heading level="3">S</heading>{b}')
    return ('<doclang version="0.12">' + "<page_break/>".join(pages) + "</doclang>").encode()


def check_structure(row, expected: bytes, count: int, edits: int, zipped: bool, verify: bool) -> None:
    check(row["steps"] == 8 * edits + 6, "unexpected number of XPath steps")
    check(row["builds"] == 5, "expected one candidate per change and none for the no-op")
    wrapper = len('<group><thread thread_id="2"/></group>')
    check(row["emitted"] == 5 * len(expected) + count * wrapper, "unexpected candidate bytes")
    check(row["section_nodes"] == 4 * (5 * count + edits), "expected two analyses per conversion")
    check(row["pushes"] == 8 * count and row["pops"] == 8 * (count - 1), "section stack work")
    check(row["title_bytes"] == 8 * count, "unexpected heading reading work")
    paths = sum(len(f"/doclang[1]/group[{i}]") for i in range(1, count + 1))
    check(row["path_bytes"] == paths, "unexpected internal path expansion")
    check(row["other_reads"] == 0, "expanded an attachment during structural editing")
    if zipped:
        # Neither the preview nor the original was opened by this workload.
        check(row["open_reads"] == 3 and row["save_reads"] == 2 * int(verify), "unexpected structural ZIP reads")
        check(row["encoded"] == 1 and row["copied"] == 4, "unexpected structural member rewrite")
        check(row["verified"] == (4 if verify else 0), "structural integrity policy")


def run(driver: Path, source: Path, shape: str, count: int, edits: int, mb: int, verify: bool, samples: int):
    if shape == "structure":
        expected = structural_markup(count, edits)
    else:
        expected = markup(shape == "table", count, edits, located=shape == "located")
        root = ElementTree.fromstring(expected)
        nodes = sum(1 for _ in root.iter())
        texts = ["".join(node.itertext()) for node in root.iter("text")]
        check(texts == [f"AB{i}" for i in range(1, count + 1)], "fixture changed reading")
    for sample in range(1, samples + 1):
        with tempfile.TemporaryDirectory(dir=source.parent) as work:
            outputs = [Path(work) / f"{mode}{source.suffix}" for mode in ("cold", "warm")]
            command = [str(driver), str(source), *map(str, outputs), shape, str(count), str(edits), str(int(verify))]
            result = subprocess.run(command, check=True, text=True, stdout=subprocess.PIPE)
            rows = [json.loads(line) for line in result.stdout.splitlines()]
            check(len(rows) == 2, "missing measurement")
            for output, row in zip(outputs, rows):
                check(row["size"] == output.stat().st_size, "short write")
                if shape == "structure":
                    check_structure(row, expected, count, edits, bool(mb), verify)
                else:
                    check_counts(row, bool(mb), verify, nodes)
                if mb:
                    row["compressed_source"] = check_archive(source, output, expected)
                else:
                    check(output.read_bytes() == expected, "DCLG XML differs from the independently generated output")
                yield dict(
                    shape=shape, count=count, edits=edits, mb=mb, verify=verify, sample=sample, mode=output.stem, **row
                )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("driver", type=Path, help="path to the Release doclang_benchmark executable")
    parser.add_argument("--samples", type=int, default=3, help="processes per case, each with a cold and a warm pass")
    parser.add_argument("--smoke", action="store_true", help="smaller fixtures for a quick check")
    args = parser.parse_args()
    check(args.samples > 0, "samples must be positive")
    rows = []
    with tempfile.TemporaryDirectory() as work:
        for shape, count in [("flat", 20_000), ("table", 10_000)]:
            if args.smoke:
                count = 1_000
            path = Path(work) / f"{shape}.dclg"
            path.write_bytes(markup(shape == "table", count))
            for edits in (1, 100, 1_000):
                rows.extend(run(args.driver.resolve(), path, shape, count, edits, 0, False, args.samples))
        # Deliberately omit the head so a search per coordinate would scan all siblings.
        for count in (500, 1_000) if args.smoke else (5_000, 10_000):
            path = Path(work) / f"located-{count}.dclg"
            path.write_bytes(markup(False, count, located=True))
            rows.extend(run(args.driver.resolve(), path, "located", count, 100, 0, False, args.samples))
        for mb in [1] if args.smoke else [5, 50, 250]:
            path = Path(work) / f"archive-{mb}.dclx"
            make_archive(path, markup(False, 1_000), mb)
            for verify in (False, True):
                rows.extend(run(args.driver.resolve(), path, "archive", 1_000, 100, mb, verify, args.samples))
        for count in (250, 500, 1_000) if args.smoke else (1_000, 2_000, 4_000):
            path = Path(work) / f"structural-{count}.dclg"
            path.write_bytes(structural_markup(count))
            for edits in (1, 100, count) if count == 1_000 else (count,):
                rows.extend(run(args.driver.resolve(), path, "structure", count, edits, 0, False, args.samples))
        path = Path(work) / "structural.dclx"
        mb = 1 if args.smoke else 5
        make_archive(path, structural_markup(1_000), mb)
        for verify in (False, True):
            rows.extend(run(args.driver.resolve(), path, "structure", 1_000, 1_000, mb, verify, args.samples))
    print(json.dumps(rows, indent=2))


if __name__ == "__main__":
    main()

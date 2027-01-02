# DocLang Toolkit

Official Python toolkit for working with DocLang — CLI commands and library APIs.

The [DocLang specification](../spec.md) defines the document format. For editing and retrieval, start with the [native Python guide](../docs/api/native-py-api.md). It covers [DCLG XML](../docs/api/native-py-api.md#create-and-edit-xml), [DCLX archives](#native-dclx-editing-and-archive-access), [annotation tables](../docs/api/native-py-api.md#edit-annotation-tables) and [document indexes](../docs/api/native-py-api.md#read-a-semantic-index).

## Installation

For the native preview, run one of the following from the repository root in a fresh environment. See the [build prerequisites and Git installation instructions](../docs/api/native.md#pin-a-native-python-source-build) for a separate project.

| Use case | Command from this checkout |
| --- | --- |
| Python library with native validation | `python -m pip install .` |
| CLI with XSD validation | `python -m pip install '.[cli]'` |
| Python file validation with SaxonC | `python -m pip install '.[schematron-saxon]'` |
| CLI with full file validation | `python -m pip install '.[cli,schematron-saxon]'` |

The native [document validator](_native.pyi#L759) and [archive validator](_native.pyi#L857) are available in the base installation. Both return reports. The Python [file validator](validation.py#L93) and the CLI use a separate Schematron backend for full validation. Without one, `validate(path)` raises `SchematronBackendNotFound`. Use `validate(path, xsd_only=True)`, `doclang validate --xsd-only` or a [custom backend](#custom-schematron-backends). Typer is required only for the CLI.

## CLI

### Validation

```bash
doclang validate my_document.dclg
doclang validate my_archive.dclx   # validates the archive's document.xml and its other parts (Annex B)
```

The schema is chosen as follows:

1. `--spec-version X.Y` (Python: `spec_version="X.Y"`) uses the bundled schema of that version, overriding the
   document's own. It is an error if there is none.
2. Otherwise the spec version in the `version` attribute of the document's root element is used.
3. Otherwise the latest schema (the development head) is used, with a warning. This covers documents that
   declare no version, and (with a warning naming the version) documents whose declared version has no bundled
   schema. Pass `--strict-declared-version` (Python: `strict_declared_version=True`) to fail in the latter case.

The [Python selector](_schemas.py#L154-L185) and the [native build](../CMakeLists.txt#L61-L66) use the working [XSD](doclang.xsd) and [Schematron](doclang.sch) for the current minor, 0.12. For 0.7 through 0.11 they use the corresponding [release snapshots](schemas/).

> **Note on 0.7:** the 0.7 XSD only accepts `0.7` in the root `version` attribute (later versions only
> require the `MAJOR.MINOR` format). So that a document declaring another version (e.g. `0.8`) can be
> checked against the 0.7 rules, the toolkit by default replaces the declared `version` with `0.7` in
> memory for XSD validation (the file is not modified), and says so in a note. The declared version itself
> is then not checked; all other 0.7 rules are still checked. Use `--strict-xsd-version-attr` (Python:
> `strict_xsd_version_attr=True`) to apply the XSD's version check as is, in which case such a document fails.

#### More validation scenarios

```bash
## Inject DocLang namespace if document doesn't declare it:
doclang validate my_document.dclg --allow-empty-namespace

# XSD validation only
doclang validate my_document.dclg --xsd-only

# Schematron validation only
doclang validate my_document.dclg --schematron-only

# JSON output
doclang validate my_document.dclg --format json

# Validate against a specific spec version (overrides the document's `version`)
doclang validate my_document.dclg --spec-version 0.7

# ... and apply the XSD's own `version` attribute check as is
doclang validate my_document.dclg --spec-version 0.7 --strict-xsd-version-attr

# Quiet mode (exit code only)
doclang validate my_document.dclg --quiet

# Show help
doclang --help
```

### Packaging

```bash
doclang pack markup.dclg
```

#### More packaging scenarios

```bash
doclang pack markup.dclg -o report.dclx
doclang pack markup.dclg --pages screenshots/
doclang pack markup.dclg --page a.png --page b.png
doclang pack markup.dclg --asset chart.svg=exports/diagram.svg
doclang pack markup.dclg --assets payload/
doclang pack markup.dclg --source report.pdf --keep-source-name   # source.pdf, original name "report.pdf"
doclang pack markup.dclg --source upload.bin --source-name "Q3 report.pdf"   # source.pdf, original name "Q3 report.pdf"
doclang pack markup.dclg --audio episode-12.mp3 --source episode-12.mp3 --keep-source-name   # reuses audio/1.mp3
doclang pack markup.dclg --validate
```

### Migration

Migrate a document to a specific spec version:

```bash
doclang migrate document.dclg --to 0.7
```

The migrated document goes to stdout (or `-o FILE`); what was changed goes to stderr. Migrating to an older version
is best effort: content that has an equivalent in the target version is mapped (e.g. additional captions become
`<text>`), the rest is dropped (e.g. `<track>`), and every change is reported with its location. Migrating to a
newer version rewrites the document where the newer version reads the same markup differently, so that it keeps
its meaning; otherwise only the `version` attribute changes, as documents are forward compatible.

The source version is the document's `version` attribute. A document without one is read as the latest version,
with a warning; `--from X.Y` reads it as version X.Y instead (a document that declares another version is an
error).

A `.dclx` archive is migrated to another archive, so `-o` is required: its `document.xml` is migrated as above, and
all other files are copied as they are. Whole-track media (`audio/{N}.*`, `video/{N}.*`) pairs with the N-th
`<track>`, so when tracks are dropped, the media of the remaining ones is renumbered to stay aligned with them, and
that of the dropped ones is removed (it would pair with another track). Other files that only dropped elements used
(files under `assets/` that only they referenced via `<src uri>`, the media of dropped tracks if no tracks remain,
e.g. in 0.7) are kept and reported as orphaned, so you can remove them if you like. Renamed and removed files are
reported like changed elements; orphaned ones do not fail `--strict`.

#### More migration scenarios

```bash
doclang migrate document.dclg --to 0.7 -o document_0.7.dclg
doclang migrate document.dclg --to 0.7 --strict        # fail instead of changing anything
doclang migrate undeclared.dclg --from 0.8 --to 0.9    # a document without a version attribute, written for 0.8
doclang migrate document.dclx --to 0.7 -o document_0.7.dclx   # an archive
doclang migrate document.dclg --to 0.7 --format json   # versions, changes and the document as JSON
doclang migrate document.dclg --to 0.7 --input-validation xsd --output-validation xsd   # without Schematron
doclang migrate document.dclg --to 0.7 --input-validation none                          # skip validating the input
```

By default the document is validated before the migration (against its own version) and the result afterwards
(against the target version), in full, XSD and Schematron. `--input-validation` and `--output-validation` take
`all`, `xsd`, `schematron` or `none`; `xsd` and `schematron` mean the same as `--xsd-only` and `--schematron-only`
of `doclang validate`. As there, Schematron needs a backend (see [Installation](#installation)): without one,
`doclang migrate` fails and tells you so, and you opt out explicitly, e.g. with the `xsd` scope for both.

## Python API

### Validation

The file examples use the `schematron-saxon` extra and an existing input file. Run them outside the source checkout to use the installed wheel.

```python
from doclang import validate, ValidationError

try:
    validate("my_document.dclg")
    print("Validation OK (no exception)")
except ValidationError as exc:
    print(exc)  # human-readable summary
    print(f"{exc.xsd_errors=}")
    print(f"{exc.schematron_errors=}")
```

### Writing and editing documents

Create a [document](_native.pyi#L588), append two paragraphs and add a table. This example works entirely in memory. The picture URI names an external payload to supply when [building the archive](../docs/api/native-py-api.md#round-trip-an-archive).

```python
from doclang import (
    DoclangDocument,
    DoclangPictureNode,
    DoclangTableNode,
    DoclangTextNode,
)

doc = DoclangDocument.empty()
first = doc.append_child("/doclang[1]", DoclangTextNode("Introduction"))
doc.insert_after(first, DoclangTextNode("Measurements"))

table = DoclangTableNode(rows=2, columns=2)
table.set_caption("Results")
table.append_to_cell(0, 0, DoclangTextNode("42"))
table.append_to_cell(0, 1, DoclangPictureNode("assets/plot.png"))
doc.append_child("/doclang[1]", table)

valid, error = doc.is_valid()
assert valid, error
xml = doc.xml()
```

`append_child` and `prepend_child` take a parent XPath. `insert_before` and
`insert_after` take an existing sibling XPath. `delete` removes an element at
its XPath. Each inserted node is copied into the document; editing the detached
node later does not change the document. Validation runs only when requested.
Named nodes also provide `is_valid()` for local checks and
`is_valid_in(document, InsertionSite.append_child(...))` for a proposed edit.

[`DoclangXDocument`](__init__.py#L67) inherits these edits. Editing the main XML can invalidate both annotation tables and companion documents. [Review each affected part](../docs/api/native-py-api.md#save-after-edits) before saving.

[`version()`](_native.pyi#L776) returns the declared major and minor as a `DoclangVersion`. An unloaded document or an existing root without a version yields `None`. The [empty factory](_native.pyi#L591) explicitly sets `0.12` by default. When the declaration is missing, [native validation](../docs/api/native-py-api.md#select-a-version-and-inspect-issues) uses the latest supported schema and reports a warning.

```python
from doclang import DoclangDocument, DoclangVersion, ElementTag, OtslToken, xml_name

assert DoclangDocument.empty().version() == DoclangVersion.parse("0.12")
assert DoclangDocument("<doclang/>").version() is None
assert xml_name(ElementTag.table) == "table"
assert xml_name(OtslToken.fc) == "fcel"
```

Numeric ordering compares major and minor components. Select each pre-1.0 schema independently.

### Custom Schematron backends

DocLang does not bundle a single Schematron runtime in the core package. Instead,
`validate()` accepts an optional Schematron engine via the `schematron` parameter.
When omitted, the default Saxon/C backend is used (requires `doclang[schematron-saxon]`).

Implement the [`SchematronValidator`](schematron.py#L21) protocol to plug in a different engine. Return one [`SchematronViolation`](schematron.py#L11) per failed rule. This example logs each schema selection and delegates to the [SaxonC backend](backends/saxonche.py#L125). It requires the `schematron-saxon` extra.

```python
from pathlib import Path

from doclang import SchematronViolation, validate
from doclang.backends.saxonche import SaxoncheValidator


class LoggingValidator:
    def validate(
        self,
        xml_path: Path,
        *,
        schema_path: Path,
        allow_empty_namespace: bool = False,
    ) -> list[SchematronViolation]:
        print(f"Checking {xml_path.name} against {schema_path}")
        return SaxoncheValidator().validate(
            xml_path,
            schema_path=schema_path,
            allow_empty_namespace=allow_empty_namespace,
        )


validate("my_document.dclg", schematron=LoggingValidator())
```

Notes for implementers:

- `schema_path` points at the bundled `doclang.sch` rules (XPath 3.1 / `queryBinding="xslt3"`).
- Set `allow_empty_namespace=True` when the XML may lack the DocLang namespace; the
  default Saxon backend injects it before validation — custom backends should do the same
  if they operate on file paths rather than pre-processed trees.
- Use `xsd_only=True` on `validate()` when your application does not need Schematron at all.

**Example:** [pyschematron](https://pypi.org/project/pyschematron/) is a pure-Python
Schematron evaluator you can wrap in a `SchematronValidator` and install separately in
your own project (doclang does not ship or endorse it as a dependency). Similar adapters
can be built for any engine that evaluates ISO Schematron or consumes a precompiled XSLT
stylesheet derived from `doclang.sch`.

### Packaging

```python
from doclang import pack, PackagingError

path = pack(
    "markup.dclg",
    pages="screenshots/",
    assets={"chart.svg": "exports/diagram.svg"},
)
print(f"Created {path}")
```

### Migration

```python
from doclang import migrate, MigrationError

try:
    result = migrate("document.dclg", to="0.7")
except MigrationError as exc:
    print(exc)
else:
    print(result.xml)  # the migrated document
    for change in result.changes:  # {"kind": "mapped" | "dropped", "location": ..., "line": ..., "message": ...}
        print(change["kind"], change["location"])
```

`migrate(..., strict=True)` raises `MigrationError` (carrying `changes`) if anything would be changed. The source
version is the document's `version` attribute; without one the document is treated as the latest version, with a
warning, unless `source="X.Y"` gives its version.

`migrate()` also takes a `.dclx` archive (see [Migration](#migration) above); pass `output=` to write the migrated
archive (or, for an XML file, the migrated document). The archive files renamed, removed or orphaned are reported
after the element changes, with the kind `"renamed"`, `"removed"` or `"orphaned"`, the file name as location and no line:

```python
from doclang import migrate

result = migrate("document.dclx", to="0.7", output="document_0.7.dclx")
```

The input is validated before and the result after the migration; `input_validation` and `output_validation`
(`"all"` by default, or `"xsd"`, `"schematron"`, `"none"`) select what runs. As with `validate()`, a missing
Schematron backend raises `SchematronBackendNotFound`. An invalid input raises `MigrationError`; so does an invalid
result, which indicates a bug in a migration step (or an invalid input that was not validated).

## Validation Rules

### XSD Validation (doclang.xsd)

Standard XML Schema Definition for structural validation:

- Document structure and element hierarchy
- Data types and attributes
- Element ordering

### Schematron Rules (doclang.sch)

Additional business rules that XSD cannot express, using XSLT 3.0 and XPath 3.1:

```xml
<sch:pattern id="my-rule">
  <sch:rule context="dl:element">
    <sch:assert test="condition">Error message</sch:assert>
  </sch:rule>
</sch:pattern>
```

The bundled Saxon/C backend transpiles these rules to XSLT 3.0 at validation time.
Alternative backends may evaluate the same `.sch` file directly or use a precompiled
`.xsl` artifact if their runtime requires it.

Native document validation is explicit: callers can assemble or edit a document
before requesting a validation report.

## XSD Validation with VS Code

In VS Code you can use [Red Hat's XML extension](https://open-vsx.org/vscode/item?itemName=redhat.vscode-xml) and enable IDE-native XSD validation by adding the following to your `settings.json` (ℹ️ replacing the actual XSD path):

```jsonc
    "xml.fileAssociations": [
        {
            "pattern": "**/*.dclg",
            "systemId": "file:///absolute/path/to/doclang.xsd",
        }
    ],
```

For this to work, the DocLang XML document must include the relevant namespace:

```xml
<doclang xmlns="https://www.doclang.ai/ns/v0">
    <!-- ... -->
</doclang>
```

Note that this approach does not cover Schematron validation rules.

## Native DCLX editing and archive access

The [native Python API](../docs/api/native-py-api.md) provides [`DoclangDocument`](_native.pyi#L588) for XML and [`DoclangXDocument`](__init__.py#L67) for archives. `DocLangXDocument` is another spelling of the same archive class. The wheel bundles the extension and its matching shared library.

### Open an archive and edit a sidecar

[`read`](_native.pyi#L835) selects DCLG or DCLX by filename extension. A file-backed archive keeps the input open for lazy access. Keep it unchanged while using the document. [`read_bytes`](_native.pyi#L836) takes a private copy of a complete DCLX archive. Check the boolean result and [`last_error()`](_native.pyi#L779) after a failure.

Both readers accept [`ArchiveLimits`](_native.pyi#L797). Defaults are 256 MiB of archive data, 10,000 entries, 256 MiB per expanded entry, 1 GiB expanded in total and a compression ratio of 200.

```python
from doclang import DoclangDocument, DoclangXDocument, DocLangXDocumentRole as Role

doc = DoclangXDocument('<doclang version="0.12"><heading>Report</heading></doclang>')
summary = DoclangDocument('<doclang version="0.12"><text>Short summary</text></doclang>')
assert doc.set(Role.SUMMARY, summary)
assert doc.create_toc()
doc.set_part_text("my-app/context.json", '{"kind":"example"}', "application/json")

copy = DoclangXDocument()
assert copy.read_bytes(doc.write_bytes()), copy.last_error()
stored = copy.get(Role.SUMMARY)
assert stored is not None
assert stored.at(xpath="/doclang[1]/text[1]") == "Short summary"
assert copy.get_part_text("my-app/context.json") == '{"kind":"example"}'
assert copy.validate_archive().ok()
```

[`get`](_native.pyi#L864) returns an independent copy. After editing, call [`set`](_native.pyi#L863) to replace a companion or [`clear`](_native.pyi#L865) to remove it. [Summary, TOC, concepts and references](../docs/api/native-py-api.md#edit-companion-documents) each have a reserved path. [`create_toc`](_native.pyi#L859) builds the TOC from the body outline. Use `force=True` to refresh it and [`with_nested=True`](../docs/api/native-py-api.md#include-embedded-headings) to include embedded headings as leaves.

[Properties, instances, entities and relations](../docs/api/native-py-api.md#edit-annotation-tables) support table replacement, append, indexed update and deletion. [Queries](../docs/api/native-py-api.md#query-annotation-tables) return lists of typed dictionaries. An empty result is `[]`.

### Edit threads, groups and sections

Use the [thread inventory](../docs/api/native-py-api.md#inspect-threads-and-references) to inspect members and incoming cross-references. [Connect compatible targets](../docs/api/native-py-api.md#edit-thread-membership) in one call. Use a [range group](../docs/api/native-py-api.md#group-a-range-of-blocks) to wrap an inclusive sequence of sibling blocks. These are independent operations.

[Section hierarchy](../docs/api/native-py-api.md#inspect-section-hierarchy) concerns body headings. [Nesting and flattening](../docs/api/native-py-api.md#convert-flat-and-nested-sections) keep lists, groups, tables, forms and pictures intact. The returned report translates earlier paths. When called on the main archive document, these operations update reviewed property rows, instance rows and TOC links by target identity. Check the other companion documents and annotation tables before saving.

### Identify the original source

[Annex B](../spec.md#original-source-optional) defines the `source` relationship in `_rels/.rels`. Its target identifies the original. `[Content_Types].xml` supplies the MIME type. An optional `source-metadata` relationship identifies a descriptor containing the display name.

```python
from doclang import DoclangXDocument

doc = DoclangXDocument('<doclang version="0.12"><track/></doclang>')
doc.set_part_bytes("audio/1.mp3", b"audio", "audio/mpeg")
assert doc.source_info() is None
doc.bind_source("audio/1.mp3", name="episode.mp3")
info = doc.source_info()
assert info is not None and info["part_path"] == "audio/1.mp3"
assert info["name"] == "episode.mp3"
assert doc.get_source() == (b"audio", "audio/mpeg")
doc.clear_source()
assert doc.get_part_bytes("audio/1.mp3") == b"audio"
```

Use [`set_source`](_native.pyi#L823) for new bytes or [`bind_source`](_native.pyi#L827) to reuse an existing part. [`source_info`](_native.pyi#L824) reads metadata without expanding the original. [`get_source`](_native.pyi#L830) returns `(bytes, mimetype)` or `None`. A zero-length source is valid. [`clear_source`](_native.pyi#L832) detaches the original while preserving a shared payload. See [inspection and extraction](../docs/api/native-py-api.md#inspect-and-extract-the-original) for a streaming example.

### Validate and save

Use [`validate_archive`](_native.pyi#L857) for structured issues or [`validate_dclx`](_native.pyi#L858) for a compact result with `ok`, `errors` and `warnings`. Generic [part operations](../docs/api/native-py-api.md#inspect-and-maintain-the-archive) use archive-relative names. Declare the content type of each new part and keep application data outside [reserved paths](../spec.md#reserved-paths).

A main-document edit can affect paths, offsets and derived text. Check [`annotations_stale`](_native.pyi#L846) and [`sidecars_stale`](_native.pyi#L847) before saving. The writer checks TOC targets even when the caller explicitly allows stale data. Use [`write_updated`](_native.pyi#L842) for a preserving copy at a new path, or [`write_bytes`](_native.pyi#L840) for a complete archive in memory.

[`read_xml`](_native.pyi#L837) replaces the main XML, retains the original source and discards the other archive parts. To retain those parts, [edit the loaded document](../docs/api/native-py-api.md#replace-an-element).

## References

- [DocLang specification](../spec.md)
- [XSD 1.0 Specification](https://www.w3.org/TR/xmlschema-1/)
- [ISO Schematron](http://schematron.com/)
- [XPath 3.1 Specification](https://www.w3.org/TR/xpath-31/)

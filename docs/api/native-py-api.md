# Native DocLang API for Python

[C](native-c-api.md) · [C++](native-cpp-api.md) · [Rust](native-rust-api.md) · [Build and installation](native.md)

Use a [`DoclangDocument`](../../doclang/_native.pyi#L588) for a **DCLG** file, a single XML document. Use a [`DocLangXDocument`](../../doclang/_native.pyi#L813) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

| Task | Examples |
| --- | --- |
| Work with DCLG | [Create and edit XML](#create-and-edit-xml) · [XML encodings](#xml-encodings) · [Replace an element](#replace-an-element) · [Set properties](#update-element-properties) · [Edit quads](#read-and-edit-rotated-text) · [Batch and undo](#apply-and-undo-a-batch) |
| Edit structure | [Threads](#inspect-threads-and-references) · [Thread edits](#edit-thread-membership) · [Group blocks](#group-a-range-of-blocks) · [Sections](#inspect-section-hierarchy) · [Convert sections](#convert-flat-and-nested-sections) |
| Read a revision | [Semantic index](#read-a-semantic-index) · [Complete item text](#read-a-complete-virtual-item) · [Merged cells](#inspect-tables-and-merged-cells) |
| Work with DCLX | [Round trip](#round-trip-an-archive) · [Original source](#inspect-and-extract-the-original) · [Preserving save](#save-a-preserving-copy) · [Review after edits](#save-after-edits) |
| Maintain sidecars | [Summary, TOC, concepts and references](#edit-companion-documents) · [Generate a TOC](#generate-a-table-of-contents) · [Embedded headings](#include-embedded-headings) |
| Work with annotations | [Edit tables](#edit-annotation-tables) · [Refresh after edits](#refresh-annotations-after-changing-the-xml) · [Query and filter](#query-annotation-tables) · [Follow relations](#follow-an-entity-to-its-occurrences-and-relations) |
| Validate | [Select a version](#select-a-version-and-inspect-issues) · [Check an archive](#check-an-archive-before-saving) |

## Run the examples

Run each program in its own writable scratch directory. Some examples overwrite sample files. Extraction and preserving saves require a new destination.

* For [correcting annotations](#correct-and-remove-existing-annotations) and [querying tables](#query-annotation-tables), copy [annotations.dclx](../../tests/conformance/annotations.dclx) into the working directory.
* For [saving a preserving copy](#save-a-preserving-copy), copy [original.dclx](../../tests/conformance/original.dclx) into the working directory.

Install the wheel built from this revision in a fresh environment. See [building the extension](native.md#building-the-python-extension) to build it locally. Save a block as `example.py` and run `python example.py` outside the checkout to import the installed [public API](../../doclang/__init__.py).

```sh
python -m pip install /path/to/dist/doclang-*.whl
```

The wheel includes the native runtime. You can also [install a pinned Git revision](native.md#pin-a-native-python-source-build). Both [`DoclangXDocument`](../../doclang/__init__.py#L67) and `DocLangXDocument` refer to the same Python class. Annotation queries return lists of typed dictionaries.

The [document bindings](../../src/python/native.cpp#L693) expose the XML API. The [DCLX bindings](../../src/python/native.cpp#L1415) extend it with archive operations. The API links below point to the typed signatures.

## Create and edit XML

Start with the current namespace and version. Append a text node and use the returned XPath to read it. Insert the revision **after** the original, then erase the original. The revision moves from `text[2]` to `text[1]`. Resolve paths again after structural edits.

```python
from pathlib import Path
from doclang import DoclangDocument, DoclangTextNode

doc = DoclangDocument.empty()
path = doc.append_child("/doclang[1]", DoclangTextNode("Draft"))
print(doc.at(xpath=path, mode="text"))
doc.insert_after(path, DoclangTextNode("Revised"))
doc.delete(path)

report = doc.validate()
if not report.ok():
    raise ValueError(report.first_error())
file = Path("note.dclg")
file.write_text(doc.xml(), encoding="utf-8")
copy = DoclangDocument(file.read_text(encoding="utf-8"))
print(copy.at(xpath="/doclang[1]/text[1]", mode="text"))  # Revised
```

**API links** · [`DoclangDocument.empty`](../../doclang/_native.pyi#L591), [`DoclangTextNode`](../../doclang/_native.pyi#L906), [`DoclangDocument.append_child`](../../doclang/_native.pyi#L594), [`DoclangDocument.at`](../../doclang/_native.pyi#L780), [`DoclangDocument.insert_after`](../../doclang/_native.pyi#L597), [`DoclangDocument.delete`](../../doclang/_native.pyi#L758), [`DoclangDocument.validate`](../../doclang/_native.pyi#L759), [`ValidationReport.ok`](../../doclang/_native.pyi#L171), [`ValidationReport.first_error`](../../doclang/_native.pyi#L172), [`DoclangDocument.xml`](../../doclang/_native.pyi#L777), [`DoclangDocument.__init__`](../../doclang/_native.pyi#L589)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`DoclangDocument.read_xml`](../../doclang/_native.pyi#L592), [`DoclangDocument.valid`](../../doclang/_native.pyi#L775) |
| Prepend or insert before a sibling | [`DoclangDocument.prepend_child`](../../doclang/_native.pyi#L595), [`DoclangDocument.insert_before`](../../doclang/_native.pyi#L596) |
| Visit direct children without expanding lists | [`DoclangDocument.__iter__`](../../doclang/_native.pyi#L791) |
| Find an element’s page or iterate items on one page | [`DoclangDocument.page_number`](../../doclang/_native.pyi#L786), [`DoclangDocument.iterate_items_on_page`](../../doclang/_native.pyi#L788) |
| Check validity with a diagnostic or inspect rule violations | [`DoclangDocument.is_valid`](../../doclang/_native.pyi#L767), [`DoclangDocument.schematron_errors`](../../doclang/_native.pyi#L792) |
| Traverse items or collect bounded node records | [`DoclangDocument.iterate_items`](../../doclang/_native.pyi#L787), [`DoclangDocument.iter_nodes`](../../doclang/_native.pyi#L789) |
| Build an XML fragment or heading | [`DoclangNode.from_xml`](../../doclang/_native.pyi#L195), [`DoclangHeadingNode`](../../doclang/_native.pyi#L922) |
| Build a list and add an item | [`DoclangListNode`](../../doclang/_native.pyi#L965), [`DoclangListNode.append_item_text`](../../doclang/_native.pyi#L970) |
| Build a table and set a cell | [`DoclangTableNode`](../../doclang/_native.pyi#L980), [`DoclangTableNode.set_cell`](../../doclang/_native.pyi#L990) |
| Check a detached node locally or at an insertion site | [`DoclangTextNode.validate_local`](../../doclang/_native.pyi#L908), [`DoclangTextNode.validate_in`](../../doclang/_native.pyi#L910) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Check the boolean returned by [`DoclangDocument.read_xml`](../../doclang/_native.pyi#L592) and read [`DoclangDocument.last_error`](../../doclang/_native.pyi#L779) on failure. Pass XML text to the constructor. Use `Path.read_text` to load a file first.

## Replace an element

Use [`DoclangDocument.at`](../../doclang/_native.pyi#L780) to read a string. For editing, `node_at` returns a detached copy of the element and its children. This example changes the heading level, checks the proposed replacement against a copy of the document, then updates the body text. The validation step is optional. Each `replace` copies the edited node into the original position.

```python
from doclang import DoclangDocument, InsertionSite

doc = DoclangDocument(
    '<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">'
    '<heading level="1">Results</heading><text>Draft</text></doclang>'
)
h = "/doclang[1]/heading[1]"
heading = doc.node_at(xpath=h)
heading.set_attribute("level", "2")
report = heading.validate_in(doc, InsertionSite.replace(h))
if not report.ok():
    raise ValueError(report.first_error())
h = doc.replace(xpath=h, node=heading)

p = "/doclang[1]/text[1]"
text = doc.node_at(xpath=p)
text.set_text("Costs & savings")
p = doc.replace(xpath=p, node=text)
print(doc.xml())
```

**API links** · [`DoclangDocument.__init__`](../../doclang/_native.pyi#L589), [`DoclangDocument.node_at`](../../doclang/_native.pyi#L598), [`DoclangNode.set_attribute`](../../doclang/_native.pyi#L198), [`DoclangNode.validate_in`](../../doclang/_native.pyi#L200), [`InsertionSite.replace`](../../doclang/_native.pyi#L188), [`ValidationReport.ok`](../../doclang/_native.pyi#L171), [`ValidationReport.first_error`](../../doclang/_native.pyi#L172), [`DoclangDocument.replace`](../../doclang/_native.pyi#L599), [`DoclangNode.set_text`](../../doclang/_native.pyi#L202), [`DoclangDocument.xml`](../../doclang/_native.pyi#L777)

The heading now has `level="2"` and the text serializes as `Costs &amp; savings`. `set_text` preserves attributes and head metadata such as labels and locations. It replaces direct text, CDATA and literal `<content>` runs. Styled spans and structural children prevent replacement. You can still change an attribute on the parent or edit an individual child element by its own XPath.

New text, list items and captions use [literal content](../../spec.md#content-encoding-and-whitespace-handling) when needed. For example, `" A  B "` round-trips with both outer spaces and the two spaces in the middle. A table caption belongs to the table head, even if its first cell has a separate caption.

When setting a picture source with [`DoclangPictureNode.set_src`](../../doclang/_native.pyi#L956) or writing a `uri` attribute on `src` or `href`, pass an [IRI reference](../../spec.md#iri-references). The writer converts `assets/my chart.png` to `assets/my%20chart.png` and keeps valid escapes. An unrepresentable address fails before changing the node. Imported XML retains its original URI spelling on a clean save.

Select a non-root element such as `/doclang[1]/text[1]`. The document root and `text()[1]` character runs are invalid targets. Use the returned XPath if the tag changes. For example, replacing the heading above with a text element gives it `/doclang[1]/text[1]` and moves the original paragraph to `text[2]`. A successful edit invalidates open cursors. A failed replacement leaves the document and its review flags intact.

**DCLX review** · Call the same methods on a DCLX document. Check [`DocLangXDocument.annotations_stale`](../../doclang/_native.pyi#L846) and [`DocLangXDocument.sidecars_stale`](../../doclang/_native.pyi#L847). To rebuild the TOC, call [`DocLangXDocument.create_toc`](../../doclang/_native.pyi#L859) with `force=True`. Even when the path stays the same, check instance offsets and the TOC’s text and levels. Saving is blocked by default until you review populated annotation tables and companion documents. Rebuilding the TOC only refreshes that sidecar. See [Save after edits](#save-after-edits).

## Update element properties

These four setters edit the selected element directly. This example changes the heading level, describes both the table and the picture, and copies the table’s cells into the chart. The original table keeps its own description.

```python
from doclang import DoclangDocument

doc = DoclangDocument(
    '<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">'
    '<heading>Results</heading><picture><caption>Revenue</caption>'
    '<src uri="sales.svg"/></picture><table><fcel/>Q1<fcel/>42<nl/></table></doclang>'
)
picture = "/doclang[1]/picture[1]"
table = "/doclang[1]/table[1]"
doc.set_heading_level("/doclang[1]/heading[1]", 2)
doc.set_description(table, "Quarterly figures")
doc.set_description(picture, "Q1 revenue was 42.")
doc.set_picture_classification(picture, "chart", label="bar_chart")
doc.set_picture_tabular(picture, doc.node_at(table))
print(doc.xml())
```

| Method | Behavior |
| --- | --- |
| [`DoclangDocument.set_heading_level`](../../doclang/_native.pyi#L754) | Set a positive heading level. Inline formatting and text stay intact. |
| [`DoclangDocument.set_description`](../../doclang/_native.pyi#L755) | Set or replace the host’s [description](../../spec.md#description). Pass `None` to remove it. Captions and descriptions inside cells or list items stay intact. |
| [`DoclangDocument.set_picture_classification`](../../doclang/_native.pyi#L757) | Set the picture class to `chart` or `undefined` and optionally set a [label](../../spec.md#recommended-labels). Omit the label to preserve it, or pass `""` to remove it. |
| [`DoclangDocument.set_picture_tabular`](../../doclang/_native.pyi#L756) | Copy the cell data from a table node and set the picture class to `chart`. Pass `None` to clear the data while keeping the class and label. |

**Other API links** · [`DoclangDocument.__init__`](../../doclang/_native.pyi#L589), [`DoclangDocument.node_at`](../../doclang/_native.pyi#L598), [`DoclangDocument.xml`](../../doclang/_native.pyi#L777)

The [picture schema](../../doclang/doclang.xsd#L257) distinguishes the class from the label. For example, use `chart` with `bar_chart`, or `undefined` with `photograph`. Clear existing tabular data before switching away from `chart`. A wrong target type or conflicting class raises an error and leaves the document unchanged.

On a DCLX document, these edits use the same [review checks](#save-after-edits) as replacement. After a heading level change, [rebuild the TOC](#generate-a-table-of-contents) to reflect the new level.

## Read and edit rotated text

For [DocLang 0.12 locations](../../spec.md#location), use the physical element XPath. Supply four integer `(x, y)` pairs, starting at the top left **as the content is read upright** and continuing clockwise. The first corner can be anywhere on the page after rotation. The getter preserves that order. The bounding box encloses all four points and loses the orientation.

```python
from doclang import DoclangDocument, Quad

doc = DoclangDocument("<doclang version='0.12'><text>Rotated</text></doclang>")
path = "/doclang[1]/text[1]"
corners: Quad = ((42, 10), (50, 18), (32, 36), (24, 28))
doc.set_quad(path, corners)
assert doc.quad(path) == corners
assert doc.bounding_box(path) == ((24, 10), (50, 36))

doc.set_quad(path, corners, resolutions=((100, 200),) * 4)
assert doc.document_index().at(path).resolutions == [100, 200] * 4
doc.set_quad(path, None)
assert doc.quad(path) is None
```

**API links** · [`DoclangDocument.__init__`](../../doclang/_native.pyi#L589), [`Quad`](../../doclang/types.py#L7), [`DoclangDocument.quad`](../../doclang/_native.pyi#L784), [`DoclangDocument.set_quad`](../../doclang/_native.pyi#L785), [`DoclangDocument.bounding_box`](../../doclang/_native.pyi#L781), [`DoclangDocument.document_index`](../../doclang/_native.pyi#L621), [`DocumentIndex.at`](../../doclang/_native.pyi#L471), [`Element.resolutions`](../../doclang/_native.pyi#L359)

* A four-coordinate box or a path to an element without locations yields `None`. A missing XPath is an error. Setting corners creates a quad or replaces the current box or quad. Passing `None` for the points clears only an existing quad and leaves a box intact.
* Each coordinate can have its own positive integer resolution. Pass four resolution pairs to specify all eight scales. Omitting them retains the scales on an existing quad. A new quad uses the document's default width and height, falling back to 512 per axis. Inspect `locations` and `resolutions` on the [index record](#read-a-semantic-index) for the raw values and effective scales. For mixed scales on one axis, the bounding box uses that axis's document resolution.
* Signed 64-bit coordinates can lie outside the page. The [geometry checks](../../src/doclang/quad.h) divide each coordinate by its resolution before checking strict convexity and clockwise order. They preserve the starting corner you supply. An invalid edit leaves the XML and revision unchanged.
* Changing a quad patches the UTF-8 location block in one revision. Use the same operation on the main document of a DCLX archive, then [review annotations and companion documents](#save-after-edits). A no-op leaves review flags and live cursors unchanged.

## Round-trip an archive

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the DCLX writer for ZIP output, even when the document came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```python
from doclang import DocLangXDocument, DoclangDocument, DoclangTextNode

dclx = DocLangXDocument(DoclangDocument.empty())
dclx.append_child("/doclang[1]", DoclangTextNode("Body"))
dclx.set_source(b"Body", "text/plain")
dclx.set_part_text("my-app/note.txt", "Reviewed", "text/plain")
if not dclx.write("note.dclx"):
    raise OSError(dclx.last_error())

copy = DocLangXDocument()
if not copy.read("note.dclx"):
    raise ValueError(copy.last_error())
print(copy.get_source(), copy.get_part_text("my-app/note.txt"))
copy.append_child("/doclang[1]", DoclangTextNode("Postscript"))
restored = DocLangXDocument()
if not restored.read_bytes(copy.write_bytes()):
    raise ValueError(restored.last_error())
print(restored.validate_dclx(), restored.xml())
```

**API links** · [`DocLangXDocument.__init__`](../../doclang/_native.pyi#L815), [`DocLangXDocument.set_source`](../../doclang/_native.pyi#L823), [`DocLangXDocument.set_part_text`](../../doclang/_native.pyi#L855), [`DocLangXDocument.write`](../../doclang/_native.pyi#L838), [`DoclangDocument.last_error`](../../doclang/_native.pyi#L779), [`DocLangXDocument.read`](../../doclang/_native.pyi#L835), [`DocLangXDocument.get_source`](../../doclang/_native.pyi#L830), [`DocLangXDocument.get_part_text`](../../doclang/_native.pyi#L853), [`DocLangXDocument.read_bytes`](../../doclang/_native.pyi#L836), [`DocLangXDocument.write_bytes`](../../doclang/_native.pyi#L840), [`DocLangXDocument.validate_dclx`](../../doclang/_native.pyi#L858)

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`DocLangXDocument.archive_paths`](../../doclang/_native.pyi#L851), [`DocLangXDocument.annotation_paths`](../../doclang/_native.pyi#L862) |
| Check for source bytes, replace them or remove them | [`DocLangXDocument.has_source`](../../doclang/_native.pyi#L831), [`DocLangXDocument.set_source`](../../doclang/_native.pyi#L823), [`DocLangXDocument.clear_source`](../../doclang/_native.pyi#L832) |
| Read, replace and remove a binary attachment | [`DocLangXDocument.get_part_bytes`](../../doclang/_native.pyi#L852), [`DocLangXDocument.set_part_bytes`](../../doclang/_native.pyi#L854), [`DocLangXDocument.remove_part`](../../doclang/_native.pyi#L856) |
| Set archive read limits | [`ArchiveLimits`](../../doclang/_native.pyi#L797), [`DocLangXDocument.read`](../../doclang/_native.pyi#L835) |
| Check for archive storage and populated annotations or sidecars | [`DocLangXDocument.has_archive`](../../doclang/_native.pyi#L848), [`DocLangXDocument.has_annotations`](../../doclang/_native.pyi#L849) |
| Inspect counts and role presence | [`DocLangXDocument.overview`](../../doclang/_native.pyi#L866) |
| Inspect DCLX issues | [`DocLangXDocument.validate_dclx`](../../doclang/_native.pyi#L858), [`DclxReport`](../../doclang/types.py#L69) |

Use archive-relative paths and declare a content type for each part. Reserve `assets/` for payloads referenced by the markup. Store application data under a separate prefix such as `my-app/`, outside the [reserved paths](../../spec.md#reserved-paths).

The SDK [blocks generic writes](../../src/doclang/dclx_document.h#L351) to `document.xml`, `[Content_Types].xml`, `_rels/.rels`, the source and descriptor targets, and the eight managed annotation parts. Use their dedicated APIs. You can [remove a whole CSV table](#edit-annotation-tables) by its path. The archive listing describes stored parts. The annotation listing includes all eight supported paths, even when absent. The [part setter](../../src/doclang/dclx_document.h#L129-L137) rejects new filenames under `annotations/`. Unrecognized names already in the archive have no predefined role.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check DCLX diagnostics for missing resources and invalid metadata separately from XML validation. Each DCLX issue gives a code, path and message.

The path reader and writer return booleans. When either returns `False`, inspect [`DoclangDocument.last_error`](../../doclang/_native.pyi#L779) immediately. The byte writer raises on failure. The DCLX report has an `ok` flag and an `errors` list.

Check the boolean from [`DocLangXDocument.read_bytes`](../../doclang/_native.pyi#L836) as well. To export only the main XML in its original encoding, write the bytes returned by [`DoclangDocument.xml_bytes`](../../doclang/_native.pyi#L778).

The [file reader](../../src/doclang/io/reader.h#L53) selects the format by extension. To convert a plain file, read `note.dclg` into an empty DCLX document and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded document directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L40) with empty namespaces allowed. A failed replacement leaves the previous role in place. The [Python setter](../../src/python/native.cpp#L1579) reports rejected content through its boolean result.

Each [companion role](../../spec.md#derived-doclang-documents) holds one DCLG document. The archive path determines the role. For example, `annotations/summary.dclg` summarizes the document independently of any `<summary>` element in the main XML. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L68).

| Role | File | Content |
| --- | --- | --- |
| [`DocLangXDocumentRole.SUMMARY`](../../doclang/_native.pyi#L807) | [`summary.dclg`](../../src/doclang/annotations.h#L33) | A summary of the main document, for example a `text` paragraph. |
| [`DocLangXDocumentRole.TABLE_OF_CONTENTS`](../../doclang/_native.pyi#L808) | [`toc.dclg`](../../src/doclang/annotations.h#L34) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`DocLangXDocumentRole.CONCEPTS`](../../doclang/_native.pyi#L809) | [`concepts.dclg`](../../src/doclang/annotations.h#L35) | A concept outline, for example a heading for each term. |
| [`DocLangXDocumentRole.REFERENCES`](../../doclang/_native.pyi#L810) | [`references.dclg`](../../src/doclang/annotations.h#L32) | Bibliographic entries as DCLG. Only this path defines the references role. |

The [TOC fragment](../../spec.md#table-of-contents) below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L133) resolves it against the main XML when you attach the TOC and when you write the archive.

```python
from doclang import DocLangXDocument, DocLangXDocumentRole as Role
from doclang import DoclangDocument, DoclangTextNode

dclx = DocLangXDocument("<doclang><text>Body</text></doclang>")
docs = {
    Role.SUMMARY: "<text>Draft</text>",
    Role.TABLE_OF_CONTENTS: (
        '<heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>Body</heading>'
    ),
    Role.CONCEPTS: "<heading>Iron</heading>",
    Role.REFERENCES: "<text>Lab notebook</text>",
}
for role, body in docs.items():
    if not dclx.set(role, DoclangDocument(f"<doclang>{body}</doclang>")):
        raise ValueError(dclx.last_error())

summary = dclx.get(Role.SUMMARY)
if summary is None:
    raise LookupError("Missing summary")
summary.append_child("/doclang[1]", DoclangTextNode("Reviewed"))
if not dclx.set(Role.SUMMARY, summary):
    raise ValueError(dclx.last_error())
dclx.clear(Role.CONCEPTS)
if not dclx.write("review.dclx"):
    raise OSError(dclx.last_error())
```

**API links** · [`DocLangXDocument.set`](../../doclang/_native.pyi#L863), [`DocLangXDocument.get`](../../doclang/_native.pyi#L864), [`DocLangXDocument.clear`](../../doclang/_native.pyi#L865), [`DoclangDocument.append_child`](../../doclang/_native.pyi#L594), [`DocLangXDocument.write`](../../doclang/_native.pyi#L838)

A missing role returns `None`. Check the boolean from each setter before continuing.

### Generate a table of contents

Build the TOC from the main document in memory. Saving the DCLX writes `annotations/toc.dclg`. The [generator](../../src/doclang/toc.h) visits `head/title` and body headings in document order, including headings inside groups and surfaces. By default it keeps heading levels and uses plain text for each label, including text inside inline formatting. Every entry is a [heading with an encoded XPath link](../../spec.md#table-of-contents) to its original element. A document without matches gets an empty TOC. Regenerating it leaves other sidecars and annotation tables unchanged.

By default, tables and pictures are omitted. Enable either option to include captioned items. Multiple captions on one item form one entry, linked to the item itself. Uncaptioned items are skipped. The example writes two entries, `Report` and `Sales`, to `report.dclx`.

Use `force=True` to rebuild after edits. A return value of `False` means the existing TOC was kept. Errors raise an exception.

```python
from doclang import DoclangXDocument, DocLangXDocumentRole

doc = DoclangXDocument("<doclang><heading>Report</heading><picture><caption>Sales</caption></picture></doclang>")
doc.create_toc(with_tables=False, with_pictures=True)
toc = doc.get(DocLangXDocumentRole.TABLE_OF_CONTENTS)
if toc is not None:
    print(toc.xml())
if not doc.write("report.dclx"):
    raise RuntimeError(doc.last_error())
```

**API links** · [`DocLangXDocument`](../../doclang/_native.pyi#L813), [`DocLangXDocument.create_toc`](../../doclang/_native.pyi#L859), [`DocLangXDocument.get`](../../doclang/_native.pyi#L864), [`DocLangXDocument.write`](../../doclang/_native.pyi#L838), [`DoclangDocument.xml`](../../doclang/_native.pyi#L777), [`DoclangDocument.last_error`](../../doclang/_native.pyi#L779), [`DocLangXDocumentRole.TABLE_OF_CONTENTS`](../../doclang/_native.pyi#L808)

### Include embedded headings

The [outline](../../src/doclang/navigation.h) follows body headings through groups, surfaces and parent headings. A subsection inside another heading is part of the default outline. Headings inside a picture, table, list or other semantic block are omitted by default. Request them to see them as leaves under the current body heading. They keep their own source level and XPath, and never change the parent of the next body heading. Caption, field and furniture options are independent. Element heads and metadata remain excluded apart from the direct document title.

Here `A` is level 2, the picture contains a level-1 heading, and `B` is level 3. Both `Inside` and `B` have depth 2 under `A`. The default TOC preserves source heading levels. With embedded headings enabled, it writes **outline depth** as the level of every TOC entry so opening the flat sidecar reproduces those parents. The source levels stay unchanged. See the [shared fixture](../../tests/conformance/outline.dclg).

```python
from doclang import DoclangXDocument

doc = DoclangXDocument("<doclang version='0.12'><heading level='2'>A</heading><picture><heading level='1'>Inside</heading></picture><heading level='3'>B</heading></doclang>")
assert [h.label for h in doc.headings()] == ["A", "B"]
a, inside, b = doc.document_index().headings(with_nested=True)
assert inside.parent_xpath == b.parent_xpath == a.xpath
assert doc.create_toc(with_nested=True)
```

**API links** · [`DocLangXDocument`](../../doclang/_native.pyi#L813), [`DoclangDocument.headings`](../../doclang/_native.pyi#L612), [`DoclangDocument.document_index`](../../doclang/_native.pyi#L621), [`DocumentIndex.headings`](../../doclang/_native.pyi#L488), [`DocLangXDocument.create_toc`](../../doclang/_native.pyi#L859)

## Edit annotation tables

For property and instance rows, use an [absolute element path](../../spec.md#annotation-csv-headers). New rows accept indexed paths such as `/doclang[1]/text[1]` and [Docling paths](#apply-and-undo-a-batch) such as `/d:doclang/d:text[1]`. Both give the same canonical path. A bad path rejects the whole edit. Reading a table preserves the producer's absolute path spelling. Rewriting it uses the [SDK path parser](../../src/doclang/content.h). Check the target and the producer's offset convention separately.

Each table supports full replacement and individual row edits. Each operation copies its input. Editing a query result changes your local copy until you pass it back to the document.

| Table | Create or replace all rows | Append | Replace one row | Delete one row |
| --- | --- | --- | --- | --- |
| Properties | [`DocLangXDocument.set_properties`](../../doclang/_native.pyi#L867) | [`DocLangXDocument.append_property`](../../doclang/_native.pyi#L868) | [`DocLangXDocument.update_property`](../../doclang/_native.pyi#L869) | [`DocLangXDocument.delete_property`](../../doclang/_native.pyi#L870) |
| Instances | [`DocLangXDocument.set_instances`](../../doclang/_native.pyi#L877) | [`DocLangXDocument.append_instance`](../../doclang/_native.pyi#L878) | [`DocLangXDocument.update_instance`](../../doclang/_native.pyi#L879) | [`DocLangXDocument.delete_instance`](../../doclang/_native.pyi#L880) |
| Entities | [`DocLangXDocument.set_entities`](../../doclang/_native.pyi#L872) | [`DocLangXDocument.append_entity`](../../doclang/_native.pyi#L873) | [`DocLangXDocument.update_entity`](../../doclang/_native.pyi#L874) | [`DocLangXDocument.delete_entity`](../../doclang/_native.pyi#L875) |
| Relations | [`DocLangXDocument.set_relations`](../../doclang/_native.pyi#L882) | [`DocLangXDocument.append_relation`](../../doclang/_native.pyi#L883) | [`DocLangXDocument.update_relation`](../../doclang/_native.pyi#L884) | [`DocLangXDocument.delete_relation`](../../doclang/_native.pyi#L885) |

Use dictionaries with the exact fields in the [record definitions](../../doclang/types.py#L75). The setter takes a sequence, with `[]` clearing the table. An out-of-range nonnegative index raises `IndexError`. Missing fields raise `KeyError`. Extra fields raise `ValueError`.

Use zero-based indexes from the **full table**. Filtered results have their own indexes. Deletion shifts later rows down by one. When removing several rows, delete from the highest index down. A rejected bulk replacement leaves the original table intact. Text fields must be UTF-8 without embedded NULs, confidence scores must be finite and an instance must satisfy `char_i <= char_j`.

Use [`DocLangXDocument.remove_part`](../../doclang/_native.pyi#L856) with a path such as `annotations/entities.csv` to remove the table entirely. Setting an empty collection keeps a header-only table. Removing the explicit entities table restores entity lookup from instances. Reading those derived entities leaves the table absent on disk.

### Create a linked set of annotations

These examples use the [record fields below](#fields-and-filters). The instance covers `FeSe` at offsets `[0, 4)`. Its entity ID is `42` and its occurrence ID is `7`. The relation connects those two IDs. The IDs are illustrative. Choose and apply a consistent hash and offset convention in your producer. See the [annotation specification](../../spec.md#annotations-optional).

```python
from doclang import DocLangXDocument

doc = DocLangXDocument("<doclang><text>FeSe</text></doclang>")
path = "/doclang[1]/text[1]"
doc.append_property({"type": "topic", "xpath": path, "label": "iron", "confidence": 0.5})
doc.append_instance({
    "type": "term", "subtype": "", "xpath": path, "conf": 1.0,
    "ehash": 42, "ihash": 7, "char_i": 0, "char_j": 4,
    "name": "FeSe", "original": "FeSe",
})
doc.append_entity({"type": "term", "subtype": "", "name": "FeSe", "ehash": 42, "count": 1})
doc.append_relation({"name": "mentions", "conf": 1.0, "hash_i": 42, "hash_j": 7})

topic = doc.properties()[0]
topic["label"] = "iron selenide"
doc.update_property(0, topic)
if not doc.write("terms.dclx"):
    raise OSError(doc.last_error())
copy = DocLangXDocument()
if not copy.read("terms.dclx"):
    raise ValueError(copy.last_error())
print(copy.properties()[0]["label"], copy.overview())
```

### Correct and remove existing annotations

This independent program reads [the annotated fixture](../../tests/conformance/annotations.dclx). It removes the topic, corrects the subtype in both linked records, and renames the relation. It saves `corrected.dclx`, then exports `labels.dclx` with only a language property. The source archive stays intact.

```python
from doclang import DocLangXDocument

doc = DocLangXDocument()
if not doc.read("annotations.dclx"):
    raise ValueError(doc.last_error())

doc.delete_property(1)  # Keep the language, remove the topic.
hit = doc.instances()[0]
term = doc.entities()[0]
edge = doc.relations()[0]
hit["subtype"] = term["subtype"] = "compound"
edge["name"] = "mentions"
doc.update_instance(0, hit)
doc.update_entity(0, term)
doc.update_relation(0, edge)
if not doc.write("corrected.dclx"):
    raise OSError(doc.last_error())

# Export a second version containing only the language label.
doc.delete_relation(0)
doc.delete_instance(0)
doc.delete_entity(0)
doc.set_properties([{"type": "language", "xpath": hit["xpath"], "label": "en", "confidence": 1.0}])
if not doc.write("labels.dclx"):
    raise OSError(doc.last_error())
```

Update related records together. Changing or deleting one row leaves other tables as supplied. Without an entity table, the reader groups instances by type, subtype, full name and the original `ehash` on demand. Clearing the entity table explicitly or deleting its last row [preserves an empty table](../../src/doclang/dclx_model.h#L651), even across repeated saves.

### Refresh annotations after changing the XML

An XML edit can invalidate XPaths and character offsets. Review the full list for each affected table, correct it and use its whole-table setter. The [stale check](../../src/doclang/dclx_model.h#L659) tracks each nonempty table separately. Editing one row in a multi-row table leaves its previous review status in place. If you change an ID, update its references before saving. Companion documents have a [separate review step](#save-after-edits).

## Query annotation tables

Read [annotations.dclx](../../tests/conformance/annotations.dclx) to reproduce the example. Expect two properties, one instance, one entity and one relation. The fixture omits `entities.csv` so the [reader derives entities from instances](../../src/doclang/records.h#L257). An explicit entities table takes precedence.

The [DCLX writer](../../src/doclang/io/writer.h) serializes only explicitly edited tables, including headers for empty tables. It also writes attached DCLG companions and omits cleared roles. To check whether a table has rows, inspect the counts in the overview or use the reader for that table.

The [CSV reader](../../src/doclang/annotations.h#L407) expects the headers in their declared order, finite scores and unsigned decimal hashes. [Loading the archive](../../src/doclang/annotations.h#L511) reports malformed rows. The four table paths use the `text/csv` content type. Companion documents use `application/vnd.doclang.document+xml`. See the [reserved annotation parts](../../spec.md#annotations-optional).

### Fields and filters

Each file lives under `annotations/`. Reads return independent snapshots. See the [CSV readers](../../src/doclang/annotations.h#L407) and [serialization code](../../src/doclang/annotations.h#L602).

| Table and readers | Returned fields | Accepted filters |
| --- | --- | --- |
| [`properties.csv`](../../src/doclang/annotations.h#L28)<br>[`DocLangXDocument.properties`](../../doclang/_native.pyi#L871) / [`DocLangXDocument.query_properties`](../../doclang/_native.pyi#L887) | [`PropertyRecord`](../../doclang/types.py#L75)<br>`type`, `xpath`, `label`, `confidence` | Keywords<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L29)<br>[`DocLangXDocument.instances`](../../doclang/_native.pyi#L881) / [`DocLangXDocument.query_instances`](../../doclang/_native.pyi#L894) | [`InstanceRecord`](../../doclang/types.py#L82)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | Keywords<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L30)<br>[`DocLangXDocument.entities`](../../doclang/_native.pyi#L876) / [`DocLangXDocument.query_entities`](../../doclang/_native.pyi#L890) | [`EntityRecord`](../../doclang/types.py#L95)<br>`type`, `subtype`, `name`, `ehash`, `count` | Keywords<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L31)<br>[`DocLangXDocument.relations`](../../doclang/_native.pyi#L886) / [`DocLangXDocument.query_relations`](../../doclang/_native.pyi#L899) | [`RelationRecord`](../../doclang/types.py#L103)<br>`name`, `conf`, `hash_i`, `hash_j` | Keywords<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/dclx_queries.h#L299) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance identifies the half-open span `[char_i, char_j)` at `xpath`. Its `ehash` groups occurrences of the same entity and `ihash` identifies this occurrence. Preserve all 64 bits of each hash. [Annex B](../../spec.md#annotation-csv-headers) leaves the text extraction, offset unit, index origin, hash algorithm and confidence scale to the producer.

Relation endpoints `hash_i` and `hash_j` can identify entities or occurrences. Follow the producer’s convention when joining records. The fixture links an entity to its occurrence. These semantic relations are separate from OPC relationships in `_rels/.rels`.

### Follow an entity to its occurrences and relations

```python
from doclang import DocLangXDocument

dclx = DocLangXDocument()
if not dclx.read("annotations.dclx"):
    raise ValueError(dclx.last_error())
print(dclx.overview())
for prop in dclx.query_properties(type="language", min_conf=0.9):
    print(prop["label"], dclx.at(xpath=prop["xpath"], mode="text"))
for entity in dclx.query_entities(name_contains="Fe", min_count=1):
    key = entity["ehash"]
    for hit in dclx.query_instances(entity_hash=key):
        print(hit["original"], hit["char_i"], hit["char_j"])
    for edge in dclx.query_relations(hash_i=key):
        print(edge["name"], edge["hash_j"])
```

**API links** · [`DocLangXDocument.read`](../../doclang/_native.pyi#L835), [`DocLangXDocument.overview`](../../doclang/_native.pyi#L866), [`DoclangDocument.at`](../../doclang/_native.pyi#L780)

Resolve a table text XPath to zero-based row and column with [`DocLangXDocument.table_coordinates`](../../doclang/_native.pyi#L903). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`DocLangXDocument.hash`](../../doclang/_native.pyi#L834). Use the stored hashes when joining records.

## XML encodings

For XML in a file or byte buffer, call [`DoclangDocument.read_xml_bytes`](../../doclang/_native.pyi#L593) and [`DoclangDocument.xml_bytes`](../../doclang/_native.pyi#L778). For example, `doc.read_xml_bytes(path.read_bytes())` accepts UTF-16. Use `xml()` only for UTF-8.

The [parser](../../src/doclang/content.h) decodes XML using its declared encoding and BOM. The [format](../../spec.md#content-encoding-and-whitespace-handling) assumes UTF-8 when the prolog omits the encoding. Support for other encodings depends on libxml2. Clean XML and archive saves keep the original bytes. The [batch API](#apply-and-undo-a-batch) requires UTF-8 for exact edits. Opt into reserialization to produce UTF-8 from other encodings. Request an inverse to recover the complete original byte sequence.

## Select a version and inspect issues

New documents default to 0.12. The reader preserves a missing `version` on existing XML, including after an edit. The validator chooses the declared minor or, for an unspecified version, the newest supported minor with a warning. An explicit override lasts for one validation. The SDK release number and the schema patch number do not set the document version.

Call [`DoclangDocument.empty`](../../doclang/_native.pyi#L591) with `version="0.11"` to produce 0.11. The result of [`version`](../../doclang/_native.pyi#L776) is `None` for a missing declaration. Use `doc.validate(spec_version="0.12")` for a temporary override through [`validate`](../../doclang/_native.pyi#L759). For input bytes, use [`validate_xml`](../../doclang/_native.pyi#L175). Read [`ValidationReport.issues`](../../doclang/_native.pyi#L164) for all findings, including warnings.

A failed load has `loaded` false. A loaded instance can fail checks. Inspect `complete` together with `xsd_checked` and `rules_checked` before relying on a report. Strict validation rejects unsupported versions. A tolerant fallback reports incomplete coverage even if the latest checks pass. Issues carry a stable code, severity, phase, specification version, part, XPath, message and optional source coordinates. [The conformance register](native-conformance.md) lists the exercised rules.

Text access folds XML whitespace across formatting boundaries. It preserves literal `content` and ignores comments, processing instructions and nested heads. Use XML access for raw inspection. Saving keeps adjacent formatting tight and escapes literal carriage returns so they survive reopening.

### Check an archive before saving

This example builds a document with a missing image. The report identifies `document.xml`, `/doclang[1]/picture[1]/src[1]` and `missing_source_part`. The XML alone passes schema validation.

```python
from doclang import DoclangXDocument

doc = DoclangXDocument(
    '<doclang version="0.12"><picture><src uri="assets/chart.png"/></picture></doclang>'
)
report = doc.validate_archive()
for issue in report.issues:
    print(issue["part"], issue["xpath"], issue["code"])
```

**API links** · [`DoclangXDocument.__init__`](../../doclang/_native.pyi#L818), [`validate_archive`](../../doclang/_native.pyi#L857), [`ValidationReport.issues`](../../doclang/_native.pyi#L164)

The report covers both XML phases, the [archive rules](../../spec.md#annex-b-normative-doclang-archive-format) and pending review of edited annotations. A version override applies to `document.xml` only. Each derived document selects its own version. Use the issue list for part-specific findings, including warnings. A failed archive read clears the partially loaded document. Check the read result before continuing. The public [`validate`](../../doclang/validation.py#L93) also checks CSV tables and uses the selected Schematron backend for each derived document.

## Inspect and extract the original

An archive can have zero or one [original source](../../spec.md#original-source-optional). The [OPC resolver](../../src/doclang/opc.h) follows the source relationship and looks up its content type. It checks the part override before the extension default. Three names have different meanings.

| Value | Meaning |
| --- | --- |
| [`DocLangXDocument.source_path`](../../doclang/_native.pyi#L850) | Filesystem path of the opened archive, empty after a load from bytes |
| [`DocLangXDocument.source_info`](../../doclang/_native.pyi#L824) → [`PartInfo`](../../doclang/types.py#L30) | Internal `part_path`, effective `mimetype` and uncompressed `size` in bytes, available without decompressing the source |
| `name` | Optional display filename from the descriptor at `metadata_path`. Never use this value as an output path |

A missing relationship yields no record. A zero-byte source yields a record with size zero. Records own their values, so they remain usable after closing the document.

Use [`DocLangXDocument.set_source`](../../doclang/_native.pyi#L823) to supply bytes, MIME type and a display name. For an existing payload, [`DocLangXDocument.bind_source`](../../doclang/_native.pyi#L827) references that part directly. Choose a **new path** for [`DocLangXDocument.extract_source`](../../doclang/_native.pyi#L826). It streams the bytes, checks the CRC of stored data and publishes the result only after a successful close. Remove the example output before a second run.

```python
from doclang import DoclangXDocument

doc = DoclangXDocument('<doclang version="0.12"><track/></doclang>', source=b"Hello",
                       source_mimetype="text/plain", source_name="notes.txt")
original = doc.source_info()
if original is not None:
    print(original["part_path"], original["name"], original["size"])
    doc.extract_source("py-original.txt")

doc.set_part_bytes("audio/1.mp3", b"audio", "audio/mpeg")
doc.bind_source("audio/1.mp3", name="talk.mp3")
doc.clear_source()
assert doc.get_part_bytes("audio/1.mp3") == b"audio"
```

**API links** · [`DocLangXDocument.__init__`](../../doclang/_native.pyi#L815), [`DocLangXDocument.set_part_bytes`](../../doclang/_native.pyi#L854), [`DocLangXDocument.get_part_bytes`](../../doclang/_native.pyi#L852)

Use [`DocLangXDocument.part_info`](../../doclang/_native.pyi#L825) for a single member. Compressed size, compression method and CRC are available for stored ZIP members. [`DocLangXDocument.page_images`](../../doclang/_native.pyi#L828) lists page images by page number. [`DocLangXDocument.resolve_src`](../../doclang/_native.pyi#L829) checks a relative IRI within the archive, including escaped characters. An external or missing resource yields no part. Neither network nor filesystem lookups are performed.

[`DocLangXDocument.clear_source`](../../doclang/_native.pyi#L832) detaches the source. A shared asset or track recording survives. Reloading the main XML discards the auxiliary archive parts, so the original is copied into a standalone source part with its MIME type and display name. A malformed declared source is an error.

[Annex B](../../spec.md#original-source-optional) identifies the original by the `source` relationship in `_rels/.rels`. A file named `source.pdf` is an ordinary attachment unless that relationship targets it. The target must be inside the archive and have a content type in `[Content_Types].xml`. A separate `source-metadata` relationship can identify an optional filename descriptor. A descriptor requires a source.

## Save a preserving copy

Copy [original.dclx](../../tests/conformance/original.dclx) into the working directory. The sample changes a heading and saves to a **new file**. Remove the sample output before rerunning. [`DocLangXDocument.write_updated`](../../doclang/_native.pyi#L842) refuses an existing destination, including the input. It closes the staging file before publishing by hard link on the same filesystem. A write or publication failure leaves the input and pending edits available for a retry. The [bytes variant](../../doclang/_native.pyi#L844) returns the whole output in memory.

```python
from doclang import DoclangXDocument

doc = DoclangXDocument()
if not doc.read("original.dclx"):
    raise ValueError(doc.last_error())
doc.set_heading_level("/doclang[1]/heading[1]", 2)
doc.write_updated("python-copy.dclx", verify=True)
```

**API links** · [`DocLangXDocument.read`](../../doclang/_native.pyi#L835), [`DocLangXDocument`](../../doclang/_native.pyi#L813), [`DoclangDocument.set_heading_level`](../../doclang/_native.pyi#L754), [`last_error`](../../doclang/_native.pyi#L779), [`DocLangXDocument.write_updated_bytes`](../../doclang/_native.pyi#L844)

The [writer](../../src/doclang/io/writer.h) copies untouched compressed records in source order. It preserves metadata, unknown parts and the archive comment. The default skips CRC verification of untouched data. Enable `verify` as shown to read and check all copied members. Keep the file-backed input unchanged while the document is open. Use the mutable document on one thread at a time.

The [archive validator](../../src/doclang/dclx_queries.h) reports unreferenced extensions through [`warnings`](../../doclang/types.py#L72). These warnings do not make the archive invalid.

## Apply and undo a batch

Set the heading level, the picture description and its label in one revision. Paths refer to the input document. Use absolute indexed paths such as `/doclang[1]/picture[1]`. The canonical path converter also accepts `/d:doclang/d:picture[1]` and checks every step.

```python
from doclang import Description, DoclangDocument, HeadingLevel, Label, canonical_path

xml = "<doclang><heading>Hi</heading><picture/></doclang>"
doc = DoclangDocument(xml)
h = "/doclang[1]/heading[1]"
p = canonical_path("/d:doclang/d:picture[1]")
assert doc.heading_level(h) == 1 and not doc.element_head(h)["has_level"]
edits = [HeadingLevel(h, 2), Description(p, "A & B"), Label(p, "photo")]
report = doc.apply_edits(edits, expected_revision=doc.revision(), keep_inverse=True)
assert doc.description(p) == "A & B" and doc.label(p) == "photo"
assert report.changes[0]["before"] is None
doc.undo(report)
assert doc.xml() == xml
```

The [head parser](../../src/doclang/reading.h) stops at the body or first cell, list or turn marker. A cell's description stays with the cell. An absent heading level reads as 1 on a heading or a field heading in a field region. Check `has_level` for explicit presence. An omitted label defaults to `undefined` and an omitted layer to `body`. The source URI retains its original IRI. Resolving an archive part is a separate operation.

Pass `None` to clear a description or label. An empty string sets an explicit value. A label can use an application-specific vocabulary and leaves picture classification, chart data and source untouched. A description follows the captions. Literal content protects whitespace when needed.

The [edit planner](../../src/doclang/properties.h) preserves the UTF-8 bytes outside the affected ranges, including whitespace, comments, prefixes and quoting. Use `exact=False` to opt into full UTF-8 reserialization. The operation rejects duplicate writes, invalid hosts, values, overlaps and stale revisions before committing. A failed or unchanged batch keeps existing cursors live. A change invalidates them once.

The report lists changed properties in request order, canonical paths, prior and new strings (decimal for levels), both revisions and the two DCLX review flags. Capturing an inverse costs an extra copy of the original XML. Undo requires the same document at the exact resulting revision and creates a new revision. Review attached tables and sidecars again before saving.

**API links** · [`DoclangDocument.element_head`](../../doclang/_native.pyi#L625), [`DoclangDocument.heading_level`](../../doclang/_native.pyi#L626), [`DoclangDocument.description`](../../doclang/_native.pyi#L627), [`DoclangDocument.label`](../../doclang/_native.pyi#L628), [`DoclangDocument.has_label`](../../doclang/_native.pyi#L629), [`DoclangDocument.source_uri`](../../doclang/_native.pyi#L630), [`DoclangDocument.thread_id`](../../doclang/_native.pyi#L632), [`DoclangDocument.content_layer`](../../doclang/_native.pyi#L631), [`DoclangDocument.set_label`](../../doclang/_native.pyi#L744), [`DoclangDocument.revision`](../../doclang/_native.pyi#L624), [`DoclangDocument.apply_edits`](../../doclang/_native.pyi#L745), [`DoclangDocument.undo`](../../doclang/_native.pyi#L753), [`canonical_path`](../../doclang/_native.pyi#L237), [`DoclangDocument`](../../doclang/_native.pyi#L588), [`DoclangDocument.xml`](../../doclang/_native.pyi#L777), [`Description`](../../doclang/_native.pyi#L235), [`HeadingLevel`](../../doclang/_native.pyi#L234), [`Label`](../../doclang/_native.pyi#L236), [`EditReport`](../../doclang/_native.pyi#L219), [`ElementHead`](../../doclang/types.py#L11), [`PropertyChange`](../../doclang/types.py#L23)

## Inspect threads and references

A [thread](../../spec.md#thread) joins fragments of one host type. An [xref](../../spec.md#xref) points to that thread. In this example, thread 8 has one text member and one incoming reference. The inventory reports definitions in numeric order across all pages of the current document. Each sidecar has its own ID space.

```python
from doclang import DoclangDocument, ThreadTarget

doc = DoclangDocument(
    "<doclang version='0.12'><text><thread thread_id='8'/>A</text>"
    "<text><xref thread_id='8'/>See A</text></doclang>"
)
assert doc.thread_ids() == [8]
info = doc.thread_info(8)
assert info.host == "text" and info.members == [ThreadTarget("/doclang[1]/text[1]")]
assert info.incoming[0].xpath == "/doclang[1]/text[2]"
assert (info.first_page, info.last_page) == (1, 1)
```

Pass a positive integer or its decimal spelling to `thread_info`. Check `diagnostic` for a malformed component. A virtual target uses its delimiter XPath and `is_virtual=True`.

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588) · [`DoclangDocument.thread_ids`](../../doclang/_native.pyi#L742) · [`DoclangDocument.thread_info`](../../doclang/_native.pyi#L743) · [`ThreadInfo`](../../doclang/_native.pyi#L507) · [`ThreadTarget`](../../doclang/_native.pyi#L499)

## Edit thread membership

A and B already share thread 8. Connecting C reuses 8 and changes only C. With no existing thread, the editor takes the lowest unused positive ID across the document. Members must have the same host type. Pass a virtual target for a list item, table cell or transcript turn.

```python
from doclang import DoclangDocument

doc = DoclangDocument("<doclang version='0.12'><text><thread thread_id='8'/>A</text><text><thread thread_id='8'/>B</text><text>C</text></doclang>")
a, b, c = [f"/doclang[1]/text[{i}]" for i in (1, 2, 3)]
edit = doc.connect([a, b, c], keep_inverse=True)
assert edit.thread_id == 8 and not edit.conflict
doc.undo(edit)

doc.set_thread_id(c, 12)
doc.set_xref(b, 12)
conflict = doc.connect([a, c])
assert conflict.affected_ids == [8, 12] and conflict.incoming[0].xpath == b
doc.connect([a, c], merge_into=8)
doc.rename_thread(8, 15)
doc.clear_xref(b)
doc.clear_thread(a)
assert doc.delete_thread(15).changed
```

The report identifies the affected IDs and changed revision. Repeating the connection is a no-op. Selecting multiple threads returns a conflict with all members and incoming xrefs. Choose a selected ID as `merge_into` to move **whole threads**, including unselected members and their incoming references. Clearing or deleting the last definition of a referenced thread returns a conflict. Clear or retarget those xrefs first. Setting an xref never replaces an href.

Use `expected_revision` to reject stale requests and `preview` to inspect the result without publishing it. Exact edits preserve surrounding UTF-8 bytes. Other encodings require explicit reserialization. The XML validator must accept the result, including the decimal precision of new IDs. Only a committed change can have an inverse.

Use `exact=False` to allow reserialization. `set_thread_id` moves one member, `rename_thread` retargets the whole component and `delete_thread` removes membership heads while preserving their hosts.

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588) · [`DoclangDocument.set_thread_id`](../../doclang/_native.pyi#L636) · [`DoclangDocument.clear_thread`](../../doclang/_native.pyi#L646) · [`DoclangDocument.connect`](../../doclang/_native.pyi#L693) · [`DoclangDocument.rename_thread`](../../doclang/_native.pyi#L674) · [`DoclangDocument.delete_thread`](../../doclang/_native.pyi#L684) · [`DoclangDocument.set_xref`](../../doclang/_native.pyi#L655) · [`DoclangDocument.clear_xref`](../../doclang/_native.pyi#L665) · [`StructureEdit`](../../doclang/_native.pyi#L523) · [`DoclangDocument.undo`](../../doclang/_native.pyi#L753)

### Follow an edit through DCLX

Call the same methods on `DoclangXDocument`. Use [`edit.translate(xpath)`](../../doclang/_native.pyi#L552) to resolve an old target in the result. A removed target returns `None`. Inspect `edit.affected_parts` for the archive parts that changed.

The [archive transaction](../../src/doclang/structure/archive.h) maps reviewed property and instance rows and curated TOC links by node identity. A path can still resolve after an edit and point at a different sibling. The transaction keeps labels, offsets and hashes, and rejects a stale, unresolvable or removed target before changing the archive. It leaves unrelated summaries, concepts, references, explicit entities and relations for review. Save only after checking both [review flags](#save-after-edits). Undo also checks whether a captured table or TOC changed independently.

## Group a range of blocks

Select the first and last **complete sibling blocks** in reading order. The range includes both endpoints and every block between them. Here A, the picture and B form one logical group. C stays outside. The page break stays at the root, so the two physical groups share a fresh thread ID.

```python
from doclang import DoclangDocument

doc = DoclangDocument(
    "<doclang version='0.12'><text>A</text><picture/><page_break/>"
    "<text>B</text><text>C</text></doclang>"
)
a, b, c = [f"/doclang[1]/text[{i}]" for i in (1, 2, 3)]
edit = doc.group_range(a, b)
assert len(edit.group_paths) == 2 and edit.thread_id == 1
assert edit.translate(b) == "/doclang[1]/group[2]/text[1]"
assert edit.translate(c) == a
assert doc.ungroup(edit.group_paths[0], whole_thread=True).changed
```

Use the same path twice to wrap one block. A range on a single page creates a plain group. Inside a list item, cell or transcript turn, both endpoints must be complete blocks in that same item. Reversed ranges, different parents, raw text and partial inline selections are rejected. Preserve the returned paths or translate earlier paths before making another edit.

Ordinary ungrouping only removes a plain wrapper. The example explicitly releases all page fragments together. A reference to that thread, an extra head property, attributes or namespace declarations can prevent removal. Omit `whole_thread` for a plain group.

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588) · [`DoclangDocument.group_range`](../../doclang/_native.pyi#L703) · [`StructureEdit`](../../doclang/_native.pyi#L523) · [`StructureEdit.translate`](../../doclang/_native.pyi#L552) · [`DoclangDocument.ungroup`](../../doclang/_native.pyi#L713)

## Inspect section hierarchy

Flat and nested describe **section headings only**. The [SDK outline](../../src/doclang/structure/sections.h) uses the [heading level](../../spec.md#heading), which defaults to 1, to find the nearest preceding section at a lower level. Here Sampling has level 3 and depth 2. Its direct XML parent is Methods.

```python
from doclang import DoclangDocument

doc = DoclangDocument(
    "<doclang version='0.12'><heading>Methods<text>Intro</text>"
    "<heading level='3'>Sampling</heading></heading></doclang>"
)
info = doc.structure()
assert not doc.is_flat() and doc.is_nested()
parent, child = info.sections
assert child.level == 3 and child.depth == 2
assert child.parent_xpath == child.explicit_parent_xpath == parent.xpath
assert doc.at(xpath=parent.xpath) == "Methods"
```

Read `parent_xpath` for the logical parent and `explicit_parent_xpath` for the direct enclosing section. An empty path means there is no such parent. `implicit_reason` records a `page`, `surface`, `group` or `layer` boundary. A conflicting XML parent or ambiguous mixed title produces a `diagnostic`. Use the two predicates to avoid exporting paths. A document with no representable subsection links can be both flat and nested. Partly nested XML can be neither.

The [title reader](../../src/doclang/reading.h) keeps inline formatting, literal content, linked phrases and inline formulas. It stops at the section body, so the first heading reads `Methods` and its paragraph reads `Intro`. The outline and TOC include true subsections by default. Lists, forms, tables, pictures, metadata and decorative layers do not define body sections.

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588) · [`DoclangDocument.structure`](../../doclang/_native.pyi#L633) · [`DoclangDocument.is_flat`](../../doclang/_native.pyi#L634) · [`DoclangDocument.is_nested`](../../doclang/_native.pyi#L635) · [`DoclangDocument.at`](../../doclang/_native.pyi#L780) · [`DocumentStructure`](../../doclang/_native.pyi#L576) · [`SectionLink`](../../doclang/_native.pyi#L555)

## Convert flat and nested sections

Use `set_nested` to make each representable subsection a direct child of its parent. Use `set_flat` to express that same hierarchy through levels and reading order. Both operations move complete section blocks. They preserve heading levels, preambles, groups, forms, nested lists, pictures and tables. They create no threads.

```python
from doclang import DoclangXDocument

doc = DoclangXDocument(
    "<doclang version='0.12'><heading>Methods</heading><text>Intro</text>"
    "<heading level='3'>Sampling</heading><heading>Results</heading></doclang>"
)
doc.create_toc()
old = "/doclang[1]/heading[2]"
edit = doc.set_nested()
assert doc.at(xpath=old) == "Results"
moved = edit.translate(old)
assert moved == "/doclang[1]/heading[1]/heading[1]"
assert doc.at(xpath=moved) == "Sampling"
assert not doc.set_nested().changed
assert doc.set_flat().translate(moved) == old
```

The first edit produces this [nested structure](../../src/doclang/structure/normalize.h). Sampling keeps level 3. The paragraph stays before it.

```xml
<doclang version="0.12">
  <heading>Methods<text>Intro</text><heading level="3">Sampling</heading></heading>
  <heading>Results</heading>
</doclang>
```

**Keep references by identity.** The former path of Sampling now resolves to Results. Translate it with the edit report. For an archive, edit its main document so reviewed properties, instances and TOC targets follow the move together. The editor preserves curated TOC text and order. A stale or unmappable reference blocks the edit. [Review other affected parts](#save-after-edits) before saving.

**Check the boundary policy.** A page break stays at the root. A group or surface keeps its contents. Links that would cross a protected boundary or change a layer stay implicit. Strict nesting rejects these cases. Changing a level alone can contradict the XML parent. Inspect the diagnostic and opt into repair to let levels determine the hierarchy. A lossy title split or a change to a heading’s local namespace scope still fails.

**Repeat or undo.** If the requested predicate already holds, the call makes no change. The opposite setter expresses the hierarchy in the other form. For the original bytes, capture an inverse and undo at the matching revision.

Use `doc.set_nested(strict=True)` for fully explicit parentage or `doc.set_nested(repair=True)` for deliberate repair.

**API links** · [`DocLangXDocument`](../../doclang/_native.pyi#L813) · [`DocLangXDocument.create_toc`](../../doclang/_native.pyi#L859) · [`DoclangDocument.set_nested`](../../doclang/_native.pyi#L732) · [`DoclangDocument.set_flat`](../../doclang/_native.pyi#L723) · [`DoclangDocument.at`](../../doclang/_native.pyi#L780) · [`StructureEdit.translate`](../../doclang/_native.pyi#L552) · [`DoclangDocument.undo`](../../doclang/_native.pyi#L753)

## Read a semantic index

Use an index for repeated queries on a single revision of the main XML. For a single pass, iterate directly on the document. Both share the [semantic reader](../../src/doclang/index_source.h) and [query implementation](../../src/doclang/index.h). The SDK creates no archive part.

```python
from doclang import DoclangDocument

doc = DoclangDocument("<doclang><heading>A <bold>word</bold></heading>"
                      "<page_break/><text>Next</text></doclang>")
index = doc.document_index()
heading = index.at("/doclang[1]/heading[1]")
assert heading.text == "A word" and heading.runs[1].start == 2
assert index.span_matches(heading.xpath, 2, 6, "word")
assert index.headings()[0].label == heading.text

for item in index.iter_elements(page=2, kind="component"):
    print(item.xpath, item.tag, item.text)
cursor = doc.iter_elements(kind="component", limit=1)
assert [item.text for item in cursor] == ["A word"]
if cursor.status().traversal_truncated:
    cursor.resume(10)
assert [item.text for item in cursor] == ["Next"]
assert cursor.status().complete
```

### Read a complete virtual item

Pass the delimiter XPath to [`DocumentIndex.item_text`](../../doclang/_native.pyi#L470) for the full reading of one list item, table cell or transcript turn. Inline formulas appear in reading order. The [reader](../../src/doclang/reading.h) skips the element head and list marker, even with whitespace or comments around the marker. An empty item yields an empty string. A canonical path without a virtual item raises `IndexError`.

The [whitespace rules](../../spec.md#content-encoding-and-whitespace-handling) apply separately to each block. Within one item the SDK joins the blocks without a separator. In the [shared example](../../tests/conformance/structured.dclg), `<text>North</text> <text>Sea</text>` reads as `NorthSea`. The table view joins nonempty component readings with a newline, yielding `North\nSea`. Component paths remain available. Within one virtual text block, `<bold>A</bold> <italic>B</italic>` reads as `A B`. Literal `<content>` retains its whitespace. A formula or code element can be inline with raw text or formatting, or form an independent block on its own.

```python
from doclang import DoclangDocument

doc = DoclangDocument(
    "<doclang version='0.12'><list><ldiv> <marker>1.</marker> </ldiv>"
    "See <formula>x<superscript>2</superscript></formula> now</list></doclang>"
)
index = doc.document_index()
path = "/doclang[1]/list[1]/ldiv[1]"
assert index.item_text(path) == "See x2 now"
assert index.at(path, is_virtual=True).text == "See now"
assert index.at("/doclang[1]/list[1]/formula[1]").text == "x2"
```

Use `See x2 now` for display. For annotations, the offsets for `now` are still `[4, 7)` in `See now`. The formula has its own path and offsets in `x2`. Both readings belong to the same snapshot and stay available after a document edit.

**Reading and positions**

* The physical XML element and its implied cell, list item or turn are distinct records. On a delimiter path, pass `is_virtual=True` to `at` for the implied record. Its one-based ordinal is local to the host. Both records have the same real XPath. The virtual byte range includes the delimiter and stops before the next delimiter or the closing host tag.
* `parent_xpath` follows XML containment. `container_xpath` identifies the surrounding semantic block and `container_virtual` distinguishes an implied parent. The nearest enclosing surface has its own path. Use `within` for an inclusive XML subtree and `container` for direct semantic containment.
* Text describes the block's own reading. Containers expose children separately. Caption paths, descriptions and labels belong to the leading head. Locations are raw coordinate values with one resolution per coordinate. The bounding box is a derived envelope. Pages start at 1.
* Each run names its owner by XPath. Offsets are zero-based, half-open Unicode code-point intervals in the reading. A collapsed separator belongs to its first contributor. Check imported spans only when their producer uses this convention. Raw byte ranges refer to UTF-8 XML on the indexed revision. Unavailable ranges are reported in diagnostics.

**Lifetime and budgets**

The document caches a compact position map for traversal and a separate immutable snapshot for repeated queries. A committed XML change or reload invalidates the live cursor and cache. Old snapshots remain readable with their document ID and revision. Archive-only changes leave the XML revision alone. Keep mutable handles on one writer and serialize access through aliases.

An index request fails if it exceeds the element or byte budget. Defaults are 2,000,000 records and 1 GiB of accounted positions and record data. The byte count excludes the loaded DOM, allocator overhead and binding copies. A direct iterator keeps the position map, ancestor stack, current reading and at most one pending match. By default it returns every matching record in source order. Limit records with `limit` and clip text with `max_text_chars`. Clipping preserves the original length. Resume after a traversal pause or pass the zero-based `next_start` with the same filters on the same revision. The returned values are read-only. Lists and dictionaries copied from them can be modified locally. Inspect `status()` after consuming a bounded iterator.

**Threads and headings**

Thread groups use host type and positive ID. Inspect ordered fragments, source paths, pages and virtual flags. Their derived text joins the individual readings with one newline, including empty readings. A reused ID across host types yields a diagnostic and separate groups. The [shared fixture](../../tests/conformance/index.dclg) shows a thread across two pages.

The [heading view](../../src/doclang/navigation.h) returns labels, levels, hierarchy depth, page, targets and parent paths without modifying the archive. A body heading’s parent is the nearest preceding body heading with a lower level. [Embedded headings](#include-embedded-headings) are optional leaves. It skips furniture, background elements and scoped field headings unless requested. These optional entries leave the section hierarchy unchanged. Optional table and picture caption entries attach to the current heading and leave the hierarchy unchanged. The TOC builder uses this same policy. The SDK recognizes a direct `head/title` as extension metadata. This convention appears in [informative Annex D](../../spec.md#metadata). A title is optional.

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588), [`DoclangDocument.document_index`](../../doclang/_native.pyi#L621), [`DoclangDocument.iter_elements`](../../doclang/_native.pyi#L600), [`DoclangDocument.headings`](../../doclang/_native.pyi#L612), [`DocumentIndex.at`](../../doclang/_native.pyi#L471), [`DocumentIndex.iter_elements`](../../doclang/_native.pyi#L476), [`DocumentIndex.span_matches`](../../doclang/_native.pyi#L472), [`DocumentIndex.headings`](../../doclang/_native.pyi#L488), [`DocumentIndex.thread_at`](../../doclang/_native.pyi#L475), [`DocumentIndex.threads`](../../doclang/_native.pyi#L474), [`ElementCursor.resume`](../../doclang/_native.pyi#L392), [`ElementCursor.status`](../../doclang/_native.pyi#L391), [`Element`](../../doclang/_native.pyi#L317), [`TextRun`](../../doclang/_native.pyi#L240), [`HeadingEntry`](../../doclang/_native.pyi#L268), [`LogicalThread`](../../doclang/_native.pyi#L300), [`Fragment`](../../doclang/_native.pyi#L289), [`ElementStatus`](../../doclang/_native.pyi#L249)

## Inspect tables and merged cells

The same [grid reader](../../src/doclang/index_table.h) handles a `table`, a table-like `index` and a chart picture's `tabular`. The chart data has no head of its own. This example looks up the right half of a merged cell.

```python
from doclang import DoclangDocument

doc = DoclangDocument(
    "<doclang><table><ched/>Q1<ched/>Q2<nl/>"
    "<fcel/><description>Total</description>42<lcel/><nl/></table></doclang>"
)
grid = doc.document_index().table_at("/doclang[1]/table[1]")
assert grid.complete, grid.diagnostics
for position in grid.cells():
    print(position.row, position.column, position.token, position.text)
assert grid.position_at(1, 1).token == "lcel"
anchor = grid.cell_at(1, 1)
assert anchor.column_span == 2 and anchor.element.description == "Total"
assert [h.text for h in grid.headers_at(1, 1)] == ["Q1", "Q2"]
```

Rows and columns start at zero. Every OTSL cell token has an entry, including empty cells and covered positions. Use `position_at` for the original token and `cell_at` for its resolved anchor. Calling `cells()` copies all positions. Read a single position for a large grid when possible. A covered position has zero spans. Its anchor owns the full row and column spans. The token XPath stays physical. For a malformed grid, inspect diagnostics and individual positions. Ambiguous merges have no usable anchor.

The cell retains its virtual record with the original head, geometry and run offsets. The cell reading appends nonempty direct component readings to the virtual text with a newline between blocks. Component paths allow separate lookup of nested tables and pictures. For a structured cell, interpret character offsets on each original block.

Header candidates are an SDK convention. They stay within one fragment and follow source order. Candidates include earlier corner cells above and to the left, column headers above overlapping columns, row headers to the left of overlapping rows, and the latest preceding section marker. Resolve a covered position before selecting headers.

For a combined view, pass `combined=True`. It stacks nonempty, rectangular fragments of the same host type and thread on strictly increasing pages, with matching column counts. Repeated headers stay in place. Ambiguous split cells, invalid merges or conflicting thread types prevent combination. Each position keeps the fragment XPath, page and local coordinates. See the [two-page fixture](../../tests/conformance/tables.dclg).

**API links** · [`DoclangDocument`](../../doclang/_native.pyi#L588), [`DoclangDocument.document_index`](../../doclang/_native.pyi#L621), [`TableView.cells`](../../doclang/_native.pyi#L451), [`TableView.cell_at`](../../doclang/_native.pyi#L452), [`TableView.position_at`](../../doclang/_native.pyi#L453), [`TableView.headers_at`](../../doclang/_native.pyi#L454), [`DocumentIndex.table_at`](../../doclang/_native.pyi#L473), [`Cell`](../../doclang/_native.pyi#L395)

## Save after edits

A [main-document edit](../../src/doclang/dclx_model.h#L659) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Follow the [consistency rules](../../spec.md#consistency-with-the-main-document). Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```python
from doclang import DoclangDocument, DocLangXDocument, DocLangXDocumentRole as Role
from doclang import DoclangTextNode

dclx = DocLangXDocument("<doclang><text>First</text></doclang>")
if not dclx.set(Role.SUMMARY, DoclangDocument("<doclang><text>First</text></doclang>")):
    raise ValueError(dclx.last_error())
dclx.append_child("/doclang[1]", DoclangTextNode("Second"))
if dclx.sidecars_stale():
    revised = DoclangDocument("<doclang><text>First and second</text></doclang>")
    if not dclx.set(Role.SUMMARY, revised):
        raise ValueError(dclx.last_error())
if not dclx.write("updated.dclx"):
    raise OSError(dclx.last_error())
```

**API links** · [`DocLangXDocument.set`](../../doclang/_native.pyi#L863), [`DocLangXDocument.sidecars_stale`](../../doclang/_native.pyi#L847), [`DocLangXDocument.write`](../../doclang/_native.pyi#L838)

Check [`DocLangXDocument.annotations_stale`](../../doclang/_native.pyi#L846), [`DocLangXDocument.sidecars_stale`](../../doclang/_native.pyi#L847) before saving. Pass the reviewed options as keywords to [`DocLangXDocument.write`](../../doclang/_native.pyi#L838), [`DocLangXDocument.write_bytes`](../../doclang/_native.pyi#L840).

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/dclx_document.h#L64) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/dclx_document.h#L333). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`DocLangXDocument.read_xml`](../../doclang/_native.pyi#L837) on the DCLX document. The [XML replacement path](../../src/doclang/dclx_document.h#L36) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh DCLX document when the source should also change.

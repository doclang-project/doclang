# Native DocLang API for Python

[C](native-c-api.md) · [C++](native-cpp-api.md) · [Rust](native-rust-api.md) · [Build and installation](native.md)

Use a [`DoclangDocument`](../../doclang/_native.pyi#L181) for a **DCLG** file, a single UTF-8 XML document. Use a [`DocLangXDocument`](../../doclang/_native.pyi#L238) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

[Create and edit XML](#create-and-edit-xml) · [Round-trip an archive](#round-trip-an-archive) · [Edit companion documents](#edit-companion-documents) · [Query annotation tables](#query-annotation-tables) · [Save after edits](#save-after-edits)

## Run the examples

Save and run one program at a time. Use a writable scratch directory. The examples overwrite their sample output files. The query example uses the small [annotated fixture](../../tests/conformance/annotations.dclx) from this checkout. Copy it into the working directory as `annotations.dclx`.

Install the wheel built from this revision in a fresh environment. See [building the extension](native.md#building-the-python-extension) to build it locally. Save a block as `example.py` and run `python example.py` outside the checkout to import the installed [public API](../../doclang/__init__.py).

```sh
python -m pip install /path/to/dist/doclang-*.whl
```

The wheel includes the native runtime. Annotation queries return lists of dictionaries.

The [document bindings](../../src/python/native.cpp#L366) expose the XML API. The [package bindings](../../src/python/native.cpp#L650) extend it with archive operations. The API links below point to the typed signatures.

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

**API links** · [`DoclangDocument.empty`](../../doclang/_native.pyi#L184), [`DoclangTextNode`](../../doclang/_native.pyi#L301), [`DoclangDocument.append_child`](../../doclang/_native.pyi#L186), [`DoclangDocument.at`](../../doclang/_native.pyi#L207), [`DoclangDocument.insert_after`](../../doclang/_native.pyi#L189), [`DoclangDocument.delete`](../../doclang/_native.pyi#L190), [`DoclangDocument.validate`](../../doclang/_native.pyi#L191), [`ValidationReport.ok`](../../doclang/_native.pyi#L150), [`ValidationReport.first_error`](../../doclang/_native.pyi#L151), [`DoclangDocument.xml`](../../doclang/_native.pyi#L205), [`DoclangDocument.__init__`](../../doclang/_native.pyi#L182)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`DoclangDocument.read_xml`](../../doclang/_native.pyi#L185), [`DoclangDocument.valid`](../../doclang/_native.pyi#L203) |
| Prepend or insert before a sibling | [`DoclangDocument.prepend_child`](../../doclang/_native.pyi#L187), [`DoclangDocument.insert_before`](../../doclang/_native.pyi#L188) |
| Traverse items or collect bounded node records | [`DoclangDocument.iterate_items`](../../doclang/_native.pyi#L212), [`DoclangDocument.iter_nodes`](../../doclang/_native.pyi#L214) |
| Build an XML fragment or heading | [`DoclangNode.from_xml`](../../doclang/_native.pyi#L169), [`DoclangHeadingNode`](../../doclang/_native.pyi#L317) |
| Build a list and add an item | [`DoclangListNode`](../../doclang/_native.pyi#L360), [`DoclangListNode.append_item_text`](../../doclang/_native.pyi#L365) |
| Build a table and set a cell | [`DoclangTableNode`](../../doclang/_native.pyi#L375), [`DoclangTableNode.set_cell`](../../doclang/_native.pyi#L385) |
| Check a detached node locally or at an insertion site | [`DoclangTextNode.validate_local`](../../doclang/_native.pyi#L303), [`DoclangTextNode.validate_in`](../../doclang/_native.pyi#L305) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Check the boolean returned by [`DoclangDocument.read_xml`](../../doclang/_native.pyi#L185) and read [`DoclangDocument.last_error`](../../doclang/_native.pyi#L206) on failure. Pass XML text to the constructor. Use `Path.read_text` to load a file first.

## Round-trip an archive

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the package writer for ZIP output, even when the package came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```python
from doclang import DocLangXDocument, DoclangDocument, DoclangTextNode

pkg = DocLangXDocument(DoclangDocument.empty())
pkg.append_child("/doclang[1]", DoclangTextNode("Body"))
pkg.set_source(b"Body", "text/plain")
pkg.set_part_text("assets/note.txt", "Reviewed", "text/plain")
if not pkg.write("note.dclx"):
    raise OSError(pkg.last_error())

copy = DocLangXDocument()
if not copy.read("note.dclx"):
    raise ValueError(copy.last_error())
print(copy.get_source(), copy.get_part_text("assets/note.txt"))
copy.append_child("/doclang[1]", DoclangTextNode("Postscript"))
restored = DocLangXDocument()
if not restored.read_bytes(copy.write_bytes()):
    raise ValueError(restored.last_error())
print(restored.validate_package(), restored.xml())
```

**API links** · [`DocLangXDocument.__init__`](../../doclang/_native.pyi#L240), [`DocLangXDocument.set_source`](../../doclang/_native.pyi#L248), [`DocLangXDocument.set_part_text`](../../doclang/_native.pyi#L270), [`DocLangXDocument.write`](../../doclang/_native.pyi#L257), [`DoclangDocument.last_error`](../../doclang/_native.pyi#L206), [`DocLangXDocument.read`](../../doclang/_native.pyi#L254), [`DocLangXDocument.get_source`](../../doclang/_native.pyi#L249), [`DocLangXDocument.get_part_text`](../../doclang/_native.pyi#L268), [`DocLangXDocument.read_bytes`](../../doclang/_native.pyi#L255), [`DocLangXDocument.write_bytes`](../../doclang/_native.pyi#L259), [`DocLangXDocument.validate_package`](../../doclang/_native.pyi#L272)

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`DocLangXDocument.archive_paths`](../../doclang/_native.pyi#L266), [`DocLangXDocument.annotation_paths`](../../doclang/_native.pyi#L273) |
| Check for source bytes, replace them or remove them | [`DocLangXDocument.has_source`](../../doclang/_native.pyi#L250), [`DocLangXDocument.set_source`](../../doclang/_native.pyi#L248), [`DocLangXDocument.clear_source`](../../doclang/_native.pyi#L251) |
| Read, replace and remove a binary attachment | [`DocLangXDocument.get_part_bytes`](../../doclang/_native.pyi#L267), [`DocLangXDocument.set_part_bytes`](../../doclang/_native.pyi#L269), [`DocLangXDocument.remove_part`](../../doclang/_native.pyi#L271) |
| Set archive read limits | [`ArchiveLimits`](../../doclang/_native.pyi#L222), [`DocLangXDocument.read`](../../doclang/_native.pyi#L254) |
| Inspect counts and role presence | [`DocLangXDocument.overview`](../../doclang/_native.pyi#L277) |
| Inspect package issues | [`DocLangXDocument.validate_package`](../../doclang/_native.pyi#L272), [`PackageReport`](../../doclang/types.py#L24) |

Use relative ZIP paths such as `assets/note.txt` with a content type. The [reserved parts](../../src/doclang/package_document.h#L369) are `document.xml`, `[Content_Types].xml`, `_rels/.rels`, `source/document`, `source/mimetype` and everything under `annotations/`. Use the source and role APIs for those managed values. The archive listing describes loaded parts. The annotation listing is a catalog of supported names, including absent parts.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check package diagnostics for missing resources and invalid metadata separately from XML validation. Each package issue gives a code, path and message.

The path reader and writer return booleans. When either returns `False`, inspect [`DoclangDocument.last_error`](../../doclang/_native.pyi#L206) immediately. The byte writer raises on failure. The package report has an `ok` flag and an `errors` list.

Check the boolean from [`DocLangXDocument.read_bytes`](../../doclang/_native.pyi#L255) as well. For a plain XML export, use [`DoclangDocument.xml`](../../doclang/_native.pyi#L205) on the package and save the string as UTF-8.

The [file reader](../../src/doclang/io/reader.h#L55) selects the format by extension. To convert a plain file, read `note.dclg` into an empty package and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded package directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L37) with empty namespaces allowed. A failed replacement leaves the previous role in place. The [Python setter](../../src/python/native.cpp#L769) reports rejected content through its boolean result.

Each role holds one DCLG document. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L65).

| Role | File | Content |
| --- | --- | --- |
| [`DocLangXDocumentRole.SUMMARY`](../../doclang/_native.pyi#L232) | [`summary.dclg`](../../src/doclang/annotations.h#L30) | A summary of the main document, for example a `text` paragraph. |
| [`DocLangXDocumentRole.TABLE_OF_CONTENTS`](../../doclang/_native.pyi#L233) | [`toc.dclg`](../../src/doclang/annotations.h#L31) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`DocLangXDocumentRole.CONCEPTS`](../../doclang/_native.pyi#L234) | [`concepts.dclg`](../../src/doclang/annotations.h#L32) | A concept outline, for example a heading for each term. |
| [`DocLangXDocumentRole.REFERENCES`](../../doclang/_native.pyi#L235) | [`references.dclg`](../../src/doclang/annotations.h#L29) | Bibliographic entries as DCLG. The legacy BibTeX sidecars are rejected. |

The TOC fragment below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L91) resolves it against the main XML when you attach the TOC and when you write the archive.

```python
from doclang import DocLangXDocument, DocLangXDocumentRole as Role
from doclang import DoclangDocument, DoclangTextNode

pkg = DocLangXDocument("<doclang><text>Body</text></doclang>")
docs = {
    Role.SUMMARY: "<text>Draft</text>",
    Role.TABLE_OF_CONTENTS: (
        '<heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>Body</heading>'
    ),
    Role.CONCEPTS: "<heading>Iron</heading>",
    Role.REFERENCES: "<text>Lab notebook</text>",
}
for role, body in docs.items():
    if not pkg.set(role, DoclangDocument(f"<doclang>{body}</doclang>")):
        raise ValueError(pkg.last_error())

summary = pkg.get(Role.SUMMARY)
if summary is None:
    raise LookupError("Missing summary")
summary.append_child("/doclang[1]", DoclangTextNode("Reviewed"))
if not pkg.set(Role.SUMMARY, summary):
    raise ValueError(pkg.last_error())
pkg.clear(Role.CONCEPTS)
if not pkg.write("review.dclx"):
    raise OSError(pkg.last_error())
```

**API links** · [`DocLangXDocument.set`](../../doclang/_native.pyi#L274), [`DocLangXDocument.get`](../../doclang/_native.pyi#L275), [`DocLangXDocument.clear`](../../doclang/_native.pyi#L276), [`DoclangDocument.append_child`](../../doclang/_native.pyi#L186), [`DocLangXDocument.write`](../../doclang/_native.pyi#L257)

A missing role returns `None`. Check the boolean from each setter before continuing.

## Query annotation tables

Read [annotations.dclx](../../tests/conformance/annotations.dclx) to reproduce the example. Expect two properties, one instance, one entity and one relation. The fixture omits `entities.csv` so the [reader derives entities from instances](../../src/doclang/annotations.h#L534). An explicit entities table takes precedence.

The [package writer](../../src/doclang/io/writer.h#L76) serializes the four tables, including headers for empty tables. It also writes attached DCLG companions and omits cleared roles. To check whether a table has rows, inspect the counts in the overview or use the reader for that table.

The [CSV reader](../../src/doclang/annotations.h#L343) expects the headers in their declared order, finite scores and unsigned decimal hashes. [Loading the package](../../src/doclang/annotations.h#L454) reports malformed rows. The generic attachment setter rejects reserved annotation paths.

### Fields and filters

Each filename below lives under `annotations/`. The tables support full reads and filtered snapshots. The native APIs expose these tables as read-only snapshots. To add, edit or delete rows, regenerate the CSV with your annotation producer and reopen the package. Preserve the column order and update dependent XPaths, offsets and hashes together. See the [CSV readers](../../src/doclang/annotations.h#L343) and [serialization code](../../src/doclang/annotations.h#L542).

| Table and readers | Returned fields | Accepted filters |
| --- | --- | --- |
| [`properties.csv`](../../src/doclang/annotations.h#L25)<br>[`DocLangXDocument.properties`](../../doclang/_native.pyi#L278) / [`DocLangXDocument.query_properties`](../../doclang/_native.pyi#L282) | [`PropertyRecord`](../../doclang/types.py#L29)<br>`type`, `xpath`, `label`, `confidence` | Keywords<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L26)<br>[`DocLangXDocument.instances`](../../doclang/_native.pyi#L280) / [`DocLangXDocument.query_instances`](../../doclang/_native.pyi#L289) | [`InstanceRecord`](../../doclang/types.py#L36)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | Keywords<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L27)<br>[`DocLangXDocument.entities`](../../doclang/_native.pyi#L279) / [`DocLangXDocument.query_entities`](../../doclang/_native.pyi#L285) | [`EntityRecord`](../../doclang/types.py#L49)<br>`type`, `subtype`, `name`, `ehash`, `count` | Keywords<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L28)<br>[`DocLangXDocument.relations`](../../doclang/_native.pyi#L281) / [`DocLangXDocument.query_relations`](../../doclang/_native.pyi#L294) | [`RelationRecord`](../../doclang/types.py#L57)<br>`name`, `conf`, `hash_i`, `hash_j` | Keywords<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/package_queries.h#L365) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance records an occurrence at `xpath` with offsets `char_i` and `char_j`. Its `ehash` groups occurrences of the same entity, while `ihash` identifies the occurrence. Match relation endpoints `hash_i` and `hash_j` to the corresponding identifiers supplied by the producer. Preserve all 64 bits when exporting hashes. The fixture links an entity to its occurrence.

### Follow an entity to its occurrences and relations

```python
from doclang import DocLangXDocument

pkg = DocLangXDocument()
if not pkg.read("annotations.dclx"):
    raise ValueError(pkg.last_error())
print(pkg.overview())
for prop in pkg.query_properties(type="language", min_conf=0.9):
    print(prop["label"], pkg.at(xpath=prop["xpath"], mode="text"))
for entity in pkg.query_entities(name_contains="Fe", min_count=1):
    key = entity["ehash"]
    for hit in pkg.query_instances(entity_hash=key):
        print(hit["original"], hit["char_i"], hit["char_j"])
    for edge in pkg.query_relations(hash_i=key):
        print(edge["name"], edge["hash_j"])
```

**API links** · [`DocLangXDocument.read`](../../doclang/_native.pyi#L254), [`DocLangXDocument.overview`](../../doclang/_native.pyi#L277), [`DoclangDocument.at`](../../doclang/_native.pyi#L207)

The [record definitions](../../doclang/types.py#L29) describe ordinary dictionaries. Changing an item in the returned list only changes your local copy.

Resolve a table text XPath to zero-based row and column with [`DocLangXDocument.table_coordinates`](../../doclang/_native.pyi#L298). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`DocLangXDocument.hash`](../../doclang/_native.pyi#L253). Use the stored hashes when joining records.

## Save after edits

A [main-document edit](../../src/doclang/package_document.h#L157) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```python
from doclang import DoclangDocument, DocLangXDocument, DocLangXDocumentRole as Role
from doclang import DoclangTextNode

pkg = DocLangXDocument("<doclang><text>First</text></doclang>")
if not pkg.set(Role.SUMMARY, DoclangDocument("<doclang><text>First</text></doclang>")):
    raise ValueError(pkg.last_error())
pkg.append_child("/doclang[1]", DoclangTextNode("Second"))
if pkg.sidecars_stale():
    revised = DoclangDocument("<doclang><text>First and second</text></doclang>")
    if not pkg.set(Role.SUMMARY, revised):
        raise ValueError(pkg.last_error())
if not pkg.write("updated.dclx"):
    raise OSError(pkg.last_error())
```

**API links** · [`DocLangXDocument.set`](../../doclang/_native.pyi#L274), [`DocLangXDocument.sidecars_stale`](../../doclang/_native.pyi#L262), [`DocLangXDocument.write`](../../doclang/_native.pyi#L257)

Check [`DocLangXDocument.annotations_stale`](../../doclang/_native.pyi#L261), [`DocLangXDocument.sidecars_stale`](../../doclang/_native.pyi#L262) before saving. Pass the reviewed options as keywords to [`DocLangXDocument.write`](../../doclang/_native.pyi#L257), [`DocLangXDocument.write_bytes`](../../doclang/_native.pyi#L259).

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/package_document.h#L127) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/package_document.h#L351). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`DocLangXDocument.read_xml`](../../doclang/_native.pyi#L256) on the package. The [XML replacement path](../../src/doclang/package_document.h#L99) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh package when the source should also change.

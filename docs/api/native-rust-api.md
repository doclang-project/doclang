# Native DocLang API for Rust

[C](native-c-api.md) · [C++](native-cpp-api.md) · [Python](native-py-api.md) · [Build and installation](native.md)

Use a [`DoclangDocument`](../../rust/doclang/src/document.rs#L4) for a **DCLG** file, a single XML document. Use a [`DoclangXDocument`](../../rust/doclang/src/dclx_document.rs#L132) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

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

Build the [native SDK](native.md#c20-sdk) and set the [library and loader paths](../../rust/README.md#build-and-run) in your shell. Run `cargo new --bin reader` outside the workspace. Add this dependency to the generated `[dependencies]` section, adjusting the absolute path to your checkout.

```toml
doclang = { path = "/path/to/doclang/rust/doclang" }
```

From `reader/`, save one program in `src/main.rs` and run `cargo run`. Put the annotation fixture in `reader/`. The [safe crate](../../rust/doclang/src/lib.rs#L92) checks the ABI during construction. Its handles stay on the creating thread. Propagate errors with `?` and inspect [`Error.kind`](../../rust/doclang/src/lib.rs#L43) when recovery depends on the failure.

## Create and edit XML

Start with the current namespace and version. Append a text node and use the returned XPath to read it. Insert the revision **after** the original, then erase the original. The revision moves from `text[2]` to `text[1]`. Resolve paths again after structural edits.

```rust
use doclang::{DoclangDocument, Node};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let doc = DoclangDocument::empty()?;
    let path = doc.append_child("/doclang[1]", &Node::text("Draft")?)?;
    println!("{}", doc.at(&path, "text")?);
    doc.insert_after(&path, &Node::text("Revised")?)?;
    doc.erase(&path)?;
    let report = doc.validate(Default::default())?;
    if !report.ok {
        return Err("invalid document".into());
    }
    std::fs::write("note.dclg", doc.xml()?)?;
    let copy = DoclangDocument::from_xml(&std::fs::read_to_string("note.dclg")?)?;
    println!("{}", copy.at("/doclang[1]/text[1]", "text")?);
    Ok(())
}
```

**API links** · [`DoclangDocument::empty`](../../rust/doclang/src/document.rs#L104), [`Node::text`](../../rust/doclang/src/editing.rs#L33), [`DoclangDocument::append_child`](../../rust/doclang/src/editing.rs#L218), [`DoclangDocument::at`](../../rust/doclang/src/document.rs#L160), [`DoclangDocument::insert_after`](../../rust/doclang/src/editing.rs#L239), [`DoclangDocument::erase`](../../rust/doclang/src/editing.rs#L310), [`DoclangDocument::validate`](../../rust/doclang/src/validation.rs#L150), [`ValidationReport`](../../rust/doclang/src/validation.rs#L50), [`DoclangDocument::xml`](../../rust/doclang/src/document.rs#L144), [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`DoclangDocument::read_xml`](../../rust/doclang/src/document.rs#L123), [`DoclangDocument::valid`](../../rust/doclang/src/document.rs#L147) |
| Prepend or insert before a sibling | [`DoclangDocument::prepend_child`](../../rust/doclang/src/editing.rs#L225), [`DoclangDocument::insert_before`](../../rust/doclang/src/editing.rs#L232) |
| Visit direct children without expanding lists | [`DoclangDocument::children`](../../rust/doclang/src/document.rs#L206) |
| Find an element’s page or iterate items on one page | [`DoclangDocument::page_number`](../../rust/doclang/src/document.rs#L201), [`DoclangDocument::items_on_page`](../../rust/doclang/src/document.rs#L222) |
| Inspect a document diagnostic after a lookup | [`DoclangDocument::last_error`](../../rust/doclang/src/document.rs#L156) |
| Allocate an unloaded document | [`DoclangDocument::new`](../../rust/doclang/src/document.rs#L93) |
| Traverse items or collect bounded node records | [`DoclangDocument::items`](../../rust/doclang/src/document.rs#L212), [`DoclangDocument::nodes`](../../rust/doclang/src/document.rs#L232) |
| Build an XML fragment or heading | [`Node::from_xml`](../../rust/doclang/src/editing.rs#L27), [`Node::heading`](../../rust/doclang/src/editing.rs#L45) |
| Build a list and add an item | [`Node::list`](../../rust/doclang/src/editing.rs#L69), [`Node::list_append_item_text`](../../rust/doclang/src/editing.rs#L148) |
| Build a table and set a cell | [`Node::table`](../../rust/doclang/src/editing.rs#L75), [`Node::table_set_cell`](../../rust/doclang/src/editing.rs#L206) |
| Check a detached node locally or at an insertion site | [`Node::validate_local`](../../rust/doclang/src/validation.rs#L180), [`Node::validate_in`](../../rust/doclang/src/validation.rs#L186) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

## Replace an element

Use [`DoclangDocument::at`](../../rust/doclang/src/document.rs#L160) to read a string. For editing, `node_at` returns a detached copy of the element and its children. This example changes the heading level, checks the proposed replacement against a copy of the document, then updates the body text. The validation step is optional. Each `replace` copies the edited node into the original position.

```rust
use doclang::{DoclangDocument, Insertion};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let doc = DoclangDocument::from_xml(concat!(
        r#"<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">"#,
        r#"<heading level="1">Results</heading><text>Draft</text></doclang>"#,
    ))?;
    let h = "/doclang[1]/heading[1]";
    let heading = doc.node_at(h)?;
    heading.set_attribute("level", "2")?;
    let report = heading.validate_in(&doc, Insertion::Replace, h)?;
    if !report.ok {
        return Err(report.first_error.into());
    }
    doc.replace(h, &heading)?;

    let p = "/doclang[1]/text[1]";
    let text = doc.node_at(p)?;
    text.set_text("Costs & savings")?;
    doc.replace(p, &text)?;
    print!("{}", doc.xml()?);
    Ok(())
}
```

**API links** · [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangDocument::node_at`](../../rust/doclang/src/editing.rs#L247), [`Node::set_attribute`](../../rust/doclang/src/editing.rs#L87), [`Node::validate_in`](../../rust/doclang/src/validation.rs#L186), [`DoclangDocument::replace`](../../rust/doclang/src/editing.rs#L255), [`Node::set_text`](../../rust/doclang/src/editing.rs#L100), [`DoclangDocument::xml`](../../rust/doclang/src/document.rs#L144), [`Insertion::Replace`](../../rust/doclang/src/validation.rs#L72), [`ValidationReport`](../../rust/doclang/src/validation.rs#L50)

The heading now has `level="2"` and the text serializes as `Costs &amp; savings`. `set_text` preserves attributes and head metadata such as labels and locations. It replaces direct text, CDATA and literal `<content>` runs. Styled spans and structural children prevent replacement. You can still change an attribute on the parent or edit an individual child element by its own XPath.

New text, list items and captions use [literal content](../../spec.md#content-encoding-and-whitespace-handling) when needed. For example, `" A  B "` round-trips with both outer spaces and the two spaces in the middle. A table caption belongs to the table head, even if its first cell has a separate caption.

When setting a picture source with [`Node::picture_set_src`](../../rust/doclang/src/editing.rs#L130) or writing a `uri` attribute on `src` or `href`, pass an [IRI reference](../../spec.md#iri-references). The writer converts `assets/my chart.png` to `assets/my%20chart.png` and keeps valid escapes. An unrepresentable address fails before changing the node. Imported XML retains its original URI spelling on a clean save.

Select a non-root element such as `/doclang[1]/text[1]`. The document root and `text()[1]` character runs are invalid targets. Use the returned XPath if the tag changes. For example, replacing the heading above with a text element gives it `/doclang[1]/text[1]` and moves the original paragraph to `text[2]`. A successful edit invalidates open cursors. A failed replacement leaves the document and its review flags intact.

**DCLX review** · Edit the main XML through [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159). Check [`DoclangXDocument::annotations_stale`](../../rust/doclang/src/dclx_document.rs#L221) and [`DoclangXDocument::sidecars_stale`](../../rust/doclang/src/dclx_document.rs#L224). To rebuild the TOC, call [`DoclangXDocument::create_toc`](../../rust/doclang/src/dclx_document.rs#L359) with `force: true` in [`TocOptions`](../../rust/doclang/src/dclx_document.rs#L45). Even when the path stays the same, check instance offsets and the TOC’s text and levels. Saving is blocked by default until you review populated annotation tables and companion documents. Rebuilding the TOC only refreshes that sidecar. See [Save after edits](#save-after-edits).

## Update element properties

These four setters edit the selected element directly. This example changes the heading level, describes both the table and the picture, and copies the table’s cells into the chart. The original table keeps its own description.

```rust
use doclang::DoclangDocument;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let doc = DoclangDocument::from_xml(concat!(
        r#"<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">"#,
        r#"<heading>Results</heading><picture><caption>Revenue</caption>"#,
        r#"<src uri="sales.svg"/></picture><table><fcel/>Q1<fcel/>42<nl/></table></doclang>"#,
    ))?;
    let picture = "/doclang[1]/picture[1]";
    let table = "/doclang[1]/table[1]";
    doc.set_heading_level("/doclang[1]/heading[1]", 2)?;
    doc.set_description(table, Some("Quarterly figures"))?;
    doc.set_description(picture, Some("Q1 revenue was 42."))?;
    doc.set_picture_classification(picture, "chart", Some("bar_chart"))?;
    doc.set_picture_tabular(picture, Some(&doc.node_at(table)?))?;
    print!("{}", doc.xml()?);
    Ok(())
}
```

| Method | Behavior |
| --- | --- |
| [`DoclangDocument::set_heading_level`](../../rust/doclang/src/editing.rs#L263) | Set a positive heading level. Inline formatting and text stay intact. |
| [`DoclangDocument::set_description`](../../rust/doclang/src/editing.rs#L273) | Set or replace the host’s [description](../../spec.md#description). Pass `None` to remove it. Captions and descriptions inside cells or list items stay intact. |
| [`DoclangDocument::set_picture_classification`](../../rust/doclang/src/editing.rs#L294) | Set the picture class to `chart` or `undefined` and optionally set a [label](../../spec.md#recommended-labels). Pass `None` for the label to preserve it, or pass `Some("")` to remove it. |
| [`DoclangDocument::set_picture_tabular`](../../rust/doclang/src/editing.rs#L284) | Copy the cell data from a table node and set the picture class to `chart`. Pass `None` to clear the data while keeping the class and label. |

**Other API links** · [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangDocument::node_at`](../../rust/doclang/src/editing.rs#L247), [`DoclangDocument::xml`](../../rust/doclang/src/document.rs#L144)

The [picture schema](../../doclang/doclang.xsd#L257) distinguishes the class from the label. For example, use `chart` with `bar_chart`, or `undefined` with `photograph`. Clear existing tabular data before switching away from `chart`. A wrong target type or conflicting class returns an error and leaves the document unchanged.

On a DCLX document, these edits use the same [review checks](#save-after-edits) as replacement. After a heading level change, [rebuild the TOC](#generate-a-table-of-contents) to reflect the new level.

## Read and edit rotated text

For [DocLang 0.12 locations](../../spec.md#location), use the physical element XPath. Supply four integer `(x, y)` pairs, starting at the top left **as the content is read upright** and continuing clockwise. The first corner can be anywhere on the page after rotation. The getter preserves that order. The bounding box encloses all four points and loses the orientation.

```rust
use doclang::{BoundingBox, DoclangDocument, Quad, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml("<doclang version='0.12'><text>Rotated</text></doclang>")?;
    let path = "/doclang[1]/text[1]";
    let corners = Quad([[42, 10], [50, 18], [32, 36], [24, 28]]);
    doc.set_quad(path, Some(corners), None)?;
    assert_eq!(doc.quad(path)?, Some(corners));
    assert_eq!(doc.bounding_box(path)?, Some(BoundingBox([24., 10., 50., 36.])));

    let scales = Quad([[100, 200]; 4]);
    doc.set_quad(path, Some(corners), Some(scales))?;
    doc.set_quad(path, None, None)?;
    assert_eq!(doc.quad(path)?, None);
    Ok(())
}
```

**API links** · [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`Quad`](../../rust/doclang/src/document.rs#L20), [`DoclangDocument::quad`](../../rust/doclang/src/document.rs#L174), [`DoclangDocument::set_quad`](../../rust/doclang/src/document.rs#L183), [`DoclangDocument::bounding_box`](../../rust/doclang/src/document.rs#L163), [`BoundingBox`](../../rust/doclang/src/document.rs#L23), [`Element::resolutions`](../../rust/doclang/src/index.rs#L47), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159)

* A four-coordinate box or a path to an element without locations yields `Ok(None)`. A missing XPath is an error. Setting corners creates a quad or replaces the current box or quad. Passing `None` for the points clears only an existing quad and leaves a box intact.
* Each coordinate can have its own positive integer resolution. Pass four resolution pairs to specify all eight scales. Omitting them retains the scales on an existing quad. A new quad uses the document's default width and height, falling back to 512 per axis. Inspect `locations` and `resolutions` on the [index record](#read-a-semantic-index) for the raw values and effective scales. For mixed scales on one axis, the bounding box uses that axis's document resolution.
* Signed 64-bit coordinates can lie outside the page. The [geometry checks](../../src/doclang/quad.h) divide each coordinate by its resolution before checking strict convexity and clockwise order. They preserve the starting corner you supply. An invalid edit leaves the XML and revision unchanged.
* Changing a quad patches the UTF-8 location block in one revision. Use the same operation on the main document of a DCLX archive, then [review annotations and companion documents](#save-after-edits). A no-op leaves review flags and live cursors unchanged.

## Round-trip an archive

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the DCLX writer for ZIP output, even when the document came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```rust
use doclang::{DoclangDocument, DoclangXDocument, Node, WriteOptions};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let doc = DoclangDocument::empty()?;
    doc.append_child("/doclang[1]", &Node::text("Body")?)?;
    let mut dclx = DoclangXDocument::from_document(&doc)?;
    dclx.set_source(b"Body", "text/plain")?;
    dclx.set_part("my-app/note.txt", b"Reviewed", "text/plain")?;
    dclx.write("note.dclx", WriteOptions::default())?;

    let mut copy = DoclangXDocument::new()?;
    copy.read("note.dclx", None)?;
    if let Some(source) = copy.source()? {
        println!("{} bytes", source.data.as_bytes().len());
    }
    println!("{:?}", copy.part_text("my-app/note.txt")?);
    copy.document().append_child("/doclang[1]", &Node::text("Postscript")?)?;
    let bytes = copy.write_bytes(WriteOptions::default())?;
    let mut restored = DoclangXDocument::new()?;
    restored.read_bytes(bytes.as_bytes(), None)?;
    println!("{}", restored.document().xml()?);
    if !restored.validate_dclx()?.is_empty() {
        return Err("invalid DCLX document".into());
    }
    Ok(())
}
```

**API links** · [`DoclangXDocument::from_document`](../../rust/doclang/src/dclx_document.rs#L153), [`DoclangXDocument::set_source`](../../rust/doclang/src/dclx_document.rs#L256), [`DoclangXDocument::set_part`](../../rust/doclang/src/dclx_document.rs#L333), [`DoclangXDocument::write`](../../rust/doclang/src/dclx_document.rs#L189), [`WriteOptions`](../../rust/doclang/src/dclx_document.rs#L12), [`DoclangXDocument::new`](../../rust/doclang/src/dclx_document.rs#L137), [`DoclangXDocument::read`](../../rust/doclang/src/dclx_document.rs#L169), [`DoclangXDocument::source`](../../rust/doclang/src/dclx_document.rs#L240), [`Source`](../../rust/doclang/src/dclx_document.rs#L126), [`Buffer::as_bytes`](../../rust/doclang/src/lib.rs#L201), [`DoclangXDocument::part_text`](../../rust/doclang/src/dclx_document.rs#L325), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159), [`DoclangXDocument::write_bytes`](../../rust/doclang/src/dclx_document.rs#L199), [`DoclangXDocument::read_bytes`](../../rust/doclang/src/dclx_document.rs#L179), [`DoclangXDocument::validate_dclx`](../../rust/doclang/src/queries.rs#L43)

The constructor snapshots the XML. Edit the live borrowed document through the DCLX handle. Keep the owned buffer alive for the lifetime of any byte slices you borrow from it.

Use [`ArchiveLimits::native_defaults`](../../rust/doclang/src/dclx_document.rs#L61) to get a custom limit profile. Pass `Some(&limits)` in place of `None`. Clones of a `DoclangXDocument` [share the native handle](../../rust/doclang/src/dclx_document.rs#L130). To keep an independent working copy, serialize and reload the bytes.

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`DoclangXDocument::archive_paths`](../../rust/doclang/src/dclx_document.rs#L346), [`DoclangXDocument::annotation_paths`](../../rust/doclang/src/dclx_document.rs#L352) |
| Check for source bytes, replace them or remove them | [`DoclangXDocument::has_source`](../../rust/doclang/src/dclx_document.rs#L236), [`DoclangXDocument::set_source`](../../rust/doclang/src/dclx_document.rs#L256), [`DoclangXDocument::clear_source`](../../rust/doclang/src/dclx_document.rs#L313) |
| Read, replace and remove a binary attachment | [`DoclangXDocument::part`](../../rust/doclang/src/dclx_document.rs#L316), [`DoclangXDocument::set_part`](../../rust/doclang/src/dclx_document.rs#L333), [`DoclangXDocument::remove_part`](../../rust/doclang/src/dclx_document.rs#L343) |
| Set archive read limits | [`ArchiveLimits::native_defaults`](../../rust/doclang/src/dclx_document.rs#L61), [`DoclangXDocument::read`](../../rust/doclang/src/dclx_document.rs#L169) |
| Check for archive storage and populated annotations or sidecars | [`DoclangXDocument::has_archive`](../../rust/doclang/src/dclx_document.rs#L230), [`DoclangXDocument::has_annotations`](../../rust/doclang/src/dclx_document.rs#L233) |
| Inspect counts and role presence | [`DoclangXDocument::overview`](../../rust/doclang/src/queries.rs#L24), [`Overview`](../../rust/doclang/src/queries.rs#L3) |
| Inspect DCLX issues | [`DoclangXDocument::validate_dclx`](../../rust/doclang/src/queries.rs#L43), [`DclxIssue`](../../rust/doclang/src/queries.rs#L18) |

Use archive-relative paths and declare a content type for each part. Reserve `assets/` for payloads referenced by the markup. Store application data under a separate prefix such as `my-app/`, outside the [reserved paths](../../spec.md#reserved-paths).

The SDK [blocks generic writes](../../src/doclang/dclx_document.h#L351) to `document.xml`, `[Content_Types].xml`, `_rels/.rels`, the source and descriptor targets, and the eight managed annotation parts. Use their dedicated APIs. You can [remove a whole CSV table](#edit-annotation-tables) by its path. The archive listing describes stored parts. The annotation listing includes all eight supported paths, even when absent. The [part setter](../../src/doclang/dclx_document.h#L129-L137) rejects new filenames under `annotations/`. Unrecognized names already in the archive have no predefined role.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check DCLX diagnostics for missing resources and invalid metadata separately from XML validation. Each DCLX issue gives a code, path and message.

A successful DCLX check returns a vector of issues. An empty vector means the check passed. The [`ErrorKind`](../../rust/doclang/src/lib.rs#L28) enum distinguishes input errors, I/O errors and stale DCLX documents.

The [file reader](../../src/doclang/io/reader.h#L53) selects the format by extension. To convert a plain file, read `note.dclg` into an empty DCLX document and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded document directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L40) with empty namespaces allowed. A failed replacement leaves the previous role in place. A missing role yields `Ok(None)`. Invalid content returns an error.

Each [companion role](../../spec.md#derived-doclang-documents) holds one DCLG document. The archive path determines the role. For example, `annotations/summary.dclg` summarizes the document independently of any `<summary>` element in the main XML. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L68).

| Role | File | Content |
| --- | --- | --- |
| [`Role::Summary`](../../rust/doclang/src/dclx_document.rs#L6) | [`summary.dclg`](../../src/doclang/annotations.h#L33) | A summary of the main document, for example a `text` paragraph. |
| [`Role::TableOfContents`](../../rust/doclang/src/dclx_document.rs#L7) | [`toc.dclg`](../../src/doclang/annotations.h#L34) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`Role::Concepts`](../../rust/doclang/src/dclx_document.rs#L8) | [`concepts.dclg`](../../src/doclang/annotations.h#L35) | A concept outline, for example a heading for each term. |
| [`Role::References`](../../rust/doclang/src/dclx_document.rs#L9) | [`references.dclg`](../../src/doclang/annotations.h#L32) | Bibliographic entries as DCLG. Only this path defines the references role. |

The [TOC fragment](../../spec.md#table-of-contents) below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L133) resolves it against the main XML when you attach the TOC and when you write the archive.

```rust
use doclang::{DoclangDocument, DoclangXDocument, Node, Role};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut dclx = DoclangXDocument::from_xml("<doclang><text>Body</text></doclang>")?;
    let entries = [
        (Role::Summary, "<text>Draft</text>"),
        (Role::TableOfContents,
         r##"<heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>Body</heading>"##),
        (Role::Concepts, "<heading>Iron</heading>"),
        (Role::References, "<text>Lab notebook</text>"),
    ];
    for (role, body) in entries {
        let doc = DoclangDocument::from_xml(&format!("<doclang>{body}</doclang>"))?;
        dclx.set_role(role, &doc)?;
    }
    let summary = dclx.get_role(Role::Summary)?.ok_or("missing summary")?;
    summary.append_child("/doclang[1]", &Node::text("Reviewed")?)?;
    dclx.set_role(Role::Summary, &summary)?;
    dclx.clear_role(Role::Concepts)?;
    dclx.write("review.dclx", Default::default())?;
    Ok(())
}
```

**API links** · [`DoclangXDocument::from_xml`](../../rust/doclang/src/dclx_document.rs#L147), [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangXDocument::set_role`](../../rust/doclang/src/dclx_document.rs#L366), [`DoclangXDocument::get_role`](../../rust/doclang/src/dclx_document.rs#L375), [`DoclangDocument::append_child`](../../rust/doclang/src/editing.rs#L218), [`DoclangXDocument::clear_role`](../../rust/doclang/src/dclx_document.rs#L384), [`DoclangXDocument::write`](../../rust/doclang/src/dclx_document.rs#L189)

A missing role yields `Ok(None)`. Cloning a document handle shares its state. Fetch a role again to get a fresh independent snapshot.

### Generate a table of contents

Build the TOC from the main document in memory. Saving the DCLX writes `annotations/toc.dclg`. The [generator](../../src/doclang/toc.h) visits `head/title` and body headings in document order, including headings inside groups and surfaces. By default it keeps heading levels and uses plain text for each label, including text inside inline formatting. Every entry is a [heading with an encoded XPath link](../../spec.md#table-of-contents) to its original element. A document without matches gets an empty TOC. Regenerating it leaves other sidecars and annotation tables unchanged.

By default, tables and pictures are omitted. Enable either option to include captioned items. Multiple captions on one item form one entry, linked to the item itself. Uncaptioned items are skipped. The example writes two entries, `Report` and `Sales`, to `report.dclx`.

Use `TocOptions::default()` for headings and titles only. Set `force: true` to rebuild after edits. `Ok(false)` means the existing TOC was kept.

```rust
use doclang::{DoclangXDocument, Result, Role, TocOptions};

fn main() -> Result<()> {
    let mut doc = DoclangXDocument::from_xml("<doclang><heading>Report</heading><picture><caption>Sales</caption></picture></doclang>")?;
    doc.create_toc(TocOptions { with_pictures: true, ..Default::default() })?;
    if let Some(toc) = doc.get_role(Role::TableOfContents)? {
        println!("{}", toc.xml()?);
    }
    doc.write("report.dclx", Default::default())
}
```

**API links** · [`TocOptions`](../../rust/doclang/src/dclx_document.rs#L45), [`DoclangXDocument::from_xml`](../../rust/doclang/src/dclx_document.rs#L147), [`DoclangXDocument::create_toc`](../../rust/doclang/src/dclx_document.rs#L359), [`DoclangXDocument::get_role`](../../rust/doclang/src/dclx_document.rs#L375), [`DoclangXDocument::write`](../../rust/doclang/src/dclx_document.rs#L189), [`Role::TableOfContents`](../../rust/doclang/src/dclx_document.rs#L7), [`DoclangDocument::xml`](../../rust/doclang/src/document.rs#L144)

### Include embedded headings

The [outline](../../src/doclang/navigation.h) follows body headings through groups, surfaces and parent headings. A subsection inside another heading is part of the default outline. Headings inside a picture, table, list or other semantic block are omitted by default. Request them to see them as leaves under the current body heading. They keep their own source level and XPath, and never change the parent of the next body heading. Caption, field and furniture options are independent. Element heads and metadata remain excluded apart from the direct document title.

Here `A` is level 2, the picture contains a level-1 heading, and `B` is level 3. Both `Inside` and `B` have depth 2 under `A`. The default TOC preserves source heading levels. With embedded headings enabled, it writes **outline depth** as the level of every TOC entry so opening the flat sidecar reproduces those parents. The source levels stay unchanged. See the [shared fixture](../../tests/conformance/outline.dclg).

```rust
use doclang::{DoclangXDocument, HeadingOptions, Result, TocOptions};

fn main() -> Result<()> {
    let mut doc = DoclangXDocument::from_xml("<doclang version='0.12'><heading level='2'>A</heading><picture><heading level='1'>Inside</heading></picture><heading level='3'>B</heading></doclang>")?;
    let index = doc.document().document_index()?;
    assert_eq!(index.headings(Default::default())?.len(), 2);
    let entries = index.headings(HeadingOptions { with_nested: true, ..Default::default() })?;
    assert_eq!(entries[1].parent_xpath, entries[0].xpath);
    assert_eq!(entries[2].parent_xpath, entries[0].xpath);
    doc.create_toc(TocOptions { with_nested: true, ..Default::default() })?;
    Ok(())
}
```

**API links** · [`DoclangXDocument::from_xml`](../../rust/doclang/src/dclx_document.rs#L147), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159), [`TocOptions`](../../rust/doclang/src/dclx_document.rs#L45), [`DoclangXDocument::create_toc`](../../rust/doclang/src/dclx_document.rs#L359), [`DoclangDocument::document_index`](../../rust/doclang/src/index.rs#L273), [`HeadingOptions`](../../rust/doclang/src/index.rs#L98), [`DocumentIndex::headings`](../../rust/doclang/src/index.rs#L376)

## Edit annotation tables

For property and instance rows, use an [absolute element path](../../spec.md#annotation-csv-headers). New rows accept indexed paths such as `/doclang[1]/text[1]` and [Docling paths](#apply-and-undo-a-batch) such as `/d:doclang/d:text[1]`. Both give the same canonical path. A bad path rejects the whole edit. Reading a table preserves the producer's absolute path spelling. Rewriting it uses the [SDK path parser](../../src/doclang/content.h). Check the target and the producer's offset convention separately.

Each table supports full replacement and individual row edits. Each operation copies its input. Editing a query result changes your local copy until you pass it back to the document.

| Table | Create or replace all rows | Append | Replace one row | Delete one row |
| --- | --- | --- | --- | --- |
| Properties | [`DoclangXDocument::set_properties`](../../rust/doclang/src/queries.rs#L338) | [`DoclangXDocument::append_property`](../../rust/doclang/src/queries.rs#L350) | [`DoclangXDocument::update_property`](../../rust/doclang/src/queries.rs#L355) | [`DoclangXDocument::delete_property`](../../rust/doclang/src/queries.rs#L365) |
| Instances | [`DoclangXDocument::set_instances`](../../rust/doclang/src/queries.rs#L389) | [`DoclangXDocument::append_instance`](../../rust/doclang/src/queries.rs#L401) | [`DoclangXDocument::update_instance`](../../rust/doclang/src/queries.rs#L406) | [`DoclangXDocument::delete_instance`](../../rust/doclang/src/queries.rs#L416) |
| Entities | [`DoclangXDocument::set_entities`](../../rust/doclang/src/queries.rs#L435) | [`DoclangXDocument::append_entity`](../../rust/doclang/src/queries.rs#L447) | [`DoclangXDocument::update_entity`](../../rust/doclang/src/queries.rs#L452) | [`DoclangXDocument::delete_entity`](../../rust/doclang/src/queries.rs#L462) |
| Relations | [`DoclangXDocument::set_relations`](../../rust/doclang/src/queries.rs#L480) | [`DoclangXDocument::append_relation`](../../rust/doclang/src/queries.rs#L492) | [`DoclangXDocument::update_relation`](../../rust/doclang/src/queries.rs#L497) | [`DoclangXDocument::delete_relation`](../../rust/doclang/src/queries.rs#L507) |

The examples use the crate’s [`Result`](../../rust/doclang/src/lib.rs#L71) type. Use a mutable DCLX document. Append and update borrow one record. The setter takes a slice of records, with `&[]` clearing the table. A bad index returns an error of kind `OutOfRange`.

Use zero-based indexes from the **full table**. Filtered results have their own indexes. Deletion shifts later rows down by one. When removing several rows, delete from the highest index down. A rejected bulk replacement leaves the original table intact. Text fields must be UTF-8 without embedded NULs, confidence scores must be finite and an instance must satisfy `char_i <= char_j`.

Use [`DoclangXDocument::remove_part`](../../rust/doclang/src/dclx_document.rs#L343) with a path such as `annotations/entities.csv` to remove the table entirely. Setting an empty collection keeps a header-only table. Removing the explicit entities table restores entity lookup from instances. Reading those derived entities leaves the table absent on disk.

### Create a linked set of annotations

These examples use the [record fields below](#fields-and-filters). The instance covers `FeSe` at offsets `[0, 4)`. Its entity ID is `42` and its occurrence ID is `7`. The relation connects those two IDs. The IDs are illustrative. Choose and apply a consistent hash and offset convention in your producer. See the [annotation specification](../../spec.md#annotations-optional).

```rust
use doclang::{DoclangXDocument, EntityRecord, InstanceRecord, PropertyRecord, RelationRecord, Result};

fn main() -> Result<()> {
    let mut doc = DoclangXDocument::from_xml("<doclang><text>FeSe</text></doclang>")?;
    let path = "/doclang[1]/text[1]";
    let mut topic = PropertyRecord {
        type_: "topic".into(), xpath: path.into(), label: "iron".into(), confidence: 0.5,
    };
    doc.append_property(&topic)?;
    doc.append_instance(&InstanceRecord {
        type_: "term".into(), subtype: String::new(), xpath: path.into(), conf: 1.0,
        ehash: 42, ihash: 7, char_i: 0, char_j: 4, name: "FeSe".into(), original: "FeSe".into(),
    })?;
    doc.append_entity(&EntityRecord {
        type_: "term".into(), subtype: String::new(), name: "FeSe".into(), ehash: 42, count: 1,
    })?;
    doc.append_relation(&RelationRecord {
        name: "mentions".into(), conf: 1.0, hash_i: 42, hash_j: 7,
    })?;
    topic.label = "iron selenide".into();
    doc.update_property(0, &topic)?;
    doc.write("terms.dclx", Default::default())?;
    let mut copy = DoclangXDocument::new()?;
    copy.read("terms.dclx", None)?;
    println!("{} {}", copy.properties()?[0].label, copy.overview()?.entities);
    Ok(())
}
```

### Correct and remove existing annotations

This independent program reads [the annotated fixture](../../tests/conformance/annotations.dclx). It removes the topic, corrects the subtype in both linked records, and renames the relation. It saves `corrected.dclx`, then exports `labels.dclx` with only a language property. The source archive stays intact.

```rust
use doclang::{DoclangXDocument, PropertyRecord, Result};

fn main() -> Result<()> {
    let mut doc = DoclangXDocument::new()?;
    doc.read("annotations.dclx", None)?;
    doc.delete_property(1)?;
    let mut hit = doc.instances()?.remove(0);
    let mut term = doc.entities()?.remove(0);
    let mut edge = doc.relations()?.remove(0);
    hit.subtype = "compound".into();
    term.subtype = "compound".into();
    edge.name = "mentions".into();
    doc.update_instance(0, &hit)?;
    doc.update_entity(0, &term)?;
    doc.update_relation(0, &edge)?;
    doc.write("corrected.dclx", Default::default())?;

    doc.delete_relation(0)?;
    doc.delete_instance(0)?;
    doc.delete_entity(0)?;
    doc.set_properties(&[PropertyRecord {
        type_: "language".into(), xpath: hit.xpath, label: "en".into(), confidence: 1.0,
    }])?;
    doc.write("labels.dclx", Default::default())?;
    Ok(())
}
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
| [`properties.csv`](../../src/doclang/annotations.h#L28)<br>[`DoclangXDocument::properties`](../../rust/doclang/src/queries.rs#L104) / [`DoclangXDocument::query_properties`](../../rust/doclang/src/queries.rs#L107) | [`PropertyRecord`](../../rust/doclang/src/queries.rs#L97)<br>`type_`, `xpath`, `label`, `confidence` | [`PropertyFilter`](../../rust/doclang/src/queries.rs#L90)<br>`type_`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L29)<br>[`DoclangXDocument::instances`](../../rust/doclang/src/queries.rs#L166) / [`DoclangXDocument::query_instances`](../../rust/doclang/src/queries.rs#L169) | [`InstanceRecord`](../../rust/doclang/src/queries.rs#L153)<br>`type_`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | [`InstanceFilter`](../../rust/doclang/src/queries.rs#L143)<br>`type_`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L30)<br>[`DoclangXDocument::entities`](../../rust/doclang/src/queries.rs#L230) / [`DoclangXDocument::query_entities`](../../rust/doclang/src/queries.rs#L233) | [`EntityRecord`](../../rust/doclang/src/queries.rs#L222)<br>`type_`, `subtype`, `name`, `ehash`, `count` | [`EntityFilter`](../../rust/doclang/src/queries.rs#L214)<br>`type_`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L31)<br>[`DoclangXDocument::relations`](../../rust/doclang/src/queries.rs#L286) / [`DoclangXDocument::query_relations`](../../rust/doclang/src/queries.rs#L289) | [`RelationRecord`](../../rust/doclang/src/queries.rs#L279)<br>`name`, `conf`, `hash_i`, `hash_j` | [`RelationFilter`](../../rust/doclang/src/queries.rs#L271)<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/dclx_queries.h#L299) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance identifies the half-open span `[char_i, char_j)` at `xpath`. Its `ehash` groups occurrences of the same entity and `ihash` identifies this occurrence. Preserve all 64 bits of each hash. [Annex B](../../spec.md#annotation-csv-headers) leaves the text extraction, offset unit, index origin, hash algorithm and confidence scale to the producer.

Relation endpoints `hash_i` and `hash_j` can identify entities or occurrences. Follow the producer’s convention when joining records. The fixture links an entity to its occurrence. These semantic relations are separate from OPC relationships in `_rels/.rels`.

### Follow an entity to its occurrences and relations

```rust
use doclang::{DoclangXDocument, EntityFilter, InstanceFilter, PropertyFilter, RelationFilter};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut dclx = DoclangXDocument::new()?;
    dclx.read("annotations.dclx", None)?;
    println!("{} occurrences", dclx.overview()?.instances);
    let language = PropertyFilter { type_: "language", min_conf: 0.9, ..Default::default() };
    for prop in dclx.query_properties(&language)? {
        println!("{} {}", prop.label, dclx.document().at(&prop.xpath, "text")?);
    }
    let terms = EntityFilter { name_contains: "Fe", min_count: 1, ..Default::default() };
    for entity in dclx.query_entities(&terms)? {
        let hits = InstanceFilter { entity_hash: entity.ehash, ..Default::default() };
        for hit in dclx.query_instances(&hits)? {
            println!("{} {} {}", hit.original, hit.char_i, hit.char_j);
        }
        let edges = RelationFilter { hash_i: entity.ehash, ..Default::default() };
        for edge in dclx.query_relations(&edges)? {
            println!("{} {}", edge.name, edge.hash_j);
        }
    }
    Ok(())
}
```

**API links** · [`DoclangXDocument::read`](../../rust/doclang/src/dclx_document.rs#L169), [`DoclangXDocument::overview`](../../rust/doclang/src/queries.rs#L24), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159), [`DoclangDocument::at`](../../rust/doclang/src/document.rs#L160)

Filters borrow string slices for the duration of the call. Each result is a `Vec` of owned records. The Rust field `type_` maps to the CSV column `type`.

Resolve a table text XPath to zero-based row and column with [`DoclangXDocument::table_coordinates`](../../rust/doclang/src/queries.rs#L79). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`DoclangXDocument::hash`](../../rust/doclang/src/queries.rs#L83). Use the stored hashes when joining records.

## XML encodings

Use [`DoclangDocument::read_xml_bytes`](../../rust/doclang/src/document.rs#L127) or [`DoclangXDocument::read_xml_bytes`](../../rust/doclang/src/dclx_document.rs#L166) to load a byte slice. Read the output of [`DoclangDocument::xml_buffer`](../../rust/doclang/src/document.rs#L137) with [`Buffer::as_bytes`](../../rust/doclang/src/lib.rs#L201). Use `xml()` only for UTF-8.

The [parser](../../src/doclang/content.h) decodes XML using its declared encoding and BOM. The [format](../../spec.md#content-encoding-and-whitespace-handling) assumes UTF-8 when the prolog omits the encoding. Support for other encodings depends on libxml2. Clean XML and archive saves keep the original bytes. The [batch API](#apply-and-undo-a-batch) requires UTF-8 for exact edits. Opt into reserialization to produce UTF-8 from other encodings. Request an inverse to recover the complete original byte sequence.

## Select a version and inspect issues

New documents default to 0.12. The reader preserves a missing `version` on existing XML, including after an edit. The validator chooses the declared minor or, for an unspecified version, the newest supported minor with a warning. An explicit override lasts for one validation. The SDK release number and the schema patch number do not set the document version.

Use [`empty_version`](../../rust/doclang/src/document.rs#L107) with `"0.11".parse()?` to produce 0.11. The result of [`version`](../../rust/doclang/src/document.rs#L150) contains `None` when the declaration is absent. Set `spec_version` on [`ValidationOptions`](../../rust/doclang/src/validation.rs#L4) for [`validate`](../../rust/doclang/src/validation.rs#L150) or [`validate_xml`](../../rust/doclang/src/validation.rs#L137). The [`ValidationReport`](../../rust/doclang/src/validation.rs#L50) owns the strings in every [`Issue`](../../rust/doclang/src/validation.rs#L38).

A failed load has `loaded` false. A loaded instance can fail checks. Inspect `complete` together with `xsd_checked` and `rules_checked` before relying on a report. Strict validation rejects unsupported versions. A tolerant fallback reports incomplete coverage even if the latest checks pass. Issues carry a stable code, severity, phase, specification version, part, XPath, message and optional source coordinates. [The conformance register](native-conformance.md) lists the exercised rules.

Text access folds XML whitespace across formatting boundaries. It preserves literal `content` and ignores comments, processing instructions and nested heads. Use XML access for raw inspection. Saving keeps adjacent formatting tight and escapes literal carriage returns so they survive reopening.

### Check an archive before saving

This example builds a document with a missing image. The report identifies `document.xml`, `/doclang[1]/picture[1]/src[1]` and `missing_source_part`. The XML alone passes schema validation.

```rust
use doclang::{DoclangXDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangXDocument::from_xml(
        r#"<doclang version="0.12"><picture><src uri="assets/chart.png"/></picture></doclang>"#,
    )?;
    let report = doc.validate_archive(Default::default())?;
    for issue in report.issues {
        println!("{} {} {}", issue.part, issue.xpath, issue.code);
    }
    Ok(())
}
```

**API links** · [`DoclangXDocument::from_xml`](../../rust/doclang/src/dclx_document.rs#L147), [`validate_archive`](../../rust/doclang/src/validation.rs#L166), [`ValidationReport`](../../rust/doclang/src/validation.rs#L50)

The report covers both XML phases, the [archive rules](../../spec.md#annex-b-normative-doclang-archive-format) and pending review of edited annotations. A version override applies to `document.xml` only. Each derived document selects its own version. Use the issue list for part-specific findings, including warnings. A failed archive read clears the partially loaded document. Check the read result before continuing.

## Inspect and extract the original

An archive can have zero or one [original source](../../spec.md#original-source-optional). The [OPC resolver](../../src/doclang/opc.h) follows the source relationship and looks up its content type. It checks the part override before the extension default. Three names have different meanings.

| Value | Meaning |
| --- | --- |
| [`DoclangXDocument::source_path`](../../rust/doclang/src/dclx_document.rs#L227) | Filesystem path of the opened archive, empty after a load from bytes |
| [`DoclangXDocument::source_info`](../../rust/doclang/src/dclx_document.rs#L265) → [`PartInfo`](../../rust/doclang/src/dclx_document.rs#L95) | Internal `part_path`, effective `mimetype` and uncompressed `size` in bytes, available without decompressing the source |
| `name` | Optional display filename from the descriptor at `metadata_path`. Never use this value as an output path |

A missing relationship yields no record. A zero-byte source yields a record with size zero. Records own their values, so they remain usable after closing the document.

Use [`DoclangXDocument::set_named_source`](../../rust/doclang/src/dclx_document.rs#L271) to supply bytes, MIME type and a display name. For an existing payload, [`DoclangXDocument::bind_source`](../../rust/doclang/src/dclx_document.rs#L281) references that part directly. Choose a **new path** for [`DoclangXDocument::extract_source`](../../rust/doclang/src/dclx_document.rs#L291). It streams the bytes, checks the CRC of stored data and publishes the result only after a successful close. Remove the example output before a second run.

```rust
use doclang::{DoclangDocument, DoclangXDocument};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut doc = DoclangXDocument::from_document(&DoclangDocument::empty()?)?;
    doc.set_named_source(b"Hello", "text/plain", "notes.txt")?;
    if let Some(original) = doc.source_info()? {
        println!("{} has {} bytes", original.part_path, original.size);
        doc.extract_source("rust-original.txt")?;
    }
    Ok(())
}
```

**API links** · [`DoclangXDocument::from_document`](../../rust/doclang/src/dclx_document.rs#L153), [`DoclangDocument::empty`](../../rust/doclang/src/document.rs#L104)

Use [`DoclangXDocument::part_info`](../../rust/doclang/src/dclx_document.rs#L268) for a single member. Compressed size, compression method and CRC are available for stored ZIP members. [`DoclangXDocument::page_images`](../../rust/doclang/src/dclx_document.rs#L299) lists page images by page number. [`DoclangXDocument::resolve_src`](../../rust/doclang/src/dclx_document.rs#L305) checks a relative IRI within the archive, including escaped characters. An external or missing resource yields no part. Neither network nor filesystem lookups are performed.

[`DoclangXDocument::clear_source`](../../rust/doclang/src/dclx_document.rs#L313) detaches the source. A shared asset or track recording survives. Reloading the main XML discards the auxiliary archive parts, so the original is copied into a standalone source part with its MIME type and display name. A malformed declared source is an error.

[Annex B](../../spec.md#original-source-optional) identifies the original by the `source` relationship in `_rels/.rels`. A file named `source.pdf` is an ordinary attachment unless that relationship targets it. The target must be inside the archive and have a content type in `[Content_Types].xml`. A separate `source-metadata` relationship can identify an optional filename descriptor. A descriptor requires a source.

## Save a preserving copy

Copy [original.dclx](../../tests/conformance/original.dclx) into the working directory. The sample changes a heading and saves to a **new file**. Remove the sample output before rerunning. [`DoclangXDocument::write_updated`](../../rust/doclang/src/dclx_document.rs#L206) refuses an existing destination, including the input. It closes the staging file before publishing by hard link on the same filesystem. A write or publication failure leaves the input and pending edits available for a retry. The [bytes variant](../../rust/doclang/src/dclx_document.rs#L215) returns the whole output in memory.

```rust
use doclang::{DoclangXDocument, UpdateOptions};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut doc = DoclangXDocument::new()?;
    doc.read("original.dclx", None)?;
    doc.document().set_heading_level("/doclang[1]/heading[1]", 2)?;
    doc.write_updated("rust-copy.dclx", UpdateOptions {
        verify: true, ..Default::default()
    })?;
    Ok(())
}
```

**API links** · [`DoclangXDocument::read`](../../rust/doclang/src/dclx_document.rs#L169), [`DoclangXDocument::new`](../../rust/doclang/src/dclx_document.rs#L137), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159), [`UpdateOptions`](../../rust/doclang/src/dclx_document.rs#L24), [`DoclangDocument::set_heading_level`](../../rust/doclang/src/editing.rs#L263), [`DoclangXDocument::write_updated_bytes`](../../rust/doclang/src/dclx_document.rs#L215)

The [writer](../../src/doclang/io/writer.h) copies untouched compressed records in source order. It preserves metadata, unknown parts and the archive comment. The default skips CRC verification of untouched data. Enable `verify` as shown to read and check all copied members. Keep the file-backed input unchanged while the document is open. Use the mutable document on one thread at a time.

The [archive validator](../../src/doclang/dclx_queries.h) reports unreferenced extensions through [`DoclangXDocument::dclx_warnings`](../../rust/doclang/src/queries.rs#L47). These warnings do not make the archive invalid.

## Apply and undo a batch

Set the heading level, the picture description and its label in one revision. Paths refer to the input document. Use absolute indexed paths such as `/doclang[1]/picture[1]`. The canonical path converter also accepts `/d:doclang/d:picture[1]` and checks every step.

```rust
use doclang::{canonical_path, DoclangDocument, Edit, EditOptions};

fn main() -> doclang::Result<()> {
    let xml = "<doclang><heading>Hi</heading><picture/></doclang>";
    let doc = DoclangDocument::from_xml(xml)?;
    let h = "/doclang[1]/heading[1]";
    let p = canonical_path("/d:doclang/d:picture[1]")?;
    assert_eq!(doc.heading_level(h)?, 1);
    assert!(!doc.element_head(h)?.has_level);
    let batch = [
        Edit::HeadingLevel(h, 2),
        Edit::Description(&p, Some("A & B")),
        Edit::Label(&p, Some("photo")),
    ];
    let report = doc.apply_edits(&batch, EditOptions {
        expected_revision: Some(doc.revision()?),
        keep_inverse: true,
        ..Default::default()
    })?;
    assert_eq!(doc.description(&p)?.as_deref(), Some("A & B"));
    assert_eq!(doc.label(&p)?, "photo");
    assert_eq!(report.changes[0].before, None);
    doc.undo(&report)?;
    assert_eq!(doc.xml()?, xml);
    Ok(())
}
```

The [head parser](../../src/doclang/reading.h) stops at the body or first cell, list or turn marker. A cell's description stays with the cell. An absent heading level reads as 1 on a heading or a field heading in a field region. Check `has_level` for explicit presence. An omitted label defaults to `undefined` and an omitted layer to `body`. The source URI retains its original IRI. Resolving an archive part is a separate operation.

Pass `None` to clear a description or label. An empty string sets an explicit value. A label can use an application-specific vocabulary and leaves picture classification, chart data and source untouched. A description follows the captions. Literal content protects whitespace when needed.

The [edit planner](../../src/doclang/properties.h) preserves the UTF-8 bytes outside the affected ranges, including whitespace, comments, prefixes and quoting. Use `reserialize: true` to opt into full UTF-8 reserialization. The operation rejects duplicate writes, invalid hosts, values, overlaps and stale revisions before committing. A failed or unchanged batch keeps existing cursors live. A change invalidates them once.

The report lists changed properties in request order, canonical paths, prior and new strings (decimal for levels), both revisions and the two DCLX review flags. Capturing an inverse costs an extra copy of the original XML. Undo requires the same document at the exact resulting revision and creates a new revision. Review attached tables and sidecars again before saving.

**API links** · [`DoclangDocument::element_head`](../../rust/doclang/src/properties.rs#L83), [`DoclangDocument::heading_level`](../../rust/doclang/src/properties.rs#L92), [`DoclangDocument::description`](../../rust/doclang/src/properties.rs#L106), [`DoclangDocument::label`](../../rust/doclang/src/properties.rs#L100), [`DoclangDocument::has_label`](../../rust/doclang/src/properties.rs#L103), [`DoclangDocument::source_uri`](../../rust/doclang/src/properties.rs#L115), [`DoclangDocument::thread_id`](../../rust/doclang/src/properties.rs#L112), [`DoclangDocument::content_layer`](../../rust/doclang/src/properties.rs#L109), [`DoclangDocument::set_label`](../../rust/doclang/src/properties.rs#L118), [`DoclangDocument::revision`](../../rust/doclang/src/properties.rs#L80), [`DoclangDocument::apply_edits`](../../rust/doclang/src/properties.rs#L129), [`DoclangDocument::undo`](../../rust/doclang/src/properties.rs#L197), [`canonical_path`](../../rust/doclang/src/properties.rs#L5), [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangDocument::xml`](../../rust/doclang/src/document.rs#L144), [`EditReport`](../../rust/doclang/src/properties.rs#L50), [`EditOptions`](../../rust/doclang/src/properties.rs#L29), [`ElementHead`](../../rust/doclang/src/properties.rs#L10), [`Edit`](../../rust/doclang/src/properties.rs#L23)

## Inspect threads and references

A [thread](../../spec.md#thread) joins fragments of one host type. An [xref](../../spec.md#xref) points to that thread. In this example, thread 8 has one text member and one incoming reference. The inventory reports definitions in numeric order across all pages of the current document. Each sidecar has its own ID space.

```rust
use doclang::{DoclangDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml(
        "<doclang version='0.12'><text><thread thread_id='8'/>A</text>\
         <text><xref thread_id='8'/>See A</text></doclang>",
    )?;
    assert_eq!(doc.thread_ids()?, ["8"]);
    let info = doc.thread_info(8)?;
    assert_eq!(info.members.len(), 1);
    assert_eq!(info.incoming[0].xpath, "/doclang[1]/text[2]");
    Ok(())
}
```

IDs are decimal strings so large XML integers round-trip. The snapshot includes the member page span and a diagnostic string. For an archive, call these methods through `archive.document()`.

**API links** · [`DoclangDocument.from_xml`](../../rust/doclang/src/document.rs#L117) · [`DoclangXDocument.document`](../../rust/doclang/src/dclx_document.rs#L159) · [`DoclangDocument.thread_ids`](../../rust/doclang/src/structure.rs#L39) · [`DoclangDocument.thread_info`](../../rust/doclang/src/structure.rs#L53) · [`ThreadInfo`](../../rust/doclang/src/structure.rs#L27) · [`ThreadTarget`](../../rust/doclang/src/structure.rs#L5)

## Edit thread membership

A and B already share thread 8. Connecting C reuses 8 and changes only C. With no existing thread, the editor takes the lowest unused positive ID across the document. Members must have the same host type. Pass a virtual target for a list item, table cell or transcript turn.

```rust
use doclang::{DoclangDocument, Result, StructureOptions};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml("<doclang version='0.12'><text><thread thread_id='8'/>A</text><text><thread thread_id='8'/>B</text><text>C</text></doclang>")?;
    let targets = ["/doclang[1]/text[1]".into(), "/doclang[1]/text[2]".into(),
                   "/doclang[1]/text[3]".into()];
    let opts = StructureOptions { keep_inverse: true, ..Default::default() };
    let edit = doc.connect(&targets, None, opts)?;
    assert_eq!(edit.thread_id.as_deref(), Some("8"));
    doc.undo_structure(&edit)?;
    Ok(())
}
```

The report identifies the affected IDs and changed revision. Repeating the connection is a no-op. Selecting multiple threads returns a conflict with all members and incoming xrefs. Choose a selected ID as `merge_into` to move **whole threads**, including unselected members and their incoming references. Clearing or deleting the last definition of a referenced thread returns a conflict. Clear or retarget those xrefs first. Setting an xref never replaces an href.

Use `expected_revision` to reject stale requests and `preview` to inspect the result without publishing it. Exact edits preserve surrounding UTF-8 bytes. Other encodings require explicit reserialization. The XML validator must accept the result, including the decimal precision of new IDs. Only a committed change can have an inverse.

Pass `Some("8")` as the second argument for an explicit merge. Set `reserialize: true` to allow UTF-8 reserialization.

**API links** · [`DoclangDocument.from_xml`](../../rust/doclang/src/document.rs#L117) · [`DoclangDocument.set_thread_id`](../../rust/doclang/src/structure.rs#L237) · [`DoclangDocument.clear_thread`](../../rust/doclang/src/structure.rs#L251) · [`DoclangDocument.connect`](../../rust/doclang/src/structure.rs#L315) · [`DoclangDocument.rename_thread`](../../rust/doclang/src/structure.rs#L289) · [`DoclangDocument.delete_thread`](../../rust/doclang/src/structure.rs#L303) · [`DoclangDocument.set_xref`](../../rust/doclang/src/structure.rs#L263) · [`DoclangDocument.clear_xref`](../../rust/doclang/src/structure.rs#L277) · [`StructureOptions`](../../rust/doclang/src/structure.rs#L106) · [`StructureEdit`](../../rust/doclang/src/structure.rs#L131) · [`DoclangDocument.undo_structure`](../../rust/doclang/src/structure.rs#L335)

### Follow an edit through DCLX

Use `archive.document()` to edit the main document. [`StructureEdit.translate`](../../rust/doclang/src/structure.rs#L225) returns `Ok(None)` for a removed target. Inspect `edit.affected_parts` for the archive parts that changed.

The [archive transaction](../../src/doclang/structure/archive.h) maps reviewed property and instance rows and curated TOC links by node identity. A path can still resolve after an edit and point at a different sibling. The transaction keeps labels, offsets and hashes, and rejects a stale, unresolvable or removed target before changing the archive. It leaves unrelated summaries, concepts, references, explicit entities and relations for review. Save only after checking both [review flags](#save-after-edits). Undo also checks whether a captured table or TOC changed independently.

## Group a range of blocks

Select the first and last **complete sibling blocks** in reading order. The range includes both endpoints and every block between them. Here A, the picture and B form one logical group. C stays outside. The page break stays at the root, so the two physical groups share a fresh thread ID.

```rust
use doclang::{DoclangDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml("<doclang version='0.12'><text>A</text><picture/><page_break/><text>B</text><text>C</text></doclang>")?;
    let edit = doc.group_range("/doclang[1]/text[1]", "/doclang[1]/text[2]",
                               Default::default())?;
    assert_eq!(edit.group_paths.len(), 2);
    let release = doc.ungroup(&edit.group_paths[0], true, Default::default())?;
    assert!(release.changed);
    Ok(())
}
```

Use the same path twice to wrap one block. A range on a single page creates a plain group. Inside a list item, cell or transcript turn, both endpoints must be complete blocks in that same item. Reversed ranges, different parents, raw text and partial inline selections are rejected. Preserve the returned paths or translate earlier paths before making another edit.

Ordinary ungrouping only removes a plain wrapper. The example explicitly releases all page fragments together. A reference to that thread, an extra head property, attributes or namespace declarations can prevent removal. Pass `false` as the second argument for a plain group.

**API links** · [`DoclangDocument.from_xml`](../../rust/doclang/src/document.rs#L117) · [`DoclangDocument.group_range`](../../rust/doclang/src/structure.rs#L347) · [`StructureEdit`](../../rust/doclang/src/structure.rs#L131) · [`DoclangDocument.ungroup`](../../rust/doclang/src/structure.rs#L364)

## Inspect section hierarchy

Flat and nested describe **section headings only**. The [SDK outline](../../src/doclang/structure/sections.h) uses the [heading level](../../spec.md#heading), which defaults to 1, to find the nearest preceding section at a lower level. Here Sampling has level 3 and depth 2. Its direct XML parent is Methods.

```rust
use doclang::{DoclangDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml("<doclang version='0.12'><heading>Methods<text>Intro</text><heading level='3'>Sampling</heading></heading></doclang>")?;
    let info = doc.structure()?;
    assert!(!doc.is_flat()? && doc.is_nested()?);
    let child = &info.sections[1];
    assert_eq!((child.level, child.depth), (3, 2));
    assert_eq!(child.explicit_parent_xpath, info.sections[0].xpath);
    Ok(())
}
```

Read `parent_xpath` for the logical parent and `explicit_parent_xpath` for the direct enclosing section. An empty path means there is no such parent. `implicit_reason` records a `page`, `surface`, `group` or `layer` boundary. A conflicting XML parent or ambiguous mixed title produces a `diagnostic`. Use the two predicates to avoid exporting paths. A document with no representable subsection links can be both flat and nested. Partly nested XML can be neither.

The [title reader](../../src/doclang/reading.h) keeps inline formatting, literal content, linked phrases and inline formulas. It stops at the section body, so the first heading reads `Methods` and its paragraph reads `Intro`. The outline and TOC include true subsections by default. Lists, forms, tables, pictures, metadata and decorative layers do not define body sections.

**API links** · [`DoclangDocument.from_xml`](../../rust/doclang/src/document.rs#L117) · [`DoclangDocument.structure`](../../rust/doclang/src/structure.rs#L407) · [`DoclangDocument.is_flat`](../../rust/doclang/src/structure.rs#L438) · [`DoclangDocument.is_nested`](../../rust/doclang/src/structure.rs#L442) · [`DocumentStructure`](../../rust/doclang/src/structure.rs#L397) · [`SectionLink`](../../rust/doclang/src/structure.rs#L384)

## Convert flat and nested sections

Use `set_nested` to make each representable subsection a direct child of its parent. Use `set_flat` to express that same hierarchy through levels and reading order. Both operations move complete section blocks. They preserve heading levels, preambles, groups, forms, nested lists, pictures and tables. They create no threads.

```rust
use doclang::{DoclangDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml("<doclang version='0.12'><heading>Methods</heading><text>Intro</text><heading level='3'>Sampling</heading><heading>Results</heading></doclang>")?;
    let edit = doc.set_nested(Default::default())?;
    let moved = edit.translate("/doclang[1]/heading[2]")?;
    assert_eq!(moved.as_deref(), Some("/doclang[1]/heading[1]/heading[1]"));
    assert!(doc.set_flat(Default::default())?.changed);
    Ok(())
}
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

Set `strict: true` or `repair: true` in `StructureOptions` when needed.

**API links** · [`DoclangDocument.from_xml`](../../rust/doclang/src/document.rs#L117) · [`DoclangDocument.set_nested`](../../rust/doclang/src/structure.rs#L455) · [`DoclangDocument.set_flat`](../../rust/doclang/src/structure.rs#L448) · [`StructureOptions`](../../rust/doclang/src/structure.rs#L106) · [`StructureEdit.translate`](../../rust/doclang/src/structure.rs#L225) · [`DoclangDocument.undo_structure`](../../rust/doclang/src/structure.rs#L335)

## Read a semantic index

Use an index for repeated queries on a single revision of the main XML. For a single pass, iterate directly on the document. Both share the [semantic reader](../../src/doclang/index_source.h) and [query implementation](../../src/doclang/index.h). The SDK creates no archive part.

```rust
use doclang::{DoclangDocument, ElementFilter, HeadingOptions};

fn main() -> doclang::Result<()> {
    let doc = DoclangDocument::from_xml(concat!(
        "<doclang><heading>A <bold>word</bold></heading>",
        "<page_break/><text>Next</text></doclang>"
    ))?;
    let index = doc.document_index()?;
    let h = index.at("/doclang[1]/heading[1]")?;
    assert!(index.span_matches(&h.xpath, 2..6, "word", false)?);
    assert_eq!(index.headings(HeadingOptions::default())?[0].label, h.text);
    let filter = ElementFilter { page: Some(2), kind: "component", ..Default::default() };
    for item in index.iter_elements(filter)? {
        let row = item?;
        println!("{} {}", row.xpath, row.text);
    }
    let mut cursor = doc.iter_elements(ElementFilter {
        kind: "component", limit: Some(1), ..Default::default()
    })?;
    for item in &mut cursor { println!("{}", item?.text); }
    if cursor.status()?.traversal_truncated { cursor.resume(10)?; }
    assert_eq!(cursor.next().unwrap()?.text, "Next");
    Ok(())
}
```

### Read a complete virtual item

Pass the delimiter XPath to [`DocumentIndex::item_text`](../../rust/doclang/src/index.rs#L331) for the full reading of one list item, table cell or transcript turn. Inline formulas appear in reading order. The [reader](../../src/doclang/reading.h) skips the element head and list marker, even with whitespace or comments around the marker. An empty item yields an empty string. A canonical path without a virtual item returns an error.

The [whitespace rules](../../spec.md#content-encoding-and-whitespace-handling) apply separately to each block. Within one item the SDK joins the blocks without a separator. In the [shared example](../../tests/conformance/structured.dclg), `<text>North</text> <text>Sea</text>` reads as `NorthSea`. The table view joins nonempty component readings with a newline, yielding `North\nSea`. Component paths remain available. Within one virtual text block, `<bold>A</bold> <italic>B</italic>` reads as `A B`. Literal `<content>` retains its whitespace. A formula or code element can be inline with raw text or formatting, or form an independent block on its own.

```rust
use doclang::{DoclangDocument, Result};

fn main() -> Result<()> {
    let doc = DoclangDocument::from_xml(concat!(
        "<doclang version='0.12'><list><ldiv> <marker>1.</marker> </ldiv>",
        "See <formula>x<superscript>2</superscript></formula> now</list></doclang>"
    ))?;
    let index = doc.document_index()?;
    let path = "/doclang[1]/list[1]/ldiv[1]";
    assert_eq!(index.item_text(path)?, "See x2 now");
    assert_eq!(index.virtual_at(path)?.text, "See now");
    assert_eq!(index.at("/doclang[1]/list[1]/formula[1]")?.text, "x2");
    Ok(())
}
```

Use `See x2 now` for display. For annotations, the offsets for `now` are still `[4, 7)` in `See now`. The formula has its own path and offsets in `x2`. Both readings belong to the same snapshot and stay available after a document edit.

**Reading and positions**

* The physical XML element and its implied cell, list item or turn are distinct records. On a delimiter path, call `virtual_at` for the implied record. Its one-based ordinal is local to the host. Both records have the same real XPath. The virtual byte range includes the delimiter and stops before the next delimiter or the closing host tag.
* `parent_xpath` follows XML containment. `container_xpath` identifies the surrounding semantic block and `container_virtual` distinguishes an implied parent. The nearest enclosing surface has its own path. Use `within` for an inclusive XML subtree and `container` for direct semantic containment.
* Text describes the block's own reading. Containers expose children separately. Caption paths, descriptions and labels belong to the leading head. Locations are raw coordinate values with one resolution per coordinate. The bounding box is a derived envelope. Pages start at 1.
* Each run names its owner by XPath. Offsets are zero-based, half-open Unicode code-point intervals in the reading. A collapsed separator belongs to its first contributor. Check imported spans only when their producer uses this convention. Raw byte ranges refer to UTF-8 XML on the indexed revision. Unavailable ranges are reported in diagnostics.

**Lifetime and budgets**

The document caches a compact position map for traversal and a separate immutable snapshot for repeated queries. A committed XML change or reload invalidates the live cursor and cache. Old snapshots remain readable with their document ID and revision. Archive-only changes leave the XML revision alone. Keep mutable handles on one writer and serialize access through aliases.

An index request fails if it exceeds the element or byte budget. Defaults are 2,000,000 records and 1 GiB of accounted positions and record data. The byte count excludes the loaded DOM, allocator overhead and binding copies. A direct iterator keeps the position map, ancestor stack, current reading and at most one pending match. By default it returns every matching record in source order. Limit records with `limit` and clip text with `max_text_chars`. Clipping preserves the original length. Resume after a traversal pause or pass the zero-based `next_start` with the same filters on the same revision. The iterator yields `Result<Element>`. A pause ends the current iteration. Resume on the same mutable cursor. Use `document_index_with` to set budgets.

**Threads and headings**

Thread groups use host type and positive ID. Inspect ordered fragments, source paths, pages and virtual flags. Their derived text joins the individual readings with one newline, including empty readings. A reused ID across host types yields a diagnostic and separate groups. The [shared fixture](../../tests/conformance/index.dclg) shows a thread across two pages.

The [heading view](../../src/doclang/navigation.h) returns labels, levels, hierarchy depth, page, targets and parent paths without modifying the archive. A body heading’s parent is the nearest preceding body heading with a lower level. [Embedded headings](#include-embedded-headings) are optional leaves. It skips furniture, background elements and scoped field headings unless requested. These optional entries leave the section hierarchy unchanged. Optional table and picture caption entries attach to the current heading and leave the hierarchy unchanged. The TOC builder uses this same policy. The SDK recognizes a direct `head/title` as extension metadata. This convention appears in [informative Annex D](../../spec.md#metadata). A title is optional.

**API links** · [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangDocument::document_index`](../../rust/doclang/src/index.rs#L273), [`DoclangDocument::iter_elements`](../../rust/doclang/src/index.rs#L289), [`DoclangDocument::headings`](../../rust/doclang/src/index.rs#L299), [`DoclangDocument::document_index_with`](../../rust/doclang/src/index.rs#L276), [`DocumentIndex::at`](../../rust/doclang/src/index.rs#L337), [`DocumentIndex::iter_elements`](../../rust/doclang/src/index.rs#L366), [`DocumentIndex::span_matches`](../../rust/doclang/src/index.rs#L350), [`DocumentIndex::headings`](../../rust/doclang/src/index.rs#L376), [`DocumentIndex::thread_at`](../../rust/doclang/src/index.rs#L405), [`DocumentIndex::threads`](../../rust/doclang/src/index.rs#L409), [`DocumentIndex::virtual_at`](../../rust/doclang/src/index.rs#L344), [`DocumentIndex::info`](../../rust/doclang/src/index.rs#L309), [`DocumentIndex::diagnostics`](../../rust/doclang/src/index.rs#L320), [`ElementCursor::resume`](../../rust/doclang/src/index.rs#L253), [`ElementCursor::status`](../../rust/doclang/src/index.rs#L239), [`Element`](../../rust/doclang/src/index.rs#L25), [`TextRun`](../../rust/doclang/src/index.rs#L19), [`HeadingEntry`](../../rust/doclang/src/index.rs#L121), [`LogicalThread`](../../rust/doclang/src/index.rs#L140), [`Fragment`](../../rust/doclang/src/index.rs#L133), [`ElementStatus`](../../rust/doclang/src/index.rs#L87), [`IndexLimits`](../../rust/doclang/src/index.rs#L5), [`ElementFilter`](../../rust/doclang/src/index.rs#L53), [`HeadingOptions`](../../rust/doclang/src/index.rs#L98)

## Inspect tables and merged cells

The same [grid reader](../../src/doclang/index_table.h) handles a `table`, a table-like `index` and a chart picture's `tabular`. The chart data has no head of its own. This example looks up the right half of a merged cell.

```rust
use doclang::DoclangDocument;

fn main() -> doclang::Result<()> {
    let doc = DoclangDocument::from_xml(concat!(
        "<doclang><table><ched/>Q1<ched/>Q2<nl/>",
        "<fcel/><description>Total</description>42<lcel/><nl/></table></doclang>"
    ))?;
    let grid = doc.document_index()?.table_at("/doclang[1]/table[1]")?;
    assert!(grid.info()?.complete);
    for c in grid.cells()? {
        println!("{} {} {} {}", c.row, c.column, c.token, c.text);
    }
    assert_eq!(grid.position_at(1, 1)?.token, "lcel");
    let anchor = grid.cell_at(1, 1)?;
    assert_eq!(anchor.column_span, 2);
    assert_eq!(anchor.element.head.description.as_deref(), Some("Total"));
    assert_eq!(grid.headers_at(1, 1)?.len(), 2);
    Ok(())
}
```

Rows and columns start at zero. Every OTSL cell token has an entry, including empty cells and covered positions. Use `position_at` for the original token and `cell_at` for its resolved anchor. Calling `cells()` copies all positions. Read a single position for a large grid when possible. A covered position has zero spans. Its anchor owns the full row and column spans. The token XPath stays physical. For a malformed grid, inspect diagnostics and individual positions. Ambiguous merges have no usable anchor.

The cell retains its virtual record with the original head, geometry and run offsets. The cell reading appends nonempty direct component readings to the virtual text with a newline between blocks. Component paths allow separate lookup of nested tables and pictures. For a structured cell, interpret character offsets on each original block.

Header candidates are an SDK convention. They stay within one fragment and follow source order. Candidates include earlier corner cells above and to the left, column headers above overlapping columns, row headers to the left of overlapping rows, and the latest preceding section marker. Resolve a covered position before selecting headers.

For a combined view, call `combined_table_at`. It stacks nonempty, rectangular fragments of the same host type and thread on strictly increasing pages, with matching column counts. Repeated headers stay in place. Ambiguous split cells, invalid merges or conflicting thread types prevent combination. Each position keeps the fragment XPath, page and local coordinates. See the [two-page fixture](../../tests/conformance/tables.dclg).

**API links** · [`DoclangDocument::from_xml`](../../rust/doclang/src/document.rs#L117), [`DoclangDocument::document_index`](../../rust/doclang/src/index.rs#L273), [`TableView::cells`](../../rust/doclang/src/grid.rs#L122), [`TableView::cell_at`](../../rust/doclang/src/grid.rs#L131), [`TableView::position_at`](../../rust/doclang/src/grid.rs#L126), [`TableView::headers_at`](../../rust/doclang/src/grid.rs#L136), [`TableView::info`](../../rust/doclang/src/grid.rs#L58), [`TableView::fragments`](../../rust/doclang/src/grid.rs#L76), [`TableView::diagnostics`](../../rust/doclang/src/grid.rs#L68), [`DocumentIndex::table_at`](../../rust/doclang/src/grid.rs#L40), [`DocumentIndex::combined_table_at`](../../rust/doclang/src/grid.rs#L44), [`Cell`](../../rust/doclang/src/grid.rs#L4)

## Save after edits

A [main-document edit](../../src/doclang/dclx_model.h#L659) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Follow the [consistency rules](../../spec.md#consistency-with-the-main-document). Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```rust
use doclang::{DoclangDocument, DoclangXDocument, Node, Role};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut dclx = DoclangXDocument::from_xml("<doclang><text>First</text></doclang>")?;
    let summary = DoclangDocument::from_xml("<doclang><text>First</text></doclang>")?;
    dclx.set_role(Role::Summary, &summary)?;
    dclx.document().append_child("/doclang[1]", &Node::text("Second")?)?;
    if dclx.sidecars_stale()? {
        let revised = DoclangDocument::from_xml("<doclang><text>First and second</text></doclang>")?;
        dclx.set_role(Role::Summary, &revised)?;
    }
    dclx.write("updated.dclx", Default::default())?;
    Ok(())
}
```

**API links** · [`DoclangXDocument::set_role`](../../rust/doclang/src/dclx_document.rs#L366), [`DoclangXDocument::document`](../../rust/doclang/src/dclx_document.rs#L159), [`DoclangDocument::append_child`](../../rust/doclang/src/editing.rs#L218), [`DoclangXDocument::sidecars_stale`](../../rust/doclang/src/dclx_document.rs#L224), [`DoclangXDocument::write`](../../rust/doclang/src/dclx_document.rs#L189)

Check [`DoclangXDocument::annotations_stale`](../../rust/doclang/src/dclx_document.rs#L221), [`DoclangXDocument::sidecars_stale`](../../rust/doclang/src/dclx_document.rs#L224) before saving. Set only the reviewed fields of [`WriteOptions`](../../rust/doclang/src/dclx_document.rs#L12) and pass it to the writer.

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/dclx_document.h#L64) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/dclx_document.h#L333). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`DoclangXDocument::read_xml`](../../rust/doclang/src/dclx_document.rs#L162) on the DCLX document. The [XML replacement path](../../src/doclang/dclx_document.h#L36) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh DCLX document when the source should also change.

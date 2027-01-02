# Native DocLang API for C++

[C](native-c-api.md) · [Rust](native-rust-api.md) · [Python](native-py-api.md) · [Build and installation](native.md)

Use a [`DoclangDocument`](../../include/doclang.hpp#L1385) for a **DCLG** file, a single XML document. Use a [`DoclangXDocument`](../../include/doclang.hpp#L2579) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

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

Build the [native SDK](native.md#c20-sdk) and set `SDK` to its absolute installation prefix. With CMake, link `Doclang::sdk`. On Linux or macOS, save one program as `example.cpp` and run it with the matching headers and runtime.

```sh
export PKG_CONFIG_PATH="$SDK/lib/pkgconfig:$PKG_CONFIG_PATH"
c++ -std=c++20 example.cpp $(pkg-config --cflags --libs doclang) -Wl,-rpath,"$SDK/lib" -o example
./example
```

The [C++20 wrapper](../../include/doclang.hpp) manages handle lifetimes. A failed native operation throws [`Error`](../../include/doclang.hpp#L21) or a derived exception. The short programs let failures propagate. Catch `const doclang::Error&` at your application boundary and read `what()`. Missing parts and roles return an empty `std::optional`.

## Create and edit XML

Start with the current namespace and version. Append a text node and use the returned XPath to read it. Insert the revision **after** the original, then erase the original. The revision moves from `text[2]` to `text[1]`. Resolve paths again after structural edits.

```cpp
#include <doclang.hpp>
#include <fstream>
#include <iostream>
#include <sstream>

int main() {
    using namespace doclang;
    auto doc = DoclangDocument::empty();
    auto path = doc.append_child("/doclang[1]", Text("Draft"));
    std::cout << doc.at(path, "text") << '\n';
    doc.insert_after(path, Text("Revised"));
    doc.erase(path);
    auto report = doc.validate();
    if (!report.ok()) {
        std::cerr << report.first_error() << '\n';
        return 1;
    }
    {
        std::ofstream out("note.dclg", std::ios::binary);
        out << doc.xml();
        out.close();
        if (!out) return 1;
    }
    std::ifstream in("note.dclg", std::ios::binary);
    if (!in) return 1;
    std::ostringstream xml;
    xml << in.rdbuf();
    DoclangDocument copy(xml.str());
    std::cout << copy.at("/doclang[1]/text[1]", "text") << '\n';
}
```

**API links** · [`DoclangDocument::empty`](../../include/doclang.hpp#L1474), [`Text`](../../include/doclang.hpp#L526), [`DoclangDocument::append_child`](../../include/doclang.hpp#L1409), [`DoclangDocument::at`](../../include/doclang.hpp#L1478), [`DoclangDocument::insert_after`](../../include/doclang.hpp#L1412), [`DoclangDocument::erase`](../../include/doclang.hpp#L1473), [`DoclangDocument::validate`](../../include/doclang.hpp#L1405), [`ValidationReport::ok`](../../include/doclang.hpp#L418), [`ValidationReport::first_error`](../../include/doclang.hpp#L419), [`DoclangDocument::xml`](../../include/doclang.hpp#L1403), [`DoclangDocument::DoclangDocument`](../../include/doclang.hpp#L1390)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`DoclangDocument::read_xml`](../../include/doclang.hpp#L1402), [`DoclangDocument::valid`](../../include/doclang.hpp#L1475) |
| Prepend or insert before a sibling | [`DoclangDocument::prepend_child`](../../include/doclang.hpp#L1410), [`DoclangDocument::insert_before`](../../include/doclang.hpp#L1411) |
| Visit direct children without expanding lists | [`DoclangDocument::children`](../../include/doclang.hpp#L1486) |
| Find an element’s page or iterate items on one page | [`DoclangDocument::page_number`](../../include/doclang.hpp#L1484), [`DoclangDocument::iterate_items_on_page`](../../include/doclang.hpp#L1488) |
| Inspect a document diagnostic after a lookup | [`DoclangDocument::last_error`](../../include/doclang.hpp#L1477) |
| Adopt an owned C handle or borrow the underlying handle | [`DoclangDocument::adopt`](../../include/doclang.hpp#L1397), [`DoclangDocument::adopt_optional`](../../include/doclang.hpp#L1398), [`DoclangDocument::get`](../../include/doclang.hpp#L1399) |
| Check validity with a diagnostic or inspect rule violations | [`DoclangDocument::is_valid`](../../include/doclang.hpp#L1406), [`DoclangDocument::schematron_errors`](../../include/doclang.hpp#L1407) |
| Traverse items or collect bounded node records | [`DoclangDocument::iterate_items`](../../include/doclang.hpp#L1487), [`DoclangDocument::iter_nodes`](../../include/doclang.hpp#L1489) |
| Build an XML fragment or heading | [`Node::from_xml`](../../include/doclang.hpp#L463), [`Heading`](../../include/doclang.hpp#L538) |
| Build a list and add an item | [`List`](../../include/doclang.hpp#L571), [`List::append_item_text`](../../include/doclang.hpp#L579) |
| Build a table and set a cell | [`Table`](../../include/doclang.hpp#L584), [`Table::set_cell`](../../include/doclang.hpp#L598) |
| Check a detached node locally or at an insertion site | [`Node::validate_local`](../../include/doclang.hpp#L474), [`Node::validate_in`](../../include/doclang.hpp#L476) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Use [`DoclangDocument::DoclangDocument(xml)`](../../include/doclang.hpp#L1508) for in-memory XML. The [`DoclangXDocument::DoclangXDocument(xml)`](../../include/doclang.hpp#L2585) overload initializes the main XML from the same string format.

## Replace an element

Use [`DoclangDocument::at`](../../include/doclang.hpp#L1478) to read a string. For editing, `node_at` returns a detached copy of the element and its children. This example changes the heading level, checks the proposed replacement against a copy of the document, then updates the body text. The validation step is optional. Each `replace` copies the edited node into the original position.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    DoclangDocument doc(
        R"(<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">)"
        R"(<heading level="1">Results</heading><text>Draft</text></doclang>)");
    const auto h = "/doclang[1]/heading[1]";
    auto heading = doc.node_at(h);
    heading.set_attribute("level", "2");
    auto report = heading.validate_in(doc, InsertionSite::replace(h));
    if (!report.ok()) {
        std::cerr << report.first_error() << '\n';
        return 1;
    }
    doc.replace(h, heading);

    const auto p = "/doclang[1]/text[1]";
    auto text = doc.node_at(p);
    text.set_text("Costs & savings");
    doc.replace(p, text);
    std::cout << doc.xml();
}
```

**API links** · [`DoclangDocument::node_at`](../../include/doclang.hpp#L1821), [`Node::validate_in`](../../include/doclang.hpp#L2427), [`InsertionSite::replace`](../../include/doclang.hpp#L2323), [`ValidationReport::ok`](../../include/doclang.hpp#L2295), [`ValidationReport::first_error`](../../include/doclang.hpp#L2299), [`DoclangDocument::replace`](../../include/doclang.hpp#L1827), [`Node::set_text`](../../include/doclang.hpp#L1773), [`DoclangDocument::xml`](../../include/doclang.hpp#L1569), [`DoclangDocument::DoclangDocument`](../../include/doclang.hpp#L1508), [`Node::set_attribute`](../../include/doclang.hpp#L1765)

The heading now has `level="2"` and the text serializes as `Costs &amp; savings`. `set_text` preserves attributes and head metadata such as labels and locations. It replaces direct text, CDATA and literal `<content>` runs. Styled spans and structural children prevent replacement. You can still change an attribute on the parent or edit an individual child element by its own XPath.

New text, list items and captions use [literal content](../../spec.md#content-encoding-and-whitespace-handling) when needed. For example, `" A  B "` round-trips with both outer spaces and the two spaces in the middle. A table caption belongs to the table head, even if its first cell has a separate caption.

When setting a picture source with [`Picture::set_src`](../../include/doclang.hpp#L567) or writing a `uri` attribute on `src` or `href`, pass an [IRI reference](../../spec.md#iri-references). The writer converts `assets/my chart.png` to `assets/my%20chart.png` and keeps valid escapes. An unrepresentable address fails before changing the node. Imported XML retains its original URI spelling on a clean save.

Select a non-root element such as `/doclang[1]/text[1]`. The document root and `text()[1]` character runs are invalid targets. Use the returned XPath if the tag changes. For example, replacing the heading above with a text element gives it `/doclang[1]/text[1]` and moves the original paragraph to `text[2]`. A successful edit invalidates open cursors. A failed replacement leaves the document and its review flags intact.

**DCLX review** · Call the same methods on a DCLX document. Check [`DoclangXDocument::annotations_stale`](../../include/doclang.hpp#L2753) and [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L2757). To rebuild the TOC with headings only, call [`DoclangXDocument::create_toc`](../../include/doclang.hpp#L2928) with `(false, false, true)`. Even when the path stays the same, check instance offsets and the TOC’s text and levels. Saving is blocked by default until you review populated annotation tables and companion documents. Rebuilding the TOC only refreshes that sidecar. See [Save after edits](#save-after-edits).

## Update element properties

These four setters edit the selected element directly. This example changes the heading level, describes both the table and the picture, and copies the table’s cells into the chart. The original table keeps its own description.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangDocument doc(
        R"(<doclang xmlns="https://www.doclang.ai/ns/v0" version="0.7">)"
        R"(<heading>Results</heading><picture><caption>Revenue</caption>)"
        R"(<src uri="sales.svg"/></picture><table><fcel/>Q1<fcel/>42<nl/></table></doclang>)");
    const auto picture = "/doclang[1]/picture[1]";
    const auto table = "/doclang[1]/table[1]";
    doc.set_heading_level("/doclang[1]/heading[1]", 2);
    doc.set_description(table, "Quarterly figures");
    doc.set_description(picture, "Q1 revenue was 42.");
    doc.set_picture_classification(picture, "chart", "bar_chart");
    doc.set_picture_tabular(picture, doc.node_at(table));
    std::cout << doc.xml();
}
```

| Method | Behavior |
| --- | --- |
| [`DoclangDocument::set_heading_level`](../../include/doclang.hpp#L2179) | Set a positive heading level. Inline formatting and text stay intact. |
| [`DoclangDocument::set_description`](../../include/doclang.hpp#L2183) | Set or replace the host’s [description](../../spec.md#description). Pass `std::nullopt` to remove it. Captions and descriptions inside cells or list items stay intact. |
| [`DoclangDocument::set_picture_classification`](../../include/doclang.hpp#L2196) | Set the picture class to `chart` or `undefined` and optionally set a [label](../../spec.md#recommended-labels). Omit the label to preserve it, or pass `""` to remove it. |
| [`DoclangDocument::set_picture_tabular`](../../include/doclang.hpp#L2190) | Copy the cell data from a table node and set the picture class to `chart`. Pass `std::nullopt` to clear the data while keeping the class and label. |

**Other API links** · [`DoclangDocument::DoclangDocument`](../../include/doclang.hpp#L1508), [`DoclangDocument::node_at`](../../include/doclang.hpp#L1821), [`DoclangDocument::xml`](../../include/doclang.hpp#L1569)

The [picture schema](../../doclang/doclang.xsd#L257) distinguishes the class from the label. For example, use `chart` with `bar_chart`, or `undefined` with `photograph`. Clear existing tabular data before switching away from `chart`. A wrong target type or conflicting class raises an error and leaves the document unchanged.

On a DCLX document, these edits use the same [review checks](#save-after-edits) as replacement. After a heading level change, [rebuild the TOC](#generate-a-table-of-contents) to reflect the new level.

## Read and edit rotated text

For [DocLang 0.12 locations](../../spec.md#location), use the physical element XPath. Supply four integer `(x, y)` pairs, starting at the top left **as the content is read upright** and continuing clockwise. The first corner can be anywhere on the page after rotation. The getter preserves that order. The bounding box encloses all four points and loses the orientation.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc("<doclang version='0.12'><text>Rotated</text></doclang>");
    const auto path = "/doclang[1]/text[1]";
    const doclang::Quad corners{{{42, 10}, {50, 18}, {32, 36}, {24, 28}}};
    doc.set_quad(path, corners);
    assert(doc.quad(path) == corners);
    const doclang::BoundingBox bounds{24, 10, 50, 36};
    assert(doc.bounding_box(path) == bounds);

    doclang::Quad scales;
    scales.fill({100, 200});
    doc.set_quad(path, corners, scales);
    doc.set_quad(path, std::nullopt);
    assert(!doc.quad(path));
}
```

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1390), [`Quad`](../../include/doclang.hpp#L322), [`DoclangDocument::quad`](../../include/doclang.hpp#L1481), [`DoclangDocument::set_quad`](../../include/doclang.hpp#L1482), [`DoclangDocument::bounding_box`](../../include/doclang.hpp#L1480), [`BoundingBox`](../../include/doclang.hpp#L321), [`Element::resolutions`](../../include/doclang.hpp#L707)

* A four-coordinate box or a path to an element without locations yields `std::nullopt`. A missing XPath is an error. Setting corners creates a quad or replaces the current box or quad. Passing `std::nullopt` for the points clears only an existing quad and leaves a box intact.
* Each coordinate can have its own positive integer resolution. Pass four resolution pairs to specify all eight scales. Omitting them retains the scales on an existing quad. A new quad uses the document's default width and height, falling back to 512 per axis. Inspect `locations` and `resolutions` on the [index record](#read-a-semantic-index) for the raw values and effective scales. For mixed scales on one axis, the bounding box uses that axis's document resolution.
* Signed 64-bit coordinates can lie outside the page. The [geometry checks](../../src/doclang/quad.h) divide each coordinate by its resolution before checking strict convexity and clockwise order. They preserve the starting corner you supply. An invalid edit leaves the XML and revision unchanged.
* Changing a quad patches the UTF-8 location block in one revision. Use the same operation on the main document of a DCLX archive, then [review annotations and companion documents](#save-after-edits). A no-op leaves review flags and live cursors unchanged.

## Round-trip an archive

[`DoclangXDocument`](../../include/doclang.hpp#L2579) inherits the XML editing operations from [`DoclangDocument`](../../include/doclang.hpp#L1385). Constructing it from a document [copies the XML](../../include/doclang.hpp#L2713). Apply later edits to the DCLX document itself.

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the DCLX writer for ZIP output, even when the document came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    DoclangXDocument dclx(DoclangDocument::empty());
    dclx.append_child("/doclang[1]", Text("Body"));
    dclx.set_source("Body", "text/plain");
    dclx.set_part_text("my-app/note.txt", "Reviewed", "text/plain");
    dclx.write("note.dclx");

    DoclangXDocument copy;
    copy.read("note.dclx");
    if (auto source = copy.get_source())
        std::cout << source->second << ' ' << source->first.size() << '\n';
    std::cout << copy.get_part_text("my-app/note.txt").value_or("") << '\n';
    copy.append_child("/doclang[1]", Text("Postscript"));
    DoclangXDocument restored;
    restored.read_bytes(copy.write_bytes());
    std::cout << restored.xml() << '\n';
    return restored.validate_dclx().ok() ? 0 : 1;
}
```

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L2586), [`DoclangXDocument::set_source`](../../include/doclang.hpp#L2604), [`DoclangXDocument::set_part_text`](../../include/doclang.hpp#L2621), [`DoclangXDocument::write`](../../include/doclang.hpp#L2591), [`DoclangXDocument::read`](../../include/doclang.hpp#L2589), [`DoclangXDocument::get_source`](../../include/doclang.hpp#L2603), [`DoclangXDocument::get_part_text`](../../include/doclang.hpp#L2618), [`DoclangDocument::append_child`](../../include/doclang.hpp#L1409), [`DoclangXDocument::read_bytes`](../../include/doclang.hpp#L2590), [`DoclangXDocument::write_bytes`](../../include/doclang.hpp#L2594), [`DoclangXDocument::validate_dclx`](../../include/doclang.hpp#L2632), [`DclxReport::ok`](../../include/doclang.hpp#L2482)

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`DoclangXDocument::archive_paths`](../../include/doclang.hpp#L2615), [`DoclangXDocument::annotation_paths`](../../include/doclang.hpp#L2616) |
| Check for source bytes, replace them or remove them | [`DoclangXDocument::has_source`](../../include/doclang.hpp#L2602), [`DoclangXDocument::set_source`](../../include/doclang.hpp#L2604), [`DoclangXDocument::clear_source`](../../include/doclang.hpp#L2612) |
| Read, replace and remove a binary attachment | [`DoclangXDocument::get_part_bytes`](../../include/doclang.hpp#L2617), [`DoclangXDocument::set_part_bytes`](../../include/doclang.hpp#L2619), [`DoclangXDocument::remove_part`](../../include/doclang.hpp#L2622) |
| Set archive read limits | [`ArchiveLimits`](../../include/doclang.hpp#L2441), [`DoclangXDocument::read`](../../include/doclang.hpp#L2589) |
| Check for archive storage and populated annotations or sidecars | [`DoclangXDocument::has_archive`](../../include/doclang.hpp#L2597), [`DoclangXDocument::has_annotations`](../../include/doclang.hpp#L2598) |
| Inspect counts and role presence | [`DoclangXDocument::overview`](../../include/doclang.hpp#L2636), [`DclxOverview`](../../include/doclang.hpp#L2491) |
| Inspect DCLX issues | [`DoclangXDocument::validate_dclx`](../../include/doclang.hpp#L2632), [`DclxReport`](../../include/doclang.hpp#L2480) |

Use archive-relative paths and declare a content type for each part. Reserve `assets/` for payloads referenced by the markup. Store application data under a separate prefix such as `my-app/`, outside the [reserved paths](../../spec.md#reserved-paths).

The SDK [blocks generic writes](../../src/doclang/dclx_document.h#L351) to `document.xml`, `[Content_Types].xml`, `_rels/.rels`, the source and descriptor targets, and the eight managed annotation parts. Use their dedicated APIs. You can [remove a whole CSV table](#edit-annotation-tables) by its path. The archive listing describes stored parts. The annotation listing includes all eight supported paths, even when absent. The [part setter](../../src/doclang/dclx_document.h#L129-L137) rejects new filenames under `annotations/`. Unrecognized names already in the archive have no predefined role.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check DCLX diagnostics for missing resources and invalid metadata separately from XML validation. Each DCLX issue gives a code, path and message.

Missing source bytes or custom parts yield an empty optional. [`DclxReport::ok`](../../include/doclang.hpp#L2482) tests whether the issue list is empty. Inspect the returned [`DclxIssue`](../../include/doclang.hpp#L2467) records to identify failing parts.

The [file reader](../../src/doclang/io/reader.h#L53) selects the format by extension. To convert a plain file, read `note.dclg` into an empty DCLX document and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded document directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L40) with empty namespaces allowed. A failed replacement leaves the previous role in place. A missing role yields `std::nullopt`. Invalid content raises an exception.

Each [companion role](../../spec.md#derived-doclang-documents) holds one DCLG document. The archive path determines the role. For example, `annotations/summary.dclg` summarizes the document independently of any `<summary>` element in the main XML. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L68).

| Role | File | Content |
| --- | --- | --- |
| [`Role::summary`](../../include/doclang.hpp#L2462) | [`summary.dclg`](../../src/doclang/annotations.h#L33) | A summary of the main document, for example a `text` paragraph. |
| [`Role::table_of_contents`](../../include/doclang.hpp#L2463) | [`toc.dclg`](../../src/doclang/annotations.h#L34) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`Role::concepts`](../../include/doclang.hpp#L2464) | [`concepts.dclg`](../../src/doclang/annotations.h#L35) | A concept outline, for example a heading for each term. |
| [`Role::references`](../../include/doclang.hpp#L2465) | [`references.dclg`](../../src/doclang/annotations.h#L32) | Bibliographic entries as DCLG. Only this path defines the references role. |

The [TOC fragment](../../spec.md#table-of-contents) below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L133) resolves it against the main XML when you attach the TOC and when you write the archive.

```cpp
#include <doclang.hpp>

int main() {
    using namespace doclang;
    DoclangXDocument dclx("<doclang><text>Body</text></doclang>");
    dclx.set(Role::summary, DoclangDocument("<doclang><text>Draft</text></doclang>"));
    dclx.set(Role::table_of_contents, DoclangDocument(
        R"(<doclang><heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>)"
        "Body</heading></doclang>"));
    dclx.set(Role::concepts, DoclangDocument("<doclang><heading>Iron</heading></doclang>"));
    dclx.set(Role::references, DoclangDocument("<doclang><text>Lab notebook</text></doclang>"));

    auto summary = dclx.get(Role::summary);
    if (!summary) return 1;
    summary->append_child("/doclang[1]", Text("Reviewed"));
    dclx.set(Role::summary, *summary);
    dclx.clear(Role::concepts);
    dclx.write("review.dclx");
}
```

**API links** · [`Role`](../../include/doclang.hpp#L2460), [`DoclangXDocument::set`](../../include/doclang.hpp#L2628), [`DoclangXDocument::get`](../../include/doclang.hpp#L2629), [`DoclangDocument::append_child`](../../include/doclang.hpp#L1409), [`DoclangXDocument::clear`](../../include/doclang.hpp#L2630), [`DoclangXDocument::write`](../../include/doclang.hpp#L2591)

### Generate a table of contents

Build the TOC from the main document in memory. Saving the DCLX writes `annotations/toc.dclg`. The [generator](../../src/doclang/toc.h) visits `head/title` and body headings in document order, including headings inside groups and surfaces. By default it keeps heading levels and uses plain text for each label, including text inside inline formatting. Every entry is a [heading with an encoded XPath link](../../spec.md#table-of-contents) to its original element. A document without matches gets an empty TOC. Regenerating it leaves other sidecars and annotation tables unchanged.

By default, tables and pictures are omitted. Enable either option to include captioned items. Multiple captions on one item form one entry, linked to the item itself. Uncaptioned items are skipped. The example writes two entries, `Report` and `Sales`, to `report.dclx`.

The arguments are `with_tables`, `with_pictures`, `force` and `with_nested`, all defaulting to `false`. A return value of `false` means the existing TOC was kept. Pass `true` for `force` to rebuild after edits.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangXDocument doc("<doclang><heading>Report</heading><picture><caption>Sales</caption></picture></doclang>");
    doc.create_toc(false, true);
    if (auto toc = doc.get(doclang::Role::table_of_contents))
        std::cout << toc->xml() << '\n';
    doc.write("report.dclx");
}
```

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L2709), [`DoclangXDocument::create_toc`](../../include/doclang.hpp#L2928), [`DoclangXDocument::get`](../../include/doclang.hpp#L2942), [`DoclangXDocument::write`](../../include/doclang.hpp#L2725), [`DoclangDocument::xml`](../../include/doclang.hpp#L1569), [`Role::table_of_contents`](../../include/doclang.hpp#L2463)

### Include embedded headings

The [outline](../../src/doclang/navigation.h) follows body headings through groups, surfaces and parent headings. A subsection inside another heading is part of the default outline. Headings inside a picture, table, list or other semantic block are omitted by default. Request them to see them as leaves under the current body heading. They keep their own source level and XPath, and never change the parent of the next body heading. Caption, field and furniture options are independent. Element heads and metadata remain excluded apart from the direct document title.

Here `A` is level 2, the picture contains a level-1 heading, and `B` is level 3. Both `Inside` and `B` have depth 2 under `A`. The default TOC preserves source heading levels. With embedded headings enabled, it writes **outline depth** as the level of every TOC entry so opening the flat sidecar reproduces those parents. The source levels stay unchanged. See the [shared fixture](../../tests/conformance/outline.dclg).

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangXDocument doc("<doclang version='0.12'><heading level='2'>A</heading><picture><heading level='1'>Inside</heading></picture><heading level='3'>B</heading></doclang>");
    assert(doc.headings().size() == 2);
    auto entries = doc.document_index().headings({.with_nested = true});
    assert(entries.size() == 3);
    assert(entries[1].parent_xpath == entries[0].xpath);
    assert(entries[2].parent_xpath == entries[0].xpath);
    doc.create_toc(false, false, false, true);
}
```

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L2709), [`HeadingOptions`](../../include/doclang.hpp#L729), [`DoclangDocument::headings`](../../include/doclang.hpp#L1856), [`DoclangDocument::document_index`](../../include/doclang.hpp#L1833), [`DocumentIndex::headings`](../../include/doclang.hpp#L1059), [`DoclangXDocument::create_toc`](../../include/doclang.hpp#L2928)

## Edit annotation tables

For property and instance rows, use an [absolute element path](../../spec.md#annotation-csv-headers). New rows accept indexed paths such as `/doclang[1]/text[1]` and [Docling paths](#apply-and-undo-a-batch) such as `/d:doclang/d:text[1]`. Both give the same canonical path. A bad path rejects the whole edit. Reading a table preserves the producer's absolute path spelling. Rewriting it uses the [SDK path parser](../../src/doclang/content.h). Check the target and the producer's offset convention separately.

Each table supports full replacement and individual row edits. Each operation copies its input. Editing a query result changes your local copy until you pass it back to the document.

| Table | Create or replace all rows | Append | Replace one row | Delete one row |
| --- | --- | --- | --- | --- |
| Properties | [`DoclangXDocument::set_properties`](../../include/doclang.hpp#L2648) | [`DoclangXDocument::append_property`](../../include/doclang.hpp#L2649) | [`DoclangXDocument::update_property`](../../include/doclang.hpp#L2650) | [`DoclangXDocument::delete_property`](../../include/doclang.hpp#L2651) |
| Instances | [`DoclangXDocument::set_instances`](../../include/doclang.hpp#L2652) | [`DoclangXDocument::append_instance`](../../include/doclang.hpp#L2653) | [`DoclangXDocument::update_instance`](../../include/doclang.hpp#L2654) | [`DoclangXDocument::delete_instance`](../../include/doclang.hpp#L2655) |
| Entities | [`DoclangXDocument::set_entities`](../../include/doclang.hpp#L2656) | [`DoclangXDocument::append_entity`](../../include/doclang.hpp#L2657) | [`DoclangXDocument::update_entity`](../../include/doclang.hpp#L2658) | [`DoclangXDocument::delete_entity`](../../include/doclang.hpp#L2659) |
| Relations | [`DoclangXDocument::set_relations`](../../include/doclang.hpp#L2660) | [`DoclangXDocument::append_relation`](../../include/doclang.hpp#L2661) | [`DoclangXDocument::update_relation`](../../include/doclang.hpp#L2662) | [`DoclangXDocument::delete_relation`](../../include/doclang.hpp#L2663) |

Pass a record by const reference for append or update. A setter accepts a vector of the corresponding records. Pass `{}` to clear the table. A bad index throws `OutOfRange`.

Use zero-based indexes from the **full table**. Filtered results have their own indexes. Deletion shifts later rows down by one. When removing several rows, delete from the highest index down. A rejected bulk replacement leaves the original table intact. Text fields must be UTF-8 without embedded NULs, confidence scores must be finite and an instance must satisfy `char_i <= char_j`.

Use [`DoclangXDocument::remove_part`](../../include/doclang.hpp#L2622) with a path such as `annotations/entities.csv` to remove the table entirely. Setting an empty collection keeps a header-only table. Removing the explicit entities table restores entity lookup from instances. Reading those derived entities leaves the table absent on disk.

### Create a linked set of annotations

These examples use the [record fields below](#fields-and-filters). The instance covers `FeSe` at offsets `[0, 4)`. Its entity ID is `42` and its occurrence ID is `7`. The relation connects those two IDs. The IDs are illustrative. Choose and apply a consistent hash and offset convention in your producer. See the [annotation specification](../../spec.md#annotations-optional).

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    DoclangXDocument doc("<doclang><text>FeSe</text></doclang>");
    const auto path = "/doclang[1]/text[1]";
    PropertyRecord topic{"topic", path, "iron", 0.5f};
    doc.append_property(topic);
    doc.append_instance({"term", "", path, 1.0f, 42, 7, 0, 4, "FeSe", "FeSe"});
    doc.append_entity({"term", "", "FeSe", 42, 1});
    doc.append_relation({"mentions", 1.0f, 42, 7});

    topic.label = "iron selenide";
    doc.update_property(0, topic);
    doc.write("terms.dclx");
    DoclangXDocument copy;
    copy.read("terms.dclx");
    std::cout << copy.properties().at(0).label << ' ' << copy.overview().entities << '\n';
}
```

### Correct and remove existing annotations

This independent program reads [the annotated fixture](../../tests/conformance/annotations.dclx). It removes the topic, corrects the subtype in both linked records, and renames the relation. It saves `corrected.dclx`, then exports `labels.dclx` with only a language property. The source archive stays intact.

```cpp
#include <doclang.hpp>

int main() {
    using namespace doclang;
    DoclangXDocument doc;
    doc.read("annotations.dclx");
    doc.delete_property(1);  // Remove the topic.
    auto hit = doc.instances().at(0);
    auto term = doc.entities().at(0);
    auto edge = doc.relations().at(0);
    hit.subtype = term.subtype = "compound";
    edge.name = "mentions";
    doc.update_instance(0, hit);
    doc.update_entity(0, term);
    doc.update_relation(0, edge);
    doc.write("corrected.dclx");

    doc.delete_relation(0);
    doc.delete_instance(0);
    doc.delete_entity(0);
    doc.set_properties({{"language", hit.xpath, "en", 1.0f}});
    doc.write("labels.dclx");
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
| [`properties.csv`](../../src/doclang/annotations.h#L28)<br>[`DoclangXDocument::properties`](../../include/doclang.hpp#L2639) / [`DoclangXDocument::query_properties`](../../include/doclang.hpp#L2640) | [`PropertyRecord`](../../include/doclang.hpp#L2506)<br>`type`, `xpath`, `label`, `confidence` | [`PropertyFilter`](../../include/doclang.hpp#L2514)<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L29)<br>[`DoclangXDocument::instances`](../../include/doclang.hpp#L2641) / [`DoclangXDocument::query_instances`](../../include/doclang.hpp#L2642) | [`InstanceRecord`](../../include/doclang.hpp#L2521)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | [`InstanceFilter`](../../include/doclang.hpp#L2535)<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L30)<br>[`DoclangXDocument::entities`](../../include/doclang.hpp#L2643) / [`DoclangXDocument::query_entities`](../../include/doclang.hpp#L2644) | [`EntityRecord`](../../include/doclang.hpp#L2545)<br>`type`, `subtype`, `name`, `ehash`, `count` | [`EntityFilter`](../../include/doclang.hpp#L2554)<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L31)<br>[`DoclangXDocument::relations`](../../include/doclang.hpp#L2645) / [`DoclangXDocument::query_relations`](../../include/doclang.hpp#L2646) | [`RelationRecord`](../../include/doclang.hpp#L2562)<br>`name`, `conf`, `hash_i`, `hash_j` | [`RelationFilter`](../../include/doclang.hpp#L2570)<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/dclx_queries.h#L299) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance identifies the half-open span `[char_i, char_j)` at `xpath`. Its `ehash` groups occurrences of the same entity and `ihash` identifies this occurrence. Preserve all 64 bits of each hash. [Annex B](../../spec.md#annotation-csv-headers) leaves the text extraction, offset unit, index origin, hash algorithm and confidence scale to the producer.

Relation endpoints `hash_i` and `hash_j` can identify entities or occurrences. Follow the producer’s convention when joining records. The fixture links an entity to its occurrence. These semantic relations are separate from OPC relationships in `_rels/.rels`.

### Follow an entity to its occurrences and relations

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    DoclangXDocument dclx;
    dclx.read("annotations.dclx");
    std::cout << dclx.overview().instances << " occurrence(s)\n";
    PropertyFilter language{};
    language.type = "language";
    language.min_conf = 0.9f;
    for (const auto& prop : dclx.query_properties(language))
        std::cout << prop.label << ' ' << dclx.at(prop.xpath, "text") << '\n';
    EntityFilter terms{};
    terms.name_contains = "Fe";
    terms.min_count = 1;
    for (const auto& entity : dclx.query_entities(terms)) {
        InstanceFilter occurrences{};
        occurrences.entity_hash = entity.ehash;
        for (const auto& hit : dclx.query_instances(occurrences))
            std::cout << hit.original << ' ' << hit.char_i << ' ' << hit.char_j << '\n';
        RelationFilter edges{};
        edges.hash_i = entity.ehash;
        for (const auto& edge : dclx.query_relations(edges))
            std::cout << edge.name << ' ' << edge.hash_j << '\n';
    }
}
```

**API links** · [`DoclangXDocument::read`](../../include/doclang.hpp#L2589), [`DoclangXDocument::overview`](../../include/doclang.hpp#L2636), [`DoclangDocument::at`](../../include/doclang.hpp#L1478)

Each reader returns a `std::vector` of value records. The strings belong to the records. Keep the vector alive while you hold references to its elements.

Resolve a table text XPath to zero-based row and column with [`DoclangXDocument::table_coordinates`](../../include/doclang.hpp#L2638). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`DoclangXDocument::hash`](../../include/doclang.hpp#L2635). Use the stored hashes when joining records.

## XML encodings

Pass a length-aware `std::string_view` to [`DoclangDocument::read_xml`](../../include/doclang.hpp#L1564). The `std::string` returned by [`DoclangDocument::xml`](../../include/doclang.hpp#L1569) may contain zero bytes. Use its size when writing it.

The [parser](../../src/doclang/content.h) decodes XML using its declared encoding and BOM. The [format](../../spec.md#content-encoding-and-whitespace-handling) assumes UTF-8 when the prolog omits the encoding. Support for other encodings depends on libxml2. Clean XML and archive saves keep the original bytes. The [batch API](#apply-and-undo-a-batch) requires UTF-8 for exact edits. Opt into reserialization to produce UTF-8 from other encodings. Request an inverse to recover the complete original byte sequence.

## Select a version and inspect issues

New documents default to 0.12. The reader preserves a missing `version` on existing XML, including after an edit. The validator chooses the declared minor or, for an unspecified version, the newest supported minor with a warning. An explicit override lasts for one validation. The SDK release number and the schema patch number do not set the document version.

Call [`DoclangDocument::empty`](../../include/doclang.hpp#L1474) with `Version{0, 11}` to produce 0.11. An empty optional from [`version`](../../include/doclang.hpp#L1476) represents an absent declaration. Use `doc.validate({.spec_version = "0.12"})` with [`ValidationOptions`](../../include/doclang.hpp#L429) or validate a buffer with [`validate_xml`](../../include/doclang.hpp#L2393). The returned [`ValidationReport`](../../include/doclang.hpp#L416) owns its [`Issue`](../../include/doclang.hpp#L411) records.

A failed load has `loaded` false. A loaded instance can fail checks. Inspect `complete` together with `xsd_checked` and `rules_checked` before relying on a report. Strict validation rejects unsupported versions. A tolerant fallback reports incomplete coverage even if the latest checks pass. Issues carry a stable code, severity, phase, specification version, part, XPath, message and optional source coordinates. [The conformance register](native-conformance.md) lists the exercised rules.

Text access folds XML whitespace across formatting boundaries. It preserves literal `content` and ignores comments, processing instructions and nested heads. Use XML access for raw inspection. Saving keeps adjacent formatting tight and escapes literal carriage returns so they survive reopening.

### Check an archive before saving

This example builds a document with a missing image. The report identifies `document.xml`, `/doclang[1]/picture[1]/src[1]` and `missing_source_part`. The XML alone passes schema validation.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangXDocument doc(
        R"(<doclang version="0.12"><picture><src uri="assets/chart.png"/></picture></doclang>)");
    auto report = doc.validate_archive();
    for (const auto& issue : report.issues)
        std::cout << issue.part << " " << issue.xpath << " " << issue.code << "\n";
}
```

**API links** · [`DoclangXDocument`](../../include/doclang.hpp#L2585), [`validate_archive`](../../include/doclang.hpp#L2631), [`ValidationReport`](../../include/doclang.hpp#L416)

The report covers both XML phases, the [archive rules](../../spec.md#annex-b-normative-doclang-archive-format) and pending review of edited annotations. A version override applies to `document.xml` only. Each derived document selects its own version. Use the issue list for part-specific findings, including warnings. A failed archive read clears the partially loaded document. Check the read result before continuing.

## Inspect and extract the original

An archive can have zero or one [original source](../../spec.md#original-source-optional). The [OPC resolver](../../src/doclang/opc.h) follows the source relationship and looks up its content type. It checks the part override before the extension default. Three names have different meanings.

| Value | Meaning |
| --- | --- |
| [`DoclangXDocument::source_path`](../../include/doclang.hpp#L2599) | Filesystem path of the opened archive, empty after a load from bytes |
| [`DoclangXDocument::source_info`](../../include/doclang.hpp#L2607) → [`PartInfo`](../../include/doclang.hpp#L2471) | Internal `part_path`, effective `mimetype` and uncompressed `size` in bytes, available without decompressing the source |
| `name` | Optional display filename from the descriptor at `metadata_path`. Never use this value as an output path |

A missing relationship yields no record. A zero-byte source yields a record with size zero. Records own their values, so they remain usable after closing the document.

Use [`DoclangXDocument::set_source`](../../include/doclang.hpp#L2604) to supply bytes, MIME type and a display name. For an existing payload, [`DoclangXDocument::bind_source`](../../include/doclang.hpp#L2606) references that part directly. Choose a **new path** for [`DoclangXDocument::extract_source`](../../include/doclang.hpp#L2609). It streams the bytes, checks the CRC of stored data and publishes the result only after a successful close. Remove the example output before a second run.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangXDocument doc("<doclang/>");
    doc.set_source("Hello", "text/plain", "notes.txt");
    if (auto original = doc.source_info()) {
        std::cout << original->part_path << " has " << original->size << " bytes\n";
        doc.extract_source("cpp-original.txt");
    }
}
```

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L2585)

Use [`DoclangXDocument::part_info`](../../include/doclang.hpp#L2608) for a single member. Compressed size, compression method and CRC are available for stored ZIP members. [`DoclangXDocument::page_images`](../../include/doclang.hpp#L2610) lists page images by page number. [`DoclangXDocument::resolve_src`](../../include/doclang.hpp#L2611) checks a relative IRI within the archive, including escaped characters. An external or missing resource yields no part. Neither network nor filesystem lookups are performed.

[`DoclangXDocument::clear_source`](../../include/doclang.hpp#L2612) detaches the source. A shared asset or track recording survives. Reloading the main XML discards the auxiliary archive parts, so the original is copied into a standalone source part with its MIME type and display name. A malformed declared source is an error.

[Annex B](../../spec.md#original-source-optional) identifies the original by the `source` relationship in `_rels/.rels`. A file named `source.pdf` is an ordinary attachment unless that relationship targets it. The target must be inside the archive and have a content type in `[Content_Types].xml`. A separate `source-metadata` relationship can identify an optional filename descriptor. A descriptor requires a source.

## Save a preserving copy

Copy [original.dclx](../../tests/conformance/original.dclx) into the working directory. The sample changes a heading and saves to a **new file**. Remove the sample output before rerunning. [`DoclangXDocument::write_updated`](../../include/doclang.hpp#L2592) refuses an existing destination, including the input. It closes the staging file before publishing by hard link on the same filesystem. A write or publication failure leaves the input and pending edits available for a retry. The [bytes variant](../../include/doclang.hpp#L2593) returns the whole output in memory.

```cpp
#include <doclang.hpp>

int main() {
    doclang::DoclangXDocument doc;
    doc.read("original.dclx");
    doc.set_heading_level("/doclang[1]/heading[1]", 2);
    doc.write_updated("cpp-copy.dclx", {.verify = true});
}
```

**API links** · [`DoclangXDocument::read`](../../include/doclang.hpp#L2589), [`DoclangXDocument`](../../include/doclang.hpp#L2584), [`UpdateOptions`](../../include/doclang.hpp#L2454), [`DoclangDocument::set_heading_level`](../../include/doclang.hpp#L1468), [`DoclangXDocument::write_updated_bytes`](../../include/doclang.hpp#L2593)

The [writer](../../src/doclang/io/writer.h) copies untouched compressed records in source order. It preserves metadata, unknown parts and the archive comment. The default skips CRC verification of untouched data. Enable `verify` as shown to read and check all copied members. Keep the file-backed input unchanged while the document is open. Use the mutable document on one thread at a time.

The [archive validator](../../src/doclang/dclx_queries.h) reports unreferenced extensions through [`DclxReport::warnings`](../../include/doclang.hpp#L2484). These warnings do not make the archive invalid.

## Apply and undo a batch

Set the heading level, the picture description and its label in one revision. Paths refer to the input document. Use absolute indexed paths such as `/doclang[1]/picture[1]`. The canonical path converter also accepts `/d:doclang/d:picture[1]` and checks every step.

```cpp
#include <doclang.hpp>
#include <cassert>
using namespace doclang;

int main() {
    const char *xml = "<doclang><heading>Hi</heading><picture/></doclang>";
    DoclangDocument doc(xml);
    const char *h = "/doclang[1]/heading[1]";
    auto p = canonical_path("/d:doclang/d:picture[1]");
    assert(doc.heading_level(h) == 1 && !doc.element_head(h).has_level);
    auto report = doc.apply_edits({
        Edit::heading_level(h, 2), Edit::description(p, "A & B"), Edit::label(p, "photo")
    }, {.expected_revision = doc.revision(), .keep_inverse = true});
    assert(doc.description(p) == "A & B" && doc.label(p) == "photo");
    assert(!report.changes.at(0).before);
    doc.undo(report);
    assert(doc.xml() == xml);
}
```

The [head parser](../../src/doclang/reading.h) stops at the body or first cell, list or turn marker. A cell's description stays with the cell. An absent heading level reads as 1 on a heading or a field heading in a field region. Check `has_level` for explicit presence. An omitted label defaults to `undefined` and an omitted layer to `body`. The source URI retains its original IRI. Resolving an archive part is a separate operation.

Pass `std::nullopt` to clear a description or label. An empty string sets an explicit value. A label can use an application-specific vocabulary and leaves picture classification, chart data and source untouched. A description follows the captions. Literal content protects whitespace when needed.

The [edit planner](../../src/doclang/properties.h) preserves the UTF-8 bytes outside the affected ranges, including whitespace, comments, prefixes and quoting. Use `.exact = false` to opt into full UTF-8 reserialization. The operation rejects duplicate writes, invalid hosts, values, overlaps and stale revisions before committing. A failed or unchanged batch keeps existing cursors live. A change invalidates them once.

The report lists changed properties in request order, canonical paths, prior and new strings (decimal for levels), both revisions and the two DCLX review flags. Capturing an inverse costs an extra copy of the original XML. Undo requires the same document at the exact resulting revision and creates a new revision. Review attached tables and sidecars again before saving.

**API links** · [`DoclangDocument::element_head`](../../include/doclang.hpp#L1866), [`DoclangDocument::heading_level`](../../include/doclang.hpp#L1875), [`DoclangDocument::description`](../../include/doclang.hpp#L1884), [`DoclangDocument::label`](../../include/doclang.hpp#L1888), [`DoclangDocument::has_label`](../../include/doclang.hpp#L1892), [`DoclangDocument::source_uri`](../../include/doclang.hpp#L1896), [`DoclangDocument::thread_id`](../../include/doclang.hpp#L1904), [`DoclangDocument::content_layer`](../../include/doclang.hpp#L1900), [`DoclangDocument::set_label`](../../include/doclang.hpp#L2119), [`DoclangDocument::revision`](../../include/doclang.hpp#L1860), [`DoclangDocument::apply_edits`](../../include/doclang.hpp#L2125), [`DoclangDocument::undo`](../../include/doclang.hpp#L2175), [`canonical_path`](../../include/doclang.hpp#L669), [`DoclangDocument`](../../include/doclang.hpp#L1390), [`DoclangDocument::xml`](../../include/doclang.hpp#L1569), [`Edit::heading_level`](../../include/doclang.hpp#L630), [`Edit::description`](../../include/doclang.hpp#L634), [`Edit::label`](../../include/doclang.hpp#L638), [`EditOptions`](../../include/doclang.hpp#L642), [`EditReport`](../../include/doclang.hpp#L654), [`ElementHead`](../../include/doclang.hpp#L601)

## Inspect threads and references

A [thread](../../spec.md#thread) joins fragments of one host type. An [xref](../../spec.md#xref) points to that thread. In this example, thread 8 has one text member and one incoming reference. The inventory reports definitions in numeric order across all pages of the current document. Each sidecar has its own ID space.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc(
        "<doclang version='0.12'><text><thread thread_id='8'/>A</text>"
        "<text><xref thread_id='8'/>See A</text></doclang>");
    auto ids = doc.thread_ids();
    auto info = doc.thread_info(ids.at(0));
    assert(info.host == "text" && info.members.size() == 1);
    assert(info.incoming.at(0).xpath == "/doclang[1]/text[2]");
}
```

IDs are decimal strings so large XML integers round-trip. You can also call `thread_info(8)`. Each snapshot includes the first and last member pages and a diagnostic string.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1385) · [`DoclangDocument.thread_ids`](../../include/doclang.hpp#L1462) · [`DoclangDocument.thread_info`](../../include/doclang.hpp#L1463) · [`ThreadInfo`](../../include/doclang.hpp#L1233) · [`ThreadTarget`](../../include/doclang.hpp#L1220)

## Edit thread membership

A and B already share thread 8. Connecting C reuses 8 and changes only C. With no existing thread, the editor takes the lowest unused positive ID across the document. Members must have the same host type. Pass a virtual target for a list item, table cell or transcript turn.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc("<doclang version='0.12'><text><thread thread_id='8'/>A</text><text><thread thread_id='8'/>B</text><text>C</text></doclang>");
    auto edit = doc.connect({"/doclang[1]/text[1]", "/doclang[1]/text[2]",
                             "/doclang[1]/text[3]"}, std::nullopt, {.keep_inverse = true});
    assert(edit.conflict.empty() && edit.thread_id == "8");
    doc.undo(edit);
}
```

The report identifies the affected IDs and changed revision. Repeating the connection is a no-op. Selecting multiple threads returns a conflict with all members and incoming xrefs. Choose a selected ID as `merge_into` to move **whole threads**, including unselected members and their incoming references. Clearing or deleting the last definition of a referenced thread returns a conflict. Clear or retarget those xrefs first. Setting an xref never replaces an href.

Use `expected_revision` to reject stale requests and `preview` to inspect the result without publishing it. Exact edits preserve surrounding UTF-8 bytes. Other encodings require explicit reserialization. The XML validator must accept the result, including the decimal precision of new IDs. Only a committed change can have an inverse.

Use `.exact = false` to allow reserialization. To change one member only, use `set_thread_id(path, id)` or `clear_thread(path)`.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1385) · [`DoclangDocument.set_thread_id`](../../include/doclang.hpp#L1440) · [`DoclangDocument.clear_thread`](../../include/doclang.hpp#L1444) · [`DoclangDocument.connect`](../../include/doclang.hpp#L1456) · [`DoclangDocument.rename_thread`](../../include/doclang.hpp#L1450) · [`DoclangDocument.delete_thread`](../../include/doclang.hpp#L1454) · [`DoclangDocument.set_xref`](../../include/doclang.hpp#L1445) · [`DoclangDocument.clear_xref`](../../include/doclang.hpp#L1449) · [`StructureOptions`](../../include/doclang.hpp#L1240) · [`StructureEdit`](../../include/doclang.hpp#L1263) · [`DoclangDocument.undo`](../../include/doclang.hpp#L1461)

### Follow an edit through DCLX

Call the same methods on `DoclangXDocument`. [`StructureEdit.translate`](../../include/doclang.hpp#L1360) maps an original target to the result and returns `std::nullopt` for a removed target. Inspect `edit.affected_parts()` for the archive parts that changed.

The [archive transaction](../../src/doclang/structure/archive.h) maps reviewed property and instance rows and curated TOC links by node identity. A path can still resolve after an edit and point at a different sibling. The transaction keeps labels, offsets and hashes, and rejects a stale, unresolvable or removed target before changing the archive. It leaves unrelated summaries, concepts, references, explicit entities and relations for review. Save only after checking both [review flags](#save-after-edits). Undo also checks whether a captured table or TOC changed independently.

## Group a range of blocks

Select the first and last **complete sibling blocks** in reading order. The range includes both endpoints and every block between them. Here A, the picture and B form one logical group. C stays outside. The page break stays at the root, so the two physical groups share a fresh thread ID.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc("<doclang version='0.12'><text>A</text><picture/><page_break/><text>B</text><text>C</text></doclang>");
    auto edit = doc.group_range("/doclang[1]/text[1]", "/doclang[1]/text[2]");
    auto groups = edit.group_paths();
    assert(groups.size() == 2 && edit.thread_id == "1");
    auto release = doc.ungroup(groups.front(), true);
    assert(release.changed);
}
```

Use the same path twice to wrap one block. A range on a single page creates a plain group. Inside a list item, cell or transcript turn, both endpoints must be complete blocks in that same item. Reversed ranges, different parents, raw text and partial inline selections are rejected. Preserve the returned paths or translate earlier paths before making another edit.

Ordinary ungrouping only removes a plain wrapper. The example explicitly releases all page fragments together. A reference to that thread, an extra head property, attributes or namespace declarations can prevent removal. Omit the second argument for a plain group.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1385) · [`DoclangDocument.group_range`](../../include/doclang.hpp#L1434) · [`StructureEdit.group_paths`](../../include/doclang.hpp#L1274) · [`DoclangDocument.ungroup`](../../include/doclang.hpp#L1436)

## Inspect section hierarchy

Flat and nested describe **section headings only**. The [SDK outline](../../src/doclang/structure/sections.h) uses the [heading level](../../spec.md#heading), which defaults to 1, to find the nearest preceding section at a lower level. Here Sampling has level 3 and depth 2. Its direct XML parent is Methods.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc("<doclang version='0.12'><heading>Methods<text>Intro</text><heading level='3'>Sampling</heading></heading></doclang>");
    auto info = doc.structure();
    assert(!doc.is_flat() && doc.is_nested());
    const auto& child = info.sections.at(1);
    assert(child.level == 3 && child.depth == 2);
    assert(child.explicit_parent_xpath == info.sections.front().xpath);
}
```

Read `parent_xpath` for the logical parent and `explicit_parent_xpath` for the direct enclosing section. An empty path means there is no such parent. `implicit_reason` records a `page`, `surface`, `group` or `layer` boundary. A conflicting XML parent or ambiguous mixed title produces a `diagnostic`. Use the two predicates to avoid exporting paths. A document with no representable subsection links can be both flat and nested. Partly nested XML can be neither.

The [title reader](../../src/doclang/reading.h) keeps inline formatting, literal content, linked phrases and inline formulas. It stops at the section body, so the first heading reads `Methods` and its paragraph reads `Intro`. The outline and TOC include true subsections by default. Lists, forms, tables, pictures, metadata and decorative layers do not define body sections.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1385) · [`DoclangDocument.structure`](../../include/doclang.hpp#L1427) · [`DoclangDocument.is_flat`](../../include/doclang.hpp#L1428) · [`DoclangDocument.is_nested`](../../include/doclang.hpp#L1429) · [`DocumentStructure`](../../include/doclang.hpp#L1377) · [`SectionLink`](../../include/doclang.hpp#L1371)

## Convert flat and nested sections

Use `set_nested` to make each representable subsection a direct child of its parent. Use `set_flat` to express that same hierarchy through levels and reading order. Both operations move complete section blocks. They preserve heading levels, preambles, groups, forms, nested lists, pictures and tables. They create no threads.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc("<doclang version='0.12'><heading>Methods</heading><text>Intro</text><heading level='3'>Sampling</heading><heading>Results</heading></doclang>");
    auto edit = doc.set_nested();
    auto path = edit.translate("/doclang[1]/heading[2]");
    assert(path == "/doclang[1]/heading[1]/heading[1]");
    auto flat = doc.set_flat();
    assert(flat.changed && doc.is_flat());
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

Use `doc.set_nested({.strict = true})` for fully explicit parentage or `doc.set_nested({.repair = true})` for deliberate repair.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1385) · [`DoclangDocument.set_nested`](../../include/doclang.hpp#L1431) · [`DoclangDocument.set_flat`](../../include/doclang.hpp#L1430) · [`DoclangDocument.is_flat`](../../include/doclang.hpp#L1428) · [`StructureOptions`](../../include/doclang.hpp#L1240) · [`StructureEdit.translate`](../../include/doclang.hpp#L1280) · [`DoclangDocument.undo`](../../include/doclang.hpp#L1461)

## Read a semantic index

Use an index for repeated queries on a single revision of the main XML. For a single pass, iterate directly on the document. Both share the [semantic reader](../../src/doclang/index_source.h) and [query implementation](../../src/doclang/index.h). The SDK creates no archive part.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangDocument doc("<doclang><heading>A <bold>word</bold></heading>"
                                 "<page_break/><text>Next</text></doclang>");
    auto index = doc.document_index();
    auto heading = index.at("/doclang[1]/heading[1]");
    if (!index.span_matches(heading.xpath, 2, 6, "word")) return 1;
    std::cout << index.headings().front().label << " at " << heading.runs.at(1).start << '\n';
    auto on_page = index.iter_elements({.kind = "component", .page = 2});
    while (auto item = on_page.next()) std::cout << item->xpath << ' ' << item->text << '\n';
    auto cursor = doc.iter_elements({.kind = "component", .limit = 1});
    while (cursor.next()) {}
    if (cursor.status().traversal_truncated) cursor.resume(10);
    return cursor.next().value().text == "Next" ? 0 : 1;
}
```

### Read a complete virtual item

Pass the delimiter XPath to [`DocumentIndex::item_text`](../../include/doclang.hpp#L841) for the full reading of one list item, table cell or transcript turn. Inline formulas appear in reading order. The [reader](../../src/doclang/reading.h) skips the element head and list marker, even with whitespace or comments around the marker. An empty item yields an empty string. A canonical path without a virtual item throws `OutOfRange`.

The [whitespace rules](../../spec.md#content-encoding-and-whitespace-handling) apply separately to each block. Within one item the SDK joins the blocks without a separator. In the [shared example](../../tests/conformance/structured.dclg), `<text>North</text> <text>Sea</text>` reads as `NorthSea`. The table view joins nonempty component readings with a newline, yielding `North\nSea`. Component paths remain available. Within one virtual text block, `<bold>A</bold> <italic>B</italic>` reads as `A B`. Literal `<content>` retains its whitespace. A formula or code element can be inline with raw text or formatting, or form an independent block on its own.

```cpp
#include <doclang.hpp>
#include <cassert>

int main() {
    doclang::DoclangDocument doc(
        "<doclang version='0.12'><list><ldiv> <marker>1.</marker> </ldiv>"
        "See <formula>x<superscript>2</superscript></formula> now</list></doclang>");
    auto index = doc.document_index();
    const auto path = "/doclang[1]/list[1]/ldiv[1]";
    assert(index.item_text(path) == "See x2 now");
    assert(index.at(path, true).text == "See now");
    assert(index.at("/doclang[1]/list[1]/formula[1]").text == "x2");
}
```

Use `See x2 now` for display. For annotations, the offsets for `now` are still `[4, 7)` in `See now`. The formula has its own path and offsets in `x2`. Both readings belong to the same snapshot and stay available after a document edit.

**Reading and positions**

* The physical XML element and its implied cell, list item or turn are distinct records. On a delimiter path, pass true as the second argument of `at` for the implied record. Its one-based ordinal is local to the host. Both records have the same real XPath. The virtual byte range includes the delimiter and stops before the next delimiter or the closing host tag.
* `parent_xpath` follows XML containment. `container_xpath` identifies the surrounding semantic block and `container_virtual` distinguishes an implied parent. The nearest enclosing surface has its own path. Use `within` for an inclusive XML subtree and `container` for direct semantic containment.
* Text describes the block's own reading. Containers expose children separately. Caption paths, descriptions and labels belong to the leading head. Locations are raw coordinate values with one resolution per coordinate. The bounding box is a derived envelope. Pages start at 1.
* Each run names its owner by XPath. Offsets are zero-based, half-open Unicode code-point intervals in the reading. A collapsed separator belongs to its first contributor. Check imported spans only when their producer uses this convention. Raw byte ranges refer to UTF-8 XML on the indexed revision. Unavailable ranges are reported in diagnostics.

**Lifetime and budgets**

The document caches a compact position map for traversal and a separate immutable snapshot for repeated queries. A committed XML change or reload invalidates the live cursor and cache. Old snapshots remain readable with their document ID and revision. Archive-only changes leave the XML revision alone. Keep mutable handles on one writer and serialize access through aliases.

An index request fails if it exceeds the element or byte budget. Defaults are 2,000,000 records and 1 GiB of accounted positions and record data. The byte count excludes the loaded DOM, allocator overhead and binding copies. A direct iterator keeps the position map, ancestor stack, current reading and at most one pending match. By default it returns every matching record in source order. Limit records with `limit` and clip text with `max_text_chars`. Clipping preserves the original length. Resume after a traversal pause or pass the zero-based `next_start` with the same filters on the same revision. The move-only cursor returns a copied value or an empty optional. The snapshot handle manages its lifetime. Use `IndexLimits` to lower a budget.

**Threads and headings**

Thread groups use host type and positive ID. Inspect ordered fragments, source paths, pages and virtual flags. Their derived text joins the individual readings with one newline, including empty readings. A reused ID across host types yields a diagnostic and separate groups. The [shared fixture](../../tests/conformance/index.dclg) shows a thread across two pages.

The [heading view](../../src/doclang/navigation.h) returns labels, levels, hierarchy depth, page, targets and parent paths without modifying the archive. A body heading’s parent is the nearest preceding body heading with a lower level. [Embedded headings](#include-embedded-headings) are optional leaves. It skips furniture, background elements and scoped field headings unless requested. These optional entries leave the section hierarchy unchanged. Optional table and picture caption entries attach to the current heading and leave the hierarchy unchanged. The TOC builder uses this same policy. The SDK recognizes a direct `head/title` as extension metadata. This convention appears in [informative Annex D](../../spec.md#metadata). A title is optional.

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1390), [`DoclangDocument::document_index`](../../include/doclang.hpp#L1833), [`DoclangDocument::iter_elements`](../../include/doclang.hpp#L1849), [`DoclangDocument::headings`](../../include/doclang.hpp#L1856), [`DocumentIndex::at`](../../include/doclang.hpp#L1037), [`DocumentIndex::iter_elements`](../../include/doclang.hpp#L1052), [`DocumentIndex::span_matches`](../../include/doclang.hpp#L1043), [`DocumentIndex::headings`](../../include/doclang.hpp#L1059), [`DocumentIndex::thread_at`](../../include/doclang.hpp#L1202), [`DocumentIndex::threads`](../../include/doclang.hpp#L1208), [`DocumentIndex::info`](../../include/doclang.hpp#L1012), [`DocumentIndex::diagnostics`](../../include/doclang.hpp#L1018), [`ElementCursor::resume`](../../include/doclang.hpp#L1005), [`ElementCursor::status`](../../include/doclang.hpp#L992), [`ElementCursor::next`](../../include/doclang.hpp#L982), [`Element`](../../include/doclang.hpp#L695), [`TextRun`](../../include/doclang.hpp#L686), [`HeadingEntry`](../../include/doclang.hpp#L734), [`LogicalThread`](../../include/doclang.hpp#L754), [`Fragment`](../../include/doclang.hpp#L744), [`ElementStatus`](../../include/doclang.hpp#L718), [`IndexLimits`](../../include/doclang.hpp#L676), [`ElementFilter`](../../include/doclang.hpp#L712), [`HeadingOptions`](../../include/doclang.hpp#L729)

## Inspect tables and merged cells

The same [grid reader](../../src/doclang/index_table.h) handles a `table`, a table-like `index` and a chart picture's `tabular`. The chart data has no head of its own. This example looks up the right half of a merged cell.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    doclang::DoclangDocument doc(
        "<doclang><table><ched/>Q1<ched/>Q2<nl/>"
        "<fcel/><description>Total</description>42<lcel/><nl/></table></doclang>");
    auto grid = doc.document_index().table_at("/doclang[1]/table[1]");
    if (!grid.info().complete) return 1;
    for (const auto& c : grid.cells())
        std::cout << c.row << ' ' << c.column << ' ' << c.token << ' ' << c.text << '\n';
    auto anchor = grid.cell_at(1, 1);
    return grid.position_at(1, 1).token == "lcel" && anchor.column_span == 2 &&
        anchor.element.head.description == "Total" && grid.headers_at(1, 1).size() == 2 ? 0 : 1;
}
```

Rows and columns start at zero. Every OTSL cell token has an entry, including empty cells and covered positions. Use `position_at` for the original token and `cell_at` for its resolved anchor. Calling `cells()` copies all positions. Read a single position for a large grid when possible. A covered position has zero spans. Its anchor owns the full row and column spans. The token XPath stays physical. For a malformed grid, inspect diagnostics and individual positions. Ambiguous merges have no usable anchor.

The cell retains its virtual record with the original head, geometry and run offsets. The cell reading appends nonempty direct component readings to the virtual text with a newline between blocks. Component paths allow separate lookup of nested tables and pictures. For a structured cell, interpret character offsets on each original block.

Header candidates are an SDK convention. They stay within one fragment and follow source order. Candidates include earlier corner cells above and to the left, column headers above overlapping columns, row headers to the left of overlapping rows, and the latest preceding section marker. Resolve a covered position before selecting headers.

For a combined view, pass true as the second argument of `table_at`. It stacks nonempty, rectangular fragments of the same host type and thread on strictly increasing pages, with matching column counts. Repeated headers stay in place. Ambiguous split cells, invalid merges or conflicting thread types prevent combination. Each position keeps the fragment XPath, page and local coordinates. See the [two-page fixture](../../tests/conformance/tables.dclg).

**API links** · [`DoclangDocument`](../../include/doclang.hpp#L1390), [`DoclangDocument::document_index`](../../include/doclang.hpp#L1833), [`TableView::cells`](../../include/doclang.hpp#L1144), [`TableView::cell_at`](../../include/doclang.hpp#L1165), [`TableView::position_at`](../../include/doclang.hpp#L1161), [`TableView::headers_at`](../../include/doclang.hpp#L1169), [`TableView::info`](../../include/doclang.hpp#L1078), [`TableView::fragments`](../../include/doclang.hpp#L1095), [`TableView::diagnostics`](../../include/doclang.hpp#L1083), [`DocumentIndex::table_at`](../../include/doclang.hpp#L1063), [`Cell`](../../include/doclang.hpp#L786)

## Save after edits

A [main-document edit](../../src/doclang/dclx_model.h#L659) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Follow the [consistency rules](../../spec.md#consistency-with-the-main-document). Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```cpp
#include <doclang.hpp>

int main() {
    using namespace doclang;
    DoclangXDocument dclx("<doclang><text>First</text></doclang>");
    dclx.set(Role::summary, DoclangDocument("<doclang><text>First</text></doclang>"));
    dclx.append_child("/doclang[1]", Text("Second"));
    if (dclx.sidecars_stale()) {
        dclx.set(Role::summary, DoclangDocument(
            "<doclang><text>First and second</text></doclang>"));
    }
    dclx.write("updated.dclx");
}
```

**API links** · [`DoclangXDocument::set`](../../include/doclang.hpp#L2628), [`DoclangDocument::append_child`](../../include/doclang.hpp#L1409), [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L2596), [`DoclangXDocument::write`](../../include/doclang.hpp#L2591)

Check [`DoclangXDocument::annotations_stale`](../../include/doclang.hpp#L2595), [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L2596) before saving. Set only the reviewed fields of [`WriteOptions`](../../include/doclang.hpp#L2449) and pass it to the writer. A blocked save throws [`StaleDclxDocument`](../../include/doclang.hpp#L79).

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/dclx_document.h#L64) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/dclx_document.h#L333). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`DoclangDocument::read_xml`](../../include/doclang.hpp#L1402) on the DCLX document. The [XML replacement path](../../src/doclang/dclx_document.h#L36) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh DCLX document when the source should also change.

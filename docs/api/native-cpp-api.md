# Native DocLang API for C++

[C](native-c-api.md) · [Rust](native-rust-api.md) · [Python](native-py-api.md) · [Build and installation](native.md)

Use a [`DoclangDocument`](../../include/doclang.hpp#L591) for a **DCLG** file, a single UTF-8 XML document. Use a [`DoclangXDocument`](../../include/doclang.hpp#L1266) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

[Create and edit XML](#create-and-edit-xml) · [Replace an element](#replace-an-element) · [Round-trip an archive](#round-trip-an-archive) · [Edit companion documents](#edit-companion-documents) · [Generate a TOC](#generate-a-table-of-contents) · [Edit annotation tables](#edit-annotation-tables) · [Query annotation tables](#query-annotation-tables) · [Save after edits](#save-after-edits)

## Run the examples

Save and run one program at a time. Use a writable scratch directory. The examples overwrite their sample output files. Two examples use the small [annotated fixture](../../tests/conformance/annotations.dclx) from this checkout. Copy it into the working directory as `annotations.dclx`.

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

**API links** · [`DoclangDocument::empty`](../../include/doclang.hpp#L621), [`Text`](../../include/doclang.hpp#L515), [`DoclangDocument::append_child`](../../include/doclang.hpp#L615), [`DoclangDocument::at`](../../include/doclang.hpp#L625), [`DoclangDocument::insert_after`](../../include/doclang.hpp#L618), [`DoclangDocument::erase`](../../include/doclang.hpp#L620), [`DoclangDocument::validate`](../../include/doclang.hpp#L611), [`ValidationReport::ok`](../../include/doclang.hpp#L412), [`ValidationReport::first_error`](../../include/doclang.hpp#L413), [`DoclangDocument::xml`](../../include/doclang.hpp#L609), [`DoclangDocument::DoclangDocument`](../../include/doclang.hpp#L596)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`DoclangDocument::read_xml`](../../include/doclang.hpp#L608), [`DoclangDocument::valid`](../../include/doclang.hpp#L622) |
| Prepend or insert before a sibling | [`DoclangDocument::prepend_child`](../../include/doclang.hpp#L616), [`DoclangDocument::insert_before`](../../include/doclang.hpp#L617) |
| Traverse items or collect bounded node records | [`DoclangDocument::iterate_items`](../../include/doclang.hpp#L631), [`DoclangDocument::iter_nodes`](../../include/doclang.hpp#L633) |
| Build an XML fragment or heading | [`Node::from_xml`](../../include/doclang.hpp#L452), [`Heading`](../../include/doclang.hpp#L527) |
| Build a list and add an item | [`List`](../../include/doclang.hpp#L560), [`List::append_item_text`](../../include/doclang.hpp#L568) |
| Build a table and set a cell | [`Table`](../../include/doclang.hpp#L573), [`Table::set_cell`](../../include/doclang.hpp#L587) |
| Check a detached node locally or at an insertion site | [`Node::validate_local`](../../include/doclang.hpp#L463), [`Node::validate_in`](../../include/doclang.hpp#L465) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Use [`DoclangDocument::DoclangDocument(xml)`](../../include/doclang.hpp#L652) for in-memory XML. The [`DoclangXDocument::DoclangXDocument(xml)`](../../include/doclang.hpp#L1272) overload initializes the main XML from the same string format.

## Replace an element

Use [`DoclangDocument::at`](../../include/doclang.hpp#L625) to read a string. For editing, `node_at` returns a detached copy of the element and its children. This example changes the heading level, checks the proposed replacement against a copy of the document, then updates the body text. The validation step is optional. Each `replace` copies the edited node into the original position.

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

**API links** · [`DoclangDocument::node_at`](../../include/doclang.hpp#L929), [`Node::validate_in`](../../include/doclang.hpp#L1130), [`InsertionSite::replace`](../../include/doclang.hpp#L1060), [`ValidationReport::ok`](../../include/doclang.hpp#L1032), [`ValidationReport::first_error`](../../include/doclang.hpp#L1036), [`DoclangDocument::replace`](../../include/doclang.hpp#L935), [`Node::set_text`](../../include/doclang.hpp#L881), [`DoclangDocument::xml`](../../include/doclang.hpp#L713), [`DoclangDocument::DoclangDocument`](../../include/doclang.hpp#L652), [`Node::set_attribute`](../../include/doclang.hpp#L873)

The heading now has `level="2"` and the text serializes as `Costs &amp; savings`. `set_text` preserves attributes and head metadata such as labels and locations. It replaces all direct text and CDATA. If the body contains inline markup or structural children, it rejects the edit. You can still change an attribute on the parent or edit an individual child element by its own XPath.

Select a non-root element such as `/doclang[1]/text[1]`. The document root and `text()[1]` character runs are invalid targets. Use the returned XPath if the tag changes. For example, replacing the heading above with a text element gives it `/doclang[1]/text[1]` and moves the original paragraph to `text[2]`. A successful edit invalidates open cursors. A failed replacement leaves the document and its review flags intact.

**DCLX review** · Call the same methods on a DCLX document. Check [`DoclangXDocument::annotations_stale`](../../include/doclang.hpp#L1411) and [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L1415). To rebuild the TOC with headings only, call [`DoclangXDocument::create_toc`](../../include/doclang.hpp#L1513) with `(false, false, true)`. Even when the path stays the same, check instance offsets and the TOC’s text and levels. Saving is blocked by default until you review populated annotation tables and companion documents. Rebuilding the TOC only refreshes that sidecar. See [Save after edits](#save-after-edits).

## Round-trip an archive

[`DoclangXDocument`](../../include/doclang.hpp#L1266) inherits the XML editing operations from [`DoclangDocument`](../../include/doclang.hpp#L591). Constructing it from a document [copies the XML](../../include/doclang.hpp#L1383). Apply later edits to the DCLX document itself.

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the DCLX writer for ZIP output, even when the document came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    DoclangXDocument dclx(DoclangDocument::empty());
    dclx.append_child("/doclang[1]", Text("Body"));
    dclx.set_source("Body", "text/plain");
    dclx.set_part_text("assets/note.txt", "Reviewed", "text/plain");
    dclx.write("note.dclx");

    DoclangXDocument copy;
    copy.read("note.dclx");
    if (auto source = copy.get_source())
        std::cout << source->second << ' ' << source->first.size() << '\n';
    std::cout << copy.get_part_text("assets/note.txt").value_or("") << '\n';
    copy.append_child("/doclang[1]", Text("Postscript"));
    DoclangXDocument restored;
    restored.read_bytes(copy.write_bytes());
    std::cout << restored.xml() << '\n';
    return restored.validate_dclx().ok() ? 0 : 1;
}
```

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L1273), [`DoclangXDocument::set_source`](../../include/doclang.hpp#L1289), [`DoclangXDocument::set_part_text`](../../include/doclang.hpp#L1299), [`DoclangXDocument::write`](../../include/doclang.hpp#L1278), [`DoclangXDocument::read`](../../include/doclang.hpp#L1276), [`DoclangXDocument::get_source`](../../include/doclang.hpp#L1288), [`DoclangXDocument::get_part_text`](../../include/doclang.hpp#L1296), [`DoclangDocument::append_child`](../../include/doclang.hpp#L615), [`DoclangXDocument::read_bytes`](../../include/doclang.hpp#L1277), [`DoclangXDocument::write_bytes`](../../include/doclang.hpp#L1279), [`DoclangXDocument::validate_dclx`](../../include/doclang.hpp#L1308), [`DclxReport::ok`](../../include/doclang.hpp#L1170)

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`DoclangXDocument::archive_paths`](../../include/doclang.hpp#L1293), [`DoclangXDocument::annotation_paths`](../../include/doclang.hpp#L1294) |
| Check for source bytes, replace them or remove them | [`DoclangXDocument::has_source`](../../include/doclang.hpp#L1287), [`DoclangXDocument::set_source`](../../include/doclang.hpp#L1289), [`DoclangXDocument::clear_source`](../../include/doclang.hpp#L1290) |
| Read, replace and remove a binary attachment | [`DoclangXDocument::get_part_bytes`](../../include/doclang.hpp#L1295), [`DoclangXDocument::set_part_bytes`](../../include/doclang.hpp#L1297), [`DoclangXDocument::remove_part`](../../include/doclang.hpp#L1300) |
| Set archive read limits | [`ArchiveLimits`](../../include/doclang.hpp#L1144), [`DoclangXDocument::read`](../../include/doclang.hpp#L1276) |
| Inspect counts and role presence | [`DoclangXDocument::overview`](../../include/doclang.hpp#L1312), [`DclxOverview`](../../include/doclang.hpp#L1178) |
| Inspect DCLX issues | [`DoclangXDocument::validate_dclx`](../../include/doclang.hpp#L1308), [`DclxReport`](../../include/doclang.hpp#L1168) |

Use relative ZIP paths such as `assets/note.txt` with a content type. The [reserved parts](../../src/doclang/dclx_document.h#L318) are `document.xml`, `[Content_Types].xml`, `_rels/.rels`, `source/document`, `source/mimetype` and everything under `annotations/`. Use the source and role APIs for those managed values. The archive listing describes loaded parts. The annotation listing is a catalog of supported names, including absent parts.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check DCLX diagnostics for missing resources and invalid metadata separately from XML validation. Each DCLX issue gives a code, path and message.

Missing source bytes or custom parts yield an empty optional. [`DclxReport::ok`](../../include/doclang.hpp#L1170) tests whether the issue list is empty. Inspect the returned [`DclxIssue`](../../include/doclang.hpp#L1164) records to identify failing parts.

The [file reader](../../src/doclang/io/reader.h#L55) selects the format by extension. To convert a plain file, read `note.dclg` into an empty DCLX document and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded document directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L37) with empty namespaces allowed. A failed replacement leaves the previous role in place. A missing role yields `std::nullopt`. Invalid content raises an exception.

Each role holds one DCLG document. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L65).

| Role | File | Content |
| --- | --- | --- |
| [`Role::summary`](../../include/doclang.hpp#L1159) | [`summary.dclg`](../../src/doclang/annotations.h#L30) | A summary of the main document, for example a `text` paragraph. |
| [`Role::table_of_contents`](../../include/doclang.hpp#L1160) | [`toc.dclg`](../../src/doclang/annotations.h#L31) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`Role::concepts`](../../include/doclang.hpp#L1161) | [`concepts.dclg`](../../src/doclang/annotations.h#L32) | A concept outline, for example a heading for each term. |
| [`Role::references`](../../include/doclang.hpp#L1162) | [`references.dclg`](../../src/doclang/annotations.h#L29) | Bibliographic entries as DCLG. The legacy BibTeX sidecars are rejected. |

The TOC fragment below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L95) resolves it against the main XML when you attach the TOC and when you write the archive.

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

**API links** · [`Role`](../../include/doclang.hpp#L1157), [`DoclangXDocument::set`](../../include/doclang.hpp#L1305), [`DoclangXDocument::get`](../../include/doclang.hpp#L1306), [`DoclangDocument::append_child`](../../include/doclang.hpp#L615), [`DoclangXDocument::clear`](../../include/doclang.hpp#L1307), [`DoclangXDocument::write`](../../include/doclang.hpp#L1278)

### Generate a table of contents

Build the TOC from the main document in memory. Saving the DCLX writes `annotations/toc.dclg`. The [generator](../../src/doclang/toc.h) visits `head/title` and body headings in document order, including headings inside groups. It keeps heading levels and uses plain text for each label, including text inside inline formatting. Every entry is a [heading with an encoded XPath link](../../spec.md#table-of-contents) to its original element. A document without matches gets an empty TOC. Regenerating it leaves other sidecars and annotation tables unchanged.

By default, tables and pictures are omitted. Enable either option to include captioned items. Multiple captions on one item form one entry, linked to the item itself. Uncaptioned items are skipped. The example writes two entries, `Report` and `Sales`, to `report.dclx`.

The arguments are `with_tables`, `with_pictures` and `force`, all defaulting to `false`. A return value of `false` means the existing TOC was kept. Pass `true` for `force` to rebuild after edits.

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

**API links** · [`DoclangXDocument::DoclangXDocument`](../../include/doclang.hpp#L1379), [`DoclangXDocument::create_toc`](../../include/doclang.hpp#L1513), [`DoclangXDocument::get`](../../include/doclang.hpp#L1526), [`DoclangXDocument::write`](../../include/doclang.hpp#L1395), [`DoclangDocument::xml`](../../include/doclang.hpp#L713), [`Role::table_of_contents`](../../include/doclang.hpp#L1160)

## Edit annotation tables

Each table supports full replacement and individual row edits. Each operation copies its input. Editing a query result changes your local copy until you pass it back to the document.

| Table | Create or replace all rows | Append | Replace one row | Delete one row |
| --- | --- | --- | --- | --- |
| Properties | [`DoclangXDocument::set_properties`](../../include/doclang.hpp#L1324) | [`DoclangXDocument::append_property`](../../include/doclang.hpp#L1325) | [`DoclangXDocument::update_property`](../../include/doclang.hpp#L1326) | [`DoclangXDocument::delete_property`](../../include/doclang.hpp#L1327) |
| Instances | [`DoclangXDocument::set_instances`](../../include/doclang.hpp#L1328) | [`DoclangXDocument::append_instance`](../../include/doclang.hpp#L1329) | [`DoclangXDocument::update_instance`](../../include/doclang.hpp#L1330) | [`DoclangXDocument::delete_instance`](../../include/doclang.hpp#L1331) |
| Entities | [`DoclangXDocument::set_entities`](../../include/doclang.hpp#L1332) | [`DoclangXDocument::append_entity`](../../include/doclang.hpp#L1333) | [`DoclangXDocument::update_entity`](../../include/doclang.hpp#L1334) | [`DoclangXDocument::delete_entity`](../../include/doclang.hpp#L1335) |
| Relations | [`DoclangXDocument::set_relations`](../../include/doclang.hpp#L1336) | [`DoclangXDocument::append_relation`](../../include/doclang.hpp#L1337) | [`DoclangXDocument::update_relation`](../../include/doclang.hpp#L1338) | [`DoclangXDocument::delete_relation`](../../include/doclang.hpp#L1339) |

Pass a record by const reference for append or update. A setter accepts a vector of the corresponding records. Pass `{}` to clear the table. A bad index throws `OutOfRange`.

Use zero-based indexes from the **full table**. Filtered results have their own indexes. Deletion shifts later rows down by one. When removing several rows, delete from the highest index down. A rejected bulk replacement leaves the original table intact. Text fields must be UTF-8 without embedded NULs, confidence scores must be finite and an instance must satisfy `char_i <= char_j`.

### Create a linked set of annotations

These examples use the [record fields below](#fields-and-filters). The instance covers `FeSe` at offsets `[0, 4)`. Its entity ID is `42` and its occurrence ID is `7`. The relation connects those two IDs. The IDs are illustrative. Choose and apply a consistent hash and offset convention in your producer. See the [annotation specification](../../spec.md#L3773).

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

Update related records together. Changing or deleting one row leaves other tables as supplied. When instances exist and the entity table is missing, the [writer can derive entities](../../src/doclang/io/writer.h#L78). Clearing the entity table explicitly or deleting its last row [preserves an empty table](../../src/doclang/dclx_model.h#L509), even across repeated saves.

### Refresh annotations after changing the XML

An XML edit can invalidate XPaths and character offsets. Review the full list for each affected table, correct it and use its whole-table setter. The [stale check](../../src/doclang/dclx_model.h#L517) tracks each nonempty table separately. Editing one row in a multi-row table leaves its previous review status in place. If you change an ID, update its references before saving. Companion documents have a [separate review step](#save-after-edits).

## Query annotation tables

Read [annotations.dclx](../../tests/conformance/annotations.dclx) to reproduce the example. Expect two properties, one instance, one entity and one relation. The fixture omits `entities.csv` so the [reader derives entities from instances](../../src/doclang/annotations.h#L540). An explicit entities table takes precedence.

The [DCLX writer](../../src/doclang/io/writer.h#L76) serializes the four tables, including headers for empty tables. It also writes attached DCLG companions and omits cleared roles. To check whether a table has rows, inspect the counts in the overview or use the reader for that table.

The [CSV reader](../../src/doclang/annotations.h#L347) expects the headers in their declared order, finite scores and unsigned decimal hashes. [Loading the archive](../../src/doclang/annotations.h#L458) reports malformed rows. The generic attachment setter rejects reserved annotation paths.

### Fields and filters

Each file lives under `annotations/`. Reads return independent snapshots. See the [CSV readers](../../src/doclang/annotations.h#L347) and [serialization code](../../src/doclang/annotations.h#L548).

| Table and readers | Returned fields | Accepted filters |
| --- | --- | --- |
| [`properties.csv`](../../src/doclang/annotations.h#L25)<br>[`DoclangXDocument::properties`](../../include/doclang.hpp#L1315) / [`DoclangXDocument::query_properties`](../../include/doclang.hpp#L1316) | [`PropertyRecord`](../../include/doclang.hpp#L1193)<br>`type`, `xpath`, `label`, `confidence` | [`PropertyFilter`](../../include/doclang.hpp#L1201)<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L26)<br>[`DoclangXDocument::instances`](../../include/doclang.hpp#L1317) / [`DoclangXDocument::query_instances`](../../include/doclang.hpp#L1318) | [`InstanceRecord`](../../include/doclang.hpp#L1208)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | [`InstanceFilter`](../../include/doclang.hpp#L1222)<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L27)<br>[`DoclangXDocument::entities`](../../include/doclang.hpp#L1319) / [`DoclangXDocument::query_entities`](../../include/doclang.hpp#L1320) | [`EntityRecord`](../../include/doclang.hpp#L1232)<br>`type`, `subtype`, `name`, `ehash`, `count` | [`EntityFilter`](../../include/doclang.hpp#L1241)<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L28)<br>[`DoclangXDocument::relations`](../../include/doclang.hpp#L1321) / [`DoclangXDocument::query_relations`](../../include/doclang.hpp#L1322) | [`RelationRecord`](../../include/doclang.hpp#L1249)<br>`name`, `conf`, `hash_i`, `hash_j` | [`RelationFilter`](../../include/doclang.hpp#L1257)<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/dclx_queries.h#L366) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance records an occurrence at `xpath` with offsets `char_i` and `char_j`. Its `ehash` groups occurrences of the same entity, while `ihash` identifies the occurrence. Match relation endpoints `hash_i` and `hash_j` to the corresponding identifiers supplied by the producer. Preserve all 64 bits when exporting hashes. The fixture links an entity to its occurrence.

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

**API links** · [`DoclangXDocument::read`](../../include/doclang.hpp#L1276), [`DoclangXDocument::overview`](../../include/doclang.hpp#L1312), [`DoclangDocument::at`](../../include/doclang.hpp#L625)

Each reader returns a `std::vector` of value records. The strings belong to the records. Keep the vector alive while you hold references to its elements.

Resolve a table text XPath to zero-based row and column with [`DoclangXDocument::table_coordinates`](../../include/doclang.hpp#L1314). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`DoclangXDocument::hash`](../../include/doclang.hpp#L1311). Use the stored hashes when joining records.

## Save after edits

A [main-document edit](../../src/doclang/dclx_model.h#L517) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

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

**API links** · [`DoclangXDocument::set`](../../include/doclang.hpp#L1305), [`DoclangDocument::append_child`](../../include/doclang.hpp#L615), [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L1281), [`DoclangXDocument::write`](../../include/doclang.hpp#L1278)

Check [`DoclangXDocument::annotations_stale`](../../include/doclang.hpp#L1280), [`DoclangXDocument::sidecars_stale`](../../include/doclang.hpp#L1281) before saving. Set only the reviewed fields of [`WriteOptions`](../../include/doclang.hpp#L1152) and pass it to the writer. A blocked save throws [`StaleDclxDocument`](../../include/doclang.hpp#L79).

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/dclx_document.h#L63) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/dclx_document.h#L300). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`DoclangDocument::read_xml`](../../include/doclang.hpp#L608) on the DCLX document. The [XML replacement path](../../src/doclang/dclx_document.h#L36) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh DCLX document when the source should also change.

# Native DocLang API for C++

[C](native-c-api.md) · [Rust](native-rust-api.md) · [Python](native-py-api.md) · [Build and installation](native.md)

Use a [`Document`](../../include/doclang.hpp#L588) for a **DCLG** file, a single UTF-8 XML document. Use a [`Package`](../../include/doclang.hpp#L1239) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

[Create and edit XML](#create-and-edit-xml) · [Round-trip an archive](#round-trip-an-archive) · [Edit companion documents](#edit-companion-documents) · [Query annotation tables](#query-annotation-tables) · [Save after edits](#save-after-edits)

## Run the examples

Save and run one program at a time. Use a writable scratch directory. The examples overwrite their sample output files. The query example uses the small [annotated fixture](../../tests/conformance/annotations.dclx) from this checkout. Copy it into the working directory as `annotations.dclx`.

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
    auto doc = Document::empty();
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
    Document copy(xml.str());
    std::cout << copy.at("/doclang[1]/text[1]", "text") << '\n';
}
```

**API links** · [`Document::empty`](../../include/doclang.hpp#L617), [`Text`](../../include/doclang.hpp#L512), [`Document::append_child`](../../include/doclang.hpp#L612), [`Document::at`](../../include/doclang.hpp#L621), [`Document::insert_after`](../../include/doclang.hpp#L615), [`Document::erase`](../../include/doclang.hpp#L616), [`Document::validate`](../../include/doclang.hpp#L608), [`ValidationReport::ok`](../../include/doclang.hpp#L412), [`ValidationReport::first_error`](../../include/doclang.hpp#L413), [`Document::xml`](../../include/doclang.hpp#L606), [`Document::Document`](../../include/doclang.hpp#L593)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`Document::read_xml`](../../include/doclang.hpp#L605), [`Document::valid`](../../include/doclang.hpp#L618) |
| Prepend or insert before a sibling | [`Document::prepend_child`](../../include/doclang.hpp#L613), [`Document::insert_before`](../../include/doclang.hpp#L614) |
| Traverse items or collect bounded node records | [`Document::iterate_items`](../../include/doclang.hpp#L626), [`Document::iter_nodes`](../../include/doclang.hpp#L628) |
| Build an XML fragment or heading | [`Node::from_xml`](../../include/doclang.hpp#L450), [`Heading`](../../include/doclang.hpp#L524) |
| Build a list and add an item | [`List`](../../include/doclang.hpp#L557), [`List::append_item_text`](../../include/doclang.hpp#L565) |
| Build a table and set a cell | [`Table`](../../include/doclang.hpp#L570), [`Table::set_cell`](../../include/doclang.hpp#L584) |
| Check a detached node locally or at an insertion site | [`Node::validate_local`](../../include/doclang.hpp#L461), [`Node::validate_in`](../../include/doclang.hpp#L463) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Use [`Document::Document(xml)`](../../include/doclang.hpp#L647) for in-memory XML. The [`Package::Package(xml)`](../../include/doclang.hpp#L1245) overload initializes the main XML from the same string format.

## Round-trip an archive

[`Package`](../../include/doclang.hpp#L1239) inherits the XML editing operations from [`Document`](../../include/doclang.hpp#L588). Constructing it from a document [copies the XML](../../include/doclang.hpp#L1337). Apply later edits to the package itself.

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the package writer for ZIP output, even when the package came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    Package pkg(Document::empty());
    pkg.append_child("/doclang[1]", Text("Body"));
    pkg.set_source("Body", "text/plain");
    pkg.set_part_text("assets/note.txt", "Reviewed", "text/plain");
    pkg.write("note.dclx");

    Package copy;
    copy.read("note.dclx");
    if (auto source = copy.get_source())
        std::cout << source->second << ' ' << source->first.size() << '\n';
    std::cout << copy.get_part_text("assets/note.txt").value_or("") << '\n';
    copy.append_child("/doclang[1]", Text("Postscript"));
    Package restored;
    restored.read_bytes(copy.write_bytes());
    std::cout << restored.xml() << '\n';
    return restored.validate_package().ok() ? 0 : 1;
}
```

**API links** · [`Package::Package`](../../include/doclang.hpp#L1246), [`Package::set_source`](../../include/doclang.hpp#L1262), [`Package::set_part_text`](../../include/doclang.hpp#L1272), [`Package::write`](../../include/doclang.hpp#L1251), [`Package::read`](../../include/doclang.hpp#L1249), [`Package::get_source`](../../include/doclang.hpp#L1261), [`Package::get_part_text`](../../include/doclang.hpp#L1269), [`Document::append_child`](../../include/doclang.hpp#L612), [`Package::read_bytes`](../../include/doclang.hpp#L1250), [`Package::write_bytes`](../../include/doclang.hpp#L1252), [`Package::validate_package`](../../include/doclang.hpp#L1279), [`PackageReport::ok`](../../include/doclang.hpp#L1143)

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`Package::archive_paths`](../../include/doclang.hpp#L1266), [`Package::annotation_paths`](../../include/doclang.hpp#L1267) |
| Check for source bytes, replace them or remove them | [`Package::has_source`](../../include/doclang.hpp#L1260), [`Package::set_source`](../../include/doclang.hpp#L1262), [`Package::clear_source`](../../include/doclang.hpp#L1263) |
| Read, replace and remove a binary attachment | [`Package::get_part_bytes`](../../include/doclang.hpp#L1268), [`Package::set_part_bytes`](../../include/doclang.hpp#L1270), [`Package::remove_part`](../../include/doclang.hpp#L1273) |
| Set archive read limits | [`ArchiveLimits`](../../include/doclang.hpp#L1117), [`Package::read`](../../include/doclang.hpp#L1249) |
| Inspect counts and role presence | [`Package::overview`](../../include/doclang.hpp#L1283), [`PackageOverview`](../../include/doclang.hpp#L1151) |
| Inspect package issues | [`Package::validate_package`](../../include/doclang.hpp#L1279), [`PackageReport`](../../include/doclang.hpp#L1141) |

Use relative ZIP paths such as `assets/note.txt` with a content type. The [reserved parts](../../src/doclang/package_document.h#L369) are `document.xml`, `[Content_Types].xml`, `_rels/.rels`, `source/document`, `source/mimetype` and everything under `annotations/`. Use the source and role APIs for those managed values. The archive listing describes loaded parts. The annotation listing is a catalog of supported names, including absent parts.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check package diagnostics for missing resources and invalid metadata separately from XML validation. Each package issue gives a code, path and message.

Missing source bytes or custom parts yield an empty optional. [`PackageReport::ok`](../../include/doclang.hpp#L1143) tests whether the issue list is empty. Inspect the returned [`PackageIssue`](../../include/doclang.hpp#L1137) records to identify failing parts.

The [file reader](../../src/doclang/io/reader.h#L55) selects the format by extension. To convert a plain file, read `note.dclg` into an empty package and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded package directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L37) with empty namespaces allowed. A failed replacement leaves the previous role in place. A missing role yields `std::nullopt`. Invalid content raises an exception.

Each role holds one DCLG document. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L65).

| Role | File | Content |
| --- | --- | --- |
| [`Role::summary`](../../include/doclang.hpp#L1132) | [`summary.dclg`](../../src/doclang/annotations.h#L30) | A summary of the main document, for example a `text` paragraph. |
| [`Role::table_of_contents`](../../include/doclang.hpp#L1133) | [`toc.dclg`](../../src/doclang/annotations.h#L31) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`Role::concepts`](../../include/doclang.hpp#L1134) | [`concepts.dclg`](../../src/doclang/annotations.h#L32) | A concept outline, for example a heading for each term. |
| [`Role::references`](../../include/doclang.hpp#L1135) | [`references.dclg`](../../src/doclang/annotations.h#L29) | Bibliographic entries as DCLG. The legacy BibTeX sidecars are rejected. |

The TOC fragment below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L91) resolves it against the main XML when you attach the TOC and when you write the archive.

```cpp
#include <doclang.hpp>

int main() {
    using namespace doclang;
    Package pkg("<doclang><text>Body</text></doclang>");
    pkg.set(Role::summary, Document("<doclang><text>Draft</text></doclang>"));
    pkg.set(Role::table_of_contents, Document(
        R"(<doclang><heading><href uri="#%2Fdoclang%5B1%5D%2Ftext%5B1%5D"/>)"
        "Body</heading></doclang>"));
    pkg.set(Role::concepts, Document("<doclang><heading>Iron</heading></doclang>"));
    pkg.set(Role::references, Document("<doclang><text>Lab notebook</text></doclang>"));

    auto summary = pkg.get(Role::summary);
    if (!summary) return 1;
    summary->append_child("/doclang[1]", Text("Reviewed"));
    pkg.set(Role::summary, *summary);
    pkg.clear(Role::concepts);
    pkg.write("review.dclx");
}
```

**API links** · [`Role`](../../include/doclang.hpp#L1130), [`Package::set`](../../include/doclang.hpp#L1276), [`Package::get`](../../include/doclang.hpp#L1277), [`Document::append_child`](../../include/doclang.hpp#L612), [`Package::clear`](../../include/doclang.hpp#L1278), [`Package::write`](../../include/doclang.hpp#L1251)

## Query annotation tables

Read [annotations.dclx](../../tests/conformance/annotations.dclx) to reproduce the example. Expect two properties, one instance, one entity and one relation. The fixture omits `entities.csv` so the [reader derives entities from instances](../../src/doclang/annotations.h#L534). An explicit entities table takes precedence.

The [package writer](../../src/doclang/io/writer.h#L76) serializes the four tables, including headers for empty tables. It also writes attached DCLG companions and omits cleared roles. To check whether a table has rows, inspect the counts in the overview or use the reader for that table.

The [CSV reader](../../src/doclang/annotations.h#L343) expects the headers in their declared order, finite scores and unsigned decimal hashes. [Loading the package](../../src/doclang/annotations.h#L454) reports malformed rows. The generic attachment setter rejects reserved annotation paths.

### Fields and filters

Each filename below lives under `annotations/`. The tables support full reads and filtered snapshots. The native APIs expose these tables as read-only snapshots. To add, edit or delete rows, regenerate the CSV with your annotation producer and reopen the package. Preserve the column order and update dependent XPaths, offsets and hashes together. See the [CSV readers](../../src/doclang/annotations.h#L343) and [serialization code](../../src/doclang/annotations.h#L542).

| Table and readers | Returned fields | Accepted filters |
| --- | --- | --- |
| [`properties.csv`](../../src/doclang/annotations.h#L25)<br>[`Package::properties`](../../include/doclang.hpp#L1286) / [`Package::query_properties`](../../include/doclang.hpp#L1287) | [`PropertyRecord`](../../include/doclang.hpp#L1166)<br>`type`, `xpath`, `label`, `confidence` | [`PropertyFilter`](../../include/doclang.hpp#L1174)<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L26)<br>[`Package::instances`](../../include/doclang.hpp#L1288) / [`Package::query_instances`](../../include/doclang.hpp#L1289) | [`InstanceRecord`](../../include/doclang.hpp#L1181)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | [`InstanceFilter`](../../include/doclang.hpp#L1195)<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L27)<br>[`Package::entities`](../../include/doclang.hpp#L1290) / [`Package::query_entities`](../../include/doclang.hpp#L1291) | [`EntityRecord`](../../include/doclang.hpp#L1205)<br>`type`, `subtype`, `name`, `ehash`, `count` | [`EntityFilter`](../../include/doclang.hpp#L1214)<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L28)<br>[`Package::relations`](../../include/doclang.hpp#L1292) / [`Package::query_relations`](../../include/doclang.hpp#L1293) | [`RelationRecord`](../../include/doclang.hpp#L1222)<br>`name`, `conf`, `hash_i`, `hash_j` | [`RelationFilter`](../../include/doclang.hpp#L1230)<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/package_queries.h#L365) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance records an occurrence at `xpath` with offsets `char_i` and `char_j`. Its `ehash` groups occurrences of the same entity, while `ihash` identifies the occurrence. Match relation endpoints `hash_i` and `hash_j` to the corresponding identifiers supplied by the producer. Preserve all 64 bits when exporting hashes. The fixture links an entity to its occurrence.

### Follow an entity to its occurrences and relations

```cpp
#include <doclang.hpp>
#include <iostream>

int main() {
    using namespace doclang;
    Package pkg;
    pkg.read("annotations.dclx");
    std::cout << pkg.overview().instances << " occurrence(s)\n";
    PropertyFilter language{};
    language.type = "language";
    language.min_conf = 0.9f;
    for (const auto& prop : pkg.query_properties(language))
        std::cout << prop.label << ' ' << pkg.at(prop.xpath, "text") << '\n';
    EntityFilter terms{};
    terms.name_contains = "Fe";
    terms.min_count = 1;
    for (const auto& entity : pkg.query_entities(terms)) {
        InstanceFilter occurrences{};
        occurrences.entity_hash = entity.ehash;
        for (const auto& hit : pkg.query_instances(occurrences))
            std::cout << hit.original << ' ' << hit.char_i << ' ' << hit.char_j << '\n';
        RelationFilter edges{};
        edges.hash_i = entity.ehash;
        for (const auto& edge : pkg.query_relations(edges))
            std::cout << edge.name << ' ' << edge.hash_j << '\n';
    }
}
```

**API links** · [`Package::read`](../../include/doclang.hpp#L1249), [`Package::overview`](../../include/doclang.hpp#L1283), [`Document::at`](../../include/doclang.hpp#L621)

Each reader returns a `std::vector` of value records. The strings belong to the records. Keep the vector alive while you hold references to its elements.

Resolve a table text XPath to zero-based row and column with [`Package::table_coordinates`](../../include/doclang.hpp#L1285). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`Package::hash`](../../include/doclang.hpp#L1282). Use the stored hashes when joining records.

## Save after edits

A [main-document edit](../../src/doclang/package_document.h#L157) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```cpp
#include <doclang.hpp>

int main() {
    using namespace doclang;
    Package pkg("<doclang><text>First</text></doclang>");
    pkg.set(Role::summary, Document("<doclang><text>First</text></doclang>"));
    pkg.append_child("/doclang[1]", Text("Second"));
    if (pkg.sidecars_stale()) {
        pkg.set(Role::summary, Document(
            "<doclang><text>First and second</text></doclang>"));
    }
    pkg.write("updated.dclx");
}
```

**API links** · [`Package::set`](../../include/doclang.hpp#L1276), [`Document::append_child`](../../include/doclang.hpp#L612), [`Package::sidecars_stale`](../../include/doclang.hpp#L1254), [`Package::write`](../../include/doclang.hpp#L1251)

Check [`Package::annotations_stale`](../../include/doclang.hpp#L1253), [`Package::sidecars_stale`](../../include/doclang.hpp#L1254) before saving. Set only the reviewed fields of [`WriteOptions`](../../include/doclang.hpp#L1125) and pass it to the writer. A blocked save throws [`StalePackage`](../../include/doclang.hpp#L79).

`allow_stale_annotations` permits reuse of the CSV tables. `allow_stale_sidecars` permits reuse of the companion documents. Both default to false.

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/package_document.h#L127) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/package_document.h#L351). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`Document::read_xml`](../../include/doclang.hpp#L605) on the package. The [XML replacement path](../../src/doclang/package_document.h#L99) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh package when the source should also change.

# Native DocLang API for C

[C++](native-cpp-api.md) · [Rust](native-rust-api.md) · [Python](native-py-api.md) · [Build and installation](native.md)

Use a [`dclg_document`](../../include/doclang.h#L39) for a **DCLG** file, a single XML document. Use a [`dclx_document`](../../include/doclang.h#L621) for a **DCLX** archive when you need the main `document.xml` together with annotations, companion documents, the original source or attachments. Exporting just the XML drops the archive parts from the output.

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

Build the [native SDK](native.md#c20-sdk) and set `SDK` to its absolute installation prefix. With CMake, link `Doclang::c`. On Linux or macOS, save one program as `example.c` and run it with the matching headers and runtime.

```sh
export PKG_CONFIG_PATH="$SDK/lib/pkgconfig:$PKG_CONFIG_PATH"
cc -std=c99 example.c $(pkg-config --cflags --libs doclang) -Wl,-rpath,"$SDK/lib" -o example
./example
```

The [ABI contract](native.md#compatibility-and-ownership) uses the installed version constants. Each example's `TRY` macro jumps to cleanup on failure. Read [`dclg_last_error`](../../include/doclang.h#L45) before making another status call. A [`dclg_span`](../../include/doclang.h#L66) borrows a pointer and a byte count. The `S` macro below accepts string literals only. Use explicit lengths for dynamic input. Release each owned handle once, including outputs returned on successful calls before a later failure.

The [public handle declaration](../../include/doclang.h#L39) exposes an opaque pointer. The [private definition](../../src/capi/internal.h#L25) holds the C++ document, a reference count and an optional DCLX owner. Both document types use the same XML accessors and release function.

## Create and edit XML

Start with the current namespace and version. Append a text node and use the returned XPath to read it. Insert the revision **after** the original, then erase the original. The revision moves from `text[2]` to `text[1]`. Resolve paths again after structural edits.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclg_document *doc = NULL;
    dclg_node *draft = NULL;
    dclg_node *revision = NULL;
    dclg_buffer *path = NULL;
    dclg_buffer *value = NULL;
    dclg_buffer *next = NULL;
    dclg_report *report = NULL;
    dclg_buffer *xml = NULL;

    TRY(dclg_document_empty(&doc));
    TRY(dclg_text_create(S("Draft"), &draft));
    TRY(dclg_document_append_child(doc, S("/doclang[1]"), draft, &path));
    dclg_span first = {dclg_buffer_data(path), dclg_buffer_size(path)};
    TRY(dclg_document_at(doc, first, S("text"), &value));
    fwrite(dclg_buffer_data(value), 1, dclg_buffer_size(value), stdout);
    TRY(dclg_text_create(S("Revised"), &revision));
    TRY(dclg_document_insert_after(doc, first, revision, &next));
    TRY(dclg_document_erase(doc, first));

    TRY(dclg_document_validate(doc, 0, &report));
    dclg_report_view result;
    TRY(dclg_report_get(report, &result));
    if (!result.ok) {
        fwrite(result.first_error.data, 1, result.first_error.size, stderr);
        goto done;
    }
    TRY(dclg_document_xml(doc, &xml));
    size_t n = dclg_buffer_size(xml);
    FILE *file = fopen("note.dclg", "wb");
    if (!file) goto done;
    size_t written = fwrite(dclg_buffer_data(xml), 1, n, file);
    if (fclose(file) != 0 || written != n) goto done;
    rc = 0;
done:
    dclg_buffer_release(xml);
    dclg_report_release(report);
    dclg_buffer_release(next);
    dclg_buffer_release(value);
    dclg_buffer_release(path);
    dclg_node_release(revision);
    dclg_node_release(draft);
    dclg_document_release(doc);
    return rc;
}
```

| Operation | Declarations |
| --- | --- |
| Types and status | [`dclg_span`](../../include/doclang.h#L66), [`DCLG_OK`](../../include/doclang.h#L27), [`dclg_last_error`](../../include/doclang.h#L45), [`dclg_document`](../../include/doclang.h#L39), [`dclg_node`](../../include/doclang.h#L245), [`dclg_buffer`](../../include/doclang.h#L40) |
| Validation | [`dclg_report`](../../include/doclang.h#L563), [`dclg_document_validate`](../../include/doclang.h#L608), [`dclg_report_view`](../../include/doclang.h#L564), [`dclg_report_get`](../../include/doclang.h#L613) |
| XML and edits | [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_text_create`](../../include/doclang.h#L251), [`dclg_document_append_child`](../../include/doclang.h#L269), [`dclg_document_at`](../../include/doclang.h#L186), [`dclg_document_insert_after`](../../include/doclang.h#L280), [`dclg_document_erase`](../../include/doclang.h#L528), [`dclg_document_xml`](../../include/doclang.h#L60) |
| Read bytes | [`dclg_buffer_data`](../../include/doclang.h#L61), [`dclg_buffer_size`](../../include/doclang.h#L62) |
| Cleanup | [`dclg_buffer_release`](../../include/doclang.h#L63), [`dclg_report_release`](../../include/doclang.h#L618), [`dclg_node_release`](../../include/doclang.h#L248), [`dclg_document_release`](../../include/doclang.h#L52) |

The [`dclx_document_create`](../../include/doclang.h#L634), [`dclx_document_read`](../../include/doclang.h#L637) constructor allocates an unloaded handle. Use the empty-document factory above when you need a root immediately.

Use [`dclg_document_create`](../../include/doclang.h#L49) to allocate an unloaded XML handle for parsing. The empty-document factory above starts with a root element.

### Read XML from a file or a string

Run `./example note.dclg` to read the file from disk. With no argument, this program parses a built-in XML string. The returned XML buffer owns its bytes and remains usable after you release the input handle.

```c
#include <doclang.h>
#include <stdio.h>
#include <string.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(int argc, char **argv) {
    int rc = 1;
    dclx_document *doc = NULL;
    dclg_buffer *copy = NULL;

    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc));
    if (argc > 1) {
        dclg_span file = {argv[1], strlen(argv[1])};
        TRY(dclx_document_read(doc, file, NULL));
    } else {
        const char xml[] = "<doclang><text>Revised</text></doclang>";
        TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    }
    TRY(dclg_document_xml(doc, &copy));
    dclg_document_release(doc);
    doc = NULL;
    size_t n = dclg_buffer_size(copy);
    if (fwrite(dclg_buffer_data(copy), 1, n, stdout) != n) goto done;
    rc = 0;
done:
    dclg_buffer_release(copy);
    dclg_document_release(doc);
    return rc;
}
```

**API links** · [`dclx_document_create`](../../include/doclang.h#L634), [`dclx_document_read`](../../include/doclang.h#L637), [`DCLG_ABI_VERSION`](../../include/doclang.h#L24), [`DCLG_VERSION_MAJOR`](../../include/doclang_version.h.in#L4), [`DCLG_VERSION_MINOR`](../../include/doclang_version.h.in#L5), [`dclg_document_read_xml`](../../include/doclang.h#L55)

### More ways to build and inspect the tree

| Task | API |
| --- | --- |
| Load replacement XML and check the loaded state | [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_valid`](../../include/doclang.h#L182) |
| Prepend or insert before a sibling | [`dclg_document_prepend_child`](../../include/doclang.h#L272), [`dclg_document_insert_before`](../../include/doclang.h#L276) |
| Visit direct children without expanding lists | [`dclg_document_children`](../../include/doclang.h#L229) |
| Find an element’s page or iterate items on one page | [`dclg_document_page_number`](../../include/doclang.h#L208), [`dclg_document_items_on_page`](../../include/doclang.h#L232) |
| Inspect a document diagnostic after a lookup | [`dclg_document_last_error`](../../include/doclang.h#L185) |
| Retain a shared document handle | [`dclg_document_retain`](../../include/doclang.h#L51), [`dclg_document_release`](../../include/doclang.h#L52) |
| Read a cursor item or a bounded node record | [`dclg_item_get`](../../include/doclang.h#L236), [`dclg_nodes_size`](../../include/doclang.h#L241), [`dclg_nodes_get`](../../include/doclang.h#L242) |
| Traverse items or collect bounded node records | [`dclg_document_items`](../../include/doclang.h#L230), [`dclg_cursor_next`](../../include/doclang.h#L234), [`dclg_document_nodes`](../../include/doclang.h#L239) |
| Build an XML fragment or heading | [`dclg_node_from_xml`](../../include/doclang.h#L250), [`dclg_heading_create`](../../include/doclang.h#L253) |
| Build a list and add an item | [`dclg_list_create`](../../include/doclang.h#L258), [`dclg_list_append_item_text`](../../include/doclang.h#L536) |
| Build a table and set a cell | [`dclg_table_create`](../../include/doclang.h#L259), [`dclg_table_set_cell`](../../include/doclang.h#L551) |
| Check a detached node locally or at an insertion site | [`dclg_node_validate_local`](../../include/doclang.h#L610), [`dclg_node_validate_in`](../../include/doclang.h#L611) |

XPath positions start at one. List and table indexes start at zero. Build a detached node before inserting it. Insertion copies its content. Finish a live traversal before changing the tree, then open a new cursor. Use the loaded-state check after parsing and inspect the validation report for schema and Schematron errors.

Release the outputs of traversal with [`dclg_item_release`](../../include/doclang.h#L237), [`dclg_cursor_release`](../../include/doclang.h#L235), [`dclg_nodes_release`](../../include/doclang.h#L243). For individual validation issues use [`dclg_report_xsd`](../../include/doclang.h#L614), [`dclg_report_schematron`](../../include/doclang.h#L616).

A [`dclx_document`](../../include/doclang.h#L621) is a document handle. Pass it directly to the XML editing functions. Create it with [`dclx_document_create`](../../include/doclang.h#L634) to enable DCLX operations.

## Replace an element

Use [`dclg_document_at`](../../include/doclang.h#L186) to read a string. For editing, `dclg_document_node_at` returns a detached copy of the element and its children. This example changes the heading level, checks the proposed replacement against a copy of the document, then updates the body text. The validation step is optional. Each `dclg_document_replace` copies the edited node into the original position.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    const char xml[] =
        "<doclang xmlns=\"https://www.doclang.ai/ns/v0\" version=\"0.7\">"
        "<heading level=\"1\">Results</heading><text>Draft</text></doclang>";
    const dclg_span h = S("/doclang[1]/heading[1]"), p = S("/doclang[1]/text[1]");
    dclg_document *doc = NULL;
    dclg_node *heading = NULL, *text = NULL;
    dclg_buffer *h_path = NULL, *p_path = NULL, *out = NULL;
    dclg_report *report = NULL;
    dclg_report_view view;
    int rc = 1;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclg_document_node_at(doc, h, &heading));
    TRY(dclg_node_set_attribute(heading, S("level"), S("2")));
    TRY(dclg_node_validate_in(heading, doc, DCLG_REPLACE, h, &report));
    TRY(dclg_report_get(report, &view));
    if (!view.ok) {
        fwrite(view.first_error.data, 1, view.first_error.size, stderr);
        goto done;
    }
    TRY(dclg_document_replace(doc, h, heading, &h_path));
    TRY(dclg_document_node_at(doc, p, &text));
    TRY(dclg_node_set_text(text, S("Costs & savings")));
    TRY(dclg_document_replace(doc, p, text, &p_path));
    TRY(dclg_document_xml(doc, &out));
    fwrite(dclg_buffer_data(out), 1, dclg_buffer_size(out), stdout);
    rc = 0;
done:
    dclg_buffer_release(out);
    dclg_buffer_release(p_path);
    dclg_buffer_release(h_path);
    dclg_report_release(report);
    dclg_node_release(text);
    dclg_node_release(heading);
    dclg_document_release(doc);
    return rc;
}
```

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_node_at`](../../include/doclang.h#L283), [`dclg_node_set_attribute`](../../include/doclang.h#L262), [`dclg_node_validate_in`](../../include/doclang.h#L611), [`dclg_report_get`](../../include/doclang.h#L613), [`dclg_document_replace`](../../include/doclang.h#L286), [`dclg_node_set_text`](../../include/doclang.h#L266), [`dclg_document_xml`](../../include/doclang.h#L60), [`dclg_buffer_data`](../../include/doclang.h#L61), [`dclg_buffer_size`](../../include/doclang.h#L62), [`dclg_last_error`](../../include/doclang.h#L45), [`dclg_buffer_release`](../../include/doclang.h#L63), [`dclg_report_release`](../../include/doclang.h#L618), [`dclg_node_release`](../../include/doclang.h#L248), [`dclg_document_release`](../../include/doclang.h#L52), [`DCLG_REPLACE`](../../include/doclang.h#L562)

The heading now has `level="2"` and the text serializes as `Costs &amp; savings`. `dclg_node_set_text` preserves attributes and head metadata such as labels and locations. It replaces direct text, CDATA and literal `<content>` runs. Styled spans and structural children prevent replacement. You can still change an attribute on the parent or edit an individual child element by its own XPath.

New text, list items and captions use [literal content](../../spec.md#content-encoding-and-whitespace-handling) when needed. For example, `" A  B "` round-trips with both outer spaces and the two spaces in the middle. A table caption belongs to the table head, even if its first cell has a separate caption.

When setting a picture source with [`dclg_picture_set_src`](../../include/doclang.h#L529) or writing a `uri` attribute on `src` or `href`, pass an [IRI reference](../../spec.md#iri-references). The writer converts `assets/my chart.png` to `assets/my%20chart.png` and keeps valid escapes. An unrepresentable address fails before changing the node. Imported XML retains its original URI spelling on a clean save.

Select a non-root element such as `/doclang[1]/text[1]`. The document root and `text()[1]` character runs are invalid targets. Use the returned XPath if the tag changes. For example, replacing the heading above with a text element gives it `/doclang[1]/text[1]` and moves the original paragraph to `text[2]`. A successful edit invalidates open cursors. A failed replacement leaves the document and its review flags intact.

**DCLX review** · Pass the DCLX handle directly to the editing calls. Read the review flags with [`dclx_document_stale`](../../include/doclang.h#L658). To rebuild the TOC, call [`dclx_document_create_toc`](../../include/doclang.h#L708) with [`DCLG_TOC_FORCE`](../../include/doclang.h#L704). Even when the path stays the same, check instance offsets and the TOC’s text and levels. Saving is blocked by default until you review populated annotation tables and companion documents. Rebuilding the TOC only refreshes that sidecar. See [Save after edits](#save-after-edits).

## Update element properties

These four setters edit the selected element directly. This example changes the heading level, describes both the table and the picture, and copies the table’s cells into the chart. The original table keeps its own description.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    const char xml[] =
        "<doclang xmlns=\"https://www.doclang.ai/ns/v0\" version=\"0.7\">"
        "<heading>Results</heading><picture><caption>Revenue</caption>"
        "<src uri=\"sales.svg\"/></picture><table><fcel/>Q1<fcel/>42<nl/></table></doclang>";
    const dclg_span picture = S("/doclang[1]/picture[1]"), table = S("/doclang[1]/table[1]");
    const dclg_span figures = S("Quarterly figures"), summary = S("Q1 revenue was 42.");
    const dclg_span label = S("bar_chart");
    dclg_document *doc = NULL;
    dclg_node *data = NULL;
    dclg_buffer *out = NULL;
    int rc = 1;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclg_document_set_heading_level(doc, S("/doclang[1]/heading[1]"), 2));
    TRY(dclg_document_set_description(doc, table, &figures));
    TRY(dclg_document_set_description(doc, picture, &summary));
    TRY(dclg_document_set_picture_classification(doc, picture, S("chart"), &label));
    TRY(dclg_document_node_at(doc, table, &data));
    TRY(dclg_document_set_picture_tabular(doc, picture, data));
    TRY(dclg_document_xml(doc, &out));
    fwrite(dclg_buffer_data(out), 1, dclg_buffer_size(out), stdout);
    rc = 0;
done:
    dclg_buffer_release(out);
    dclg_node_release(data);
    dclg_document_release(doc);
    return rc;
}
```

| Method | Behavior |
| --- | --- |
| [`dclg_document_set_heading_level`](../../include/doclang.h#L515) | Set a positive heading level. Inline formatting and text stay intact. |
| [`dclg_document_set_description`](../../include/doclang.h#L518) | Set or replace the host’s [description](../../spec.md#description). Pass `NULL` to remove it. Captions and descriptions inside cells or list items stay intact. |
| [`dclg_document_set_picture_classification`](../../include/doclang.h#L524) | Set the picture class to `chart` or `undefined` and optionally set a [label](../../spec.md#recommended-labels). Pass `NULL` for the label to preserve it, or pass a pointer to an empty span to remove it. |
| [`dclg_document_set_picture_tabular`](../../include/doclang.h#L521) | Copy the cell data from a table node and set the picture class to `chart`. Pass `NULL` to clear the data while keeping the class and label. |

**Other API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_node_at`](../../include/doclang.h#L283), [`dclg_document_xml`](../../include/doclang.h#L60), [`dclg_buffer_data`](../../include/doclang.h#L61), [`dclg_buffer_size`](../../include/doclang.h#L62), [`dclg_last_error`](../../include/doclang.h#L45), [`dclg_buffer_release`](../../include/doclang.h#L63), [`dclg_node_release`](../../include/doclang.h#L248), [`dclg_document_release`](../../include/doclang.h#L52)

The [picture schema](../../doclang/doclang.xsd#L257) distinguishes the class from the label. For example, use `chart` with `bar_chart`, or `undefined` with `photograph`. Clear existing tabular data before switching away from `chart`. A wrong target type or conflicting class returns an error status and leaves the document unchanged.

On a DCLX document, these edits use the same [review checks](#save-after-edits) as replacement. After a heading level change, [rebuild the TOC](#generate-a-table-of-contents) to reflect the new level.

## Read and edit rotated text

For [DocLang 0.12 locations](../../spec.md#location), use the physical element XPath. Supply four integer `(x, y)` pairs, starting at the top left **as the content is read upright** and continuing clockwise. The first corner can be anywhere on the page after rotation. The getter preserves that order. The bounding box encloses all four points and loses the orientation.

```c
#include <doclang.h>
#include <string.h>

int main(void) {
    const char xml[] = "<doclang version='0.12'><text>Rotated</text></doclang>";
    const char target[] = "/doclang[1]/text[1]";
    dclg_span path = {target, sizeof(target) - 1};
    dclg_quad corners = {{{42, 10}, {50, 18}, {32, 36}, {24, 28}}};
    dclg_quad scales = {{{100, 200}, {100, 200}, {100, 200}, {100, 200}}};
    dclg_quad actual;
    dclg_box bounds;
    dclg_document *doc = NULL;
    uint8_t present = 0;
    int status = 1;
    if (dclg_document_empty(&doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, sizeof(xml) - 1) != DCLG_OK ||
        dclg_document_set_quad(doc, path, &corners, NULL) != DCLG_OK ||
        dclg_document_quad(doc, path, &actual, &present) != DCLG_OK || !present ||
        memcmp(actual.points, corners.points, sizeof(corners.points)) != 0 ||
        dclg_document_bounding_box(doc, path, &bounds, &present) != DCLG_OK || !present ||
        bounds.x0 != 24 || bounds.y0 != 10 || bounds.x1 != 50 || bounds.y1 != 36 ||
        dclg_document_set_quad(doc, path, &corners, &scales) != DCLG_OK ||
        dclg_document_set_quad(doc, path, NULL, NULL) != DCLG_OK ||
        dclg_document_quad(doc, path, &actual, &present) != DCLG_OK || present) goto done;
    status = 0;
done:
    dclg_document_release(doc);
    return status;
}
```

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_quad`](../../include/doclang.h#L197), [`dclg_document_quad`](../../include/doclang.h#L201), [`dclg_document_set_quad`](../../include/doclang.h#L205), [`dclg_document_bounding_box`](../../include/doclang.h#L192), [`dclg_box`](../../include/doclang.h#L188), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_element_view`](../../include/doclang.h#L315)

* A four-coordinate box or a path to an element without locations yields `DCLG_OK` with `present = 0`. A missing XPath is an error. Setting corners creates a quad or replaces the current box or quad. Passing `NULL` for the points clears only an existing quad and leaves a box intact.
* Each coordinate can have its own positive integer resolution. Pass four resolution pairs to specify all eight scales. Omitting them retains the scales on an existing quad. A new quad uses the document's default width and height, falling back to 512 per axis. Inspect `locations` and `resolutions` on the [index record](#read-a-semantic-index) for the raw values and effective scales. For mixed scales on one axis, the bounding box uses that axis's document resolution.
* Signed 64-bit coordinates can lie outside the page. The [geometry checks](../../src/doclang/quad.h) divide each coordinate by its resolution before checking strict convexity and clockwise order. They preserve the starting corner you supply. An invalid edit leaves the XML and revision unchanged.
* Changing a quad patches the UTF-8 location block in one revision. Use the same operation on the main document of a DCLX archive, then [review annotations and companion documents](#save-after-edits). A no-op leaves review flags and live cursors unchanged.

## Round-trip an archive

Store the original bytes with their MIME type. Add an application-owned part, save the archive, reopen it, edit the main XML and serialize a second copy in memory. Use the DCLX writer for ZIP output, even when the document came from a plain `.dclg` file. The path reader recognizes both extensions. The byte reader expects a DCLX archive.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *dclx = NULL;
    dclg_buffer *data = NULL;
    dclg_buffer *mime = NULL;
    dclg_buffer *note = NULL;
    dclg_node *text = NULL;
    dclg_buffer *path = NULL;
    dclg_buffer *zip = NULL;
    dclx_document_report *issues = NULL;

    const char xml[] = "<doclang><text>Body</text></doclang>";
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &dclx));
    TRY(dclg_document_read_xml(dclx, xml, sizeof xml - 1));
    TRY(dclx_document_set_source(dclx, S("Body"), S("text/plain")));
    TRY(dclx_document_set_part(dclx, S("my-app/note.txt"), S("Reviewed"), S("text/plain")));
    TRY(dclx_document_write(dclx, S("note.dclx"), 0));
    TRY(dclx_document_read(dclx, S("note.dclx"), NULL));
    TRY(dclx_document_get_source(dclx, &data, &mime));
    if (data) printf("Source has %zu bytes\n", dclg_buffer_size(data));
    TRY(dclx_document_part_text(dclx, S("my-app/note.txt"), &note));
    if (note) fwrite(dclg_buffer_data(note), 1, dclg_buffer_size(note), stdout);

    TRY(dclg_text_create(S("Postscript"), &text));
    TRY(dclg_document_append_child(dclx, S("/doclang[1]"), text, &path));
    TRY(dclx_document_write_bytes(dclx, 0, &zip));
    dclg_span bytes = {dclg_buffer_data(zip), dclg_buffer_size(zip)};
    TRY(dclx_document_read_bytes(dclx, bytes, NULL));
    TRY(dclx_document_validate(dclx, &issues));
    if (dclx_document_report_size(issues) != 0) goto done;
    rc = 0;
done:
    dclx_document_report_release(issues);
    dclg_buffer_release(zip);
    dclg_buffer_release(path);
    dclg_node_release(text);
    dclg_buffer_release(note);
    dclg_buffer_release(mime);
    dclg_buffer_release(data);
    dclg_document_release(dclx);
    return rc;
}
```

| Operation | Declarations |
| --- | --- |
| Types and status | [`dclx_document`](../../include/doclang.h#L621) |
| Validation | [`dclx_document_report`](../../include/doclang.h#L722), [`dclx_document_validate`](../../include/doclang.h#L733), [`dclx_document_report_size`](../../include/doclang.h#L735) |
| DCLX I/O | [`dclx_document_create`](../../include/doclang.h#L634), [`dclx_document_write`](../../include/doclang.h#L641), [`dclx_document_read`](../../include/doclang.h#L637), [`dclx_document_write_bytes`](../../include/doclang.h#L642), [`dclx_document_read_bytes`](../../include/doclang.h#L639) |
| Source and attachments | [`dclx_document_set_source`](../../include/doclang.h#L692), [`dclx_document_set_part`](../../include/doclang.h#L699), [`dclx_document_get_source`](../../include/doclang.h#L690), [`dclx_document_part_text`](../../include/doclang.h#L697) |
| Cleanup | [`dclx_document_report_release`](../../include/doclang.h#L742) |

Check the issue count even when the validation function returns `DCLG_OK`. To print details, fetch a zero-based issue with [`dclx_document_report_get`](../../include/doclang.h#L736) and read its [`dclx_document_issue`](../../include/doclang.h#L723) fields before releasing the report.

### Inspect and maintain the archive

| Task | API |
| --- | --- |
| List loaded paths and the recognized annotation names | [`dclx_document_archive_paths`](../../include/doclang.h#L716), [`dclx_document_annotation_paths`](../../include/doclang.h#L717), [`dclg_strings_size`](../../include/doclang.h#L718), [`dclg_strings_get`](../../include/doclang.h#L719), [`dclg_strings_release`](../../include/doclang.h#L720) |
| Check for source bytes, replace them or remove them | [`dclx_document_has_source`](../../include/doclang.h#L689), [`dclx_document_set_source`](../../include/doclang.h#L692), [`dclx_document_clear_source`](../../include/doclang.h#L694) |
| Read, replace and remove a binary attachment | [`dclx_document_part`](../../include/doclang.h#L695), [`dclx_document_set_part`](../../include/doclang.h#L699), [`dclx_document_remove_part`](../../include/doclang.h#L701) |
| Set archive read limits | [`dclg_archive_limits_init`](../../include/doclang.h#L636), [`dclg_archive_limits`](../../include/doclang.h#L622) |
| Check for archive storage and populated annotations or sidecars | [`dclx_document_has_archive`](../../include/doclang.h#L660), [`dclx_document_has_annotations`](../../include/doclang.h#L661) |
| Inspect counts and role presence | [`dclx_document_overview`](../../include/doclang.h#L770), [`dclg_overview`](../../include/doclang.h#L754) |
| Inspect DCLX issues | [`dclx_document_validate`](../../include/doclang.h#L733), [`dclx_document_report_get`](../../include/doclang.h#L736), [`dclx_document_report_size`](../../include/doclang.h#L735) |

Use archive-relative paths and declare a content type for each part. Reserve `assets/` for payloads referenced by the markup. Store application data under a separate prefix such as `my-app/`, outside the [reserved paths](../../spec.md#reserved-paths).

The SDK [blocks generic writes](../../src/doclang/dclx_document.h#L351) to `document.xml`, `[Content_Types].xml`, `_rels/.rels`, the source and descriptor targets, and the eight managed annotation parts. Use their dedicated APIs. You can [remove a whole CSV table](#edit-annotation-tables) by its path. The archive listing describes stored parts. The annotation listing includes all eight supported paths, even when absent. The [part setter](../../src/doclang/dclx_document.h#L129-L137) rejects new filenames under `annotations/`. Unrecognized names already in the archive have no predefined role.

For untrusted input, start with the native limits and lower the archive size, entry count, individual entry size, total decompressed size and compression ratio to fit your application. Pass the limits to the path or byte reader. Check DCLX diagnostics for missing resources and invalid metadata separately from XML validation. Each DCLX issue gives a code, path and message.

Initialize limits with `sizeof limits` and `&limits`, then pass `&limits` in place of `NULL`. Release the overview’s owned `source_path` buffer. A successful DCLX validation call returns a report. A zero issue count indicates success.

The [file reader](../../src/doclang/io/reader.h#L53) selects the format by extension. To convert a plain file, read `note.dclg` into an empty DCLX document and write `note.dclx`. To preserve attachments when revising an existing archive, edit the loaded document directly.

## Edit companion documents

All four roles use the [DCLG validation rules](../../src/doclang/annotations.h#L40) with empty namespaces allowed. A failed replacement leaves the previous role in place. Check the status before testing the result pointer.

Each [companion role](../../spec.md#derived-doclang-documents) holds one DCLG document. The archive path determines the role. For example, `annotations/summary.dclg` summarizes the document independently of any `<summary>` element in the main XML. Read a detached copy, edit it, then set the role again to replace the stored value. Clearing a role removes that companion. The following paths are relative to `annotations/`. See the [role validators](../../src/doclang/annotations.h#L68).

| Role | File | Content |
| --- | --- | --- |
| [`DCLG_SUMMARY`](../../include/doclang.h#L629) | [`summary.dclg`](../../src/doclang/annotations.h#L33) | A summary of the main document, for example a `text` paragraph. |
| [`DCLG_TABLE_OF_CONTENTS`](../../include/doclang.h#L630) | [`toc.dclg`](../../src/doclang/annotations.h#L34) | Each entry is a `heading` with an `href` pointing into the main document. An optional `head` is allowed. |
| [`DCLG_CONCEPTS`](../../include/doclang.h#L631) | [`concepts.dclg`](../../src/doclang/annotations.h#L35) | A concept outline, for example a heading for each term. |
| [`DCLG_REFERENCES`](../../include/doclang.h#L632) | [`references.dclg`](../../src/doclang/annotations.h#L32) | Bibliographic entries as DCLG. Only this path defines the references role. |

The [TOC fragment](../../spec.md#table-of-contents) below encodes `/doclang[1]/text[1]`. Prefix the percent-encoded XPath with `#`. The [target check](../../src/doclang/annotations.h#L133) resolves it against the main XML when you attach the TOC and when you write the archive.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

static dclg_status attach(dclx_document *dclx, dclg_document *tmp,
                          uint32_t role, dclg_span xml) {
    dclg_status status = dclg_document_read_xml(tmp, xml.data, xml.size);
    if (status != DCLG_OK) return status;
    return dclx_document_set_role(dclx, role, tmp);
}

int main(void) {
    int rc = 1;
    dclx_document *dclx = NULL;
    dclg_document *value = NULL;
    dclg_document *summary = NULL;
    dclg_node *text = NULL;
    dclg_buffer *path = NULL;

    const char xml[] = "<doclang><text>Body</text></doclang>";
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &dclx));
    TRY(dclg_document_read_xml(dclx, xml, sizeof xml - 1));
    TRY(dclg_document_empty(&value));
    TRY(attach(dclx, value, DCLG_SUMMARY, S("<doclang><text>Draft</text></doclang>")));
    TRY(attach(dclx, value, DCLG_TABLE_OF_CONTENTS,
               S("<doclang><heading><href uri=\"#%2Fdoclang%5B1%5D%2Ftext%5B1%5D\"/>"
                 "Body</heading></doclang>")));
    TRY(attach(dclx, value, DCLG_CONCEPTS, S("<doclang><heading>Iron</heading></doclang>")));
    TRY(attach(dclx, value, DCLG_REFERENCES, S("<doclang><text>Lab notebook</text></doclang>")));

    TRY(dclx_document_get_role(dclx, DCLG_SUMMARY, &summary));
    if (!summary) goto done;
    TRY(dclg_text_create(S("Reviewed"), &text));
    TRY(dclg_document_append_child(summary, S("/doclang[1]"), text, &path));
    TRY(dclx_document_set_role(dclx, DCLG_SUMMARY, summary));
    TRY(dclx_document_clear_role(dclx, DCLG_CONCEPTS));
    TRY(dclx_document_write(dclx, S("review.dclx"), 0));
    rc = 0;
done:
    dclg_buffer_release(path);
    dclg_node_release(text);
    dclg_document_release(summary);
    dclg_document_release(value);
    dclg_document_release(dclx);
    return rc;
}
```

Role operations · [`dclx_document_set_role`](../../include/doclang.h#L710), [`dclx_document_get_role`](../../include/doclang.h#L712), [`dclx_document_clear_role`](../../include/doclang.h#L714)

A successful role read can return a null document for an absent role. Each non-null output is an owned document. Setting a role copies the value, so the temporary document can be reused.

### Generate a table of contents

Build the TOC from the main document in memory. Saving the DCLX writes `annotations/toc.dclg`. The [generator](../../src/doclang/toc.h) visits `head/title` and body headings in document order, including headings inside groups and surfaces. By default it keeps heading levels and uses plain text for each label, including text inside inline formatting. Every entry is a [heading with an encoded XPath link](../../spec.md#table-of-contents) to its original element. A document without matches gets an empty TOC. Regenerating it leaves other sidecars and annotation tables unchanged.

By default, tables and pictures are omitted. Enable either option to include captioned items. Multiple captions on one item form one entry, linked to the item itself. Uncaptioned items are skipped. The example writes two entries, `Report` and `Sales`, to `report.dclx`.

Pass `0` for the default selection or combine `DCLG_TOC_WITH_TABLES` and `DCLG_TOC_WITH_PICTURES` with `|`. Add `DCLG_TOC_FORCE` to rebuild after edits. On success, `created` is 1 for a new or replaced TOC and 0 if the existing TOC was kept.

```c
#include <doclang.h>
#include <stdio.h>

#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *doc = NULL;
    uint8_t created = 0;
    const char xml[] = "<doclang><heading>Report</heading><picture><caption>Sales</caption></picture></doclang>";
    dclg_span path = { "report.dclx", sizeof("report.dclx") - 1 };
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclx_document_create_toc(doc, DCLG_TOC_WITH_PICTURES, &created));
    TRY(dclx_document_write(doc, path, 0));
    rc = 0;
done:
    dclg_document_release(doc);
    return rc;
}
```

**API links** · [`dclg_last_error`](../../include/doclang.h#L45), [`dclx_document_create`](../../include/doclang.h#L634), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclx_document_create_toc`](../../include/doclang.h#L708), [`dclx_document_write`](../../include/doclang.h#L641), [`dclg_document_release`](../../include/doclang.h#L52), [`DCLG_TOC_WITH_TABLES`](../../include/doclang.h#L702), [`DCLG_TOC_WITH_PICTURES`](../../include/doclang.h#L703), [`DCLG_TOC_FORCE`](../../include/doclang.h#L704)

### Include embedded headings

The [outline](../../src/doclang/navigation.h) follows body headings through groups, surfaces and parent headings. A subsection inside another heading is part of the default outline. Headings inside a picture, table, list or other semantic block are omitted by default. Request them to see them as leaves under the current body heading. They keep their own source level and XPath, and never change the parent of the next body heading. Caption, field and furniture options are independent. Element heads and metadata remain excluded apart from the direct document title.

Here `A` is level 2, the picture contains a level-1 heading, and `B` is level 3. Both `Inside` and `B` have depth 2 under `A`. The default TOC preserves source heading levels. With embedded headings enabled, it writes **outline depth** as the level of every TOC entry so opening the flat sidecar reproduces those parents. The source levels stay unchanged. See the [shared fixture](../../tests/conformance/outline.dclg).

For the document or index query, set `base.struct_size` to the size of the full options object and pass `&options.base`. Existing callers can keep passing the original structure or `NULL` for the default selection.

```c
#include <doclang.h>
#include <stdio.h>

int main(void) {
    const char xml[] = "<doclang version='0.12'><heading level='2'>A</heading><picture><heading level='1'>Inside</heading></picture><heading level='3'>B</heading></doclang>";
    dclx_document *doc = NULL;
    dclg_headings *entries = NULL;
    dclg_heading_options_v2 options = {{sizeof(options), 0, 0, 0, 0}, 1};
    uint8_t created = 0;
    int rc = 1;
    if (dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, sizeof xml - 1) != DCLG_OK ||
        dclg_document_headings(doc, &options.base, &entries) != DCLG_OK)
        goto done;
    for (size_t i = 0; i < 3; ++i) {
        dclg_heading_view entry;
        if (dclg_headings_get(entries, i, &entry) != DCLG_OK) goto done;
        printf("%.*s at depth %zu\n", (int)entry.label.size, entry.label.data, entry.depth);
    }
    if (dclx_document_create_toc(doc, DCLG_TOC_WITH_NESTED, &created) == DCLG_OK && created)
        rc = 0;
done:
    dclg_headings_release(entries);
    dclg_document_release(doc);
    return rc;
}
```

**API links** · [`dclx_document_create`](../../include/doclang.h#L634), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_headings`](../../include/doclang.h#L456), [`dclg_index_headings`](../../include/doclang.h#L459), [`dclg_headings_get`](../../include/doclang.h#L463), [`dclx_document_create_toc`](../../include/doclang.h#L708), [`dclg_headings_release`](../../include/doclang.h#L465), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_heading_options_v2`](../../include/doclang.h#L445), [`dclg_heading_view`](../../include/doclang.h#L450), [`DCLG_TOC_WITH_NESTED`](../../include/doclang.h#L705)

## Edit annotation tables

For property and instance rows, use an [absolute element path](../../spec.md#annotation-csv-headers). New rows accept indexed paths such as `/doclang[1]/text[1]` and [Docling paths](#apply-and-undo-a-batch) such as `/d:doclang/d:text[1]`. Both give the same canonical path. A bad path rejects the whole edit. Reading a table preserves the producer's absolute path spelling. Rewriting it uses the [SDK path parser](../../src/doclang/content.h). Check the target and the producer's offset convention separately.

Each table supports full replacement and individual row edits. Each operation copies its input. Editing a query result changes your local copy until you pass it back to the document.

| Table | Create or replace all rows | Append | Replace one row | Delete one row |
| --- | --- | --- | --- | --- |
| Properties | [`dclx_document_set_properties`](../../include/doclang.h#L797) | [`dclx_document_append_property`](../../include/doclang.h#L799) | [`dclx_document_update_property`](../../include/doclang.h#L801) | [`dclx_document_delete_property`](../../include/doclang.h#L803) |
| Instances | [`dclx_document_set_instances`](../../include/doclang.h#L838) | [`dclx_document_append_instance`](../../include/doclang.h#L840) | [`dclx_document_update_instance`](../../include/doclang.h#L842) | [`dclx_document_delete_instance`](../../include/doclang.h#L844) |
| Entities | [`dclx_document_set_entities`](../../include/doclang.h#L872) | [`dclx_document_append_entity`](../../include/doclang.h#L874) | [`dclx_document_update_entity`](../../include/doclang.h#L875) | [`dclx_document_delete_entity`](../../include/doclang.h#L877) |
| Relations | [`dclx_document_set_relations`](../../include/doclang.h#L904) | [`dclx_document_append_relation`](../../include/doclang.h#L906) | [`dclx_document_update_relation`](../../include/doclang.h#L908) | [`dclx_document_delete_relation`](../../include/doclang.h#L910) |

Pass a pointer to a row view for append or update. For a whole table, pass an array of views and its length. `NULL, 0` clears it. The library copies the input spans during the call. Keep any query result alive until the last call borrowing its fields returns. A bad index returns `DCLG_OUT_OF_RANGE`.

Use zero-based indexes from the **full table**. Filtered results have their own indexes. Deletion shifts later rows down by one. When removing several rows, delete from the highest index down. A rejected bulk replacement leaves the original table intact. Text fields must be UTF-8 without embedded NULs, confidence scores must be finite and an instance must satisfy `char_i <= char_j`.

Use [`dclx_document_remove_part`](../../include/doclang.h#L701) with a path such as `annotations/entities.csv` to remove the table entirely. Setting an empty collection keeps a header-only table. Removing the explicit entities table restores entity lookup from instances. Reading those derived entities leaves the table absent on disk.

### Create a linked set of annotations

These examples use the [record fields below](#fields-and-filters). The instance covers `FeSe` at offsets `[0, 4)`. Its entity ID is `42` and its occurrence ID is `7`. The relation connects those two IDs. The IDs are illustrative. Choose and apply a consistent hash and offset convention in your producer. See the [annotation specification](../../spec.md#annotations-optional).

```c
#include <doclang.h>
#include <stdio.h>
#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *doc = NULL;
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc));
    const char xml[] = "<doclang><text>FeSe</text></doclang>";
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    dclg_span path = S("/doclang[1]/text[1]");
    dclg_property_view topic = {S("topic"), path, S("iron"), 0.5f};
    dclg_instance_view hit = {S("term"), S(""), path, 1, 42, 7, 0, 4, S("FeSe"), S("FeSe")};
    dclg_entity_view term = {S("term"), S(""), S("FeSe"), 42, 1};
    dclg_relation_view edge = {S("mentions"), 1, 42, 7};
    TRY(dclx_document_append_property(doc, &topic));
    TRY(dclx_document_append_instance(doc, &hit));
    TRY(dclx_document_append_entity(doc, &term));
    TRY(dclx_document_append_relation(doc, &edge));
    topic.label = S("iron selenide");
    TRY(dclx_document_update_property(doc, 0, &topic));
    TRY(dclx_document_write(doc, S("terms.dclx"), 0));
    TRY(dclx_document_read(doc, S("terms.dclx"), NULL));
    dclg_overview info;
    TRY(dclx_document_overview(doc, &info));
    printf("%zu properties, %zu entities\n", info.properties, info.entities);
    dclg_buffer_release(info.source_path);
    rc = 0;
done:
    dclg_document_release(doc);
    return rc;
}
```

### Correct and remove existing annotations

This independent program reads [the annotated fixture](../../tests/conformance/annotations.dclx). It removes the topic, corrects the subtype in both linked records, and renames the relation. It saves `corrected.dclx`, then exports `labels.dclx` with only a language property. The source archive stays intact.

```c
#include <doclang.h>
#include <stdio.h>
#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *doc = NULL;
    dclg_instances *hits = NULL;
    dclg_entities *terms = NULL;
    dclg_relations *edges = NULL;
    dclg_instance_view hit;
    dclg_entity_view term;
    dclg_relation_view edge;
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc));
    TRY(dclx_document_read(doc, S("annotations.dclx"), NULL));
    TRY(dclx_document_delete_property(doc, 1));
    TRY(dclx_document_query_instances(doc, NULL, &hits));
    TRY(dclx_document_query_entities(doc, NULL, &terms));
    TRY(dclx_document_query_relations(doc, NULL, &edges));
    TRY(dclg_instances_get(hits, 0, &hit));
    TRY(dclg_entities_get(terms, 0, &term));
    TRY(dclg_relations_get(edges, 0, &edge));
    hit.subtype = term.subtype = S("compound");
    edge.name = S("mentions");
    TRY(dclx_document_update_instance(doc, 0, &hit));
    TRY(dclx_document_update_entity(doc, 0, &term));
    TRY(dclx_document_update_relation(doc, 0, &edge));
    TRY(dclx_document_write(doc, S("corrected.dclx"), 0));

    TRY(dclx_document_delete_relation(doc, 0));
    TRY(dclx_document_delete_instance(doc, 0));
    TRY(dclx_document_delete_entity(doc, 0));
    dclg_property_view language = {S("language"), hit.xpath, S("en"), 1};
    TRY(dclx_document_set_properties(doc, &language, 1));
    TRY(dclx_document_write(doc, S("labels.dclx"), 0));
    rc = 0;
done:
    dclg_relations_release(edges);
    dclg_entities_release(terms);
    dclg_instances_release(hits);
    dclg_document_release(doc);
    return rc;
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
| [`properties.csv`](../../src/doclang/annotations.h#L28)<br>[`dclx_document_query_properties`](../../include/doclang.h#L804) | [`dclg_property_view`](../../include/doclang.h#L790)<br>`type`, `xpath`, `label`, `confidence` | [`dclg_property_filter`](../../include/doclang.h#L781)<br>`type`, `label`, `xpath`, `min_conf` |
| [`instances.csv`](../../src/doclang/annotations.h#L29)<br>[`dclx_document_query_instances`](../../include/doclang.h#L845) | [`dclg_instance_view`](../../include/doclang.h#L825)<br>`type`, `subtype`, `xpath`, `conf`, `ehash`, `ihash`, `char_i`, `char_j`, `name`, `original` | [`dclg_instance_filter`](../../include/doclang.h#L813)<br>`type`, `subtype`, `name`, `name_contains`, `xpath`, `min_conf`, `entity_hash` |
| [`entities.csv`](../../src/doclang/annotations.h#L30)<br>[`dclx_document_query_entities`](../../include/doclang.h#L878) | [`dclg_entity_view`](../../include/doclang.h#L864)<br>`type`, `subtype`, `name`, `ehash`, `count` | [`dclg_entity_filter`](../../include/doclang.h#L854)<br>`type`, `subtype`, `name`, `name_contains`, `min_count` |
| [`relations.csv`](../../src/doclang/annotations.h#L31)<br>[`dclx_document_query_relations`](../../include/doclang.h#L911) | [`dclg_relation_view`](../../include/doclang.h#L897)<br>`name`, `conf`, `hash_i`, `hash_j` | [`dclg_relation_filter`](../../include/doclang.h#L887)<br>`name`, `name_contains`, `min_conf`, `hash_i`, `hash_j` |

[Filters](../../src/doclang/dclx_queries.h#L299) combine with AND. Strings match exactly, except `name_contains` performs a case-sensitive substring search. Empty strings and zero hash filters disable those tests. Minimum confidence and count are inclusive. A property's `confidence` uses the filter `min_conf`. Other scores use `conf`.

An instance identifies the half-open span `[char_i, char_j)` at `xpath`. Its `ehash` groups occurrences of the same entity and `ihash` identifies this occurrence. Preserve all 64 bits of each hash. [Annex B](../../spec.md#annotation-csv-headers) leaves the text extraction, offset unit, index origin, hash algorithm and confidence scale to the producer.

Relation endpoints `hash_i` and `hash_j` can identify entities or occurrences. Follow the producer’s convention when joining records. The fixture links an entity to its occurrence. These semantic relations are separate from OPC relationships in `_rels/.rels`.

### Follow an entity to its occurrences and relations

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *dclx = NULL;
    dclg_properties *props = NULL;
    dclg_entities *entities = NULL;
    dclg_instances *instances = NULL;
    dclg_relations *relations = NULL;

    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &dclx));
    TRY(dclx_document_read(dclx, S("annotations.dclx"), NULL));
    dclg_property_filter language;
    TRY(dclg_property_filter_init(sizeof language, &language));
    language.type = S("language");
    language.min_conf = 0.9f;
    TRY(dclx_document_query_properties(dclx, &language, &props));
    for (size_t i = 0; i < dclg_properties_size(props); ++i) {
        dclg_property_view prop;
        TRY(dclg_properties_get(props, i, &prop));
        fwrite(prop.label.data, 1, prop.label.size, stdout);
    }

    TRY(dclx_document_query_entities(dclx, NULL, &entities));
    if (!dclg_entities_size(entities)) goto done;
    dclg_entity_view term;
    TRY(dclg_entities_get(entities, 0, &term));
    dclg_instance_filter hits;
    TRY(dclg_instance_filter_init(sizeof hits, &hits));
    hits.entity_hash = term.ehash;
    TRY(dclx_document_query_instances(dclx, &hits, &instances));
    dclg_relation_filter edges;
    TRY(dclg_relation_filter_init(sizeof edges, &edges));
    edges.hash_i = term.ehash;
    TRY(dclx_document_query_relations(dclx, &edges, &relations));
    printf(" %zu occurrences and %zu relations\n",
           dclg_instances_size(instances), dclg_relations_size(relations));
    rc = 0;
done:
    dclg_relations_release(relations);
    dclg_instances_release(instances);
    dclg_entities_release(entities);
    dclg_properties_release(props);
    dclg_document_release(dclx);
    return rc;
}
```

The four queries use [`dclx_document_query_properties`](../../include/doclang.h#L804), [`dclx_document_query_entities`](../../include/doclang.h#L878), [`dclx_document_query_instances`](../../include/doclang.h#L845), [`dclx_document_query_relations`](../../include/doclang.h#L911). The field table links each filter and row view. The table below lists the corresponding result functions.

Each result owns an independent snapshot. The zero-based row views borrow its spans. Copy any text you need before releasing the snapshot. Pass `NULL` for all rows or initialize the corresponding filter before setting fields.

| Table | Initialize | Count, fetch and release |
| --- | --- | --- |
| property | [`dclg_property_filter_init`](../../include/doclang.h#L789) | [`dclg_properties_size`](../../include/doclang.h#L807), [`dclg_properties_get`](../../include/doclang.h#L808), [`dclg_properties_release`](../../include/doclang.h#L810) |
| instance | [`dclg_instance_filter_init`](../../include/doclang.h#L824) | [`dclg_instances_size`](../../include/doclang.h#L848), [`dclg_instances_get`](../../include/doclang.h#L849), [`dclg_instances_release`](../../include/doclang.h#L851) |
| entity | [`dclg_entity_filter_init`](../../include/doclang.h#L863) | [`dclg_entities_size`](../../include/doclang.h#L881), [`dclg_entities_get`](../../include/doclang.h#L882), [`dclg_entities_release`](../../include/doclang.h#L884) |
| relation | [`dclg_relation_filter_init`](../../include/doclang.h#L896) | [`dclg_relations_size`](../../include/doclang.h#L914), [`dclg_relations_get`](../../include/doclang.h#L915), [`dclg_relations_release`](../../include/doclang.h#L917) |

Resolve a table text XPath to zero-based row and column with [`dclx_document_table_coordinates`](../../include/doclang.h#L751). The fixture maps `/doclang[1]/table[1]/text()[2]` to `(0, 1)`. For a stable hash of UTF-8 text use [`dclg_hash`](../../include/doclang.h#L745). Use the stored hashes when joining records.

## XML encodings

Pass the byte count to [`dclg_document_read_xml`](../../include/doclang.h#L55). Read the result of [`dclg_document_xml`](../../include/doclang.h#L60) using [`dclg_buffer_size`](../../include/doclang.h#L62). An encoded XML buffer can contain zero bytes.

The [parser](../../src/doclang/content.h) decodes XML using its declared encoding and BOM. The [format](../../spec.md#content-encoding-and-whitespace-handling) assumes UTF-8 when the prolog omits the encoding. Support for other encodings depends on libxml2. Clean XML and archive saves keep the original bytes. The [batch API](#apply-and-undo-a-batch) requires UTF-8 for exact edits. Opt into reserialization to produce UTF-8 from other encodings. Request an inverse to recover the complete original byte sequence.

## Select a version and inspect issues

New documents default to 0.12. The reader preserves a missing `version` on existing XML, including after an edit. The validator chooses the declared minor or, for an unspecified version, the newest supported minor with a warning. An explicit override lasts for one validation. The SDK release number and the schema patch number do not set the document version.

Use [`dclg_document_empty_version`](../../include/doclang.h#L181) with a `dclg_version` to select the producer. On read, [`dclg_document_version`](../../include/doclang.h#L183) sets `present` to zero for an omitted declaration. Initialize [`dclg_validation_options`](../../include/doclang.h#L582) with its byte size, flags, a version span and a tolerance flag. Pass it to [`dclg_validate_xml_with`](../../include/doclang.h#L600) or [`dclg_document_validate_with`](../../include/doclang.h#L602).

Read [`dclg_report_info`](../../include/doclang.h#L605) and iterate `issue_count` with [`dclg_report_issue`](../../include/doclang.h#L606). Spans borrow from the report. Copy them before [`dclg_report_release`](../../include/doclang.h#L618). Zero means an unavailable line or column.

A failed load has `loaded` false. A loaded instance can fail checks. Inspect `complete` together with `xsd_checked` and `rules_checked` before relying on a report. Strict validation rejects unsupported versions. A tolerant fallback reports incomplete coverage even if the latest checks pass. Issues carry a stable code, severity, phase, specification version, part, XPath, message and optional source coordinates. [The conformance register](native-conformance.md) lists the exercised rules.

Text access folds XML whitespace across formatting boundaries. It preserves literal `content` and ignores comments, processing instructions and nested heads. Use XML access for raw inspection. Saving keeps adjacent formatting tight and escapes literal carriage returns so they survive reopening.

### Check an archive before saving

This example builds a document with a missing image. The report identifies `document.xml`, `/doclang[1]/picture[1]/src[1]` and `missing_source_part`. The XML alone passes schema validation.

```c
#include <doclang.h>
#include <stdio.h>

#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    const char xml[] = "<doclang version=\"0.12\"><picture>"
                       "<src uri=\"assets/chart.png\"/></picture></doclang>";
    dclx_document *doc = NULL;
    dclg_report *report = NULL;
    dclg_validation_info info;
    int rc = 1;
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclx_document_validate_with(doc, NULL, &report));
    TRY(dclg_report_info(report, &info));
    for (size_t i = 0; i < info.issue_count; ++i) {
        dclg_issue issue;
        TRY(dclg_report_issue(report, i, &issue));
        printf("%.*s %.*s %.*s\n", (int)issue.part.size, issue.part.data,
               (int)issue.xpath.size, issue.xpath.data,
               (int)issue.code.size, issue.code.data);
    }
    rc = 0;
done:
    dclg_report_release(report);
    dclg_document_release(doc);
    return rc;
}
```

**API links** · [`dclx_document_create`](../../include/doclang.h#L634), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclx_document_validate_with`](../../include/doclang.h#L730), [`dclg_report_info`](../../include/doclang.h#L605), [`dclg_report_issue`](../../include/doclang.h#L606), [`dclg_report_release`](../../include/doclang.h#L618), [`dclg_document_release`](../../include/doclang.h#L52)

The report covers both XML phases, the [archive rules](../../spec.md#annex-b-normative-doclang-archive-format) and pending review of edited annotations. A version override applies to `document.xml` only. Each derived document selects its own version. Use the issue list for part-specific findings, including warnings. A failed archive read clears the partially loaded document. Check the read result before continuing.

## Inspect and extract the original

An archive can have zero or one [original source](../../spec.md#original-source-optional). The [OPC resolver](../../src/doclang/opc.h) follows the source relationship and looks up its content type. It checks the part override before the extension default. Three names have different meanings.

| Value | Meaning |
| --- | --- |
| [`dclx_document_source_path`](../../include/doclang.h#L659) | Filesystem path of the opened archive, empty after a load from bytes |
| [`dclx_document_source_info`](../../include/doclang.h#L674) → [`dclx_part_view`](../../include/doclang.h#L666) | Internal `part_path`, effective `mimetype` and uncompressed `size` in bytes, available without decompressing the source |
| `name` | Optional display filename from the descriptor at `metadata_path`. Never use this value as an output path |

A successful metadata query returns a null handle for absence. A zero-byte source has a handle. Read its borrowed spans with [`dclx_part_info_get`](../../include/doclang.h#L677) and check `has_name`, `has_metadata` and `stored`. Release the snapshot with [`dclx_part_info_release`](../../include/doclang.h#L678) after using the spans, even if you have already released the document.

Use [`dclx_document_set_named_source`](../../include/doclang.h#L680) to supply bytes, MIME type and a display name. For an existing payload, [`dclx_document_bind_source`](../../include/doclang.h#L682) references that part directly. Choose a **new path** for [`dclx_document_extract_source`](../../include/doclang.h#L684). It streams the bytes, checks the CRC of stored data and publishes the result only after a successful close. Remove the example output before a second run.

```c
#include <doclang.h>
#include <stdio.h>
#include <string.h>

static dclg_span span(const char *s) {
    dclg_span value = {s, strlen(s)};
    return value;
}

int main(void) {
    dclx_document *doc = NULL;
    dclx_part_info *info = NULL;
    dclx_part_view v;
    dclg_span name = span("notes.txt");
    int result = 1;
    if (dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR,
                             DCLG_VERSION_MINOR, &doc) != DCLG_OK) goto done;
    if (dclg_document_read_xml(doc, "<doclang/>", 10) != DCLG_OK) goto done;
    if (dclx_document_set_named_source(doc, span("Hello"), span("text/plain"),
                                       &name) != DCLG_OK) goto done;
    if (dclx_document_source_info(doc, &info) != DCLG_OK || !info) goto done;
    if (dclx_part_info_get(info, &v) != DCLG_OK) goto done;
    printf("%.*s has %zu bytes\n", (int)v.part_path.size, (const char *)v.part_path.data, v.size);
    if (dclx_document_extract_source(doc, span("c-original.txt")) == DCLG_OK) result = 0;
done:
    if (result) fprintf(stderr, "%s\n", dclg_last_error());
    dclx_part_info_release(info);
    dclg_document_release(doc);
    return result;
}
```

**API links** · [`dclx_document_create`](../../include/doclang.h#L634), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_last_error`](../../include/doclang.h#L45)

Use [`dclx_document_part_info`](../../include/doclang.h#L675) for a single member. Compressed size, compression method and CRC are available for stored ZIP members. [`dclx_document_page_images`](../../include/doclang.h#L686) lists page images by page number. [`dclx_document_resolve_src`](../../include/doclang.h#L687) checks a relative IRI within the archive, including escaped characters. An external or missing resource yields no part. Neither network nor filesystem lookups are performed.

[`dclx_document_clear_source`](../../include/doclang.h#L694) detaches the source. A shared asset or track recording survives. Reloading the main XML discards the auxiliary archive parts, so the original is copied into a standalone source part with its MIME type and display name. A malformed declared source is an error.

[Annex B](../../spec.md#original-source-optional) identifies the original by the `source` relationship in `_rels/.rels`. A file named `source.pdf` is an ordinary attachment unless that relationship targets it. The target must be inside the archive and have a content type in `[Content_Types].xml`. A separate `source-metadata` relationship can identify an optional filename descriptor. A descriptor requires a source.

## Save a preserving copy

Copy [original.dclx](../../tests/conformance/original.dclx) into the working directory. The sample changes a heading and saves to a **new file**. Remove the sample output before rerunning. [`dclx_document_write_updated`](../../include/doclang.h#L653) refuses an existing destination, including the input. It closes the staging file before publishing by hard link on the same filesystem. A write or publication failure leaves the input and pending edits available for a retry. The [bytes variant](../../include/doclang.h#L655) returns the whole output in memory.

```c
#include <doclang.h>
#include <stdio.h>
#include <string.h>

static dclg_span span(const char *s) {
    dclg_span result = {s, strlen(s)};
    return result;
}

int main(void) {
    dclx_document *doc = NULL;
    dclx_update_options opts = {sizeof(opts), 0, 1};
    int status = 1;
    if (dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR,
                             DCLG_VERSION_MINOR, &doc) != DCLG_OK) goto done;
    if (dclx_document_read(doc, span("original.dclx"), NULL) != DCLG_OK) goto done;
    if (dclg_document_set_heading_level(doc, span("/doclang[1]/heading[1]"), 2)
        != DCLG_OK) goto done;
    if (dclx_document_write_updated(doc, span("c-copy.dclx"), &opts) == DCLG_OK)
        status = 0;
done:
    if (status) fprintf(stderr, "%s\n", dclg_last_error());
    dclg_document_release(doc);
    return status;
}
```

**API links** · [`dclx_document_read`](../../include/doclang.h#L637), [`dclx_document_create`](../../include/doclang.h#L634), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_document_set_heading_level`](../../include/doclang.h#L515), [`dclg_last_error`](../../include/doclang.h#L45), [`dclx_update_options`](../../include/doclang.h#L647), [`dclx_document_write_updated_bytes`](../../include/doclang.h#L655)

The [writer](../../src/doclang/io/writer.h) copies untouched compressed records in source order. It preserves metadata, unknown parts and the archive comment. The default skips CRC verification of untouched data. Enable `verify` as shown to read and check all copied members. Keep the file-backed input unchanged while the document is open. Use the mutable document on one thread at a time.

The [archive validator](../../src/doclang/dclx_queries.h) reports unreferenced extensions through [`dclx_document_report_warning_count`](../../include/doclang.h#L739), [`dclx_document_report_warning`](../../include/doclang.h#L740). These warnings do not make the archive invalid.

## Apply and undo a batch

Set the heading level, the picture description and its label in one revision. Paths refer to the input document. Use absolute indexed paths such as `/doclang[1]/picture[1]`. The canonical path converter also accepts `/d:doclang/d:picture[1]` and checks every step.

```c
#include <doclang.h>
#include <string.h>

static dclg_span span(const char *s) {
    dclg_span v = {s, strlen(s)};
    return v;
}

int main(void) {
    const char *xml = "<doclang><heading>Hi</heading><picture/></doclang>";
    dclg_document *doc = NULL;
    dclg_changes *report = NULL;
    dclg_head *head = NULL;
    dclg_head_view view;
    dclg_edit_summary info;
    dclg_change_view change;
    dclg_span h = span("/doclang[1]/heading[1]"), p = span("/doclang[1]/picture[1]");
    dclg_span level = span("2"), description = span("A & B"), label = span("photo");
    dclg_edit batch[] = {{h, DCLG_EDIT_LEVEL, &level}, {p, DCLG_EDIT_DESCRIPTION, &description},
                         {p, DCLG_EDIT_LABEL, &label}};
    dclg_edit_options opts = {sizeof(opts), 0, 1, 1, 0};
    int status = 1;
    if (dclg_document_empty(&doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, strlen(xml)) != DCLG_OK ||
        dclg_document_revision(doc, &opts.expected_revision) != DCLG_OK ||
        dclg_document_apply_edits(doc, batch, 3, &opts, &report) != DCLG_OK ||
        dclg_changes_info(report, &info) != DCLG_OK || !info.has_inverse ||
        dclg_changes_get(report, 0, &change) != DCLG_OK || change.had_value ||
        dclg_document_element_head(doc, p, &head) != DCLG_OK ||
        dclg_head_get(head, &view) != DCLG_OK || !view.has_label ||
        dclg_document_undo(doc, report) != DCLG_OK) goto done;
    status = 0;
done:
    dclg_head_release(head);
    dclg_changes_release(report);
    dclg_document_release(doc);
    return status;
}
```

The [head parser](../../src/doclang/reading.h) stops at the body or first cell, list or turn marker. A cell's description stays with the cell. An absent heading level reads as 1 on a heading or a field heading in a field region. Check `has_level` for explicit presence. An omitted label defaults to `undefined` and an omitted layer to `body`. The source URI retains its original IRI. Resolving an archive part is a separate operation.

Pass a null value pointer to clear a description or label. An empty string sets an explicit value. A label can use an application-specific vocabulary and leaves picture classification, chart data and source untouched. A description follows the captions. Literal content protects whitespace when needed.

The [edit planner](../../src/doclang/properties.h) preserves the UTF-8 bytes outside the affected ranges, including whitespace, comments, prefixes and quoting. Use `reserialize = 1` to opt into full UTF-8 reserialization. The operation rejects duplicate writes, invalid hosts, values, overlaps and stale revisions before committing. A failed or unchanged batch keeps existing cursors live. A change invalidates them once.

The report lists changed properties in request order, canonical paths, prior and new strings (decimal for levels), both revisions and the two DCLX review flags. Capturing an inverse costs an extra copy of the original XML. Undo requires the same document at the exact resulting revision and creates a new revision. Review attached tables and sidecars again before saving. The head and report handles own independent snapshots. Their spans stay valid until release. Check the presence bits before reading a view. A zero heading level or thread ID denotes absence. Set `check_revision` to enforce the supplied revision. The C array and all input spans need to live only through the call.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_revision`](../../include/doclang.h#L474), [`dclg_canonical_path`](../../include/doclang.h#L473), [`dclg_document_element_head`](../../include/doclang.h#L467), [`dclg_head_get`](../../include/doclang.h#L469), [`dclg_head_release`](../../include/doclang.h#L470), [`dclg_document_set_label`](../../include/doclang.h#L471), [`dclg_document_apply_edits`](../../include/doclang.h#L504), [`dclg_changes_info`](../../include/doclang.h#L508), [`dclg_changes_get`](../../include/doclang.h#L509), [`dclg_changes_release`](../../include/doclang.h#L512), [`dclg_document_undo`](../../include/doclang.h#L511), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_edit`](../../include/doclang.h#L481), [`dclg_edit_options`](../../include/doclang.h#L487), [`dclg_head_view`](../../include/doclang.h#L292), [`dclg_edit_summary`](../../include/doclang.h#L498), [`dclg_change_view`](../../include/doclang.h#L492)

## Inspect threads and references

A [thread](../../spec.md#thread) joins fragments of one host type. An [xref](../../spec.md#xref) points to that thread. In this example, thread 8 has one text member and one incoming reference. The inventory reports definitions in numeric order across all pages of the current document. Each sidecar has its own ID space.

```c
#include <doclang.h>
#include <stdio.h>

int main(void) {
    const char xml[] = "<doclang version='0.12'><text><thread thread_id='8'/>A</text>"
                       "<text><xref thread_id='8'/>See A</text></doclang>";
    dclg_document *doc = NULL;
    dclg_thread_ids *ids = NULL;
    dclg_thread_info *info = NULL;
    dclg_thread_info_view row;
    dclg_thread_target source;
    dclg_span id;
    int rc = 1;
    if (dclg_document_empty(&doc) || dclg_document_read_xml(doc, xml, sizeof xml - 1)
        || dclg_document_thread_ids(doc, &ids) || dclg_thread_ids_size(ids) != 1
        || dclg_thread_ids_get(ids, 0, &id) || dclg_document_thread_info(doc, id, &info)
        || dclg_thread_info_get(info, &row) || row.member_count != 1
        || dclg_thread_info_target(info, 1, 0, &source)) goto done;
    fwrite(source.xpath.data, 1, source.xpath.size, stdout);
    rc = 0;
done:
    dclg_thread_info_release(info);
    dclg_thread_ids_release(ids);
    dclg_document_release(doc);
    return rc;
}
```

Thread IDs are decimal spans. Pass 0 to the target selector for members or 1 for incoming references. Each result owns its views until release. Read `first_page`, `last_page` and `diagnostic` on the info view.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179) · [`dclg_document_read_xml`](../../include/doclang.h#L55) · [`dclg_document_thread_ids`](../../include/doclang.h#L932) · [`dclg_thread_ids_size`](../../include/doclang.h#L933) · [`dclg_thread_ids_get`](../../include/doclang.h#L934) · [`dclg_document_thread_info`](../../include/doclang.h#L937) · [`dclg_thread_info_get`](../../include/doclang.h#L939) · [`dclg_thread_info_target`](../../include/doclang.h#L942) · [`dclg_thread_info_release`](../../include/doclang.h#L944) · [`dclg_thread_ids_release`](../../include/doclang.h#L936) · [`dclg_document_release`](../../include/doclang.h#L52)

## Edit thread membership

A and B already share thread 8. Connecting C reuses 8 and changes only C. With no existing thread, the editor takes the lowest unused positive ID across the document. Members must have the same host type. Pass a virtual target for a list item, table cell or transcript turn.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) goto done; } while (0)

int main(void) {
    const char xml[] = "<doclang version='0.12'><text><thread thread_id='8'/>A</text><text><thread thread_id='8'/>B</text><text>C</text></doclang>";
    dclg_document *doc = NULL;
    dclg_structure_edit *edit = NULL;
    dclg_structure_edit_view report;
    int rc = 1;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    dclg_structure_options opts = {0};
    opts.struct_size = sizeof opts;
    opts.keep_inverse = 1;
    dclg_thread_target items[] = {
        {S("/doclang[1]/text[1]"), 0}, {S("/doclang[1]/text[2]"), 0},
        {S("/doclang[1]/text[3]"), 0}
    };
    TRY(dclg_document_connect(doc, items, 3, NULL, &opts, &edit));
    TRY(dclg_structure_edit_get(edit, &report));
    if (report.conflict.size || !report.changed) goto done;
    fwrite(report.thread_id.data, 1, report.thread_id.size, stdout);
    TRY(dclg_document_undo_structure(doc, edit));
    rc = 0;
done:
    dclg_structure_edit_release(edit);
    dclg_document_release(doc);
    return rc;
}
```

The report identifies the affected IDs and changed revision. Repeating the connection is a no-op. Selecting multiple threads returns a conflict with all members and incoming xrefs. Choose a selected ID as `merge_into` to move **whole threads**, including unselected members and their incoming references. Clearing or deleting the last definition of a referenced thread returns a conflict. Clear or retarget those xrefs first. Setting an xref never replaces an href.

Use `expected_revision` to reject stale requests and `preview` to inspect the result without publishing it. Exact edits preserve surrounding UTF-8 bytes. Other encodings require explicit reserialization. The XML validator must accept the result, including the decimal precision of new IDs. Only a committed change can have an inverse.

Pass a decimal span by address for an explicit merge. Set `has_expected_revision` when supplying a revision. Use `reserialize = 1` to allow UTF-8 reserialization. Inspect report lists with `dclg_structure_edit_at` and release each returned buffer.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179) · [`dclg_document_read_xml`](../../include/doclang.h#L55) · [`dclg_document_set_thread_id`](../../include/doclang.h#L982) · [`dclg_document_clear_thread`](../../include/doclang.h#L986) · [`dclg_document_connect`](../../include/doclang.h#L995) · [`dclg_document_rename_thread`](../../include/doclang.h#L999) · [`dclg_document_delete_thread`](../../include/doclang.h#L1003) · [`dclg_document_set_xref`](../../include/doclang.h#L989) · [`dclg_document_clear_xref`](../../include/doclang.h#L992) · [`dclg_structure_edit_get`](../../include/doclang.h#L971) · [`dclg_structure_edit_at`](../../include/doclang.h#L974) · [`dclg_document_undo_structure`](../../include/doclang.h#L980) · [`dclg_structure_edit_release`](../../include/doclang.h#L979)

### Follow an edit through DCLX

Pass the `dclx_document` handle to the XML edit functions. [`dclg_structure_edit_translate`](../../include/doclang.h#L977) returns an owned path buffer or a null pointer for a removed target. Read `DCLG_EDIT_ARCHIVE_PARTS` entries to identify the parts that changed.

The [archive transaction](../../src/doclang/structure/archive.h) maps reviewed property and instance rows and curated TOC links by node identity. A path can still resolve after an edit and point at a different sibling. The transaction keeps labels, offsets and hashes, and rejects a stale, unresolvable or removed target before changing the archive. It leaves unrelated summaries, concepts, references, explicit entities and relations for review. Save only after checking both [review flags](#save-after-edits). Undo also checks whether a captured table or TOC changed independently.

## Group a range of blocks

Select the first and last **complete sibling blocks** in reading order. The range includes both endpoints and every block between them. Here A, the picture and B form one logical group. C stays outside. The page break stays at the root, so the two physical groups share a fresh thread ID.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) goto done; } while (0)

int main(void) {
    const char xml[] = "<doclang version='0.12'><text>A</text><picture/><page_break/><text>B</text><text>C</text></doclang>";
    dclg_document *doc = NULL;
    dclg_structure_edit *edit = NULL;
    dclg_structure_edit_view report;
    int rc = 1;
    dclg_structure_edit *release = NULL;
    dclg_buffer *first = NULL;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclg_document_group_range(doc, S("/doclang[1]/text[1]"),
                                   S("/doclang[1]/text[2]"), NULL, &edit));
    TRY(dclg_structure_edit_get(edit, &report));
    if (report.group_count != 2) goto done;
    TRY(dclg_structure_edit_at(edit, DCLG_EDIT_GROUP_PATHS, 0, NULL, &first));
    dclg_span path = {dclg_buffer_data(first), dclg_buffer_size(first)};
    TRY(dclg_document_ungroup(doc, path, 1, NULL, &release));
    TRY(dclg_structure_edit_get(release, &report));
    if (!report.changed) goto done;
    rc = 0;
done:
    dclg_buffer_release(first);
    dclg_structure_edit_release(release);
    dclg_structure_edit_release(edit);
    dclg_document_release(doc);
    return rc;
}
```

Use the same path twice to wrap one block. A range on a single page creates a plain group. Inside a list item, cell or transcript turn, both endpoints must be complete blocks in that same item. Reversed ranges, different parents, raw text and partial inline selections are rejected. Preserve the returned paths or translate earlier paths before making another edit.

Ordinary ungrouping only removes a plain wrapper. The example explicitly releases all page fragments together. A reference to that thread, an extra head property, attributes or namespace declarations can prevent removal. Pass `0` as the third argument to unwrap one plain group.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179) · [`dclg_document_read_xml`](../../include/doclang.h#L55) · [`dclg_document_group_range`](../../include/doclang.h#L1008) · [`dclg_structure_edit_get`](../../include/doclang.h#L971) · [`dclg_structure_edit_at`](../../include/doclang.h#L974) · [`dclg_buffer_data`](../../include/doclang.h#L61) · [`dclg_buffer_size`](../../include/doclang.h#L62) · [`dclg_document_ungroup`](../../include/doclang.h#L1012) · [`dclg_buffer_release`](../../include/doclang.h#L63) · [`dclg_structure_edit_release`](../../include/doclang.h#L979) · [`dclg_document_release`](../../include/doclang.h#L52)

## Inspect section hierarchy

Flat and nested describe **section headings only**. The [SDK outline](../../src/doclang/structure/sections.h) uses the [heading level](../../spec.md#heading), which defaults to 1, to find the nearest preceding section at a lower level. Here Sampling has level 3 and depth 2. Its direct XML parent is Methods.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) goto done; } while (0)

int main(void) {
    const char xml[] = "<doclang version='0.12'><heading>Methods<text>Intro</text><heading level='3'>Sampling</heading></heading></doclang>";
    dclg_document *doc = NULL;
    dclg_structure *outline = NULL;
    dclg_structure_view report;
    int rc = 1;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    uint8_t flat, nested;
    dclg_section_link child;
    TRY(dclg_document_is_flat(doc, &flat));
    TRY(dclg_document_is_nested(doc, &nested));
    TRY(dclg_document_structure(doc, &outline));
    TRY(dclg_structure_get(outline, &report));
    if (flat || !nested || report.section_count != 2) goto done;
    TRY(dclg_structure_section(outline, 1, &child));
    if (child.level != 3 || child.depth != 2) goto done;
    fwrite(child.parent_xpath.data, 1, child.parent_xpath.size, stdout);
    rc = 0;
done:
    dclg_structure_release(outline);
    dclg_document_release(doc);
    return rc;
}
```

Read `parent_xpath` for the logical parent and `explicit_parent_xpath` for the direct enclosing section. An empty path means there is no such parent. `implicit_reason` records a `page`, `surface`, `group` or `layer` boundary. A conflicting XML parent or ambiguous mixed title produces a `diagnostic`. Use the two predicates to avoid exporting paths. A document with no representable subsection links can be both flat and nested. Partly nested XML can be neither.

The [title reader](../../src/doclang/reading.h) keeps inline formatting, literal content, linked phrases and inline formulas. It stops at the section body, so the first heading reads `Methods` and its paragraph reads `Intro`. The outline and TOC include true subsections by default. Lists, forms, tables, pictures, metadata and decorative layers do not define body sections.

Section indices start at zero. The snapshot owns all returned spans and can outlive the document.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179) · [`dclg_document_read_xml`](../../include/doclang.h#L55) · [`dclg_document_is_flat`](../../include/doclang.h#L1031) · [`dclg_document_is_nested`](../../include/doclang.h#L1032) · [`dclg_document_structure`](../../include/doclang.h#L1033) · [`dclg_structure_get`](../../include/doclang.h#L1034) · [`dclg_structure_section`](../../include/doclang.h#L1035) · [`dclg_structure_release`](../../include/doclang.h#L1037) · [`dclg_document_release`](../../include/doclang.h#L52)

## Convert flat and nested sections

Use `set_nested` to make each representable subsection a direct child of its parent. Use `set_flat` to express that same hierarchy through levels and reading order. Both operations move complete section blocks. They preserve heading levels, preambles, groups, forms, nested lists, pictures and tables. They create no threads.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) goto done; } while (0)

int main(void) {
    const char xml[] = "<doclang version='0.12'><heading>Methods</heading><text>Intro</text><heading level='3'>Sampling</heading><heading>Results</heading></doclang>";
    dclg_document *doc = NULL;
    dclg_structure_edit *edit = NULL;
    dclg_structure_edit_view report;
    dclg_structure_edit *flat = NULL;
    dclg_buffer *moved = NULL;
    int rc = 1;
    TRY(dclg_document_empty(&doc));
    TRY(dclg_document_read_xml(doc, xml, sizeof xml - 1));
    TRY(dclg_document_set_nested(doc, NULL, &edit));
    TRY(dclg_structure_edit_get(edit, &report));
    if (!report.changed) goto done;
    dclg_thread_target old = {S("/doclang[1]/heading[2]"), 0};
    TRY(dclg_structure_edit_translate(edit, old, &moved));
    if (!moved) goto done;
    fwrite(dclg_buffer_data(moved), 1, dclg_buffer_size(moved), stdout);
    TRY(dclg_document_set_flat(doc, NULL, &flat));
    TRY(dclg_structure_edit_get(flat, &report));
    if (!report.changed) goto done;
    rc = 0;
done:
    dclg_structure_edit_release(flat);
    dclg_buffer_release(moved);
    dclg_structure_edit_release(edit);
    dclg_document_release(doc);
    return rc;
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

Pass a zero-initialized `dclg_structure_options` with `struct_size` set to its size. Set `strict`, `repair` or `keep_inverse` to `1` when needed.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179) · [`dclg_document_read_xml`](../../include/doclang.h#L55) · [`dclg_document_set_nested`](../../include/doclang.h#L1044) · [`dclg_document_set_flat`](../../include/doclang.h#L1041) · [`dclg_structure_edit_get`](../../include/doclang.h#L971) · [`dclg_structure_edit_translate`](../../include/doclang.h#L977) · [`dclg_buffer_data`](../../include/doclang.h#L61) · [`dclg_buffer_size`](../../include/doclang.h#L62) · [`dclg_buffer_release`](../../include/doclang.h#L63) · [`dclg_document_undo_structure`](../../include/doclang.h#L980) · [`dclg_structure_edit_release`](../../include/doclang.h#L979) · [`dclg_document_release`](../../include/doclang.h#L52)

## Read a semantic index

Use an index for repeated queries on a single revision of the main XML. For a single pass, iterate directly on the document. Both share the [semantic reader](../../src/doclang/index_source.h) and [query implementation](../../src/doclang/index.h). The SDK creates no archive part.

```c
#include <doclang.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *xml = "<doclang><heading>A <bold>word</bold></heading>"
                      "<page_break/><text>Next</text></doclang>";
    dclg_span path = {"/doclang[1]/heading[1]", sizeof("/doclang[1]/heading[1]") - 1};
    dclg_document *doc = NULL;
    dclg_index *index = NULL;
    dclg_element *item = NULL;
    dclg_elements *cursor = NULL;
    dclg_element_view row;
    dclg_text_run run;
    dclg_element_filter filter = {0};
    filter.struct_size = sizeof(filter);
    filter.page = 2;
    int status = 1;
    if (dclg_document_empty(&doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, strlen(xml)) != DCLG_OK ||
        dclg_document_index(doc, NULL, &index) != DCLG_OK ||
        dclg_index_at(index, path, 0, &item) != DCLG_OK ||
        dclg_element_run(item, 1, &run) != DCLG_OK || run.start != 2) goto done;
    dclg_element_release(item);
    item = NULL;
    if (dclg_index_elements(index, &filter, &cursor) != DCLG_OK) goto done;
    for (;;) {
        if (dclg_elements_next(cursor, &item) != DCLG_OK) goto done;
        if (!item) break;
        if (dclg_element_get(item, &row) != DCLG_OK) goto done;
        fwrite(row.text.data, 1, row.text.size, stdout);
        dclg_element_release(item);
        item = NULL;
    }
    status = 0;
done:
    dclg_element_release(item);
    dclg_elements_release(cursor);
    dclg_index_release(index);
    dclg_document_release(doc);
    return status;
}
```

### Read a complete virtual item

Pass the delimiter XPath to [`dclg_index_item_text`](../../include/doclang.h#L344) for the full reading of one list item, table cell or transcript turn. Inline formulas appear in reading order. The [reader](../../src/doclang/reading.h) skips the element head and list marker, even with whitespace or comments around the marker. An empty item yields an empty string. A canonical path without a virtual item returns `DCLG_OUT_OF_RANGE`. The returned UTF-8 span is valid until you release the index.

The [whitespace rules](../../spec.md#content-encoding-and-whitespace-handling) apply separately to each block. Within one item the SDK joins the blocks without a separator. In the [shared example](../../tests/conformance/structured.dclg), `<text>North</text> <text>Sea</text>` reads as `NorthSea`. The table view joins nonempty component readings with a newline, yielding `North\nSea`. Component paths remain available. Within one virtual text block, `<bold>A</bold> <italic>B</italic>` reads as `A B`. Literal `<content>` retains its whitespace. A formula or code element can be inline with raw text or formatting, or form an independent block on its own.

```c
#include <doclang.h>
#include <stdio.h>

#define SPAN(s) (dclg_span){s, sizeof(s) - 1}

int main(void) {
    const char xml[] =
        "<doclang version='0.12'><list><ldiv> <marker>1.</marker> </ldiv>"
        "See <formula>x<superscript>2</superscript></formula> now</list></doclang>";
    dclg_span path = SPAN("/doclang[1]/list[1]/ldiv[1]"), text;
    dclg_span formula = SPAN("/doclang[1]/list[1]/formula[1]");
    dclg_document *doc = NULL;
    dclg_index *index = NULL;
    dclg_element *item = NULL, *math = NULL;
    dclg_element_view own, part;
    int status = 1;
    if (dclg_document_empty(&doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, sizeof(xml) - 1) != DCLG_OK ||
        dclg_document_index(doc, NULL, &index) != DCLG_OK ||
        dclg_index_item_text(index, path, &text) != DCLG_OK ||
        dclg_index_at(index, path, 1, &item) != DCLG_OK ||
        dclg_index_at(index, formula, 0, &math) != DCLG_OK ||
        dclg_element_get(item, &own) != DCLG_OK ||
        dclg_element_get(math, &part) != DCLG_OK) goto done;
    printf("%.*s\n", (int)text.size, text.data);           /* See x2 now */
    printf("%.*s\n", (int)own.text.size, own.text.data);   /* See now */
    printf("%.*s\n", (int)part.text.size, part.text.data); /* x2 */
    status = 0;
done:
    dclg_element_release(math);
    dclg_element_release(item);
    dclg_index_release(index);
    dclg_document_release(doc);
    return status;
}
```

Use `See x2 now` for display. For annotations, the offsets for `now` are still `[4, 7)` in `See now`. The formula has its own path and offsets in `x2`. Both readings belong to the same snapshot and stay available after a document edit.

**Reading and positions**

* The physical XML element and its implied cell, list item or turn are distinct records. On a delimiter path, pass 1 for `is_virtual` for the implied record. Its one-based ordinal is local to the host. Both records have the same real XPath. The virtual byte range includes the delimiter and stops before the next delimiter or the closing host tag.
* `parent_xpath` follows XML containment. `container_xpath` identifies the surrounding semantic block and `container_virtual` distinguishes an implied parent. The nearest enclosing surface has its own path. Use `within` for an inclusive XML subtree and `container` for direct semantic containment.
* Text describes the block's own reading. Containers expose children separately. Caption paths, descriptions and labels belong to the leading head. Locations are raw coordinate values with one resolution per coordinate. The bounding box is a derived envelope. Pages start at 1.
* Each run names its owner by XPath. Offsets are zero-based, half-open Unicode code-point intervals in the reading. A collapsed separator belongs to its first contributor. Check imported spans only when their producer uses this convention. Raw byte ranges refer to UTF-8 XML on the indexed revision. Unavailable ranges are reported in diagnostics.

**Lifetime and budgets**

The document caches a compact position map for traversal and a separate immutable snapshot for repeated queries. A committed XML change or reload invalidates the live cursor and cache. Old snapshots remain readable with their document ID and revision. Archive-only changes leave the XML revision alone. Keep mutable handles on one writer and serialize access through aliases.

An index request fails if it exceeds the element or byte budget. Defaults are 2,000,000 records and 1 GiB of accounted positions and record data. The byte count excludes the loaded DOM, allocator overhead and binding copies. A direct iterator keeps the position map, ancestor stack, current reading and at most one pending match. By default it returns every matching record in source order. Limit records with `limit` and clip text with `max_text_chars`. Clipping preserves the original length. Resume after a traversal pause or pass the zero-based `next_start` with the same filters on the same revision. Release each returned element and each iterator. Spans borrow their owning handles. Copy cursor diagnostics before advancing. Zero the filter, set `struct_size` and enable each requested limit with its presence bit. At a successful null result, inspect `dclg_elements_info` to distinguish a pause from the end. Initialize index limits before lowering a budget. A nonzero `location_count` also indicates a usable bounding box.

**Threads and headings**

Thread groups use host type and positive ID. Inspect ordered fragments, source paths, pages and virtual flags. Their derived text joins the individual readings with one newline, including empty readings. A reused ID across host types yields a diagnostic and separate groups. The [shared fixture](../../tests/conformance/index.dclg) shows a thread across two pages.

The [heading view](../../src/doclang/navigation.h) returns labels, levels, hierarchy depth, page, targets and parent paths without modifying the archive. A body heading’s parent is the nearest preceding body heading with a lower level. [Embedded headings](#include-embedded-headings) are optional leaves. It skips furniture, background elements and scoped field headings unless requested. These optional entries leave the section hierarchy unchanged. Optional table and picture caption entries attach to the current heading and leave the hierarchy unchanged. The TOC builder uses this same policy. The SDK recognizes a direct `head/title` as extension metadata. This convention appears in [informative Annex D](../../spec.md#metadata). A title is optional.

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_index`](../../include/doclang.h#L335), [`dclg_index_limits_init`](../../include/doclang.h#L334), [`dclg_index_info`](../../include/doclang.h#L337), [`dclg_index_diagnostic`](../../include/doclang.h#L338), [`dclg_index_at`](../../include/doclang.h#L339), [`dclg_index_span_matches`](../../include/doclang.h#L346), [`dclg_index_release`](../../include/doclang.h#L349), [`dclg_element_get`](../../include/doclang.h#L350), [`dclg_element_run`](../../include/doclang.h#L351), [`dclg_element_caption`](../../include/doclang.h#L352), [`dclg_element_release`](../../include/doclang.h#L353), [`dclg_document_elements`](../../include/doclang.h#L372), [`dclg_index_elements`](../../include/doclang.h#L375), [`dclg_elements_next`](../../include/doclang.h#L379), [`dclg_elements_info`](../../include/doclang.h#L380), [`dclg_elements_resume`](../../include/doclang.h#L381), [`dclg_elements_release`](../../include/doclang.h#L382), [`dclg_index_thread`](../../include/doclang.h#L396), [`dclg_index_thread_at`](../../include/doclang.h#L397), [`dclg_index_fragment`](../../include/doclang.h#L399), [`dclg_document_headings`](../../include/doclang.h#L456), [`dclg_index_headings`](../../include/doclang.h#L459), [`dclg_headings_count`](../../include/doclang.h#L462), [`dclg_headings_get`](../../include/doclang.h#L463), [`dclg_headings_release`](../../include/doclang.h#L465), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_element_filter`](../../include/doclang.h#L358), [`dclg_element_view`](../../include/doclang.h#L315), [`dclg_heading_options`](../../include/doclang.h#L438)

## Inspect tables and merged cells

The same [grid reader](../../src/doclang/index_table.h) handles a `table`, a table-like `index` and a chart picture's `tabular`. The chart data has no head of its own. This example looks up the right half of a merged cell.

```c
#include <doclang.h>
#include <string.h>

int main(void) {
    const char *xml = "<doclang><table><ched/>Q1<ched/>Q2<nl/>"
                      "<fcel/><description>Total</description>42<lcel/><nl/></table></doclang>";
    const char *path = "/doclang[1]/table[1]";
    dclg_document *doc = NULL;
    dclg_index *index = NULL;
    dclg_grid *grid = NULL;
    dclg_grid_summary info;
    dclg_cell_view anchor;
    dclg_span xpath = {path, strlen(path)};
    size_t i, headers[2], count;
    int status = 1;
    if (dclg_document_empty(&doc) != DCLG_OK ||
        dclg_document_read_xml(doc, xml, strlen(xml)) != DCLG_OK ||
        dclg_document_index(doc, NULL, &index) != DCLG_OK ||
        dclg_index_table_at(index, xpath, 0, &grid) != DCLG_OK ||
        dclg_grid_info(grid, &info) != DCLG_OK || !info.complete ||
        dclg_grid_find(grid, 1, 1, 1, &i) != DCLG_OK ||
        dclg_grid_cell(grid, i, &anchor) != DCLG_OK || anchor.column_span != 2 ||
        dclg_grid_headers(grid, 1, 1, headers, 2, &count) != DCLG_OK ||
        count != 2) goto done;
    status = 0;
done:
    dclg_grid_release(grid);
    dclg_index_release(index);
    dclg_document_release(doc);
    return status;
}
```

Rows and columns start at zero. Every OTSL cell token has an entry, including empty cells and covered positions. Pass 0 as the resolve flag to find the original position or 1 for the anchor. Iterate the flat indices from 0 through `count - 1`. For an unknown header count, call the header function with a null array and zero capacity first. Views borrow the grid. Release the element handle returned by the cell metadata accessor separately. A covered position has zero spans. Its anchor owns the full row and column spans. The token XPath stays physical. For a malformed grid, inspect diagnostics and individual positions. Ambiguous merges have no usable anchor.

The cell retains its virtual record with the original head, geometry and run offsets. The cell reading appends nonempty direct component readings to the virtual text with a newline between blocks. Component paths allow separate lookup of nested tables and pictures. For a structured cell, interpret character offsets on each original block.

Header candidates are an SDK convention. They stay within one fragment and follow source order. Candidates include earlier corner cells above and to the left, column headers above overlapping columns, row headers to the left of overlapping rows, and the latest preceding section marker. Resolve a covered position before selecting headers.

For a combined view, set the combined argument to 1. It stacks nonempty, rectangular fragments of the same host type and thread on strictly increasing pages, with matching column counts. Repeated headers stay in place. Ambiguous split cells, invalid merges or conflicting thread types prevent combination. Each position keeps the fragment XPath, page and local coordinates. See the [two-page fixture](../../tests/conformance/tables.dclg).

**API links** · [`dclg_document_empty`](../../include/doclang.h#L179), [`dclg_document_read_xml`](../../include/doclang.h#L55), [`dclg_document_index`](../../include/doclang.h#L335), [`dclg_index_table_at`](../../include/doclang.h#L418), [`dclg_grid_info`](../../include/doclang.h#L420), [`dclg_grid_cell`](../../include/doclang.h#L423), [`dclg_grid_find`](../../include/doclang.h#L430), [`dclg_grid_headers`](../../include/doclang.h#L434), [`dclg_grid_fragment`](../../include/doclang.h#L421), [`dclg_grid_diagnostic`](../../include/doclang.h#L422), [`dclg_grid_element`](../../include/doclang.h#L425), [`dclg_grid_component`](../../include/doclang.h#L426), [`dclg_grid_release`](../../include/doclang.h#L436), [`dclg_index_release`](../../include/doclang.h#L349), [`dclg_document_release`](../../include/doclang.h#L52), [`dclg_cell_view`](../../include/doclang.h#L411)

## Save after edits

A [main-document edit](../../src/doclang/dclx_model.h#L659) can make both the CSV tables and the companion documents stale. Default writes reject stale data. Follow the [consistency rules](../../spec.md#consistency-with-the-main-document). Review every affected companion and replace or clear it. Recompute annotations if text, offsets or paths changed. This example refreshes the sole summary after appending a paragraph.

```c
#include <doclang.h>
#include <stdio.h>

#define S(lit) ((dclg_span){(lit), sizeof(lit) - 1})
#define TRY(call) do { if ((call) != DCLG_OK) { \
    fprintf(stderr, "%s\n", dclg_last_error()); goto done; } } while (0)

int main(void) {
    int rc = 1;
    dclx_document *dclx = NULL;
    dclg_document *summary = NULL;
    dclg_node *text = NULL;
    dclg_buffer *path = NULL;

    const char xml[] = "<doclang><text>Body</text></doclang>";
    TRY(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &dclx));
    TRY(dclg_document_read_xml(dclx, xml, sizeof xml - 1));
    TRY(dclg_document_empty(&summary));
    TRY(dclg_document_read_xml(summary, xml, sizeof xml - 1));
    TRY(dclx_document_set_role(dclx, DCLG_SUMMARY, summary));
    TRY(dclg_text_create(S("Second"), &text));
    TRY(dclg_document_append_child(dclx, S("/doclang[1]"), text, &path));
    uint32_t flags;
    TRY(dclx_document_stale(dclx, &flags));
    if (flags & DCLG_ALLOW_STALE_SIDECARS) {
        const char revised[] = "<doclang><text>Body and second</text></doclang>";
        TRY(dclg_document_read_xml(summary, revised, sizeof revised - 1));
        TRY(dclx_document_set_role(dclx, DCLG_SUMMARY, summary));
    }
    TRY(dclx_document_write(dclx, S("updated.dclx"), 0));
    rc = 0;
done:
    dclg_buffer_release(path);
    dclg_node_release(text);
    dclg_document_release(summary);
    dclg_document_release(dclx);
    return rc;
}
```

**API links** · [`dclx_document_stale`](../../include/doclang.h#L658), [`DCLG_ALLOW_STALE_SIDECARS`](../../include/doclang.h#L628)

Check [`dclx_document_stale`](../../include/doclang.h#L658) before saving. The returned bit mask uses [`DCLG_ALLOW_STALE_ANNOTATIONS`](../../include/doclang.h#L627) and [`DCLG_ALLOW_STALE_SIDECARS`](../../include/doclang.h#L628). OR together only the bits you reviewed and pass the result to the writer. A blocked save reports [`DCLG_STALE_DCLX_DOCUMENT`](../../include/doclang.h#L37).

An override keeps the existing offsets, hashes and links. A [successful write](../../src/doclang/dclx_document.h#L64) resets the stale flags. The [writer still checks TOC targets](../../src/doclang/dclx_document.h#L333). If a target moved, update the fragment or clear the TOC before saving.

To start over with plain XML, use [`dclg_document_read_xml`](../../include/doclang.h#L55) on the DCLX document. The [XML replacement path](../../src/doclang/dclx_document.h#L36) clears annotations, roles and custom parts while retaining the embedded source. Use a fresh DCLX document when the source should also change.

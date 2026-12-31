# Native SDK and Python bindings

Python imports `doclang._native` from the wheel. The [nanobind adapter](../../src/python/native.cpp) calls the public C++20 API, which wraps the C99 ABI. The [Rust workspace](../../rust/README.md) links to that same ABI through generated declarations. Applications can install the [C and C++ SDK](#c20-sdk) separately.

See the [conformance register](native-conformance.md) for specification coverage and the [native performance report](native-performance.md) for reproducible timings, memory use and ZIP preservation checks.

The API guides cover [C](native-c-api.md), [C++](native-cpp-api.md), [Python](native-py-api.md) and [Rust](native-rust-api.md).

## Choose a consumer

The [installation check](#verify-the-installation) builds the C and C++ examples against a relocated SDK and runs both on [the XML fixture](../../tests/install/sample.dclg). The standalone Cargo workflow is in [the Rust guide](../../rust/README.md#build-and-run).

| Language | Entry point | Example |
| --- | --- | --- |
| Python | `pip install doclang` | [Edit an archive](../../doclang/README.md#native-dclx-editing-and-archive-access) |
| C99 | `find_package(Doclang CONFIG REQUIRED)` and `Doclang::c` | [Read XML and release the owned snapshot](../../tests/install/document.c) |
| C++20 | `Doclang::sdk` and `<doclang.hpp>` | [Load a document and compare its XML](../../tests/install/document.cpp) |
| Rust | `doclang` path dependency plus the installed library | [Read and write a DCLX document](../../rust/README.md) |

## Pin a native Python source build

Before a wheel release, a consumer can build this preview from Git. Use Python 3.10 or later, Git, a C++20 toolchain and the LibXml2 development files. On macOS, the Xcode Command Line Tools supply the compiler and SDK. On Ubuntu, install `build-essential` and `libxml2-dev`. The [isolated build](../../pyproject.toml) installs its Python build tools. [CMake](../../CMakeLists.txt) fetches missing pugixml and miniz sources, so a cold build needs network access.

Use the full 40-character SHA from the reviewed build in the consumer's `pyproject.toml`. Add the requirement to its existing dependency list and the source to its existing `tool.uv.sources` table.

```toml
[project]
dependencies = ["doclang>=0.12,<0.13"]

[tool.uv.sources]
doclang = { git = "https://github.com/doclang-project/doclang", rev = "<full-commit>" }
```

Lock once and commit both files in the consumer. If the project also uses Docling Core, lock a revision that accepts DocLang 0.12. In that case add `--upgrade-package docling-core` to the lock command. For a clean installation, run the sync in a copy containing only the project's metadata, lockfile and Python version file.

```sh
uv lock --upgrade-package doclang
uv sync --locked --cache-dir "$(mktemp -d)"
.venv/bin/python -I /path/to/doclang/utils/check_native_pin.py '<full-commit>' 0.12.1.dev1
```

Replace `<full-commit>` in both places. On Windows, use the interpreter in `.venv/Scripts`. The [installation check](../../utils/check_native_pin.py) verifies the Git origin, requested and installed revisions, distribution version and loaded extension. It exercises [index construction](../../doclang/_native.pyi#L532), [cell readings](../../doclang/_native.pyi#L470), [heading selection](../../doclang/_native.pyi#L488) and [quad lookup](../../doclang/_native.pyi#L584). A successful second `uv sync --locked` reuses the environment.

For maintainers, keep each tested commit reachable with a dedicated branch after CI passes on Linux, macOS and Windows. Leave that branch in place and use a new branch and development number for the next pin. Keep release tags for releases. When a suitable wheel is published, remove the Git source and refresh the consumer lockfile.

## Experimental C API

The public [C99 header](../../include/doclang.h) and its generated companion `doclang_version.h` are the build-tree contract. [The C consumer](../../tests/c/test_document.c) shows the error paths and the lifetime of a snapshot. Configure with `-DDOCLANG_BUILD_PYTHON=OFF -DDOCLANG_BUILD_C_TESTS=ON` and link `Doclang::c`. The target supplies both public include directories. The engine, XML dependencies and embedded schema are private.

### Compatibility and ownership

Call `dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)` using the constants from the consumer's headers. The library checks those three values before allocating. ABI 0 is experimental. Use the same ABI generation and major/minor release for the headers and loaded runtime. Rebuild native clients when those values change. New element names receive fresh codes without changing existing ones. Patch releases within the same major and minor share a loader name. `dclg_abi_version()` only identifies the ABI generation. The release numbers describe the package and are independent of the XML version in a document.

- A successful create transfers one reference to an initially unloaded document. Retain once per additional owner. Release once per reference. A retained handle shares document changes. Serialize reads, writes, retain and release on a document across all aliases. Independent documents can be used by different threads. The engine initializes libxml2 once, including for [concurrent first reads](../../rust/doclang/tests/parallel_xml.rs).
- Pass XML bytes in the document encoding and their byte count to `dclg_document_read_xml`. The caller owns the input through the call. A null pointer with zero bytes denotes empty input, which fails parsing. A null pointer with a positive size is an argument error. Parsing uses the engine's XML loader. A successful load alone makes no claim about schema validity.
- `dclg_document_xml` transfers an immutable buffer containing a copy of the current XML. A newly created document or one cleared by a failed parse returns a zero-length snapshot. Copy exactly `dclg_buffer_size` bytes from `dclg_buffer_data`. The view remains valid through subsequent reloads and document destruction until the caller invokes `dclg_buffer_release`. Use the library's release functions for both opaque types. Both accept null. A null buffer reports zero bytes and null data.
- Output pointers must address writable slots. On failure each supplied output slot is cleared. Release a previous owned value before reusing its slot. A malformed reload clears the document. A successful reload restores it.

### Status and diagnostics

A status call returns a signed 32-bit integer. On failure, copy the string returned by `dclg_last_error()` before the next status call on that thread. Each status call resets that diagnostic. Version access, buffer access, and release preserve it. The thread-local message is independent of the document's persistent parse diagnostic. An oversized message is replaced by a fixed fallback. Exceptions are translated inside the shared library.

| Status | Meaning |
| --- | --- |
| `DCLG_OK` | The operation succeeded. |
| `DCLG_INVALID_ARGUMENT` | A document, required output slot or byte span was invalid. |
| `DCLG_VERSION_MISMATCH` | ABI, major or minor differs from the loaded library. |
| `DCLG_INVALID_XML` | Parsing failed or the required DocLang root was missing. |
| `DCLG_OUT_OF_MEMORY` | The C++ implementation raised an allocation failure. |
| `DCLG_INTERNAL_ERROR` | An unexpected exception or exhausted reference count prevented the operation. |

## C++20 SDK

The [public wrapper](../../include/doclang.hpp) uses the C ABI for every operation. Build once with Python disabled to install the shared library, C and C++ headers, release constants, CMake targets and pkg-config file.

```sh
cmake -S . -B build/native -DDOCLANG_BUILD_PYTHON=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel
cmake --install build/native --config Release --prefix "$PWD/build/sdk"
```

Point the consuming project's `CMAKE_PREFIX_PATH` at the installed prefix. Keep the include, library and executable install directories relative to that prefix so the tree can move as a unit. On Windows, put the installed `bin` directory on `PATH` when running executables. On Unix, add the installed library's `pkgconfig` directory to `PKG_CONFIG_PATH` for `pkg-config --cflags --libs doclang`.

```cmake
find_package(Doclang CONFIG REQUIRED)
target_link_libraries(reader PRIVATE Doclang::sdk)
```

Link C99 programs to `Doclang::c`. Both targets are also available through `add_subdirectory`. The SDK target supplies the C++20 requirement and links the C library. A versioned CMake request accepts compatible patches within the requested major and minor release.

```cpp
#include <doclang.hpp>
#include <iostream>

int main()
{
    doclang::DoclangDocument document("<doclang><text>Hello</text></doclang>");
    auto snapshot = document.xml();
    auto alias = document;
    alias.read_xml("<doclang/>");
    std::cout << snapshot << '\n' << document.xml() << '\n';
}
```

### Document ownership

- Copies share a mutable handle. Serialize calls across aliases, including copies and destruction. A move transfers the reference and clears the source. A moved-from object supports destruction and reassignment. Reading it throws `doclang::InvalidArgument`.
- `xml()` returns an owned string. In the example the original text survives in the snapshot, and the document now contains the empty root. The wrapper releases the intermediate C buffer even if constructing the string throws.
- `DoclangDocument::adopt` consumes one owned reference from the same compatible library and rejects null. `DoclangDocument::adopt_optional` maps null to `std::nullopt`. A present, unloaded document has an empty XML string. Check the C status before adoption. A null result caused by an error must be handled as an error.
- `get()` borrows the handle. To pass it to an owner that outlives this object, retain a separate reference first.
- Malformed input clears the document and throws `doclang::InvalidXml`. The handle can be reused. `doclang::VersionMismatch` reports an incompatible library. Catch `doclang::Error` for DocLang statuses and read `status()` and `what()` for the code and copied diagnostic. Allocation failures raise `std::bad_alloc`.

### Verify the installation

With C++ tests enabled, run `ctest --test-dir build/native -C Release -L sdk --output-on-failure` for the [lifetime tests](../../tests/cpp/test_sdk.cpp). Use the [relocation test](../../tests/install/verify.cmake) to build the standalone [C](../../tests/install/document.c) and [C++](../../tests/install/document.cpp) consumers from an independent directory. It requires pkg-config on Unix.

```sh
cmake -DBUILD_DIR=build/native "-DWORK_DIR=${TMPDIR:-/tmp}" -P tests/install/verify.cmake
```

## Versions, vocabulary and traversal

Use `DCLG_ELEMENT`, `DCLG_ATTRIBUTE` and `DCLG_OTSL` for name lookup. The header assigns fixed positive IDs per family. Unknown spelling succeeds with ID zero. A bad family or an unknown numeric ID is an argument error. The returned XML spelling is a static, read-only string. Both short and XML spellings are accepted for OTSL. The SDK uses scoped enums and optional inverse lookups. Version pairs use unsigned 32-bit components and numeric ordering.

Pass spans by value as a pointer and byte count. A null pointer with a nonzero count is invalid. Text inputs reject embedded zero. Lookup returns a snapshot of the selected content in auto, text or doclang mode. A miss returns an empty string. Copy the persistent document error to distinguish a miss from empty text. Check the presence flag before reading a version, page or box. The default constructor is unloaded and `DoclangDocument::empty()` constructs a versioned root.

Children preserve the list element. Item cursors expand list entries, optionally below an XPath or on a one-based page. A cursor retains the engine. A successful next transfers one item reference or null at exhaustion. Releasing the cursor or advancing it leaves previously returned items intact. Check for `DCLG_STALE_CURSOR` after changing the document. The SDK maps it to `StaleCursor`. Bounded nodes return an independent snapshot of 1–100000 requested records with a text budget of 1–1048576 Unicode code points per node. The default limits are 1000 and 65536. Record boxes retain floating-point coordinates. Item boxes are rounded. Spans in a view remain valid until its item or record set is released. Release cursors, items and node sets with their respective release calls. An out-of-range record index gives `DCLG_OUT_OF_RANGE`.

The [C probe](../../tests/c/test_traversal.c) and [SDK probe](../../tests/cpp/test_sdk_traversal.cpp) exercise the public handles. The [Annex A inventory](native-conformance.md#annex-a-vocabulary) checks every named element against independently authored examples.

### Indexes and exact edits

A [document index](native-cpp-api.md#read-a-semantic-index) owns the selected revision's element records, text runs, headings, threads and table views. A live cursor checks for edits on every advance. The positional prepass also supports a streamed visit without materializing every text run. A count or byte limit can leave the result incomplete. Check the completion flag before inferring that no match exists.

Use [property batches](native-cpp-api.md#apply-and-undo-a-batch) for one atomic generation change. Exact mode retains the original UTF-8 spelling outside the requested spans. Request an inverse before applying the edits to recover original spellings. A [preserving archive copy](native-cpp-api.md#save-a-preserving-copy) retains clean compressed members and can verify their integrity separately.

## Detached nodes and document edits

`dclg_node` owns an independent XML fragment. Use `dclg_node_element` for a named element and `dclg_node_from_xml` to parse one non-document element. Typed constructors create editable text, formula, heading, footnote, field region and item, picture, list and table nodes. C callers can convert a vocabulary ID to a name with `dclg_vocabulary_name`. The SDK accepts enum values directly. Typed list, picture and table operations check the constructor kind and reject mismatches. Release one reference per create or retain. Copies of an SDK node share the detached object.

Use `dclg_document_node_at` to copy a non-root element, including its attributes, head metadata and children. The result is a generic detached node. Use `dclg_node_set_attribute` to change a heading level or `dclg_node_set_text` to replace direct text, CDATA and literal content. The latter preserves metadata and rejects styled spans and structural children. The [shared writer](../../src/doclang/reading.h) protects significant whitespace in new text and captions. New source and link values use [escaped IRI references](../../src/doclang/content.h). Use `dclg_document_replace` to copy the result back into its original position. The SDK exposes `DoclangDocument::node_at`, `Node::set_text` and `DoclangDocument::replace`. See the [C](native-c-api.md#replace-an-element), [C++](native-cpp-api.md#replace-an-element), [Rust](native-rust-api.md#replace-an-element) and [Python](native-py-api.md#replace-an-element) examples.

Append, prepend, relative insertion and replacement copy the supplied subtree. Later changes to the detached node leave the document intact. These operations return the new one-based XPath in an owned buffer. Changing the tag can renumber later siblings. Deletion returns only a status. Missing targets give an out-of-range error. Selecting a text run as an element, deleting or replacing the root, inserting beside it or using a node as its own child gives an argument error.

Six XPath setters handle common edits directly. `set_label` changes or clears a host label. `set_heading_level` changes a positive level without altering inline content. `set_description` writes or removes the host description while preserving captions and cell metadata. `set_picture_classification` sets `chart` or `undefined` and optionally updates the label. `set_picture_tabular` copies the table body and selects `chart`. Clear the data before changing away from `chart`. The [C](native-c-api.md#update-element-properties), [C++](native-cpp-api.md#update-element-properties), [Rust](native-rust-api.md#update-element-properties) and [Python](native-py-api.md#update-element-properties) examples use the same document.

For rotated or skewed content use `quad` and `set_quad`. They read and write the four ordered [corners](../../spec.md#location) as raw integers. The axis-aligned `bounding_box` is a separate calculation. See the examples in [C](native-c-api.md#read-and-edit-rotated-text), [C++](native-cpp-api.md#read-and-edit-rotated-text), [Python](native-py-api.md#read-and-edit-rotated-text) and [Rust](native-rust-api.md#read-and-edit-rotated-text).

Successful edits invalidate document cursors and mark populated DCLX annotation tables and companion documents stale. Even when the XPath stays the same, check instance character offsets and TOC titles and levels. Rebuilding the TOC leaves all other review flags intact. Failed replacements preserve the tree, cursors and review state.

List and grid indexes start at zero. Insertion at the current size appends. An ordinary cell mutation requires a simple rectangular grid. A table must retain at least one row and one column. Use `set_cell` to replace content and `append_to_cell` to keep earlier content. Clearing the original table after adding it to a picture leaves the copied table intact. See [C editing](../../tests/c/test_editing.c) and [SDK editing](../../tests/cpp/test_sdk_editing.cpp).

## Validation reports and insertion sites

`dclg_validate_xml`, `dclg_document_validate`, `dclg_node_validate_local` and `dclg_node_validate_in` each produce one owned, immutable report. Inspect `dclg_report_get` and each zero-based XSD or Schematron entry before `dclg_report_release`. An invalid document returns a successful call with a negative report. A missing required handle, an unknown option bit, both exclusive modes or an invalid site discriminator produce an argument error.

Zero flags enable both validators. The standard namespace may be omitted. The legacy empty-namespace flag remains accepted. Parsing and the DTD/entity rejection policy still apply with Schematron alone. XSD entries carry the line and diagnostic. Schematron entries carry the assertion ID, location and diagnostic. The first message uses the engine's XSD-first ordering. SDK reports own all fields after the C report and inputs have been released. The SDK's `ok()`, `first_error()` and `is_valid()` cover the boolean and diagnostic forms.

For a DCLX use [`dclx_document_validate_with`](../../include/doclang.h#L731) or `validate_archive` with both XML phases. This returns the same structured issue format as XML validation. Each finding identifies its phase, severity and affected part. The report's version fields and separate XSD and Schematron lists describe the main document. Read the combined issue list for sidecars, missing assets, stale annotations and OPC findings. The [same example](native-cpp-api.md#check-an-archive-before-saving) runs through the public SDK.

Local scope omits context-dependent checks. Contextual validation stages the node on a private document copy at append, prepend, before, after or replacement (`DCLG_REPLACE`). Use `InsertionSite::replace(path)` to validate a replacement before applying it. An unresolved target becomes a contextual issue. The operation leaves both originals and existing cursors intact. See [validation matrix](../../tests/conformance/validation.tsv), [C lifetime checks](../../tests/c/test_validation.c) and [SDK corpus tests](../../tests/cpp/test_sdk_validation.cpp).

The engine implements the 30 assertions in the bundled Schematron. The [shared matrix](../../tests/conformance/validation.tsv) supplies a passing and failing input for each assertion. Coordinates may lie beyond the page. Each consecutive run of four coordinates describes a box, and eight describe a strictly convex clockwise quadrilateral. Coordinates use the effective resolution of each axis. Track turns restart at a block divider or voice change. Untimed audio is valid, and a timed audio clip needs both endpoints.

The C element codes for `redaction` and `surface` are 69 and 70. Python appends them at 68 and 69 because the C API reserves zero for an unknown name. Existing IDs retain their values.

## DCLX I/O and snapshots

Create a DCLX document with `dclx_document_create` using the same three version constants as document creation. The resulting handle accepts all document operations, including validation, edits, XML reload and traversal. Retain and release through the document API. A plain document passed to a DCLX operation is an argument error. In C++, `DoclangXDocument` shares the document through ordinary copies. `DoclangXDocument(original_document)` starts with an independent copy of its current XML.

- `read` accepts a length-delimited file path and selects XML or DCLX by extension. `read_bytes` expects a DCLX archive. Both use the engine reader. Start with `dclg_archive_limits_init(sizeof(limits), &limits)` or pass null for native defaults. Set maximum archive bytes, entries, entry bytes, expanded total and compression ratio independently. An empty or malformed ZIP and a rejected limit produce `DCLG_INVALID_DCLX_DOCUMENT` for bytes. File reader failures produce `DCLG_IO_ERROR`. Query the document diagnostic before reusing it. An unsuccessful archive load discards partial markup and annotation tables. A subsequent write requires a successful load.
- Original source handling follows the [Annex B relationships](../../spec.md#original-source-optional). Inspect the owned [metadata snapshot](native-c-api.md#inspect-and-extract-the-original) before requesting bytes. Reuse an existing part by binding it to the source role. Legacy fixed paths require explicit migration.
- A file-backed archive keeps a read-only stream open for lazy access. Keep the input unchanged until the document is released or reloaded. A bytes-based read takes a private copy. Confine each document and its cursors to one thread. Metadata and returned byte buffers are independent snapshots.
- The SDK uses length-aware strings for opaque payloads including embedded zeros. A successful read of a missing source returns two null handles. A present source transfers two independent buffers for bytes and MIME type. Supply distinct outputs and release both. XML replacement snapshots and restores the original source, including a present zero-length payload, while clearing annotations and auxiliary parts.
- Read raw parts with `dclx_document_part` or ask for checked UTF-8 using `dclx_document_part_text`. Absence returns null. An empty part returns a real buffer of size zero. All outputs survive owner disposal. Both setters in the SDK use the binary-safe part writer with an explicit content type. Use dedicated APIs for XML, annotation tables, ZIP metadata and original source. Removing a custom part also removes its content-type override. Archive paths describe the stored parts. Annotation paths are the supported reserved names. Both calls return string snapshots whose spans live until `dclg_strings_release`.
- Companion roles are summary, table of contents, concepts and references. The four role constants are stable across C and C++. Set stores a parsed snapshot. Get returns a separate editable document or null when absent. Release each detached document independently. A failed table-of-contents target check preserves the previous role.
- `dclx_document_stale` returns independent annotation and sidecar bits. Default writes refuse unresolved stale state with `DCLG_STALE_DCLX_DOCUMENT`. Supply only the reviewed overrides. A successful write records the current generation. Editing through a base document alias has the same effect as editing through a DCLX handle. The two write overrides leave TOC target checks active.
- Generate `annotations/toc.dclg` from the main document with `dclx_document_create_toc`. An existing TOC is kept unless you request a rebuild. Body headings include those in groups and surfaces. Select `DCLG_TOC_WITH_NESTED` to include headings inside other blocks as leaves. See the examples for [C](native-c-api.md#generate-a-table-of-contents), [C++](native-cpp-api.md#generate-a-table-of-contents), [Rust](native-rust-api.md#generate-a-table-of-contents) and [Python](native-py-api.md#generate-a-table-of-contents).
- DCLX validation returns an owned issue collection. Each issue borrows its code, part path and message from that collection. Zero errors means success. Advisory warnings have separate accessors. The SDK copies the issues into a `DclxReport`. The status call itself can succeed for a structurally invalid DCLX document. See [binary ownership tests](../../tests/c/test_dclx.c) and [archive and role tests](../../tests/cpp/test_sdk_dclx.cpp).

The [DCLX engine](../../src/doclang/dclx_document.h) is shared by both adapters. The conformance ZIPs exercise parent traversal, repeated document names, embedded zeros in entry names, 10000 expanded bytes in 28 compressed bytes and broken package metadata. The compression limit compares the exact ratio, including the fractional part.

## Annotation snapshots and table coordinates

Each table supports whole-table replacement, append, indexed update and deletion. The examples show how to write an annotated document, reopen it and edit related rows in [C](native-c-api.md#edit-annotation-tables), [C++](native-cpp-api.md#edit-annotation-tables), [Rust](native-rust-api.md#edit-annotation-tables) and [Python](native-py-api.md#edit-annotation-tables). Each setter copies its inputs. Use indexes from the full table. After changing the XML, replace each reviewed table to refresh its stale status.

- Call `dclx_document_overview` for DCLX state, record counts and sidecar flags. Release the returned source path with `dclg_buffer_release`. The SDK copies the path into `DclxOverview`.
- The four `dclx_document_query_*` calls return properties, instances, entities and relations in archive order. Derived entities follow the engine’s aggregation order. Pass a null filter for every row. For a filtered request, initialize the corresponding structure with e.g. `dclg_instance_filter_init(sizeof(filter), &filter)`. Short inputs fail with `DCLG_INVALID_ARGUMENT`. Larger inputs use the known prefix. The caller owns the filter and input spans for the duration of the call.
- Filters combine all supplied conditions. Empty strings and zero hash selectors disable their respective conditions. Substring matching is case-sensitive. Confidence and count thresholds are inclusive. A successful empty query returns a snapshot with size zero. Use the typed size and get functions with zero-based indexes. Each row borrows its strings from the snapshot until its matching release call. The DCLX document can be changed or released independently. The SDK returns vectors of owning records. Empty strings stay empty and hashes and offsets retain all 64 bits.
- `dclg_hash` includes every supplied byte, including embedded zeros. `dclx_document_table_coordinates` returns a presence flag and zero-based row and column. A missing target sets the document error. A resolved node outside the table clears the error. Both yield absent coordinates, represented by an empty optional in the SDK.

## Rust consumers

The [Rust workspace](../../rust/README.md) links the installed DocLang shared library. The [raw crate](../../rust/doclang-sys/src/lib.rs) uses the checked-in declarations generated from the installed header. The [safe crate](../../rust/doclang/src/lib.rs) checks compatibility before creating objects, copies thread-local errors immediately and releases native handles on drop. Applications can inspect both the stable status category and the original numeric code.

Cloning a DCLG document, DCLX document or detached node retains a shared reference. Cursors retain the owner and reject subsequent edits. Snapshot records and validation issues own their text. Returned bytes borrow an independent buffer until it is dropped. See [the workspace guide](../../rust/README.md#build-and-run) for the build variable, loader paths and a safe round trip, and [the ABI probe](../../rust/check_abi.py) for the layout checks.

## Building the Python extension

Build with Python 3.10 or newer and a C++20 toolchain. The isolated build installs scikit-build-core and the pinned nanobind package. CMake resolves LibXml2 and uses installed targets or fetches the pinned pugixml and miniz sources. For SDK-only builds, set `DOCLANG_BUILD_PYTHON=OFF` to skip Python discovery.

```sh
work=$(mktemp -d)
export UV_PROJECT_ENVIRONMENT="$work/venv"
uv sync --frozen --no-default-groups --group ci --no-install-project --python 3.13
python="$UV_PROJECT_ENVIRONMENT/bin/python"
uv build --wheel --python "$python" --out-dir "$work"
uv pip install --python "$python" --no-deps "$work"/*.whl
uv pip install --python "$python" nanobind==3.1.0
"$python" -I utils/check_native_stubs.py
"$python" -I -m pytest --import-mode=importlib tests
```

The wheel installs the extension beside its matching shared library. Upgrade or roll back the complete wheel so the loader finds the matching runtime. The Python package import path stays `doclang._native`. Python enum members compare by equality and `int(member)` exposes the stable Python ordinal.

The [maintained stub](../../doclang/_native.pyi) preserves overloads and typed annotation rows. The [reviewed stub snapshot](nanobind.pyi.txt) comes from nanobind 3.1.0 stubgen on CPython 3.13 with private symbols enabled. Compare the installed module with both files using the command above. After reviewing a deliberate API change, run the same command with `--update` to regenerate the snapshot and inspect the diff.

The [operation ledger](native-api.tsv) checks 500 names including registered members, enum values and package exports. The [binding tests](../../tests/test_binding_parity.py) also compare observable values against the [last matching snapshot](../../tests/conformance/python-api.json) captured with both binders. That fixture preserves dictionary order, Unicode, integer hashes and source bytes. Review changes against the shared [operation corpus](../../tests/conformance/cases.tsv) before updating it.

### Rolling back a release

Reinstall the last verified wheel as a unit. The final dual-binding source revision was [the passing CI revision](https://github.com/doclang-project/doclang/actions/runs/52254519100). To rebuild that version, use a separate checkout of its exact commit and the matching build requirements. Verify the module and library together with the wheel checks below.

## Installed wheel checks

Run `uv build --sdist` and `python utils/check_sdist.py dist/*.tar.gz` in a clean checkout. Unpack the source archive into an empty directory and build the wheel there. The [CI workflow](../../.github/workflows/ci.yml) uses auditwheel on Linux, delocate on macOS and delvewheel on Windows. Set `wheel` to the repaired file and run the following with the target Python interpreter.

```sh
python utils/check_wheel.py --wheel "$wheel" --report wheel-results.json
```

The [wheel test](../../utils/check_wheel.py) requires uv, CMake and either nm or dumpbin. It creates four isolated environments and tests the installed library, annotation queries, UTF-8 edits, validation and archive round trips. The export check compares the installed runtime with the public C declarations. The SDK headers and build configuration ship separately. CI stores the dependency inspection and test output in each wheel's JSON report.

The [last two-binding CI run](https://github.com/doclang-project/doclang/actions/runs/52254519100) passed every combination of CPython 3.10–3.14, operating system and adapter. Each of the 30 wheels passed four clean installations. The 15 nanobind jobs retain the same dependency, loader and round-trip checks.

Pre-removal results on macOS arm64 with CPython 3.13, using two repaired wheels built from the same source archive:

| Install | pybind11 | nanobind | CLI | Schematron |
| --- | --- | --- | --- | --- |
| `doclang` | Passed | Passed | Install guidance | Missing-backend diagnostic |
| `doclang[cli]` | Passed | Passed | Help and XSD | Missing-backend diagnostic |
| `doclang[schematron-saxon]` | Passed | Passed | Install guidance | Passed |
| `doclang[cli,schematron-saxon]` | Passed | Passed | Help, XSD and full validation | Passed |

Each historical wheel contained a single ABI-versioned runtime beside the extension. The nanobind extension loaded it through `@loader_path`. The historical extension embedded the engine. Both builds used system LibXml2 and statically linked pugixml and miniz. The step 8 suites reproduced the [historical failures](#historical-failures-resolved-during-the-switch). The final two-backend run resolved all 12 failures.

## Historical baseline

The isolated build used a Git archive of `ee15c2f` with the already approved annotation changes from the working tree overlaid before building. Those changes affect the extension, stubs, record types, DCLX tests and changelog. A plain checkout of this commit returns DataFrames. Use the modified baseline when comparing backends. The temporary checkout excluded the developer environment and reference repositories.

The baseline ran on macOS arm64 with CPython 3.13.18, pytest 8.4.2, AppleClang 21 and LibXml2 2.9.13. Run the first command block in the plan, then run `uv run --no-sync python -m pytest -q --tb=no` independently because the hook chain stops at the first formatting failure. Run formatting hooks in a disposable copy because Ruff can edit files.

| Check | Observed outcome |
| --- | --- |
| Frozen CI group and editable extension | Installed successfully. The CI group pulls pandas transitively. An additional Python 3.12 native test run blocked pandas imports. |
| CMake, Python disabled, both test switches enabled | Build succeeded. Six core tests and one validation test passed. |
| Full pytest | 946 passed, 17 skipped, 12 failed. One duplicate ZIP member warning from the malformed archive test. |
| Six native Python files with pandas blocked | 171 passed and the same 12 failed. All nine X-document tests passed. |
| Pre-commit | After formatting the record change, Ruff formatting and lint, clang-format, mypy, reference sync and lock checks passed. Pytest ran separately against the rebuilt extension and reproduced all 12 failure IDs with 946 passes and 17 skips. All seven C++ tests passed again. |
| Shared table | All 14 cases matched the extension in direct Python probes at that revision. |

### Historical failures resolved during the switch

These historical failures were resolved during the step 9 review. The native engine adopted the current location and track rules, added surface head validation and completed the XSD vocabulary. Keep the original IDs below for historical comparisons. The wheel checks require passing tests on both backends.

```text
tests/test_native_validation.py::test_native_matrix_covers_every_schema_assertion
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_location_off_page]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_location_quad]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_surface]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_blocks_out_of_order]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_chapters_same_start]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_cue_block_empty]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_cue_block_without_timestamp]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_mixed]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_semantic_transcript]
tests/test_native_validation.py::test_existing_valid_fixtures_pass_native_rules[ok_track_turn_element_head]
tests/test_native_vocabulary_version.py::test_vocabulary_covers_schema_elements_and_attributes
```

### Performance reference

Single local sample for trend comparison. A fresh process took 44.3 ms to import doclang. With `tests/data/valid/ok_caption_multiple.dclg` read into memory as XML, the median of five batches of 100 operations was 1.02 µs per document construction, 15.31 µs per `list(d)`, 33.10 µs per `d.validate()` and 2565 µs per `x.read_bytes(b) and x.write_bytes()` where `x = DocLangXDocument(d)` and `b = x.write_bytes()`. Process peak RSS was 37,126,144 bytes for the combined run. These measurements are descriptive and carry no CI thresholds.

### Default switch measurements

We rebuilt the step 1 commit and the two backends available at the time on the same macOS arm64 host with CPython 3.13, Release builds and delocate. Each column shows the median across five fresh processes, except for the compressed wheel size. Each process used the XML and archive fixture above and measured five batches of 100 operations. Construction includes parsing the XML string. Peak RSS covers the combined workload.

| Wheel | Import (ms) | Parse (µs) | Iterate (µs) | Validate (µs) | Archive (µs) | Peak RSS (bytes) | Wheel (bytes) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Step 1 `b720b5b` | 34.83 | 0.886 | 13.59 | 30.18 | 1449.5 | 36,405,248 | 567,721 |
| Step 9 pybind11 | 35.48 | 0.864 | 13.63 | 28.50 | 1473.9 | 36,732,928 | 841,644 |
| Step 9 nanobind | 36.42 | 0.689 | 11.84 | 31.23 | 1468.2 | 36,651,008 | 523,109 |

Compared with the step 9 pybind11 build, nanobind reduced wheel size by 38% and sped up parsing and iteration. Validation took 2.73 µs longer per call. Import took about 1 ms longer and archive time varied by less than 1%. We accepted the validation cost for this switch given the smaller distribution and faster traversal.

## Reading the operation ledger

[The TSV inventory](native-api.tsv) has 500 rows for the module's own functions, registered methods, constructors, properties, protocol helpers and enum members. Inherited operations use the defining class row. The package export column refers to the top-level symbol or owning class. The package additionally exports `DoclangXDocument` as an alias of `DocLangXDocument`. Preserve identity and Python inheritance. Exclude compiler internals, pickle plumbing and the pybind11 conduit from the SDK.

[The checker](../../utils/check_native_stubs.py) compares every runtime signature, including overloads and argument modes, to [the nanobind declarations](nanobind.pyi.txt) generated from the installed wheel. It compares the public type column to the [maintained Python stubs](../../doclang/_native.pyi). The table also records inherited enum operations and the runtime-only helpers. Read it as tab-separated text without CSV quoting. Overloads use a vertical bar with spaces.

The final column identifies a concrete test as `module::function` in [tests](../../tests). [Binding parity](../../tests/test_binding_parity.py) checks for duplicate rows, missing test functions and mismatched exports or enum ordinals. The named test is a starting point for reviewing behavior. One row can represent several overloads. Run the [installed-wheel checks](#installed-wheel-checks) after changing a registration.

### Compatibility decisions

- The module keeps the private hash helper and the public `DocLangXDocument.hash` method. The iterator follows Python's iterator protocol.
- Preserve Python enum ordinals independently of C vocabulary codes. The two new XSD element names append to both lists. Keep the Python escape for `class_`.
- Call `xml_name` with one positional value. Pass `xpath` by keyword to `at`. Test integer range errors and archive byte limits alongside ordinary calls.
- The XML validation helper accepts strings and bytes. The maintained Python overlay gives traversal records, DCLX diagnostics and annotation rows their typed dictionary fields. An empty query returns `[]`.

## Ownership and observable behavior

| Operation | Baseline and wrapper obligation | Shared case or Python evidence |
| --- | --- | --- |
| Create and load | A default document can be invalid. The empty factory creates a valid version 0.12 root by default. The declared version of an existing unversioned document is absent. Malformed XML reload returns false, clears XML, invalidates the document and records a parse diagnostic. A successful subsequent read clears the diagnostic. | doc.empty, doc.reload and test_parse_errors_and_recovery |
| Lookup | A missing path yields an empty string and sets last_error. A successful text lookup yields decoded content. Retain the distinction from invalid call arguments. | doc.lookup, doc.missing |
| Edit | Insertion and replacement copy the detached node, return a one-based XPath and permit reuse of the input. Later edits of the input leave the inserted content intact. Rejected edits preserve the tree. | edit.copy, test_empty_parent_and_failed_edits and test_replace_detached_element |
| Traverse | A live cursor keeps the owner alive. An edit after cursor creation must be detected before the next dereference. Python raises RuntimeError containing the change diagnostic. Normal exhaustion raises StopIteration. Bounded traversal rejects a zero limit with ValueError. | cursor.owner, cursor.changed, doc.bounds |
| Validate | A well-formed document may still fail schema checks. Return a report with scope, separate XSD and Schematron issues and first error. The invalid fixture parses successfully. Compare structured line numbers and issue identifiers across libraries. Localized XML diagnostic prose may differ. | validation.good, validation.bad |
| DCLX | Constructing an archive from a document snapshots its XML. Getting a role returns a detached document. Clearing a role yields None on a subsequent get. Loading plain XML resets DCLX state. Distinguish missing source, empty bytes and arbitrary binary bytes. | archive.copy, archive.source and test_sidecars_clear_and_plain_xml_replaces_dclx_state |
| Write and query | Preserve stale-write rejection, per-category override flags, filters and exact hash values. Compare archive entries by path and decompressed bytes, excluding variable ZIP timestamps. | archive.empty, archive.hash and test_dclx_tables_queries_and_round_trip |

## Shared case format

Read [cases.tsv](../../tests/conformance/cases.tsv) as UTF-8 with one header, literal tabs and JSON arguments and expectations. Fixture paths are relative to the repository root. The built-in fixtures are the empty factory, a new DCLX document and a text document containing `<doclang><text>A</text></doclang>`. Each case gets a fresh fixture. Compare the expected subset of fields exactly. Interpret diagnostic strings as required substrings. For failed reload compare the diagnostic prefix before the colon. For a missing lookup also require an empty return. Rejected means a false result, invalid_argument means an input error and stale means an invalidated iterator. The validation.bad result is a successful report call with a negative validity flag.

For edit.copy, append a text node under /doclang[1], modify the original node and look up the returned path. For cursor.owner, release the original document reference before advancing. For cursor.changed, create the cursor and append another text node before advancing. For archive.copy, wrap the text document, append to the original and count the DCLX document’s items. For archive.source, wrap an empty document with the given source, write to bytes and read into a fresh DCLX document. Decode the returned bytes as hex for comparison. Preserve exact unsigned integers when parsing expected JSON.

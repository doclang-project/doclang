# Refactor the DocLang native backend

**Status** All nine steps implemented. Historical reference checkout `.references/docling-pdf` at `97224a3`. Paths below are relative to the respective repository roots. The reference is design input only. Builds and tests run from a clean DocLang checkout.

**Goal** Ship one native implementation that applications can use from C, C++, Python and Rust. Preserve the existing Python surface and document semantics. Keep the DocLang file format, schema evolution and Python-only functionality outside this migration. The original design and historical measurements are preserved below. See the [native API guide](../../docs/api/native.md) for the current build and compatibility contract.

## Implementation status

| Step | State | Evidence |
| --- | --- | --- |
| 1. Baseline | Completed and pushed in `b720b5b` | All eight annotation readers and queries return lists of typed dictionaries. The 292-entry ledger and 14 shared cases capture the migration baseline. All seven C++ tests passed. Pytest recorded 946 passes, 17 skips and 12 [known failures](https://github.com/doclang-project/doclang/blob/3867ba6851dd7751b086fa33b11666fe9ee8345b/docs/api/native.md#historical-failures-resolved-during-the-switch). |
| 2. Language-independent operations | Implemented and verified against step 1 in `afbce16` | The Python-disabled build passed all nine C++ tests. The rebuilt wheel reproduced the same 12 pytest failures with 946 passes and 17 skips. No new failure IDs. |
| 3. Shared library | Implemented and tested on macOS in `ed731c9` | The C99 consumer and export check passed alongside all nine C++ tests. The Python wheel matched the baseline. Linux and Windows export checks run in CI. |
| 4. C++ SDK and native installation | Implemented and tested on macOS | All 12 native tests passed. C99, C++20 and pkg-config consumers round-tripped the shared XML fixture after relocation. The wheel reproduced all 12 baseline failures. |
| 5. Native feature groups | 5a–5e | See the per-group verification below. |
| 6. Parallel Python builds | Implemented and compared on macOS | Both wheels match the documented failure set. CI checks signatures and installed-wheel parity. |
| 7. Rust consumers | Implemented and tested on macOS | [Safe and raw APIs](../../rust/README.md), installed SDK, shared fixtures, ABI checks and binding regeneration. |
| 8. Release artifacts | Verified on Linux, macOS and Windows | [Installed wheel checks](../../docs/api/native.md#installed-wheel-checks) on CPython 3.10–3.14 with both adapters and four dependency sets. |
| 9. Switch and retirement | Nanobind is the sole Python binding | [Measurements](https://github.com/doclang-project/doclang/blob/3867ba6851dd7751b086fa33b11666fe9ee8345b/docs/api/native.md#default-switch-measurements), [build instructions](../../docs/api/native.md#building-the-python-extension) and [compatibility checks](../../tests/test_binding_parity.py). |

The base installation requires lxml. Install `doclang[cli]` for Typer, `doclang[schematron-saxon]` for SaxonC or `doclang[cli,schematron-saxon]` for both.

## 1. Reference implementation and original gaps

| Concern | docling-pdf evidence | DocLang today and proposed change |
| --- | --- | --- |
| Core | `CMakeLists.txt` defines an internal INTERFACE core and builds a SHARED library from `src/capi/docling_pdf.cpp`. | `doclang_native` is a C++20 INTERFACE target. Keep its header-based implementation private. Add a shared library even with Python disabled. |
| Binary interface | `include/docling_pdf.h` defines C99 types, fixed-width status values, ABI version 0 and visibility macros. `src/capi/docling_pdf.cpp` catches exceptions. The ELF map and Darwin export list restrict symbols. | The extension and native tests consume implementation headers directly. Introduce one versioned `dclg_*` interface, including archive operations. |
| Public C++ | `include/docling_pdf.hpp` wraps the C header, manages references and translates status codes. CMake installs an SDK INTERFACE target, package config and pkg-config metadata. | Add an installed SDK. Keep current white-box tests for the engine and add independent installed-header consumers. |
| Python | `src/python/native.cpp` includes the SDK, registers `NB_MODULE` and translates errors. CMake links the SDK and installs the shared library beside the module. `pyproject.toml` pins nanobind 3.1.0. | `src/python/native.cpp` registers the nanobind module and links to `Doclang::sdk`. The selector was removed in step 9. |
| Rust | `rust/docling-pdf-sys/{bindgen.sh,build.rs,src/bindings.rs}` commits generated declarations and links a specified library directory. `rust/docling-pdf/src/{handle,error}.rs` owns references and maps failures. | Add a raw crate and a safe crate linked to the same shared library. No Rust toolchain dependency for Python users. |
| Verification | `tests/c`, `tests/cpp`, `tests/conformance`, `tests/install` and Rust integration tests exercise the public boundary. | Extend the existing native CTest and Python suites with shared cases, install tests and drift checks. |

Two parts of the existing binding require extraction before changing generators.

- `src/pybind/doclang_document.h` holds a shared document, pugixml cursors, a generation check, list expansion, XPath filtering and Python tuple/dictionary construction. Moving only the registration code would leave traversal unavailable to C and Rust.
- `src/pybind/doclang_x_document.h` mixes DCLX operations with Python bytes and Python record construction. Move filtering, record selection and DCLX semantics into native code. Build lists of dictionaries in the Python adapter using the four TypedDict schemas in `doclang/types.py`. The baseline for the binding migration includes this return-type change.

The reference's PDF resource lookup, parser callbacks, custom build frontend and wheel tags solve separate requirements. Retain DocLang's XSD embedding, scikit-build-core and Python ≥3.10 support. Establish ordinary per-interpreter wheels first. Evaluate limited-API wheels separately after testing the supported interpreter matrix.

## 2. Target architecture and compatibility contract

```text
Python doclang._native                       Rust doclang
   nanobind                                   safe API
       |                                         |
C++ consumers -> include/doclang.hpp          doclang-sys       C consumers
                       |                          |                 |
                       +---------- include/doclang.h ---------------+
                                        |
                          shared library (dclg_* exports)
                             src/capi/doclang.cpp
                                        |
                         src/doclang + generated schema
                         pugixml / miniz / LibXml2
```

Only the C implementation and internal tests may depend on the engine. The C++ SDK may include the public C header and standard headers. Python compiles against the SDK. Rust generates declarations from the C header. Check the actual include and link commands in CI so a directory-wide include path cannot silently bypass this design.

### Proposed repository layout

| Path | Responsibility |
| --- | --- |
| `include/doclang.h`, `docs/api/native.md` | C99 declarations and normative ownership, errors, defaults, encoding, concurrency and version rules |
| `src/capi/doclang.cpp`, `src/capi/doclang.{map,exp}` | Handle implementations, guarded entry points and export controls |
| `include/doclang.hpp` | Header-only C++20 SDK in namespace `doclang` |
| `src/python/native.cpp`, `doclang/_native.pyi` | Module registration, conversions, exception translation and Python type contract |
| `rust/Cargo.toml`, `rust/doclang-sys/`, `rust/doclang/` | Workspace, raw ABI and safe API |
| `tests/c/`, `tests/sdk/`, `tests/conformance/`, `tests/install/` | Public consumers, common expectations and packaging checks |

### C boundary decisions

- Start with `DCLG_ABI_VERSION 0` and `dclg_abi_version()`. While experimental, require matching minor releases via library naming and a runtime version check before creating handles. Version 0 alone cannot distinguish incompatible builds. Test a mismatched library. Freeze only after all consumers pass. Then add functions and append size-guarded input fields with defaults. Give incompatible signatures new names.
- Use opaque handles for documents, nodes, archives, iterators, reports and result sets. A successful create or get returning an owned handle transfers one reference. Retain on copy and release on destruction. Define null release as a no-op. Never expose pugixml nodes, STL containers, Python objects or allocator-dependent frees.
- Pass UTF-8 and binary data as separate pointer/length inputs. Borrow only for the call. Accept null with zero length for empty data, encode absence separately, reject embedded NUL in paths and preserve NUL in payloads. Return immutable owned buffers with explicit release and length accessors. Keep borrowed field views valid only while the owning immutable result lives. Copy into language-owned values before dropping it.
- Use `int32_t` statuses, fixed-width codes for vocabulary values and explicit presence flags for optional fields. Pin numeric IDs independently of private enum order. Use `size_t` for memory lengths and checked conversions for indexes, limits, hashes and offsets. Provide initializers for size-prefixed archive/query options. Test shorter supported inputs and larger unknown tails.
- Validate pointer/length pairs, range conversions and required outputs once at the C boundary. Keep XML, XPath, edit, validation and DCLX rules in the engine. Clear valid output slots before fallible work. Guard every exported call against exceptions, including allocation failures. Provide a per-thread diagnostic copied immediately on failure with a fallback that requires no allocation. Distinguish that diagnostic from persistent document `last_error()`.
- Separate operational failure from a successful negative result. Invalid documents can produce reports, absent parts can return no value, and end of iteration is normal. Preserve Python methods returning `False` with `last_error()` where applicable. Map argument, I/O, malformed input, limit, stale cursor and internal errors explicitly in each wrapper.
- Retain the parent document while an iterator exists. Check generation before dereferencing a cursor, including during list expansion. Preserve `RuntimeError("DocLang document changed during iteration")`. Characterize shared versus copied nodes and role documents before fixing ownership rules. Prevent cycles between parent and child handles.
- Start with externally serialized access to each mutable object and its aliases. Keep the GIL for mutable operations. Release it only for operations proven safe with retained immutable input, with all Python conversions outside the released region. Keep Rust handles neither Send nor Sync until supported by explicit guarantees and tests.

## 3. API migration ledger

Expand each row into a symbol-by-symbol checklist during step 1. Record C entry points, SDK methods, Python signatures, Rust methods, ownership and fixture IDs. Preserve casing such as `DoclangDocument` versus `DocLangXDocument`.

| Slice | Existing sources and observable behavior | Proposed public representation and parity test |
| --- | --- | --- |
| Version and vocabulary | `version.h`, `vocabulary.h`, `DoclangVersion`, `ElementTag`, `AttributeName`, `OtslToken`, overloaded `xml_name` and inverse lookups | Version pair and parse/format calls, stable constants with typed SDK wrappers. Round-trip every spelling including Python `class_`, unknown names and comparisons. |
| Documents | `dclg_document.h`, `io/reader.h`, `io/writer.h`, `DoclangDocument` | New/empty/load, valid, version, XML, last error, XPath lookup and modes. Test failed reload state, missing paths, namespaces and serialization. |
| Traversal | `src/pybind/doclang_document.h`, `doclang/types.py` | Owned cursor with next and explicit exhaustion, typed record fields and optional page/bbox. Preserve lazy item iteration separately from bounded `iter_nodes` records. Test list items, page filters, XPath, truncation, mutation and exhaustion. |
| Editing | `dclg_node.h`, `dclg_node/`, document insertion/deletion | Common node handle with checked kind-specific calls. Cover text, formula, heading, footnote, field region/item, picture, list and table. Compare returned paths, child order, index bases and failed edits. |
| Validation | `validation/{element,rules,full}.h`, `doclang/validation.py` | Insertion site, report handle and indexed diagnostics. Preserve scope, XSD/Schematron fields, first error, local/contextual checks, `is_valid` tuples and `_schematron_errors_xml` including bytes and namespace flags. |
| DCLX documents | `dclx_document.h`, `archive.h`, `opc.h`, `source.h` | Archive handle, limits, paths, XML/bytes/file I/O, source MIME, part operations, DCLX report, role set/get/clear and stale flags. Verify empty versus absent source, size limits, bad ZIPs and both stale-write overrides independently. |
| Annotations and queries | `annotations.h`, `records.h`, `src/pybind/doclang_x_document.h` | Typed result sets with row count, ordered columns, typed nullable values and filters. Cover overview, properties, entities, instances, relations, hash, annotation paths and table coordinates. Verify 64-bit hashes, confidence thresholds, ordering, empty lists, key order and Python scalar types. |

## 4. Execution sequence

Each numbered step is a reviewable change or series of small commits. Keep the current extension as the default through step 8. Steps 6 and 7 can proceed independently after step 5. Add shared cases with each operation so later consumers inherit the same expectations.

### 1. Capture the baseline and agree on contracts

- [x] Build `ee15c2f` plus the approved record API changes in a clean environment. Run the commands below. Record tool versions, test counts and existing failures, especially validation after the merge from main. Resolve or track discrepancies independently before using results as an oracle.
- [x] Compare `doclang/_native.pyi`, module registration, `doclang/__init__.py`, `doclang/validation.py` and the six `tests/test_native_*.py` files. Include runtime-only helpers, keyword-only arguments, enum values, overloads, defaults, exceptions and return types. Resolve differences against observed calls and tests.
- [x] Specify edit aliasing, failed reads, parent disposal, iterator invalidation, validation diagnostics and archive ownership in `docs/api/native.md`. Create shared fixture IDs with expected outcomes. Reuse `tests/data/valid` and `tests/data/invalid`. Use deterministic DCLX fixtures and compare unpacked contents where ZIP metadata varies.
- [x] **Exit** Every exposed operation has a ledger row and a test or named test gap. Save baseline Python results for comparison in separate environments.

Baseline evidence and outstanding failures are in [the native contract](../../docs/api/native.md). The [operation ledger](../../docs/api/native-api.tsv) records signatures and named gaps. Use [shared cases](../../tests/conformance/cases.tsv) as the initial parity corpus. Recheck current failures before declaring parity.

### 2. Extract language-independent operations

- [x] Move iterator state, XPath/page selection, list expansion and bounded record construction into private C++ types under `src/doclang/`. Keep generation tracking and shared ownership. Return typed values with explicit missing fields. Convert to Python containers only in the existing adapter.
- [x] Extract DCLX record selection and report construction where still coupled to Python. Reuse existing readers, writers, archive limits, validation and record headers. Map native fields directly to Python strings, floats and integers. Follow `.agents/skills/cpp-layout/SKILL.md` for headers under `src/`.
- [x] **Exit** All native tests pass and the Python suite matches the step 1 failure IDs. Add focused native tests for previously Python-only behavior. The engine compiles without Python headers.

[Traversal](../../src/doclang/traversal.h) owns the document cursor and returns owned item and node records. Parent release, generation checks during list expansion, page scoping, XPath resolution, rounded and precise boxes, and traversal limits are covered by [test_traversal](../../tests/cpp/test_traversal.cpp).

[DCLX queries](../../src/doclang/dclx_queries.h) return typed diagnostics, overview counts and filtered annotation records. The adapter supplies the current stale flags and converts results to Python containers. [test_dclx_queries](../../tests/cpp/test_dclx_queries.cpp) checks diagnostic ordering, thresholds, 64-bit identifiers and empty results.

Run `ctest --test-dir build/native-tests -R 'test_traversal|test_dclx_queries' --output-on-failure` for the two focused targets. Run the full suite before each sign-off. Compare exact pytest failure IDs with the [baseline](../../docs/api/native.md) and investigate any change before pushing. The schema and vocabulary failures remain open.

### 3. Establish the shared library with a working document example

- [x] Keep `doclang_native` private for existing tests. Add an explicit SHARED target `doclang_c` with output name `doclang`, linking the engine privately despite `BUILD_SHARED_LIBS OFF`. Keep the generated XSD include private and make XSD edits trigger reconfiguration. Preserve dependency discovery and pinned fallbacks.
- [x] Implement visibility macros, hidden defaults, ELF version script, macOS export list and Windows explicit exports. Compare actual symbols to the C header on every supported platform.
- [x] Implement ABI/version checks, status diagnostics, buffer release and document create/read/XML/release. Write a C99 consumer in `tests/c/` compiled as C. Exercise UTF-8, malformed XML, null outputs, failure cleanup and multiple references.
- [x] **Exit** A Python-disabled build runs the C round trip and existing core/validation tests. The library exports only declared `dclg_*` symbols. C consumers need no private includes.

The [C contract](../../docs/api/native.md#experimental-c-api) covers ABI 0, release checks, error lifetime and buffer ownership. The [C99 consumer](../../tests/c/test_document.c) links to `Doclang::c`. Its [symbol check](../../tests/c/exports.cmake) compares the public declarations with the built library. On macOS the Python-disabled Release build passed 11/11 tests with exactly ten public exports. The source archive produced a standalone native build and a wheel. The Python suite reproduced the step 1 failure set. Confirm Linux and Windows results in CI before freezing the ABI.

### 4. Build the C++ SDK and prove installed consumption

- [x] Add `doclang_sdk` as an INTERFACE target linking `doclang_c`. Expose `Doclang::sdk` and `Doclang::c` in build and install trees. Install headers, library, relocatable CMake config/version and pkg-config metadata in native mode.
- [x] Implement checked adoption, copy/retain, move, assignment and nonthrowing destruction. Wrap buffers immediately, translate errors to typed exceptions and provide value results for optional data. Test self-assignment, moved-from destruction, exception cleanup and parent release.
- [x] **Exit** Compile standalone C and C++ examples against a relocated install prefix outside the checkout. Run both on the same fixture and verify no engine or Python include directories appear.

The [SDK contract](../../docs/api/native.md#c20-sdk) describes the lifetime of aliases, owned XML snapshots, optional adoption and typed exceptions. [The standalone consumers](../../tests/install/CMakeLists.txt) build and run outside the checkout using a relocated prefix containing spaces. The macOS checks passed for the default layout and a custom include directory. The SDK tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer on the C++ consumer. The wheel excludes native installation metadata and headers. Verify Linux and Windows in CI.

### 5. Complete native feature groups in order

- [x] **5a** Add versions, vocabulary, document lookup, iterators and bounded records. Ensure advancing a cursor cannot corrupt a previously returned record. Preserve existing limits of 1–100000 records and 1–1048576 text characters for bounded traversal.
- [x] **5b** Add generic nodes and document edits, then typed constructors, list and table operations. Verify that successful mutations invalidate cursors and characterize failed mutations against the baseline.
- [x] **5c** Add validation reports, insertion sites and raw XML validation. Exercise schema and Schematron cases from the existing corpus. Track any differences with the Python validator explicitly.
- [x] **5d** Add archive/source/part I/O, role documents, limits and DCLX validation. Test malformed paths, compressed-size and expansion limits, stale annotations/sidecars, round trips and binary payloads with embedded zeros.
- [x] **5e** Add record and query APIs. Keep the filter implementation shared. Test zero rows, null fields, large identifiers, Unicode and filter combinations.
- [x] **Exit per group** Update C declarations, implementation, export lists, SDK, spec and shared cases together. Run C and SDK consumers under sanitizers.
- [x] **Cutover gate** Require complete coverage in both downstream wrappers before cutover. See steps 6 and 7 for ledger, stub and installed-consumer verification.

**5a verification** Both public traversal suites passed with AddressSanitizer and UndefinedBehaviorSanitizer. All 14 native tests passed. The SDK round-tripped every declared spelling and exercised invalidation, parent disposal, limits and Unicode truncation.

**5b verification** The public editing tests passed in Release and under both sanitizers. They verify copied insertion, aliasing, successful and rejected cursor invalidation, index bounds and retained cell content.

**5c verification** 18 native tests passed. Both public validation suites passed under ASan and UBSan. The SDK and engine share 27 passing/failing Schematron pairs. Raw and loaded reports agree across both fixture directories, with explicit checks for the two baseline validation fixtures.

**5d verification** All 20 native tests passed. AddressSanitizer and UndefinedBehaviorSanitizer passed both public DCLX suites. A fresh wheel passed 946 Python tests, skipped 17 and reproduced the 12 original failures by ID. Shared checks cover binary source, copied companions, ZIP metadata repair, protected paths and all five read limits.

**5e verification** All 22 native tests and three relocated consumers passed. The public C and C++ query tests passed under ASan and UBSan. The annotation fixture covers Unicode, empty subtypes, empty results, combined filters, UINT64_MAX, retained results, cell positions and both stale-write overrides. A rebuilt wheel passed 946 tests, skipped 17 and reproduced the same 12 failures by ID as step 4. Step 6 is next.

### 6. Introduce nanobind alongside the baseline build

- [x] Add a temporary build selector with mutually exclusive pybind11 and nanobind paths producing `doclang._native` in separate build directories. Use isolated environments to compare the same imports. Keep the old path buildable until the new wheel passes.
- [x] In `pyproject.toml` add a tested nanobind build requirement, using the reference pin as the initial candidate. Update `uv.lock` where applicable. Find Python Interpreter and Development.Module, locate nanobind via the build interpreter, then use `nanobind_add_module(_native src/python/native.cpp)` linked only to `doclang_sdk`. Keep dependency lookup inside `DOCLANG_BUILD_PYTHON`.
- [x] Register versions, enums, reports and documents first, then typed node inheritance, iteration and DCLX documents. Use SDK-owned values, explicit bytes conversions and exception translation. Test positional/keyword behavior, optional None, equality, enum identity, object retention and StopIteration. Preserve `doclang.validation` imports and the list-of-dictionaries contract for all eight annotation and query methods.
- [x] Generate a stub snapshot with nanobind.stubgen. Compare it to the maintained `_native.pyi` and runtime exports. Keep richer `DoclangNodeRecord` and `DclxReport` annotations via deterministic overlays or explicit typed checks. Fail CI on unreviewed drift.
- [x] **Exit** Run identical Python suites and compare normalized outputs for both builds. Investigate every difference before changing the default.

**6 verification** On macOS arm64 with CPython 3.13, both installed wheels ran 981 cases each. Both passed 952, skipped 17 and reproduced the 12 known failures. The new tests check the runtime inventory, vocabulary values, constructor modes, detached cursors, validation and typed annotation results. The normalized snapshots match. The vocabulary failure has the same TypeError with different binding-specific overload text. Both report the same schema assertion mismatch and the same ten invalid fixture outcomes. All 22 native tests passed. ASan and UBSan passed the two DCLX consumers.

**Build and drift checks** See the [installed extension checks](../../docs/api/native.md#building-the-python-extension). The nanobind wheel loads its adjacent shared library through the SDK. The selector defaulted to pybind11 through step 8. The build requirement alone did not change the dependency lock.

### 7. Add Rust consumers

- [x] Create `rust/doclang-sys` with `links = "doclang"`. Require `DOCLANG_LIB_DIR` in `build.rs`, validate it, emit rerun, native search, dynamic link and downstream directory metadata. Document runtime loader paths for tests and installed binaries.
- [x] Pin bindgen and rustfmt in the regeneration job. Allowlist `dclg_.*` and `DCLG_.*`, commit `src/bindings.rs` and compare regenerated output in CI. Normal builds consume the checked-in file. Verify sizes, offsets and constants against C on supported architectures.
- [x] In `rust/doclang` centralize unsafe calls, check status before reading outputs, adopt owned handles with NonNull, implement Drop and retain-backed Clone where allowed. Bind borrowed views to owner lifetimes or copy. Distinguish Result, Option and exhausted iterators. Check ABI compatibility at initialization.
- [x] Port each step 5 group with shared cases. Include compile-fail lifetime and thread-marker tests, error path cleanup, invalid UTF-8 handling and binary source round trips.
- [x] **Exit** Run workspace tests, formatting and clippy against the same installed library as C and C++. Confirm the raw crate builds without local bindgen and the safe API requires no unsafe caller code.

**7 verification** The [Rust workspace](../../rust/README.md) consumes the installed C library. The public wrappers reference all 140 declarations. Tests on macOS arm64 passed all 43 operation cases and 27 pairs of validation fixtures. Tests cover incompatible versions, cleared error outputs, aliased document edits, cursor lifetime, snapshot cleanup, byte ownership, malformed UTF-8, binary ZIP round trips and full-width record identifiers. Three failing-to-compile examples guard borrowed slices and thread restrictions. The documentation example also runs as a consumer.

The host ABI probe matched 274 C and Rust constants and layout observations. Regeneration with bindgen-cli 0.72.1 and Rust 1.91.1 reproduced the committed declarations. An independent offline project built both path dependencies with an empty Cargo home and the relocated SDK. The CI matrix adds Linux and MSVC checks and a pinned Linux regeneration check. The C, C++ and pkg-config consumers also passed against that installation. Cargo tests passed in debug and release, formatting and Clippy passed, and the baseline Python wheel recorded 952 passes, 17 skips and the same 12 failing IDs as step 4. Step 8 follows.

### 8. Package and verify release artifacts

#### Optional Python dependencies

- [x] Move `typer>=0.15.1` from base requirements to `cli`. Keep `lxml` for XML processing and migration. Keep `saxonche>=12.9.0` in the existing `schematron-saxon` extra. Keep annotation results usable without pandas. Refresh the lockfile and include the CLI extra in development and CI environments that run `tests/test_cli.py`.
- [x] Keep the `doclang` console script pointing to a lightweight launcher that imports `doclang.cli` on demand. Catch only a missing `typer` and exit with a concise installation command for `pip install 'doclang[cli]'`. Preserve other import errors. Retain the existing missing-backend diagnostics for SaxonC. Document the CLI installation change in the README and release notes.
- [x] Build one wheel and install it into four fresh environments outside the checkout. Base and Saxon-only installs must show CLI installation guidance when Typer is absent. CLI-only and combined installs must pass `doclang --help` and an XSD-only validation. Run a Saxon-dependent check with and without the extra and verify the specific missing-backend error. All four must import the library and run native annotation queries. Inspect installed dependencies independently of the CI group, which brings in extra packages for tests.
- [x] **Exit** Publish the four install results and verify base wheel metadata lists Typer and SaxonC only behind extras. Check the migration command `pip install 'doclang[cli,schematron-saxon]'` for users needing both.

#### Native distribution

- [x] Update scikit-build sdist includes for `include/`, `src/capi/`, `src/python/`, CMake templates, export controls, schema inputs and required licenses. Audit `MANIFEST.in` against the actual sdist. Rebuild a wheel from that sdist outside the source tree.
- [x] In wheel mode install the shared library beside `_native` under `doclang/`. Use loader-relative paths on macOS and Linux and configure the Windows CI job to test DLL discovery. Check transitive LibXml2, miniz and pugixml dependencies, repair tools, bundled notices and symbol visibility. Keep native SDK installation separate from wheel contents.
- [x] Extend `.github/workflows/ci.yml` with native install consumers, Rust, binding drift, ASan/UBSan and wheel smoke jobs. Retain both CTest labels. Configure both builds on Python 3.10–3.14 for Linux, macOS and Windows. Run installed imports from an unrelated directory with build paths removed.
- [x] **Exit** An installed wheel can parse, edit, validate, write and reopen an archive on each release platform. No dependency on the checkout, reference tree or a separately installed DocLang library. Verify a clean native build without Python or Cargo.

**Step 8 verification** The manifest audit matched 322 archive files. The Python-disabled build from the unpacked archive passed all 22 tests in Release and again under ASan and UBSan. All three relocated consumers passed. Both repaired CPython 3.13 wheels passed the four [isolated installation checks](../../utils/check_wheel.py) on macOS arm64. Each wheel recorded 956 passes, 17 skips and the same 12 failing IDs as step 4. CI publishes the per-wheel reports. The full matrix passed during step 9. Step 8 used pybind11 by default.

### 9. Switch and retire the old path

- [x] Make nanobind the default in one reversible commit. Compare import time, XML parse/iteration, validation, archive round trips, peak memory and wheel size against step 1 on the same machine and inputs. Record regressions and their disposition.

**Switch verification** Fresh Release wheels from the same 322-file source archive selected nanobind by default and pybind11 on request. On macOS arm64 both passed all four dependency sets and the operation ledger. The [API comparison](../../tests/test_binding_parity.py) matched the API snapshots and all 987 outcomes, including the first diagnostic for each of the 12 known failures. Each run had 958 passes and 17 skips. The nanobind stub check passed. See the [same-host comparison](https://github.com/doclang-project/doclang/blob/3867ba6851dd7751b086fa33b11666fe9ee8345b/docs/api/native.md#default-switch-measurements) for the validation cost and wheel size savings.

**Retirement gate** Linux wheel repair now selects a supported policy. Windows closes the temporary SaxonC input before reopening it and inspects the bundled C runtime for dependencies even when the extension embeds the engine. The schema reconciliation added the two missing element names with stable IDs, replaced obsolete location and transcript rules, and aligned all 27 assertion pairs across the shared consumers. Both wheels passed 983 tests with 17 skips on macOS, resolving all 12 [historical failures](https://github.com/doclang-project/doclang/blob/3867ba6851dd7751b086fa33b11666fe9ee8345b/docs/api/native.md#historical-failures-resolved-during-the-switch). All 22 native tests, the Rust workspace and 276 ABI probes passed. The [pre-removal matrix](https://github.com/doclang-project/doclang/actions/runs/52254519100) passed 40 of 40 jobs on `7379487`. All 30 wheel jobs ran four isolated installs across Linux, macOS and Windows, CPython 3.10–3.14 and both adapters. Retried jobs had been cancelled in the macOS runner queue.

- [x] Remove the legacy adapter, the CMake selector and the pybind11 requirement. Refresh archive manifests, license notices, stub provenance, [build instructions and consumer examples](../../docs/api/native.md#choose-a-consumer). Verify the lockfile and the experimental [ABI policy](../../docs/api/native.md#compatibility-and-ownership).
- [x] **Exit** Tested a clean staged checkout and standalone consumers. The compatibility check resolved all 294 ledger entries, including package re-exports and enum values. All 260 signature and field names in the maintained Python stub have ledger entries. The 152 historical coverage notes include enum members and generated protocol methods. The ledger verifies availability and ordinal stability. A named test candidate still needs individual behavior review when changing an operation. Keep the engine, C header, SDK, Python, Rust, docs and shared tests in the same review for future public changes.
- [x] **Rollback procedure** Revert the cleanup commit to restore the selector. From a clean tree, build the fallback with `uv build --wheel -Ccmake.define.DOCLANG_PYTHON_BINDING=pybind11`. Revert the default switch only if restoring the previous default is required. Ship the verified module and runtime together and keep the shared fixtures.

**Final verification** In a separate clean checkout the frozen CI install, full pre-commit suite, native build with Python disabled, all 22 CTest cases, three relocated consumers and Rust checks passed. The Rust declarations regenerated byte for byte and the ABI probe matched 276 constants and layout observations. The 320-member sdist passed its manifest audit. A repaired CPython 3.13 wheel built solely from that archive passed 984 tests with 17 skips and the reviewed stub check. The Python API snapshot matches the last dual-binding results. The macOS arm64 wheel smoke suite passed all 20 environments on CPython 3.10–3.14. The build-only dependency removal required no change to `uv.lock`. Both the project and pre-commit versions of uv verified it.
## 5. Verification commands and conformance criteria

Run from the repository root. The first block uses the existing CI configuration. Use a clean build directory for each platform.

```sh
uv sync --frozen --no-default-groups --group ci
uv run --no-sync pre-commit run --all-files
cmake -S . -B build/native-tests -G Ninja -DDOCLANG_BUILD_PYTHON=OFF -DDOCLANG_BUILD_C_TESTS=ON -DDOCLANG_BUILD_CPP_TESTS=ON -DDOCLANG_BUILD_VALIDATION_TESTS=ON
cmake --build build/native-tests --parallel
ctest --test-dir build/native-tests -L capi --no-tests=error --output-on-failure
ctest --test-dir build/native-tests -L sdk --no-tests=error --output-on-failure
ctest --test-dir build/native-tests -L core --output-on-failure
ctest --test-dir build/native-tests -L validation --output-on-failure
```

Run the full native suite and the installed-consumer check below. The latter installs, moves and loads the SDK outside the repository. Unix requires pkg-config.

```sh
ctest --test-dir build/native-tests --output-on-failure
cmake -DBUILD_DIR=build/native-tests "-DWORK_DIR=${TMPDIR:-/tmp}" -P tests/install/verify.cmake
```

For the [Rust workspace](../../rust/README.md), use the actual installation library directory on multilib systems and add the DLL directory to PATH on Windows.

```sh
cmake --install build/native-tests --prefix "$PWD/build/sdk"
export DOCLANG_LIB_DIR="$PWD/build/sdk/lib"
cargo test --manifest-path rust/Cargo.toml --workspace --locked
cargo fmt --manifest-path rust/Cargo.toml --all -- --check
cargo clippy --manifest-path rust/Cargo.toml --workspace --all-targets --locked -- -D warnings
uv run --no-sync python -m pytest -q tests/test_native_*.py
uv build --sdist
```

For the release check, unpack the newly built sdist in a fresh directory, build with `uv build --wheel` there, install the resulting wheel into an empty environment and run the installed-package smoke tests outside the checkout. Inspect dependencies with the platform's binary tools. Verify the loaded library path and ABI version.

### Shared test contract

Use small version-controlled tables in `tests/conformance/` keyed by case ID, fixture path, operation, arguments, expected status and expected result file. Keep binary payloads in fixtures. Run the same IDs in all four languages and fail on silently skipped rows. Separate C-only pointer and output initialization tests from language-specific exceptions, ownership and dictionary key checks.

| Case | Required observation |
| --- | --- |
| Read valid XML, then malformed XML | Baseline return value, retained state and diagnostic match across wrappers |
| Release document while cursor lives, then edit through an alias | Parent remains live, subsequent mutation produces the specified stale-cursor error |
| Insert a node at a disallowed site | Local and contextual reports remain distinct, with matching scope and first error |
| Round-trip source containing zero bytes and an empty part | Exact bytes and MIME survive, missing and empty remain distinct |
| Edit an annotated archive and write with each override combination | Both stale flags and rejection behavior match the baseline |
| Query entities with a filter yielding zero rows | Native schema remains available and Python returns `[]` |
| Load the wrong library or deliberately fail an allocation | Controlled diagnostic, no exception across C, no leaked output handles |

The migration is ready when the public consumers run without private headers, the installed artifacts load independently, the cross-language case IDs agree, and the existing Python and native suites pass with every baseline difference accounted for.

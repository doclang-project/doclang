## Unreleased

* [Headings and TOCs](docs/api/native-py-api.md#include-nested-headings) now omit headings inside pictures, cells and other semantic blocks by default. Select `with_nested` to include them as leaves without changing the parents of subsequent body headings. C callers can use `dclg_heading_options_v2` and `DCLG_TOC_WITH_NESTED`.
* [Complete item readings](docs/api/native-py-api.md#read-a-complete-virtual-item) now ignore indentation between independent paragraphs in cells, list items and transcript turns. Inline spaces, literal content, component offsets and the table view's newline separators are preserved.
* [Located documents](docs/api/native-performance.md#located-text-without-a-document-head) now resolve the default coordinate scale once per index build, validation or traversal. This removes repeated scans of every sibling when a PDF conversion omits the document head.
* [Rotated text](docs/api/native-py-api.md#read-and-edit-rotated-text) now has `quad` and `set_quad` in C++, Python and Rust, with `dclg_document_quad` and `dclg_document_set_quad` in C. The four corners retain their reading order and individual resolutions. The existing bounding box remains available.
* [Complete virtual readings](docs/api/native-py-api.md#read-a-complete-virtual-item) are available through `DocumentIndex.item_text(xpath)` in C++, Python and Rust and `dclg_index_item_text` in C. Inline formulas stay available separately with their own text and offsets.
* List readings now exclude the marker even when whitespace, comments or processing instructions precede it inside `<ldiv>`. Direct marker access and older item text written inside the divider still work.
* Property and instance edits now reject unsupported paths before changing a table. Native and Python validators reject relative annotation paths. The four APIs share [virtual text examples](tests/conformance/virtual.tsv) and [semantic assertion pairs](tests/conformance/validation.tsv).
* Native text, caption and list writers preserve significant whitespace. Caption edits keep cell metadata intact. Source and link setters escape new IRI references. Python packing escapes shared original paths in both OPC relationships and overrides.
* Concurrent first reads of independent XML documents now initialize libxml2 once. This fixes an intermittent crash when decoding UTF-16 on macOS.
* [Detailed DCLX reports](docs/api/native-py-api.md#check-an-archive-before-saving) expose XML and archive issues with their part, path and severity in C, C++, Python and Rust. A failed archive read discards partially loaded markup and annotation tables.
* Full Python archive validation checks the reserved CSV tables, derived documents and TOC links. Each sidecar selects its own schema. Native and reference validation ignore custom payloads when counting pages, tracks and source links.
* DocLang 0.12 validators now check each virtual item, cell and transcript turn independently. They check the final row width, chart grids, nested field keys, cue order, usable coordinate resolutions and numeric thread identifiers. The [shared cases](tests/conformance/contexts.tsv) cover valid and invalid examples.
* [XML byte access](docs/api/native-py-api.md#xml-encodings) preserves declared encodings on clean saves, including UTF-16. Python and Rust now accept byte buffers directly for both document types.

* [Table queries](docs/api/native-py-api.md#inspect-tables-and-merged-cells) preserve OTSL tokens, resolve merged cells, expose header candidates and support compatible multi-page fragments while retaining local coordinates.
* [Document indexes](docs/api/native-py-api.md#read-a-semantic-index) provide immutable snapshots, resumable traversal, character ownership, geometry and threads. Read-only heading queries and TOC generation share label and link handling. Generated TOCs follow the input version and skip furniture and field headings.
* [Property batches](docs/api/native-py-api.md#apply-and-undo-a-batch) expose element heads and update levels, descriptions and labels in one revision. The default preserves unaffected UTF-8 bytes. Callers can request an exact inverse and check the DCLX review flags.
* [Preserving DCLX saves](docs/api/native-py-api.md#save-a-preserving-copy) copy unchanged compressed streams and retain unknown parts, entry metadata and sparse annotation tables. CRC verification of copied entries is opt-in. Entity fallback groups whole producer names and preserves their identifiers. Unreferenced parts are warnings.
* DCLX originals now use [Annex B](spec.md#original-source-optional) relationships, content types and optional filename descriptors. Inspect source or part metadata without expanding the original, bind a shared part or stream to a new destination. Files at `source/document` and `source/mimetype` are ordinary attachments until [explicitly migrated](docs/api/native-py-api.md#inspect-and-extract-the-original).
* Native XML producers default to 0.12. An omitted version now remains absent in C, C++, Python and Rust. Version-specific validation covers 0.7 through 0.12 and reports structured issues, warnings and coverage. The working schema covers the current minor, including redaction and corrected field and inline contexts.
* Mixed text uses the specification’s XML whitespace rules. Compact XML and DCLX serialization preserve adjacent formatting, comments and processing instructions. Signed and quadrilateral locations now support derived bounds.

* Python wheels now bundle the nanobind extension and its matching DocLang runtime. Source builds use nanobind through the C++ SDK. The build selector has been removed. Build the standalone SDK for C, C++ and Rust with `-DDOCLANG_BUILD_PYTHON=OFF`.
* The native vocabulary now covers `redaction` and `surface`. The native validator follows the current Schematron rules for off-page coordinates, quadrilaterals and transcript turns.

* **CLI installation change** — Typer is now optional. Install `pip install 'doclang[cli]'` for the console commands or `pip install 'doclang[cli,schematron-saxon]'` for the CLI with SaxonC. Existing Python-only applications can continue using `pip install doclang`.

* **Breaking Python API change** — `DocLangXDocument.properties()`, `instances()`, `entities()`,
  `relations()` and their `query_*` methods now return lists of dictionaries. Use
  `doc.entities()[0]["name"]` in place of `doc.entities().loc[0, "name"]`.
  Empty results return `[]`. Callers using pandas can build a DataFrame with
  `pd.DataFrame.from_records(doc.entities(), columns=["type", "subtype", "name", "ehash", "count"])`
  and set any required dtypes explicitly.

## [v0.12.0](https://github.com/doclang-project/doclang/releases/tag/v0.12.0)

* add surface element (#257)
* add security considerations annex (#255)
* define uri attributes as IRI references (#254)
* allow quadrilateral locations (#253)

## [v0.11.0](https://github.com/doclang-project/doclang/releases/tag/v0.11.0)

* move track recommendations to Annex C (#251)
* generalize tracks with optional times and rich turns (#250)

## [v0.10.1](https://github.com/doclang-project/doclang/releases/tag/v0.10.1)

* fix source example comments in tooling README (#244)
* add default content types for legacy audio and video formats (#246)

## [v0.10.0](https://github.com/doclang-project/doclang/releases/tag/v0.10.0)

* locate the original source of DCLX archives by relationship (#239)
* validate the rules of DCLX archives (#241)
* restart ordered-list numbering in DOCX export (#225)
* refine annex references from the body text (#232)
* add optional original source to DCLX archives (#236)
* fix whitespace edge cases in migrate (#228)

## [v0.9.1](https://github.com/doclang-project/doclang/releases/tag/v0.9.1)

* fix whitespace edge cases in migrate (#228)

## [v0.9.0](https://github.com/doclang-project/doclang/releases/tag/v0.9.0)

* make tests survive a release (#223)
* allow semantic elements in markers (#222)
* fix malformed field examples (#221)
* support archives in migrate (#220)
* add a source version option to migrate (#219)
* define whitespace handling (#205)
  * **BREAKING CHANGE**: interpretation of whitespace in raw text outside `<content>` now prescribed by spec
* allow `<content>` in `<field_heading>` (#212)
* fix schematron union contexts and element head detection (#211)
* support migrating to newer versions (#207)
* add reference sync check (#204)
* add definition of abbreviations/acronyms (#185)
* change headings capitalization from title case to sentence case (#181)

## [v0.8.1](https://github.com/doclang-project/doclang/releases/tag/v0.8.1)

* fix element head rules for all their elements (#213)

## [v0.8.0](https://github.com/doclang-project/doclang/releases/tag/v0.8.0)

* add version migration (#196)
* enable version-specific validation (#195)
  * **BREAKING CHANGE**: XSD no longer restricts `version` attribute to one value nor does it give it a default; selection of version to validate against now defined in spec and implemented by reference toolkit.
* reformat appendix into annexes (#187)
* add conformance clause, move versioning rules into it, define roles (#193)
* fix `<src>` reference entry for `<frame>`, `<cover>` and `<audio>` (#199)
* define subject matter in scope section (#192)
* replace mermaid governance workflow diagram with static file (#194)
* remove section on version 0.x behavior (#191)
* reorganize terms and definitions, disambiguate "document" (#184)
* fix normative references and bibliography clauses (#183)
* move motivation details out of spec (#180)
* move list of contributors from spec to README (#179)
* specify spec as authoritative source in case of discrepancies
* fix commented out section so nothing gets left behind (#190)
* allow multiple captions (#176)
* add `<track>` for time-aligned media transcripts (#175)
* expose special token vocabulary (#174)

## [v0.7.4](https://github.com/doclang-project/doclang/releases/tag/v0.7.4)

* fix element head rules for all their elements (#214)

## [v0.7.3](https://github.com/doclang-project/doclang/releases/tag/v0.7.3)

* refuse symbolic links when packing pages and assets (#171)
* reject DTD and entity references in DocLang validation (#170)

## [v0.7.2](https://github.com/doclang-project/doclang/releases/tag/v0.7.2)

* expand lxml version support (#158)

## [v0.7.1](https://github.com/doclang-project/doclang/releases/tag/v0.7.1)

* extend version sync to versioned fixture (#156)
* add pluggable Schematron validation backends (#155)
  * **BREAKING CHANGE**: `saxonche` is no longer installed by default; install `doclang[schematron-saxon]` (or pass a custom `schematron=` backend) for Schematron validation.

## [v0.7.0](https://github.com/doclang-project/doclang/releases/tag/v0.7.0)

* add archive packaging (#151)
* add `<description>` and `<summary>` (#150)
* update recommended file extensions (#148)
* introduce archive format (#147)
* report all XSD & Schematron errors in one run, simplify validation API (#95)
  * **BREAKING CHANGE**: `ValidationError` no longer exposes `file`, `xsd_valid`, or `schematron_valid`; use `xsd_errors` and `schematron_errors` instead. CLI JSON output no longer includes a top-level `file` field.

## [v0.6.0](https://github.com/doclang-project/doclang/releases/tag/v0.6.0)

* improve spec export, minor test renaming (#91)
* allow full sem. body in `<picture>`, add `<tabular>` for chart tables (#90)
  * **BREAKING CHANGE**: chart-specific element body preamble shape changed from `<table>` -> `<src>` to `<src>` -> `<tabular>`

## [v0.5.0](https://github.com/doclang-project/doclang/releases/tag/v0.5.0)

* refine spec recommendations, add example fixes, BibTeX citation, PyPI metadata (#88)
* add `<layer>`, document tokenization guidelines (#87)

## [v0.4.0](https://github.com/doclang-project/doclang/releases/tag/v0.4.0)

* refine public API and reorganize validator docs (#85)
* update spec example picture, add fixture (#84)
* enforce field scope rules, expand recommendation guidance (#83)
* improve `<location>` handling, various spec refinements (#82)
* add version to spec, rescope example showing planned feature (#81)
* refine `<picture>` subclassing, update examples (#80)
* add CI, enhance dev env and validation tools (#79)
* Update spec.md
* extend `<picture>` documentation, detail `src.uri`, improve `<smiles>`
* clarify `<picture>`/`<src>`, update default class/label & picture labels
* improve documentation of `<formula>`, `<superscript>` & `<subscript>`
* limit scope that goes into package sdist
* enable package versioning w/out Git info
* add `<label>`, document recommended values
* refactor spec for clarity and correctness
* refine repo layout
* enhance `location@value` validation in schema and documentation
* remove `<floating_group>` from validator
* align `field_heading@level` spec
* align `heading@level` constraints
* add `<custom>`, defer `<meta>`
* sync validator w.r.t. `<layer>`
* add `<default_resolution>` to validator, add tests, align `<h_thread>`
* add `<page_break>` to validator, add tests
* refactor spec, separating out planned features
* fix typo
* add missing caption test
* restor broken image link
* refactor terminology, move `<caption>` to element head
* minor test improvements
* add `<thread>` validation & tests
* add cross-reference support, refactor hyperlink support
* refine terminology
* enhance release preparation, add changelog
* switch to dynamic versioning, document release process
* improve semantic element nesting handling
* add content element to virtual text schema
* update version retrieval method
* Update ISO standard contributor table

## [v0.3.0](https://github.com/doclang-project/doclang/releases/tag/v0.3.0)

* add table index class and version sync utility
* add virtual text support to lists and tables, incl. validation

## [v0.2.0](https://github.com/doclang-project/doclang/releases/tag/v0.2.0)

* chore: align lists, tables, groups, headings
* fix table structure description and examples
* restructure specification incl. appendices, auto-inject ref data


## [v0.1.0](https://github.com/doclang-project/doclang/releases/tag/v0.1.0)

* Initial version

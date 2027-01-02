## Unreleased

### Native APIs and installation

* Create, read, edit and save DCLG documents and DCLX archives in [C](docs/api/native-c-api.md), [C++](docs/api/native-cpp-api.md), [Python](docs/api/native-py-api.md) and [Rust](docs/api/native-rust-api.md). The [standalone SDK](docs/api/native.md#c20-sdk) provides the shared C library and C++20 headers. Python wheels include the nanobind extension and its matching runtime.
* Typer is optional. Install `doclang[cli]` for the console commands or `doclang[cli,schematron-saxon]` for the CLI with SaxonC. [Native validation](docs/api/native-py-api.md#select-a-version-and-inspect-issues) is available in the base library.

### Document editing and retrieval

* [Inspect thread IDs and references](docs/api/native-py-api.md#inspect-threads-and-references), connect compatible members, merge complete components and retarget incoming references. [Group a sibling range](docs/api/native-py-api.md#group-a-range-of-blocks) across one or more pages, or remove unprotected wrappers.
* [Inspect and convert section hierarchy](docs/api/native-py-api.md#inspect-section-hierarchy) while preserving groups and embedded structures. Heading readings contain the title. True subsections appear in the outline and TOC. Structural edits support preview, path translation, revision checks and exact undo. Reviewed DCLX properties, instances and TOC links follow their targets.

* [Replace a subtree](docs/api/native-py-api.md#replace-an-element) by XPath, edit heading levels and descriptions, and set picture classifications and chart data. [Property batches](docs/api/native-py-api.md#apply-and-undo-a-batch) apply changes in one revision, preserve unaffected UTF-8 bytes by default and can return an exact inverse.
* [Document indexes](docs/api/native-py-api.md#read-a-semantic-index) capture a revision’s elements, text runs, geometry, headings and threads. [Table views](docs/api/native-py-api.md#inspect-tables-and-merged-cells) expose OTSL tokens, merged cells, header candidates and compatible multi-page fragments.
* [Complete item readings](docs/api/native-py-api.md#read-a-complete-virtual-item) include inline formulas and retain separate component readings and offsets. List markers stay separate even after whitespace, comments or processing instructions. Indentation between independent paragraphs in cells, list items and transcript turns does not add text. Inline spaces, literal content and table-view line breaks are preserved.
* [Read and edit quadrilaterals](docs/api/native-py-api.md#read-and-edit-rotated-text) in reading order with per-axis resolutions, or request a bounding box. [Located documents](docs/api/native-performance.md#located-text-without-a-document-head) resolve the default scale once per traversal, index build or validation.
* [XML byte access](docs/api/native-py-api.md#xml-encodings) preserves declared encodings on clean saves, including UTF-16. Concurrent first reads initialize libxml2 once. Text, caption and list writers preserve significant whitespace. Caption edits retain cell metadata. Source and link setters escape IRI references.

### Archives and validation

* The [Annex B source relationship](spec.md#original-source-optional) identifies the original. [Inspect its metadata](docs/api/native-py-api.md#inspect-and-extract-the-original) without decompressing the payload, bind an existing part or stream the original to a new file. Python packing escapes shared part paths in relationships and content-type overrides.
* [Edit properties, instances, entities and relations](docs/api/native-py-api.md#edit-annotation-tables) by table or by row. Python [queries](docs/api/native-py-api.md#query-annotation-tables) return lists of typed dictionaries, with `[]` for an empty result. Entity fallback groups whole names and preserves producer identifiers.
* [Manage summaries, TOCs, concepts and references](docs/api/native-py-api.md#edit-companion-documents). Generated TOCs use the main document’s version and omit furniture and field headings. Select [embedded headings](docs/api/native-py-api.md#include-embedded-headings) to include headings inside pictures, cells and other semantic blocks as leaves.
* [Preserving saves](docs/api/native-py-api.md#save-a-preserving-copy) copy unchanged compressed streams and preserve unknown parts, entry metadata and sparse annotation tables. CRC verification of copied entries is optional. Check [review flags](docs/api/native-py-api.md#save-after-edits) after editing the main document.
* [Archive reports](docs/api/native-py-api.md#check-an-archive-before-saving) identify each issue’s part, location and severity. Failed reads discard partially loaded markup and tables. Full Python archive validation covers reserved CSV tables, companion documents and TOC targets. Each companion selects its own schema. Native and Python validators reject relative annotation paths and exclude custom payloads from page, track and source counts.
* New XML defaults to DocLang 0.12. An omitted version remains absent. Native validation covers 0.7 through 0.12. The [conformance cases](docs/api/native-conformance.md) cover vocabulary including `redaction` and `surface`, virtual items, grid width, chart data, field keys, cues, coordinate resolutions and thread identifiers.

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

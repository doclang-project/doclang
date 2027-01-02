# Native conformance register

[DocLang 0.12](../../spec.md#conformance) defines the requirements. This register maps the language, Annex A and Annex B to the implementation and executable checks. The schemas provide a separate cross-check. [SDK conventions](#recommendations-and-sdk-decisions) document choices the format leaves open.

## How to read the register

P means producer, R processor and V validator. Required includes constraints that apply only when an optional item is present. The tables cover 0.12 unless a row gives a version range. The final column identifies the public test programs. A program exercises the shared contract for that group. The named Python tests add independent archive variations, byte comparisons and edge cases.

| Key | C | C++ | Python | Rust |
| --- | --- | --- | --- | --- |
| A · language and contexts | [matrix](../../tests/c/test_conformance.c) | [SDK cases](../../tests/cpp/test_sdk_conformance.cpp) | [Annex A and contexts](../../tests/test_native_conformance.py) | [annex_and_readings](../../rust/doclang/tests/conformance.rs) |
| V · versions and validation | [matrix](../../tests/c/test_conformance.c), [reports](../../tests/c/test_validation.c) | [assertions](../../tests/cpp/test_sdk_validation.cpp), [reports](../../tests/cpp/test_sdk_conformance.cpp) | [assertions](../../tests/test_native_validation.py), [versions](../../tests/test_native_conformance.py) | [shared_rules](../../rust/doclang/tests/conformance.rs), [reports](../../rust/doclang/tests/ownership.rs) |
| R · readings and edits | [reading](../../tests/c/test_conformance.c), [edits](../../tests/c/test_editing.c) | [reading](../../tests/cpp/test_sdk_conformance.cpp), [edits](../../tests/cpp/test_sdk_editing.cpp) | [readings](../../tests/test_native_conformance.py), [editing](../../tests/test_native_editing.py), [batches](../../tests/test_native_properties.py) | [readings](../../rust/doclang/tests/conformance.rs), [edits](../../rust/doclang/tests/ownership.rs) |
| I · semantic records | [index and cells](../../tests/c/test_conformance.c) | [SDK index](../../tests/cpp/test_sdk_conformance.cpp), [core bounds](../../tests/cpp/test_index.cpp) | [index](../../tests/test_native_index.py), [grids](../../tests/test_native_tables.py) | [shared_index and shared_tables](../../rust/doclang/tests/conformance.rs) |
| B · archive and source | [ZIP](../../tests/c/test_dclx.c), [source and issues](../../tests/c/test_conformance.c) | [ZIP](../../tests/cpp/test_sdk_dclx.cpp), [source and issues](../../tests/cpp/test_sdk_conformance.cpp) | [OPC fixtures](../../tests/test_native_opc.py), [originals](../../tests/test_native_source.py) | [archives](../../rust/doclang/tests/conformance.rs), [source and issues](../../rust/doclang/tests/ownership.rs) |
| E · annotation tables and sidecars | [records](../../tests/c/test_queries.c), [roles](../../tests/c/test_dclx.c) | [records](../../tests/cpp/test_sdk_queries.cpp), [roles](../../tests/cpp/test_sdk_dclx.cpp) | [records and roles](../../tests/test_native_x_document.py), [interoperability](../../tests/test_native_opc.py) | [records, roles and review](../../rust/doclang/tests/ownership.rs) |

The four bindings read the same [69 element pairs](../../tests/conformance/language.tsv), [24 context pairs](../../tests/conformance/contexts.tsv) and [30 semantic assertion pairs](../../tests/conformance/validation.tsv). For each ID the two bodies give a positive and a negative witness. The assertion matrix checks the named rule, including separate rows for both occurrences of `element-head-placement` and `track-structure`. The [14 readings](../../tests/conformance/readings.tsv) specify decoded text and the owner of each half-open interval. The [five virtual hosts](../../tests/conformance/virtual.tsv) each contain two adjacent blocks with separate descriptions. These expected values were written independently of the SDK.

[Structural editing fixtures](../../tests/conformance/structure.tsv) cover whole and partial thread selections, virtual hosts, page continuations, flat and nested sections, protected containers and ambiguous archive targets. The [Python tests](../../tests/test_native_structure.py) validate them against both the native engine and the file validator. The [native tests](../../tests/cpp/test_structure.cpp) also count work on progressively larger inputs.

## Language rules

| Section and rule | Role | Strength | Implementation | Witnesses | Key |
| --- | --- | --- | --- | --- | --- |
| [Version](../../spec.md#version) uses a published major and minor, independent of the library release and schema patch | PV | Required if present | [version](../../src/doclang/version.h), [selection](../../src/doclang/validation/full.h) | `test_version_selection`, `test_version_differential` for 0.7–0.12, `test_old_surface` | V |
| [Omission](../../spec.md#omitted-version) leaves the declaration unspecified. New documents default to 0.12. Warn and check the latest supported version on omission. An override applies to one call | PV | Declaration and warning recommended, override permitted | [factory](../../src/doclang/dclg_document.h), [reports](../../src/doclang/validation/full.h) | `test_version_reports` checks omission, explicit override, strict rejection and incomplete fallback | V |
| [Root](../../spec.md#doclang) uses the v0 URI or omits the namespace. Only the initial document head holds global metadata. Page breaks are root children | PRV | Required | [validation](../../src/doclang/validation/rules.h), [schemas](../../doclang/schemas) | `doclang`, `head`, `page_break`, `document-head`, `head-metadata`, `head-heading`, `test_namespace_and_encoding` | A V |
| [Element head](../../spec.md#element-head) in order, with at most one label, thread, link, layer, description, summary and custom payload. Locations precede repeatable captions. Each virtual block has its own head | PRV | Required | [schema](../../doclang/doclang.xsd), [head boundaries](../../src/doclang/reading.h), [rules](../../src/doclang/validation/rules.h) | `element-head-placement`, `xref-href-mutual-exclusivity`, `list-head`, `chart-head`, `turn-head`, `test_virtual_heads` | A V R |
| [Thread](../../spec.md#thread) IDs join like hosts. Cross-references resolve and exclude an external link on the same host | PRV | Required | [rules](../../src/doclang/validation/rules.h), [fragments](../../src/doclang/index.h) | `xref-thread-defined`, `thread-host-type-consistency`, `numeric-thread`, `turn-thread`, `chart-thread`, `list-links`, `cell-links`, `turn-links`, `test_threads` | A V I |
| [XML decoding](../../spec.md#content-encoding-and-whitespace-handling) honors declared encoding, references, CDATA and line endings. Exclude comments, processing instructions and nested heads from body readings | PR | Required | [loader](../../src/doclang/content.h), [reader](../../src/doclang/reading.h) | [utf16.dclg](../../tests/conformance/utf16.dclg), `test_xml_bytes`, `test_unknown_encoding_and_entity_reference`, `comment`, `head`, `cdata`, `unicode`, `cr` | R |
| [Text blocks](../../spec.md#content-encoding-and-whitespace-handling) fold only XML whitespace, trim edges, preserve adjacent markup and attribute a folded space to the first owner. Literal content retains its characters | PR | Required | [block reader and writer](../../src/doclang/reading.h), [traversal](../../src/doclang/traversal.h) | `tight`, `water`, `owner`, `edges`, `literal`, `four`, `literal-cdata`, `separator`, `format`, `test_tight_save`, `test_equivalent_splits`, `test_authored_text_survives_literal_edits_and_archive_reload` | R |
| [IRI references](../../spec.md#iri-references) escape new values and resolve relative references from the instance. Consumers should tolerate existing invalid spellings | PR | Valid output required, tolerance recommended | [encoding](../../src/doclang/content.h), [resolution](../../src/doclang/opc.h) | `href`, `src`, `test_new_iris_are_encoded_without_rewriting_imported_spelling`, `test_pack_escapes_shared_source_target_and_override` | A R B |
| [Subclasses](../../spec.md#subclasses) permit an open label independent of the closed class values | PRV | Required | [vocabulary](../../src/doclang/vocabulary.h), [picture edits](../../src/doclang/dclg_node/element_edits.h) | `label`, `picture`, `test_label_preserves_chart_data`, `test_document_setters_keep_heading_and_picture_content` | A R |
| [Lists](../../spec.md#lists) start each item with a divider containing at most one marker | PRV | Required | [list rules](../../src/doclang/validation/rules.h), [item edits](../../src/doclang/dclg_node/dclg_list.h) | `list-structure`, `list-virtual-text-element-head`, `list-start`, `list-unwrapped`, `ldiv`, `test_virtual_readings`, [`test_list_marker_padding_does_not_change_item_text`](../../tests/test_native_document.py) | A V R |
| [Tables](../../spec.md#tables) use OTSL cell markers and row delimiters. The final row contributes to width, including in indexes and chart data | PRV | Required | [grid rules](../../src/doclang/validation/rules.h), [cell positions](../../src/doclang/index_table.h) | `table-structure`, `table-rectangular-grid`, `table-virtual-text-element-head`, `cell-start`, `cell-stop`, `row-stop`, `last-row`, `chart-start`, `chart-rows` | A V I |
| [Pictures](../../spec.md#picture) place optional source and chart-only tabular content before ordinary semantic children | PRV | Required | [rules](../../src/doclang/validation/rules.h), [captions](../../src/doclang/dclg_node/caption.h) | `picture-src-first`, `picture-tabular-chart`, `picture-tabular-after-src`, `test_literal_text_and_caption_ownership` | A V R |
| [Fields](../../spec.md#field-structure-rules) scope headings, hints and items to a region. An item owns at most one key and may have several values | PRV | Required | [scope checks](../../src/doclang/validation/rules.h) | `field-heading-region`, `field-item-region`, `hint-region`, `key-field-item`, `value-field-item`, `field-item-own-key`, `own-key` | A V |
| [Tracks](../../spec.md#track-rules) place a cover before cue blocks. A block starts at a divider and orders timestamps, chapter, frame, audio and turns | PRV | Required | [cue checks](../../src/doclang/validation/rules.h), [virtual turns](../../src/doclang/reading.h) | `track-structure`, `track-cue-block`, `track-virtual-text-element-head`, `track-start`, `track-text`, `cue-order` | A V R |
| [Timing](../../spec.md#tracks) uses seconds with optional hours, minutes and milliseconds. Missing units are zero. Timed audio requires the ordered end timestamp | PRV | Required | [timing](../../src/doclang/validation/rules.h) | `track-cue-block-timestamp-order`, `track-audio-requires-end`, `time-order`, `hours`, `minutes`, `seconds`, `msecs` | A V |
| [Locations](../../spec.md#location) use signed coordinates and resolve each axis from the coordinate, then the document default, then 512. Check the normalized box or strictly convex clockwise quadrilateral | PRV | Required | [geometry](../../src/doclang/validation/rules.h), [traversal](../../src/doclang/traversal.h) | `location-resolution`, `location-block-size`, `location-block-order`, `location-block-convexity`, `test_positions`, `test_cross_version_location`, `test_position_and_scope` | V I |

## Annex A vocabulary

Each row is a required PRV constraint for 0.12. The element name is the ID of both witnesses in [language.tsv](../../tests/conformance/language.tsv), exercised by A. [validation.tsv](../../tests/conformance/validation.tsv) contains additional V pairs. Every row uses [vocabulary.h](../../src/doclang/vocabulary.h), [validation/full.h](../../src/doclang/validation/full.h) and [validation/rules.h](../../src/doclang/validation/rules.h). Element links point at the specification. Attributes with `!` are required and `?` denotes optional. `=` gives the default. H, T and S mean head, raw text and primary semantic children. V denotes virtual blocks only. The rules above give the ordering and cardinality for each named model. A dash means none.

| Element / fixture | Context | Attributes and domains | H | T | S | Body or position |
| --- | --- | --- | --- | --- | --- | --- |
| [`doclang`](../../spec.md#doclang) | Exists exactly once, as root element | xmlns?=https://www.doclang.ai/ns/v0 v0, version? published major.minor | – | – | yes | head? then body and page breaks |
| [`head`](../../spec.md#head) | Can only be first child of doclang | – | – | – | – | global metadata, including default_resolution |
| [`page_break`](../../spec.md#page_break) | doclang | – | – | – | – | empty |
| [`text`](../../spec.md#text) | semantic | – | yes | yes | yes | mixed |
| [`heading`](../../spec.md#heading) | semantic | level?=1 Positive integer | yes | yes | yes | mixed |
| [`footnote`](../../spec.md#footnote) | semantic | – | yes | yes | yes | mixed |
| [`page_header`](../../spec.md#page_header) | semantic | – | yes | yes | yes | mixed |
| [`page_footer`](../../spec.md#page_footer) | semantic | – | yes | yes | yes | mixed |
| [`field_region`](../../spec.md#field_region) | semantic | – | yes | – | yes | semantic |
| [`list`](../../spec.md#list) | semantic | class?=unordered {"unordered", "ordered"} | yes | V | yes | items |
| [`table`](../../spec.md#table) | semantic | – | yes | V | yes | cells |
| [`index`](../../spec.md#index) | semantic | – | yes | V | yes | cells |
| [`formula`](../../spec.md#formula) | semantic | – | yes | yes | – | mixed |
| [`code`](../../spec.md#code) | semantic | – | yes | yes | – | mixed |
| [`picture`](../../spec.md#picture) | semantic | class?=undefined {"undefined", "chart"} | yes | – | yes | src? tabular? then semantic |
| [`marker`](../../spec.md#marker) | semantic | – | yes | yes | yes | mixed |
| [`group`](../../spec.md#group) | semantic | – | yes | – | yes | semantic |
| [`surface`](../../spec.md#surface) | semantic | – | yes | – | yes | semantic |
| [`field_heading`](../../spec.md#field_heading) | within field_region | level?=1 Positive integer | yes | yes | yes | mixed |
| [`field_item`](../../spec.md#field_item) | within field_region | – | yes | – | yes | own key? value* |
| [`key`](../../spec.md#key) | within field_item | – | yes | yes | yes | at most one in owning item |
| [`value`](../../spec.md#value) | within field_item | class?=read_only {"read_only", "fillable"} | yes | yes | yes | mixed |
| [`hint`](../../spec.md#hint) | within field_region | – | yes | yes | yes | mixed |
| [`caption`](../../spec.md#caption) | head | – | yes | yes | yes | repeatable head |
| [`track`](../../spec.md#track) | semantic | – | yes | V | specific | cue sequence |
| [`cover`](../../spec.md#cover) | Can only appear inside a track, before the first bdiv | – | yes | – | yes | once, src? |
| [`frame`](../../spec.md#frame) | Can only appear inside a track cue block | – | yes | – | yes | once per cue, src? |
| [`audio`](../../spec.md#audio) | Can only appear inside a track cue block | – | yes | – | yes | once per cue, src? |
| [`voice`](../../spec.md#voice) | Can only appear inside a track cue block | – | yes | yes | yes | starts turn |
| [`chapter`](../../spec.md#chapter) | Can only appear inside a track cue block, after the start (and optional end) timestamp and before any frame | – | yes | yes | yes | once per cue |
| [`label`](../../spec.md#label) | head | value?=undefined open | – | – | – | empty |
| [`thread`](../../spec.md#thread) | head | thread_id! Positive integer | – | – | – | same host type |
| [`xref`](../../spec.md#xref) | head | thread_id! Positive integer | – | – | – | defined thread |
| [`href`](../../spec.md#href) | head | uri! IRI reference | – | – | – | head link |
| [`description`](../../spec.md#description) | head | – | – | yes | – | head sequence |
| [`summary`](../../spec.md#summary) | head | – | – | yes | – | head sequence |
| [`custom`](../../spec.md#custom) | head | – | – | – | – | extension XML |
| [`location`](../../spec.md#location) | head | resolution?=axis or 512 Positive integer, value! Integer | – | – | – | 0, 4 or 8 together |
| [`layer`](../../spec.md#layer) | head | value?=body {"body", "background", "furniture"} | – | – | – | empty |
| [`src`](../../spec.md#src) | Can only be part of the picture-specific element body sequence of picture, or come right after the element head of frame, cover or audio | uri! IRI reference | – | – | – | first payload |
| [`tabular`](../../spec.md#tabular) | Can only be part of the picture-specific element body sequence of picture | – | V | V | yes | cells, no host head |
| [`checkbox`](../../spec.md#checkbox) | inline | class?=unselected {"unselected", "selected"} | – | – | – | empty |
| [`redaction`](../../spec.md#redaction) | inline | – | – | yes | – | mixed |
| [`content`](../../spec.md#content) | inline | – | – | yes | – | literal |
| [`hours`](../../spec.md#hours) | timestamp | value! Non-negative integer | – | – | – | empty |
| [`minutes`](../../spec.md#minutes) | timestamp | value! Integer within [0, 59] | – | – | – | empty |
| [`seconds`](../../spec.md#seconds) | timestamp | value! Integer within [0, 59] | – | – | – | empty |
| [`msecs`](../../spec.md#msecs) | timestamp | value! Integer within [0, 999] | – | – | – | empty |
| [`bold`](../../spec.md#bold) | inline | – | – | yes | – | mixed |
| [`italic`](../../spec.md#italic) | inline | – | – | yes | – | mixed |
| [`underline`](../../spec.md#underline) | inline | – | – | yes | – | mixed |
| [`strikethrough`](../../spec.md#strikethrough) | inline | – | – | yes | – | mixed |
| [`superscript`](../../spec.md#superscript) | inline | – | – | yes | – | mixed |
| [`subscript`](../../spec.md#subscript) | inline | – | – | yes | – | mixed |
| [`handwriting`](../../spec.md#handwriting) | inline | – | – | yes | – | mixed |
| [`rtl`](../../spec.md#rtl) | inline | – | – | yes | – | mixed |
| [`fcel`](../../spec.md#fcel) | table, index, or tabular | – | – | – | – | empty |
| [`ecel`](../../spec.md#ecel) | table, index, or tabular | – | – | – | – | empty |
| [`ched`](../../spec.md#ched) | table, index, or tabular | – | – | – | – | empty |
| [`rhed`](../../spec.md#rhed) | table, index, or tabular | – | – | – | – | empty |
| [`corn`](../../spec.md#corn) | table, index, or tabular | – | – | – | – | empty |
| [`srow`](../../spec.md#srow) | table, index, or tabular | – | – | – | – | empty |
| [`lcel`](../../spec.md#lcel) | table, index, or tabular | – | – | – | – | empty |
| [`ucel`](../../spec.md#ucel) | table, index, or tabular | – | – | – | – | empty |
| [`xcel`](../../spec.md#xcel) | table, index, or tabular | – | – | – | – | empty |
| [`nl`](../../spec.md#nl) | table, index, or tabular | – | – | – | – | empty |
| [`ldiv`](../../spec.md#ldiv) | list | – | – | – | specific | starts item, marker? |
| [`bdiv`](../../spec.md#bdiv) | Can only be a child of track | – | – | – | – | starts cue |
| [`default_resolution`](../../spec.md#default_resolution) | head | width?=512 Non-negative integer, height?=512 Non-negative integer | – | – | – | axis defaults |

## Annex B archive rules

Each row names an accepted fixture and a rejection or preservation check. The [independent archive builder](../../tests/test_native_opc.py) constructs both variants with Python's ZIP writer, without calling the native serializer. [original.dclx](../../tests/conformance/original.dclx) uses prefixed OPC XML, a root-relative escaped target, a PDF default, a separate name descriptor, a custom relationship and opaque bytes. [annotations.dclx](../../tests/conformance/annotations.dclx) covers all four record types.

| Section and rule | Role | Strength | Implementation | Witnesses | Key |
| --- | --- | --- | --- | --- | --- |
| [Layout](../../spec.md#layout) uses ZIP with `document.xml`, `_rels/.rels` and `[Content_Types].xml`. Optional directories need no explicit entries | PRV | Required | [ZIP](../../src/doclang/archive.h), [reader](../../src/doclang/io/reader.h) | `test_sparse_preservation`, [duplicate.dclx](../../tests/conformance/duplicate.dclx), [unsafe.dclx](../../tests/conformance/unsafe.dclx), [embedded-zero.dclx](../../tests/conformance/embedded-zero.dclx) | B |
| [Content types](../../spec.md#package-parts) require the document override and a declaration for every part. A part override takes precedence over the extension default | PRV | Required | [OPC](../../src/doclang/opc.h), [reference packer](../../doclang/_packaging.py) | `test_override_and_unknown_name`, `test_annex_b_overrides_take_precedence`, `test_broken_relationships` with `invalid_source_type` | B E |
| [Root relationships](../../spec.md#package-parts) identify exactly one main part by namespace, type and target. IDs are unique | PRV | Required | [relationship map](../../src/doclang/opc.h) | `test_original`, `test_broken_relationships` with `document_relation_count` and `relationship_id`, [metadata.dclx](../../tests/conformance/metadata.dclx) | B |
| [Main markup](../../spec.md#package-parts) is a valid DocLang instance. Relative `src` references must resolve to parts. Asset names do not imply order | PRV | Required | [archive checks](../../src/doclang/dclx_queries.h), [resolver](../../src/doclang/opc.h) | `test_media_positions_and_relative_references`, [diagnostics.dclg](../../tests/conformance/diagnostics.dclg), `test_archive_diagnostics`, `test_missing_src_before_first_save` | V B |
| [Page alignment](../../spec.md#page-alignment) uses one-based raster names up to one plus the page break count. Sparse images are allowed | PRV | Required when present | [media checks](../../src/doclang/dclx_queries.h) | `test_explicit_source_binding_and_sparse_pages`, `test_media_positions_and_relative_references` adds a duplicate image, unsupported suffix or out-of-range page | B |
| [Track alignment](../../spec.md#track-alignment) counts nested tracks in document order and allows one recording per modality per track. Cue payloads resolve independently | PRV | Required when present | [media checks](../../src/doclang/dclx_queries.h), [walker](../../src/doclang/navigation.h) | `test_media_positions_and_relative_references` accepts both media for the nested track and rejects a duplicate, zero or excess ordinal. `test_markup_excludes_custom_payload` checks scope | B |
| [CSV tables](../../spec.md#annotation-csv-headers) are independent optional `text/csv` parts with exact headers, widths and typed values. Header-only tables are allowed | PRV | Required when present | [CSV](../../src/doclang/annotations.h), [records](../../src/doclang/records.h) | `test_changed_part_set_and_csv_states`, `test_annex_b_optional_parts`, `test_annex_b_invalid_annotation` changes header order, case, record width and numbers | B E |
| [Properties and occurrences](../../spec.md#annotation-csv-headers) use absolute paths. Hashes are unsigned 64-bit values. An occurrence spans `[char_i, char_j)` | PRV | Required when present | [paths](../../src/doclang/content.h), [CSV](../../src/doclang/annotations.h), [mutation](../../src/capi/queries.cpp) | `test_imported_absolute_paths_keep_their_spelling_until_rewritten`, `test_invalid_annotation_path_is_atomic`, `test_annex_b_invalid_annotation` includes reversed intervals and hash overflow | E |
| [Derived documents](../../spec.md#derived-doclang-documents) have document MIME type, their own root and their own version. Only the reserved path establishes the summary, concepts, references or TOC role | PRV | Required when present | [role validation](../../src/doclang/annotations.h), [Python validation](../../doclang/validation.py) | `test_annex_b_optional_parts`, `test_declared_sidecar_version_and_custom_backend`, `test_annex_b_invalid_annotation` checks each invalid role | V E |
| [TOC](../../spec.md#table-of-contents) contains ordered headings only. Each links through a percent-encoded fragment to an existing element in `document.xml` using one-based same-name sibling positions | PRV | Required when present | [writer](../../src/doclang/toc.h), [targets](../../src/doclang/annotations.h) | `test_outline_and_toc`, `test_curated_links`, `test_annex_b_invalid_annotation` rejects a missing link, wrong body, malformed fragment or missing target | I E |
| [Original](../../spec.md#original-source-optional) is the internal target of a single source relationship. Preserve the exact payload, including zero bytes, with its effective MIME type | PRV | Required when present | [source](../../src/doclang/source.h), [OPC](../../src/doclang/opc.h) | `test_source_default`, `test_interop`, `test_broken_relationships` with `invalid_source_target` and `duplicate_source_role`, `test_ambiguous_targets_and_silent_aliases` | B |
| [Source descriptor](../../spec.md#original-source-optional) requires the original. Validate its relationship, MIME, root and optional display filename. Tolerate extensions | PRV | Required when present | [descriptor](../../src/doclang/source.h) | `test_original`, `test_override_and_unknown_name`, `test_broken_relationships` with orphan, duplicate, wrong namespace, MIME and unsafe name | B |
| [Source naming](../../spec.md#original-source-optional) prefers `source.ext`, `source` or reuse of an existing member. Consumers locate it by relationship | PR | Naming recommended, lookup required | [source](../../src/doclang/source.h), [packer](../../doclang/_packaging.py) | `test_interop`, `test_shared_source`, `test_source_requires_relationship` | B |
| [Reserved paths](../../spec.md#reserved-paths) identify roles case-sensitively. Unknown annotation names have no predefined role. Governance and extension parts need content types | PRV | Reserved use and types required, preservation recommended | [part access](../../src/doclang/dclx_document.h), [OPC](../../src/doclang/opc.h), [writer](../../src/doclang/io/writer.h) | `test_annex_b_optional_parts`, `test_changed_part_set_and_csv_states`, `test_source_parts_require_dedicated_setter`, `test_unsafe_or_ambiguous_part_names` | B E |
| [Consistency](../../spec.md#consistency-with-the-main-document) after edits calls for review, refresh or removal of affected parts. TOC links must still resolve | P | Review recommended, valid targets required | [review state](../../src/doclang/dclx_model.h), [save checks](../../src/doclang/dclx_document.h) | `test_review_and_atomicity`, `test_create_toc_does_not_review_stale_annotations`, `test_failed_save_keeps_review_and_dangling_toc` | R E |

## Recommendations and SDK decisions

The [working schema](../../doclang/doclang.xsd) supplies 0.12. The [release snapshots](../../doclang/schemas) supply 0.7 through 0.11. The [compatibility rule](../../spec.md#compatibility) starts at major version 1. Select each 0.x minor independently. The [validation options](native-py-api.md#check-an-archive-before-saving) expose the effective version, phases run, severity, location and coverage. An unsupported version fails strict validation. Explicit fallback reports incomplete coverage.

* The [document head](../../spec.md#document-head) admits global metadata. The SDK recognizes a direct `head/title` as a navigation label and excludes body-only elements. [Annex A](../../spec.md#checkbox) describes checkboxes in raw-text contexts. The [form examples](../../spec.md#field-region-examples) also put an empty control directly in `field_item`. The SDK accepts this form while rejecting bare text there.
* The producer supplies the first quadrilateral corner at the upright top left. A validator can check normalized winding and convexity from the points alone. It cannot infer content orientation. The index retains the original point order and reports the enclosing rectangle separately.
* Validate output, use literal content only as needed, choose a distinct extension prefix and preserve unfamiliar parts. Unreferenced parts raise warnings. The [informative labels and timing advice](../../spec.md#annex-c-informative-recommendations) and [future extensions](../../spec.md#annex-d-informative-future-extensions) impose no extra 0.12 checks.
* [Annotation offsets](../../spec.md#annotation-csv-headers) have no mandated unit or origin. New SDK spans use zero-based Unicode code points. A path syntax check alone cannot prove that the target or its text still matches a producer's intention. Review those values after edits. The format also leaves confidence scales, hash generation, normalization, aggregation and relation endpoint interpretation open.

| SDK choice | Implementation | Passing and rejection checks | Key |
| --- | --- | --- | --- |
| Read raw corners in order. Create, replace or clear a quadrilateral in a single revision. Keep existing per-coordinate resolutions by default | [location blocks](../../src/doclang/quad.h), [shape checks](../../src/doclang/validation/rules.h) | [quad.dclg](../../tests/conformance/quad.dclg), [geometry tests](../../tests/test_native_quad.py), `test_quad_round_trip`, `test_quad_preserves_reading_order_at_every_rotation`, `test_quad_dclx_review_and_snapshot` | I R |
| Exact UTF-8 patches, one resolution traversal, revision checks and optional exact undo | [ranges](../../src/doclang/xml_ranges.h), [planner](../../src/doclang/properties.h) | `test_exact_batch`, `test_reject_path`, `test_docling_paths`, `test_patch_rejects_ambiguous_heads`, `test_review_and_atomicity`, `test_xml_bytes` | R |
| Immutable snapshots, live cursors, resume positions, text runs, source ranges and physical fragments | [index](../../src/doclang/index.h), [source mapping](../../src/doclang/index_source.h) | [index.dclg](../../tests/conformance/index.dclg), `test_owner_round_trip`, `test_virtual_blocks`, `test_limits_and_resume`, `test_snapshot_and_reload`, `test_threads` | I |
| Complete virtual readings include inline formulas and omit markers and heads. Each component keeps its own text and span offsets | [readings](../../src/doclang/reading.h), [snapshot](../../src/doclang/index.h) | [items.dclg](../../tests/conformance/items.dclg), `test_item_text_with_formulas`, `test_item_text_keeps_literal_whitespace_and_nested_formula_markup` | I R |
| Independent blocks in a cell, list item or turn ignore layout between them. The SDK joins complete item text without separators and joins nonempty grid components with newlines | [whitespace rules](../../spec.md#content-encoding-and-whitespace-handling), [reader](../../src/doclang/reading.h), [grid](../../src/doclang/index_table.h) | [structured.dclg](../../tests/conformance/structured.dclg), `test_structured_cell_whitespace`, `test_structured_items`, `test_virtual_segments`, `test_structured_edit_save_undo`, `test_structured_boundaries` | I R |
| OTSL anchors, header candidates, fragment joins and diagnostics for ambiguous merges | [table views](../../src/doclang/index_table.h) | [tables.dclg](../../tests/conformance/tables.dclg), `test_table_views`, `test_combined`, `test_grid_diagnostics`, `test_ambiguous_join` | I |
| A [thread](../../spec.md#thread) has a single host kind. Incoming [cross-references](../../spec.md#xref) follow whole-component merges and renames. Virtual hosts have bounded heads. The editor rejects dangling references and skips custom payloads | [inventory](../../src/doclang/structure/inventory.h), [edits](../../src/doclang/structure/threads.h) | `test_thread_inventory`, `test_thread_spelling_and_custom`, `test_connect_threads`, `test_merge_and_retarget`, `test_thread_boundaries` | I E |
| An inclusive [group](../../spec.md#group) range keeps complete siblings together. Page breaks stay at the root. Plain ungrouping protects metadata. Cell, list and transcript readings keep block ownership | [group planning](../../src/doclang/structure/groups.h), [reader](../../src/doclang/reading.h), [cells](../../src/doclang/index_table.h) | `test_group_range`, `test_group_virtual_blocks`, `test_group_range_rejections` | I E |
| [Heading levels](../../spec.md#heading) determine logical section parents. The two predicates describe section edges independently. The editor preserves authored containers and rejects ambiguous title boundaries | [analysis](../../src/doclang/structure/sections.h), [conversion](../../src/doclang/structure/normalize.h) | `test_section_structure`, `test_rich_section_readings`, `test_section_conversions`, `test_sections_inside_protected_scopes`, `test_section_ambiguous_title_is_atomic`, `test_section_conflicts_and_repair` | I E |
| Structural edits update current annotation and TOC targets by identity. No-op and preview calls preserve the revision. An inverse cannot overwrite a later independent edit | [transaction](../../src/doclang/structure/transaction.h), [DCLX translation](../../src/doclang/structure/archive.h) | `test_group_archive_follows_identity`, `test_sections_archive_round_trip`, `test_archive_translation_and_undo`, `test_archive_inverse_detects_independent_changes`, `test_archive_rejected_edit_preserves_state` | I E |
| Body headings in groups, surfaces and other body headings stay in the outline. Headings inside pictures, cells and other blocks require `with_nested` and never become parents. An opt-in TOC records outline depths to preserve those parents after reopening | [navigation](../../src/doclang/navigation.h), [index](../../src/doclang/index.h), [TOC](../../src/doclang/toc.h) | [outline.dclg](../../tests/conformance/outline.dclg), `test_nested_outline`, `test_nested_heading_scope`, `nested_headings` | I E |
| In-memory heading selection and optional caption entries. A curated TOC keeps its labels and order when its targets move | [navigation](../../src/doclang/navigation.h), [TOC](../../src/doclang/toc.h) | `test_outline_and_toc`, `test_create_toc_force_and_review`, `test_curated_links` | I E |
| Bounded access, optional integrity verification and unchanged compressed member copies. Publish through a fresh destination by default | [reader](../../src/doclang/io/reader.h), [ZIP](../../src/doclang/io/zip.h), [publication](../../src/doclang/io/output.h) | [compressed.dclx](../../tests/conformance/compressed.dclx), `test_limits`, `test_copy_and_retry`, `test_stream_descriptors_and_zip64`, `test_extraction_error_discards_staging` | B |

See the [four API guides](native.md), [operation ledger](native-api.tsv), [cross-language cases](../../tests/conformance/cases.tsv) and [measured preservation checks](native-performance.md) for reproduction details.

## Verify the register

Use an [installed build](native.md#building-the-python-extension) from this checkout. Run the following from a clean copy of the repository with the test dependencies installed.

```sh
python -I -m pytest --import-mode=importlib -q tests/test_native_conformance.py tests/test_native_source.py tests/test_native_opc.py tests/test_native_index.py tests/test_native_tables.py tests/test_native_structure.py
```

The [register checks](../../tests/test_native_conformance.py) compare the Annex A vocabulary with `spec.md` and check the fixture IDs and referenced Python test names. [Reading fixtures](../../tests/conformance/readings.tsv) use backslash escapes for CR, LF and tab. Intervals count decoded Unicode code points. [Virtual examples](../../tests/conformance/virtual.tsv) give adjacent entries separate descriptions. The expected readings are independent of the SDK.

For the other language bindings, use the [C and C++ tests](../../tests/cpp/README.md) and [Rust workspace](../../rust/README.md#build-and-run). See [Annex B](../../spec.md#annex-b-normative-doclang-archive-format) for archive requirements, including the [relationship that identifies the original source](../../spec.md#original-source-optional).

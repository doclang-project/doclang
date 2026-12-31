# Native conformance register

This register tracks [DocLang 0.12](../../spec.md#conformance) against the native SDK. Requirement strength follows the specification. The XSD and Schematron are independent aids. The examples deliberately include cases where the reference schema and the specification disagree.

## How to read the register

All rows apply to 0.12 unless marked otherwise. P means producer, R processor and V validator. Required means a normative constraint, including requirements conditional on presence. Recommended and permitted features are separate. A fixture pair names the positive then negative witness. For a shared row ID, use the valid and invalid columns of that row. Paths in the implementation column are relative to [the engine](../../src/doclang/). A test link identifies the runner for all rows bearing its key. Gaps at the reviewed revision are listed below.

| Key | C | C++ | Python | Rust |
| --- | --- | --- | --- | --- |
| A | [language](../../tests/c/test_conformance.c) | [language](../../tests/cpp/test_sdk_conformance.cpp) | [test_annex_a](../../tests/test_native_conformance.py) | [language](../../rust/doclang/tests/conformance.rs) |
| V | [reports](../../tests/c/test_validation.c) | [assertions](../../tests/cpp/test_sdk_validation.cpp) | [validation](../../tests/test_native_validation.py) | [validation](../../rust/doclang/tests/conformance.rs) |
| R | [readings](../../tests/c/test_conformance.c) | [readings](../../tests/cpp/test_sdk_conformance.cpp) | [readings](../../tests/test_native_conformance.py) | [conformance](../../rust/doclang/tests/conformance.rs) |
| B | [archive](../../tests/c/test_dclx.c) | [archive](../../tests/cpp/test_sdk_dclx.cpp) | [ZIP witnesses](../../tests/test_native_conformance.py) | [conformance](../../rust/doclang/tests/conformance.rs) |
| E | [editing](../../tests/c/test_editing.c) | [editing](../../tests/cpp/test_sdk_editing.cpp) | [editing](../../tests/test_native_conformance.py) | [conformance](../../rust/doclang/tests/conformance.rs) |

## Language rules

| Section and rule | Role | Strength | Implementation | Fixture pair | Key |
| --- | --- | --- | --- | --- | --- |
| [Version](../../spec.md#version), published MAJOR.MINOR distinct from schema patch, 0.7–0.12 | PV | Required if present | version.h, validation/full.h | version_selection / old_surface | V |
| [Omission](../../spec.md#omitted-version), declare on creation, warn and choose latest on omission | PV | Recommended | dclg_document.h, validation/full.h | version_selection / undeclared | V |
| [Override](../../spec.md#omitted-version), explicit per-call schema selection | V | Permitted | validation/full.h | override / unsupported | V |
| [Root](../../spec.md#doclang), v0 URI or omission, optional initial head, page-level children | PRV | Required | dclg_document.h, validation/full.h | doclang, head, page_break | A |
| [Head](../../spec.md#element-head), label? thread? (xref or href)? layer? location{0,4,8} caption* description? summary? custom? before body | PRV | Required | validation/rules.h, dclg_node/element_edits.h | element-head-placement, xref-href-mutual-exclusivity | VA |
| [Threads](../../spec.md#thread), same host type, xrefs resolve | PRV | Required | validation/rules.h | xref-thread-defined, thread-host-type-consistency | V |
| [XML](../../spec.md#content-encoding-and-whitespace-handling), decode XML, omit comments, PIs and embedded heads from host text | PR | Required | content.h | comment, head, unicode / tight_save | R |
| [Blocks](../../spec.md#content-encoding-and-whitespace-handling), ignore external and edge XML whitespace, collapse interiors to first owner across tags, preserve literal content | PR | Required | content.h, traversal.h | owner, literal, four, cr / tight_save | R |
| [IRIs](../../spec.md#iri-references), legal escaping and relative resolution against instance | PR | Required | dclx_queries.h, opc.h | href, src / bad-iri | AB |
| [Subclasses](../../spec.md#subclasses), extensible labels independent of class | PRV | Required | vocabulary.h, dclg_node/element_edits.h | label, picture | AE |
| [Lists](../../spec.md#list), ldiv starts each item, optional marker and virtual head | PRV | Required | validation/rules.h | list-structure, list-virtual-text-element-head | V |
| [Tables](../../spec.md#tables), cell delimiters and grid, virtual cells and structured alternatives | PRV | Required | validation/rules.h, traversal.h | table-structure, table-rectangular-grid, table-virtual-text-element-head | VA |
| [Pictures](../../spec.md#picture), src then chart-only tabular before semantic children | PRV | Required | validation/rules.h | picture-src-first, picture-tabular-chart, picture-tabular-after-src | V |
| [Fields](../../spec.md#field-structure-rules), field_region scope, item-owned key at most once, values repeat | PRV | Required | validation/rules.h | field-heading-region, field-item-region, key-field-item, value-field-item, field-item-own-key | VA |
| [Track](../../spec.md#track-rules), cover? (bdiv timestamps? chapter? frame? audio? turns*)*, virtual heads per turn | PRV | Required | validation/rules.h | track-structure, track-cue-block, track-virtual-text-element-head | V |
| [Timing](../../spec.md#tracks), hours? minutes? seconds msecs?, omitted units zero, ordered pair, timed audio needs end | PRV | Required | validation/rules.h | track-cue-block-timestamp-order, track-audio-requires-end | VA |
| [Geometry](../../spec.md#location), signed points, resolution then axis then 512, ordered normalized box or clockwise strictly convex quad from upright top left | PRV | Required | validation/rules.h, traversal.h | positions, location-block-size, location-block-order, location-block-convexity | VR |

## Annex A vocabulary

Each row is a required PRV constraint for 0.12. The element name is the ID of both witnesses in [language.tsv](../../tests/conformance/language.tsv), exercised by A. [validation.tsv](../../tests/conformance/validation.tsv) contains additional V pairs. Every row uses [vocabulary.h](../../src/doclang/vocabulary.h), [validation/full.h](../../src/doclang/validation/full.h) and [validation/rules.h](../../src/doclang/validation/rules.h). Element links point at the specification. Attributes with `!` are required and `?` denotes optional. `=` gives the default. H, T and S mean head, raw text and primary semantic children. V denotes virtual blocks only. The rules above give the ordering and cardinality for each named model. A dash means none.

| Element / fixture | Context | Attributes and domains | H | T | S | Body or position |
| --- | --- | --- | --- | --- | --- | --- |
| [`doclang`](../../spec.md#doclang) | Exists exactly once, as root element | xmlns?=https://www.doclang.ai/ns/v0 v0, version? published major.minor | – | – | yes | head? then body and page breaks |
| [`head`](../../spec.md#head) | Can only be first child of doclang | – | – | – | – | default_resolution? |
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

The B fixture IDs below denote pairs of package variations. These rules apply to 0.12. Extension directory names alone establish no annotation role.

| Section and rule | Role | Strength | Implementation | Positive / negative fixture | Key |
| --- | --- | --- | --- | --- | --- |
| [Layout](../../spec.md#layout), ZIP member safety and three required parts | PRV | Required | archive.h, io/reader.h | source_default / duplicate.dclx, unsafe.dclx | B |
| [Types](../../spec.md#package-parts), document override and effective declaration for every part | PRV | Required | opc.h | source_default / missing-type | B |
| [Relationships](../../spec.md#package-parts), one document.xml relationship | PRV | Required | opc.h | source_default / duplicate-role | B |
| [Main part](../../spec.md#package-parts), valid instance, page-relative locations | PRV | Required | dclx_queries.h | source_default / invalid-main | BV |
| [Pages](../../spec.md#page-alignment), sparse one-based raster names, upper bound by page breaks | PRV | Required | dclx_queries.h | sparse-pages / page-overflow | B |
| [Tracks](../../spec.md#track-alignment), one audio and one video per ordinal including nested tracks | PRV | Required | dclx_queries.h | nested-media / duplicate-media | B |
| [Assets](../../spec.md#package-parts), relative src determines association, cue payloads independent of whole-track files | PRV | Required | opc.h, dclx_queries.h | escaped-asset / missing-asset | B |
| [Tables](../../spec.md#annotation-csv-headers), independent optional properties, instances, entities, relations, text/csv with exact headers and row widths | PRV | Required | annotations.h, records.h | sparse_preservation / csv-width, csv-header | B |
| [Occurrences](../../spec.md#annotation-csv-headers), absolute paths, unsigned hashes, half-open intervals | PRV | Required | records.h, dclx_queries.h | annotations.dclx / bad-span | BE |
| [Derived parts](../../spec.md#derived-doclang-documents), summary, concepts, references and toc have independent valid roots and document MIME | PRV | Required | dclx_queries.h | sidecar-version / invalid-sidecar | BV |
| [TOC](../../spec.md#table-of-contents), ordered headings with encoded fragment href to surviving targets | PRV | Required | toc.h, dclx_queries.h | curated-toc / dangling-toc | BE |
| [Original](../../spec.md#original-source-optional), optional unique relationship and unchanged bytes, declared MIME | PRV | Required when present | source.h, opc.h | source_default / missing-source | B |
| [Metadata](../../spec.md#original-source-optional), optional singleton descriptor only with original, typed source root and optional display name | PRV | Required when present | source.h, opc.h | named-source / orphan-descriptor | B |
| [Extensions and governance](../../spec.md#reserved-paths), typed opaque parts, unknown roles ignored | PRV | Required | io/writer.h, opc.h | extension / missing-type | B |
| [Consistency](../../spec.md#consistency-with-the-main-document), review stale annotations and retain unknown members | P | Recommended | dclx_document.h, io/writer.h | sparse_preservation / stale | BE |

## Recommendations and SDK decisions

[Annex A](../../spec.md#checkbox) describes checkboxes in raw-text contexts. The [form examples](../../spec.md#field-region-examples) also place the empty control directly under `field_item`, whose body disallows raw text. The SDK accepts that documented control and rejects direct raw text. [The working schema](../../doclang/doclang.xsd) supplies 0.12. The [released snapshots](../../doclang/schemas) supply 0.7 through 0.11. A quadrilateral keeps the supplied first corner because identifying the upright top-left from page coordinates alone would require knowing the content orientation.

Producers should declare a version, validate output, use literal content only as necessary, choose an unambiguous extension prefix and prefer `source.ext` or `source` for new originals. Consumers should tolerate malformed external IRIs and unknown descriptor extensions. [Annex C](../../spec.md#annex-c-informative-recommendations) label lists and cross-cue timing guidance do not restrict conformance. Future extensions and post-1.0 compatibility confer no automatic compatibility between 0.x minors. The in-memory index, exact inverse, limits, default joins and zero-based code-point convention for new SDK spans are implementation choices. Imported offsets can use a different convention.

## Reproducible baseline

For the original results, install `b517b05` and use the step 1 tests at `9173ab6`. Run `python -m pytest -q -rx tests/test_native_conformance.py` against the installed wheel. The checks use a hand-built DEFLATE archive and ElementTree to inspect saved XML. Expected failures identify gaps, never expected output. The remaining runner links above describe the planned cross-language coverage until each step lands.

* `tight_save` finds a newline and two tabs between `</bold>` and `<italic>` on a clean ZIP save and both edited saves. Clean XML alone keeps the tags adjacent.
* `source_default` reads a valid source relationship as absent. `sparse_preservation` observes four extra CSV members and an octet-stream override shadowing the PDF default.
* `version_selection` observes 0.7 for both an undeclared root and a new instance. `old_surface` accepts a surface declared as 0.7. The default validator rejects an omitted namespace and the loader rejects the equivalent prefixed root.
* `positions` reports no rectangle for a legal signed box or quadrilateral. Both instances pass validation.
* `test_annex_a` detects false positives for raw text in field_region and semantic pictures in code and formula, plus false negatives for marker and hint. All 69 names have independent positive and negative witnesses.
* [Reading fixtures](../../tests/conformance/readings.tsv) encode only CR, LF and tab as backslash escapes. Intervals refer to decoded code points. [Virtual examples](../../tests/conformance/virtual.tsv) carry separate descriptions on adjacent items, cells and turns. Neither file uses an SDK-generated reading as an oracle.

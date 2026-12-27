# DocLang: Universal AI Document Format

Version: 0.12

## Introduction

Digital documents exist in many formats, which makes processing, conversion, and understanding challenging. Moreover, many of these formats have been designed primarily for rendering, so semantic information, structural relationships, and geometric context may be lost during document conversion.

DocLang aims to address these challenges by providing a minimalist, unambiguous markup format that:

- Preserves complete document structure and semantics
- Maintains geometric and layout information when appropriate
- Supports complex document components including tables, formulas, code, nested lists, and charts
- Enables lossless round-trip conversion between formats regarding content
- Maintains token efficiency by defining controlled vocabulary of tags and attributes
- Eliminates ambiguity by enforcing a well defined set of tags with restricted, non generic usage ( and preserves semantic clarity )

This document builds upon research in document understanding and is intended to represent the content of a document as accurately as possible while maintaining implementation simplicity.

## Scope

This document specifies DocLang, a markup language for representing structured document content, including its semantic, geometric, and formatting information.

It covers the following aspects:

- The syntax and semantics of the DocLang markup language
- Rules for encoding document structure, content, and metadata
- Primitives for representing geometric layout and pagination
- Methods for expressing formatting and text direction
- Specifications for complex document components (tables, charts, formulas, code, forms)

## Normative references

The following documents are referred to in the text in such a way that some or all of their content constitutes requirements of this document. For dated references, only the edition cited applies. For undated references, the latest edition of the referenced document (including any amendments) applies.

1. Optimized Table Tokenization for Table Structure Recognition (OTSL), https://doi.org/10.1007/978-3-031-41679-8_3
2. W3C XML 1.0 Specification (Fifth Edition)
3. W3C XML Schema Definition Language (XSD) 1.0 (Second Edition): Part 1 (Structures) and Part 2 (Datatypes)
4. IETF RFC 3629: UTF-8, a transformation format of ISO 10646
5. IETF RFC 3986: Uniform Resource Identifier (URI): Generic Syntax
6. IETF RFC 2397: The "data" URL scheme
7. Semantic Versioning 2.0.0 (semver.org)
8. IETF RFC 3987: Internationalized Resource Identifiers (IRIs)

## Terms and definitions

For the purposes of this document, the following terms and definitions apply. Terms adopted from XML are as defined in [2].

### Abstract concepts

1. **DocLang instance**

   Document content (e.g. text, tables, images) expressed in DocLang markup.

2. **document component**

   A cohesive and meaningful part of document content, e.g. a table, list item with a marker, a bold piece of text, etc.

### Roles

An implementation may act in one or more of the following roles.

1. **producer**

   An implementation that creates DocLang instances.

2. **processor**

   An implementation that reads, transforms or renders DocLang instances.

3. **validator**

   A processor that checks DocLang instances against this document.

### Adopted from XML

1. **element**

   An XML element.

2. **attribute**

   An XML attribute.

   Note 1 to entry: When referring to an attribute in prose, this document uses XPath-style notation: `element@attribute` (e.g. `label@value`, `location@resolution`).

3. **tag**

   An XML tag: can be a start-tag, an end-tag, or an empty-element tag (a.k.a. self-closing tag).

## Symbols and abbreviated terms

**CDATA**
Character data

**IRI**
Internationalized resource identifier

**LLM**
Large language model

**OTSL**
Optimised table-structure language

**URI**
Uniform resource identifier

**URL**
Uniform resource locator

**UTF**
Unicode transformation format

**XML**
Extensible Markup Language

**XSD**
XML Schema Definition

## Conformance

A DocLang instance conforms to this document if it satisfies all the requirements specified in it. Schemas for checking instances (an XSD [3] schema and Schematron rules) are provided with the reference toolkit of the DocLang Project. They are aids, not a definition of conformance: in case of discrepancies, this document is authoritative.

Requirements addressed to a producer, processor or validator apply to implementations acting in that role. A producer SHOULD ensure that the instances it produces conform, for example by validating its output and rejecting or repairing non-conforming results.

### Version

A DocLang instance states the version of this document it is intended to conform to, in `MAJOR.MINOR` format, through the `version` attribute of the root `<doclang>` element.

### Omitted version

The `version` attribute is optional. If it is omitted, the version of the instance is unspecified: it is neither implied to be the version of this document nor any earlier version.

- A producer SHOULD always set `version`.
- A validator SHOULD validate an instance with an unspecified version against the latest version of this document it supports, and SHOULD warn that no version was declared.
- A validator MAY allow the user to explicitly select the version to validate against, overriding the declared one.

### Compatibility

The versions of this document follow the principles of Semantic Versioning [7] (considering X >= 1, and Y < Z):

- A DocLang instance that conforms to version `X.Y` also conforms to version `X.Z`.
- A DocLang instance that conforms to version `X.Z` need not conform to version `X.Y`.

**Example:**
- A `1.0` instance conforms to version `1.1`
- A `1.1` instance need not conform to version `1.0`

### Schema versions

A schema may additionally carry a patch version, i.e. a full Semantic Versioning string (e.g., `1.0.0`, `1.0.1`), to track schema-level changes that do not affect document compatibility.

The XSD schema constrains the `version` attribute of the root `<doclang>` element only to the `MAJOR.MINOR` format; selecting the schema that corresponds to an instance's version is the responsibility of the validator.

## Language design principles

### Property semantics

In XML, the attribute syntax allows explicitly separating an element's properties from its content.
Let's consider the following example: `<elem size="250" color="#ffeedd">foo</elem>`.
This denotes an `elem` element, including its properties (`size` and `color`) and its content (`foo`).

For an element with multiple possible property values, the attribute syntax can lead to an increased complexity of the respective possible tokenized representations.
For instance, the following could all be valid variants of an `elem` start tag: `<elem size="300" color="#aabbcc">`, `<elem size="42">`, `<elem color="#112233">`, `<elem>`.

Aiming at LLM-friendliness, in such cases, DocLang often favors an alternative representation of property semantics, namely captured as respective elements leading the content.
The example above could be represented as `<elem><size>250</size><color>#ffeedd</color>foo</elem>`. Depending on the specific properties, empty elements are used too.

This representation can reduce the number of tokens and streamline how XML is mapped to them, making it easier for language models to learn and predict.

For elements with a strictly limited set of possible property values, attributes are still used.

### Head and body areas

Documents and their core components (as implemented via [semantic elements](#semantic-elements)) can have various properties associated with them.
To separate between properties and actual content, DocLang follows a two-part scheme, both on the the component / element level and on the global document level.

#### Element head

The XML content of a semantic element begins with an *element head*, which is a sequence of dedicated elements that establish the element's properties, namely in this order:
- [`<label>`](#label) (optional)
- [`<thread>`](#thread) (optional)
- [`<xref>`](#xref) or [`<href>`](#href) (mutually exclusive, optional)
- [`<layer>`](#layer) (optional)
- optional sequence of 4 or 8 [`<location>`](#location)s, whereby values are interpreted in alternating axis order (after resolution normalization), w.r.t. the top-left corner of the page: 4 as `x_min, y_min, x_max, y_max` of an upright bounding box, 8 as the corners `x0, y0, x1, y1, x2, y2, x3, y3` of a quadrilateral, clockwise from the top-left corner of the upright content
- [`<caption>`](#caption) (optional, may be repeated)
- [`<description>`](#description) (optional)
- [`<summary>`](#summary) (optional)
- [`<custom>`](#custom) (optional)

#### Element body

The XML content after the element head is called the *element body* and contains the effective payload of the semantic element.

#### Document head

Root element [`<doclang>`](#doclang) begins with an optional *document head*, which encapsulates any global document properties in a dedicated [`<head>`](#head) element.

#### Document body

The remaining XML content after the optional document head is called the *document body* and contains the effective payload of the DocLang instance.

#### Head and body example

While the details are specified in the sections further below, this snippet shows an example of this scheme:

```xml
<doclang>
  <!-- document head: -->
  <head>
    <default_resolution width="1024" height="1024"/>
    <!-- ... -->
  </head>

  <!-- document body: -->
  <text>

    <!-- element head: -->
    <location value="60"/><location value="260"/>
    <location value="440"/><location value="270"/>

    <!-- element body: -->
    Hello world!

  </text>
  <text>
    <!-- element body: -->
    Headless paragraph
  </text>
</doclang>
```

### Content encoding and whitespace handling

As DocLang is XML, standard XML [2] encoding rules apply — for example:
- any provided XML prolog defines the encoding, otherwise UTF-8 [4] is assumed
- special characters reserved by XML, such as `<`, can be represented either by escaping with the respective XML entities (e.g. `<` becomes `&lt;`) or by using CDATA section syntax (e.g. raw text `<foo>` can be represented as `<![CDATA[<foo>]]>`.)

In this section, *whitespace* means any of the following characters:
- space (U+0020)
- tab (U+0009)
- carriage return (U+000D)
- line feed (U+000A)

The rules below do not apply to attribute values, which are subject to XML attribute-value normalization.

[`<content>`](#content) preserves whitespace: its content shall be interpreted literally.

A *text block* is defined as any of the following:
- the body of an element in which raw text is allowed directly (raw text content type "Allowed" in [Annex A](#annex-a-normative-reference)), unless that element is part of another text block (e.g. `<bold>` within `<text>`);
- the body of a virtual [`<text>`](#text).

When reading a text block, XML comments and processing instructions within it, as well as the [element heads](#element-head) of the elements within it, are disregarded, as if they were removed. The elements of such element heads are read separately: e.g. a `<caption>` forms a text block of its own, to which the same rules apply.

A consumer shall interpret whitespace outside `<content>` as follows:

1. Whitespace outside text blocks shall be ignored.
2. Whitespace at the start and at the end of a text block shall be ignored.
3. Any other sequence of consecutive whitespace, taken as a whole, shall be interpreted as a single space. Whitespace separated only by start-tags and end-tags of elements within the text block that allow raw text (e.g. formatting elements) counts as consecutive; whitespace within a `<content>` element does not count together with whitespace outside it.
4. When a sequence of whitespace spans several elements, the space shall be attributed to the element that contains the first character of the sequence.

To retain whitespace that these rules would collapse or ignore, such as runs of spaces or line breaks, a producer shall use `<content>`. A producer should use `<content>` only where these rules would otherwise change the intended reading. Conversely, a producer can insert a line break and indentation wherever a single space is intended, for example to improve readability.

Example:

```xml
<text>
  Water (H<subscript>2</subscript>O) is <bold>clear </bold>
  <italic> and odorless</italic>.
  This keeps <content>two  spaces</content> as written.
</text>
```

This reads as `Water (H₂O) is clear and odorless. This keeps two  spaces as written.`, with:

| Part | Reason |
| --- | --- |
| no space before `Water`, none after `written.` | rule 2 (start and end of the text block) |
| `H₂O` stays tight | no whitespace in the source, so none in the reading |
| one space between `clear` and `and`, which is bold | rules 3 and 4: one sequence across the tags; its first character is in `<bold>` |
| one space between `odorless.` and `This` | rule 3: the line break and indentation read as a single space |
| `two  spaces` keeps both spaces | `<content>` is literal |

### IRI references

The `uri` attribute of [`<href>`](#href) and [`<src>`](#src) is an IRI reference [8]: either an absolute IRI (e.g. `https://example.com/image.jpg` or a `data:` URI [6]) or a relative reference (e.g. `assets/chart.svg`). Relative references resolve against the location of the DocLang instance itself, as defined in [5], section 5.

Producers MUST emit valid IRI references, percent-encoding characters not allowed in them (e.g. `my chart.png` → `my%20chart.png`). If a value cannot be made valid without changing its meaning, producers SHOULD omit the `<href>` or `<src>` element. Consumers SHOULD tolerate invalid values.

Note: The schema type `xs:anyURI` does not enforce this syntax.

For security considerations, see [Annex E](#annex-e-informative-security-considerations).

### Subclasses

For core document components like `<picture>` or `<code>`, a subclass may be indicated via the [`<label>`](#label) element. DocLang provides some recommended value domains (see [Recommendations](#annex-c-informative-recommendations)), but for extensibility purposes, the label value is not to be validated.
Additionally, some elements, e.g. `<picture>`, may include a `class` attribute for providing an intermediate classification level typically associated with specific semantics and structural implications.

In the example further below:
- `class="chart"` means the picture is semantically considered a chart and is therefore associated with special structuring rules (in the case of a chart, it can namely contain structured chart data in OTSL format)
- the label value is conveying the specific chart subclass for further classification purposes

```xml
<doclang>
  <picture class="chart">
    <label value="bar_chart"/>
    <tabular><!-- structured chart data ... --></tabular>
  </picture>
</doclang>
```

## Language specification

DocLang markup is encoded as XML. Recommended file extension: **`.dclg`**.

The individual DocLang elements and attributes, as well as DocLang's contextual rules are specified in [Annex A](#annex-a-normative-reference).

The DocLang archive format is specified in [Annex B](#annex-b-normative-doclang-archive-format).

For recommendations, see [Annex C](#annex-c-informative-recommendations).

For planned extensions, see [Annex D](#annex-d-informative-future-extensions).

For security considerations, see [Annex E](#annex-e-informative-security-considerations).

A reference toolkit for DocLang is provided by the [DocLang Project](https://github.com/doclang-project).

## Usage examples

### Simple document structure

In the simplest document example, document elements are in a flat list,

```xml
<doclang>
  <heading>Research Paper Title</heading>
  <heading level="2">Abstract</heading>
  <text>This paper presents...</text>
  <heading level="2">Introduction</heading>
  <text>In recent years...</text>
  <heading level="3">Background</heading>
  <text>Previous work has shown...</text>
</doclang>
```

In case of page-layout information, the coordinates are provided at the semantic element level.

```xml
<doclang>
  <heading>
    <location value="10"/><location value="20"/><location value="30"/><location value="40"/>
    Research Paper Title
  </heading>

  <heading level="2">
    <location value="10"/><location value="20"/><location value="30"/><location value="40"/>
    Abstract
  </heading>
  <text>
    <location value="10"/><location value="20"/><location value="30"/><location value="40"/>
    This paper presents...
  </text>

  <heading level="2">Introduction</heading>
  <text>In recent years...</text>

  <heading level="3">Background</heading>
  <text>Previous work has shown...</text>
</doclang>
```

### Pictures

Pictures are captured with the `<picture>` element and may be specialized via the `class` attribute, as detailed
in the [reference](#picture). The picture data can be provided via the [`<src>`](#src) element as an IRI reference (see [IRI references](#iri-references)), capturing the image either by linking to it (e.g. an `https` URL) or as base64-encoded data (a `data:` URI [6]).

Picture by URL:

```xml
<picture>
  <src uri="https://example.com/image.jpg"/>
</picture>
```

Picture by base64-encoded data:

```xml
<picture>
  <src uri="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAEAAAABACAIAAAAlC+aJAAAAIklEQVR4nO3BAQ0AAADCoPdPbQ8HFAAAAAAAAAAAAAAA8G4wQAABiwCo9wAAAABJRU5ErkJggg=="/>
</picture>
```

Bar chart using [recommended label](#annex-c-informative-recommendations) and [`<tabular>`](#tabular) for capturing structured chart data:

```xml
<picture class="chart">
  <label value="bar_chart"/>
  <src uri="chart.svg"/>
  <tabular>
    <ched/>Category<ched/>Value<nl/>
    <fcel/>A<fcel/>10<nl/>
    <fcel/>B<fcel/>20<nl/>
  </tabular>
</picture>
```

Picture with document [caption](#caption), [description](#description), and [summary](#summary):

```xml
<picture>
  <caption>FIG. 2. System architecture</caption>
  <description>
    A block diagram with a browser client, an application server, and a database.
    Arrows show HTTP requests from client to server and SQL queries from server to database.
  </description>
  <summary>The system uses a three-tier architecture.</summary>
  <src uri="fig2.png"/>
</picture>
```

### Code snippets

Code content is captured with `<code>`, either as a standalone block or inlined within a semantic element. For language classification, use a [`<label>`](#label) in the element head (see [Recommendations](#annex-c-informative-recommendations)).

Whitespace can be retained by `<content>` and XML escape characters can be addressed using CDATA.

Inline code:

```xml
<text>
  Check your version with <code>python --version</code>.
  We can even have <code><bold>formatted code</bold></code>.
</text>
```

Code block with language classification and whitespace preservation:

```xml
<code>
  <label value="Python"/>
  <content>def add(a, b):
    return a + b

if __name__ == "__main__":
    print(add(2, 3))</content>
</code>
```

Grouped code with caption and coordinates:

```xml
<code>
  <label value="JavaScript"/>
  <location value="10"/><location value="80"/><location value="400"/><location value="300"/>
  <caption>
    <location value="10"/><location value="20"/><location value="400"/><location value="60"/>
    Listing 1: Minimal HTTP server
  </caption>
  <content><![CDATA[// Minimal Node.js server
import http from 'node:http';
const server = http.createServer((req, res) => {
  res.end('OK');
});
server.listen(3000);]]></content>
</code>
```

Long code blocks can be split across pages using continuation elements; keep `<label>` in the first fragment.

```xml
<code>
  <label value="Shell"/>
  <thread thread_id="42"/>
  <content># Part 1
seq 1 5 | while read n; do echo $n; done</content>
</code>
<page_footer>Foo</page_footer>
<page_break/>
<code>
  <thread thread_id="42"/>
  <content>echo "done"</content>
</code>
```

### Math and equations

All math is authored as LaTeX inside `<formula>`, whether in standalone blocks or inlined within a semantic element (similar to code).

For recommendations on representing math next to scripts and symbols, see [Representing scripts, symbols and math](#representing-scripts-symbols-and-math).

Inline formula:

```xml
<text>
  The famous relation <formula>E = mc^2</formula> connects mass and energy.
  For small <formula>x</formula>, <formula>\sin x \approx x - x^3/3!</formula> holds.
  The binomial: <formula>(a+b)^n = \sum_{k=0}^n \binom{n}{k} a^{n-k} b^k</formula>.
</text>
```

Block Formula:

```xml
<formula>
  \int_{-\infty}^{\infty} e^{-x^2}\,dx = \sqrt{\pi}
</formula>
```

Formula with caption and coordinates:

```xml
<formula>
  <location value="10"/><location value="80"/><location value="400"/><location value="150"/>
  <caption>
    <location value="10"/><location value="20"/><location value="400"/><location value="60"/>
    Equation for the normal distribution
  </caption>
  f(x) = \frac{1}{\sigma\sqrt{2\pi}}\,\exp\!\left(-\frac{(x-\mu)^2}{2\sigma^2}\right)
</formula>
```

Multi-line LaTeX in a single formula:

```xml
<formula>
  <content><![CDATA[\begin{align}
  \nabla\cdot\mathbf{E} &= \frac{\rho}{\varepsilon_0} \\
  \nabla\cdot\mathbf{B} &= 0
\end{align}]]></content>
</formula>
```

Cross-page block formula with continuation:

```xml
<formula>
  <thread thread_id="42"/>
  <content>\begin{equation}
  \mathbf{F}(t) = \int_0^t e^{A(t-\tau)}\,\mathbf{b}(\tau)\,d\tau
\end{equation}</content>
</formula>
<page_footer>Foo</page_footer>
<page_break/>
<formula>
  <thread thread_id="42"/>
  <content>% Optional tail content if the printed equation spans pages</content>
</formula>
```

Note: All math content is LaTeX; omit `$...$` or `\[...\]` delimiters since the tag conveys math context.

### Lists

A list can contain as list items any semantic element sequence.
List items are namely introduced by `<ldiv>` elements, whereby an `<ldiv>` may optionally contain a marker.
This means that a non-empty `<list>` element body must begin with an `<ldiv>`.

To promote token efficiency within the repetitive context of a list, a list item (the content between two sibling `<ldiv>`s or until `</list>`) may also be a virtual [`<text>`](#text), i.e. unwrapped text content.

Basic list with virtual `<text>`

```xml
<list>
  <ldiv/>First item
  <ldiv/>Second item
  <ldiv/>Third item
</list>
```

Unordered list with optional markers

```xml
<list>
  <ldiv><marker>•</marker></ldiv>
  <text>First item with <bold>bold</bold> text</text>
  <ldiv>
    <!-- Marker with its own coordinates -->
    <marker>
      <location value="50"/><location value="110"/><location value="60"/><location value="120"/>
      •
    </marker>
  </ldiv>
  <text>Second item</text>
</list>
```

Ordered list; markers are optional and can hold the printed numbering

```xml
<list class="ordered">
  <ldiv><marker>1.</marker></ldiv>
  <text>Install dependencies</text>
  <ldiv><marker>2.</marker></ldiv>
  <text>Run tests</text>
  <ldiv/>
  <!-- No marker provided -->
  <text>Ship release</text>
</list>
```

Checkbox items with selection state; markers optional

```xml
<list>
  <ldiv><marker><checkbox class="selected"/></marker></ldiv>
  <text>Completed task</text>
  <ldiv><marker><checkbox class="unselected"/></marker></ldiv>
  <text>Pending task</text>
</list>
```

Nested lists (mixing ordered and unordered)

```xml
<list class="ordered">
  <ldiv><marker>1.</marker></ldiv>
  <text>Setup project</text>
  <list>
    <ldiv><marker>•</marker></ldiv>
    <text>Create virtual environment</text>
    <ldiv><marker>•</marker></ldiv>
    <text>Configure linter</text>
  </list>
  <ldiv><marker>2.</marker></ldiv>
  <text>Implement features</text>
</list>
```

Page breaks and continuation

Lists can span multiple pages. Use `<thread thread_id="..."/>` to indicate continuation. You may thread the whole list and, if a particular component, e.g. a `text` is broken, also thread the component itself.

List split across pages

```xml
<list class="ordered">
  <thread thread_id="1"/>
  <ldiv><marker>1.</marker></ldiv>
  <text>First item</text>
  <ldiv><marker>2.</marker></ldiv>
  <text>Second item</text>
</list>
<page_break/>
<list class="ordered">
  <thread thread_id="1"/>
  <ldiv><marker>3.</marker></ldiv>
  <text>Third item</text>
</list>
```

Single list-item broken by a page break

```xml
<list>
  <thread thread_id="2"/>
  <ldiv><marker>•</marker></ldiv>
  <text>
    <thread thread_id="3"/>
    This item starts on page 1 and continues
  </text>
</list>
<page_break/>
<list>
  <thread thread_id="2"/>
  <ldiv/>
  <text>
    <thread thread_id="3"/>
    on page 2 until it ends.
  </text>
</list>
```

Notes

- `<marker>` is optional. Include it when the printed glyph/number is visible.
- `<marker>` may begin with an [element head](#element-head) (e.g. [`<location>`](#location) coordinates to pinpoint bullet/number placement) before the visible glyph or [`<checkbox>`](#checkbox).
- Like a [`<text>`](#text), a `<marker>` may also hold semantic elements, e.g. a [`<picture>`](#picture) for an image bullet.
- Lists can nest as shown above.
- When broken across pages, close items before the `page_break`, then re-open and continue with matching `thread` ids after the break.

### Tables

A table is defined by a `<table>` element, that contains cells, as delimited by the respective OTSL [1] structural elements (e.g., `<fcel/>`, `<ched/>`).
This means that a non-empty `<table>` element body must begin with such an OTSL structural element.

Similarly to lists above, while a cell can naturally contain any semantic element sequence, it may also be a virtual [`<text>`](#text), i.e. unwrapped text content.

Basic table with virtual `<text>`:

```xml
<table>
  <ched/>Method<ched/>Accuracy<nl/>
  <fcel/>Baseline<fcel/>0.8<nl/>
  <fcel/>Proposed<fcel/>0.92<nl/>
</table>
```

Example with table location and semantic elements:

```xml
<table>
  <location value="40"/><location value="130"/><location value="400"/><location value="320"/>
  <ched/>Method<ched/>Accuracy<nl/>
  <fcel/>Baseline<fcel/>0.85<nl/>
  <fcel/>Proposed<fcel/>0.92<nl/>
</table>
```

Example with caption:

```xml
<table>
  <location value="40"/><location value="130"/><location value="400"/><location value="320"/>
  <caption>
    <location value="40"/><location value="80"/><location value="400"/><location value="110"/>
    Table 1: Experimental Results
  </caption>
  <ched/>Method<ched/>Accuracy<nl/>
  <fcel/>Baseline<fcel/>0.85<nl/>
  <fcel/>Proposed<fcel/>0.92<nl/>
</table>
```

Immediately after a cell-creating element (e.g., `<fcel/>`, `<ched/>`), place the cell’s content, which may include any [semantic element](#semantic-elements), such as `text`, `list`, even nested `table` or `picture` elements.

```xml
<table>
  <location value="40"/><location value="200"/><location value="400"/><location value="400"/>
  <caption>
    <location value="40"/><location value="140"/><location value="400"/><location value="180"/>
    Table 3: Rich Cells
  </caption>
  <ched/><text>Description</text><ched/><text>Details</text><nl/>
  <fcel/>
  <text>Pipeline steps</text>
  <fcel/>
  <list>
    <ldiv/>
    Ingest
    <ldiv/>
    Process
    <ldiv/>
    Export
  </list>
  <nl/>
  <fcel/>
  <text>Nested table</text>
  <fcel/>
  <table>
    <caption>Inner table</caption>
    <ched/>
    <text>Key</text>
    <ched/>
    <text>Value</text>
    <nl/>
    <fcel/>
    <text>A</text>
    <fcel/>
    <text>1</text>
    <nl/>
    <fcel/>
    <text>B</text>
    <fcel/>
    <text>2</text>
    <nl/>
  </table>
  <nl/>
  <fcel/>
  <text>Image</text>
  <fcel/>
  <picture>
    <caption>Example image inside a cell</caption>
    <src uri="assets/img/sample.png"/>
  </picture>
  <nl/>
</table>
```

Notes:

- OTSL follows the rectangular rule; ensure each row has the same number of structural elements up to `<nl/>`.
- A cell can include any valid DocLang semantic element sequence.


### Fields

Fields provide a flexible structure for representing key-value data and structured content. The field elements allow for more flexible document structures where keys and values may be separated by other content or organized in complex layouts.

| element | Description |
|-------|-------------|
| `<field_region>` | Field region container; can contain `field_item` elements as descendants |
| `<field_item>` | Field item container; may contain 0-1 `key` and 0-many `value` elements as descendants |
| `<field_heading>` | Field heading within a field region; has an optional attribute `level` |
| `<key>` | Key of the field item: can be a descendant of `field_item` |
| `<value>` | Value of the field item: can be a descendant of `field_item`; optional `class` attribute with values `read_only` (default) or `fillable` |
| `<hint>` | Hint for a fillable value field; recommended to be used within the context of a `field_item`; can describe a format, example, or additional description |

Note that all of the above are [semantic elements](#semantic-elements) and can therefore contain their own element head,
including e.g. their own bounding box location information.

#### Field structure rules

- Any `field_heading` or `field_item` must be a descendant of a `field_region` (not necessarily a direct child)
- Any `key` or `value` element must be a descendant of a `field_item` (not necessarily a direct child)
  — More precisely, 0 or 1 `key` element and 0 or more `value` elements are allowed within a single `field_item`
    - For a given `field_item`, the 0..1 `key` constraint applies to its own descendant scope, excluding descendants that belong to nested `field_item` elements
  - This way, the `field_item` can serve for associating the `values` with a `key`
- The `value` element has an optional `class` attribute:
  - `class="read_only"` (default): Indicates a pre-filled, non-editable value
  - `class="fillable"`: Indicates an empty or editable field that can be filled in
- The `hint` element is recommended to be used within a `field_item` context to provide guidance for relevant field elements, such as fillable values.
- All field elements are [semantic elements](#semantic-elements) and can therefore contain their own element head, including e.g. their own bounding box location information.

#### Field region examples

Basic field region with simple key-value pairs:

```xml
<field_region>
  <field_item>
    <key>Name:</key>
    <value>John Smith</value>
  </field_item>
  <field_item>
    <key>Date of Birth:</key>
    <value>1985-03-15</value>
  </field_item>
  <field_item>
    <key>Address:</key>
    <value>123 Main Street, Anytown, USA</value>
  </field_item>
</field_region>
```

Field region with headings and complex layout:

```xml
<field_region>
  <field_heading>Personal Information</field_heading>

  <field_item>
    <text><key>Full Name:</key></text>
    <text><value>Jane Doe</value></text>
  </field_item>

  <field_item>
    <text><key>Email:</key></text>
    <text><value>jane.doe@example.com</value></text>
  </field_item>

  <field_heading level="2">Employment Details</field_heading>

  <field_item>
    <text><key>Company:</key></text>
    <text><value>Acme Corporation</value></text>
  </field_item>

  <field_item>
    <text><key>Position:</key></text>
    <text><value>Senior Engineer</value></text>
  </field_item>
</field_region>
```

Field item with multiple values:

```xml
<field_region>
  <field_item>
    <key>Phone Numbers:</key>
    <value>+1-555-0100 (Home)</value>
    <value>+1-555-0101 (Work)</value>
    <value>+1-555-0102 (Mobile)</value>
  </field_item>
</field_region>
```

Field item without a key (value-only):

```xml
<field_region>
  <field_heading>Additional Notes</field_heading>
  <field_item>
    <value>This is a standalone value without an explicit key.</value>
    <value>Multiple values can be provided.</value>
  </field_item>
</field_region>
```

Fillable fields with hints:

```xml
<field_region>
  <field_heading>Application Form</field_heading>

  <field_item>
    <key>Full Name:</key>
    <value class="fillable"></value>
    <hint>Enter your first and last name</hint>
  </field_item>

  <field_item>
    <key>Date of Birth:</key>
    <value class="fillable"></value>
    <hint>Format: YYYY-MM-DD</hint>
  </field_item>

  <field_item>
    <key>Email Address:</key>
    <value class="fillable"></value>
    <hint>example@domain.com</hint>
  </field_item>

  <field_item>
    <key>Status:</key>
    <value class="read_only">Pending Review</value>
  </field_item>
</field_region>
```

Field region with mixed content:

```xml
<field_region>
  <location value="50"/><location value="100"/>
  <location value="500"/><location value="400"/>

  <field_heading>Product Specifications</field_heading>

  <text>The following specifications apply to Model XYZ-2000:</text>

  <field_item>
    <key>Dimensions:</key>
    <value>10cm × 15cm × 5cm</value>
  </field_item>

  <field_item>
    <key>Weight:</key>
    <value>250g</value>
  </field_item>

  <picture>
    <caption>Product diagram showing key components</caption>
    <src uri="assets/product-diagram.png"/>
  </picture>

  <field_item>
    <key>Materials:</key>
    <list>
      <ldiv><marker>•</marker></ldiv>
      <text><value>Aluminum alloy frame</value></text>
      <ldiv><marker>•</marker></ldiv>
      <text><value>Tempered glass display</value></text>
      <ldiv><marker>•</marker></ldiv>
      <text><value>Silicone rubber grips</value></text>
    </list>
  </field_item>
</field_region>
```

<details>
  <summary>Simple key-values</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_00.png)

  ```xml
  <field_region>
      <field_item>
          <key>Firma:</key>
          <value>Holcim ... GmbH</value>
      </field_item>
      <field_item>
          <key>Datum:</key>
        <value>23.08.2019</value>
      </field_item>
      <!--...-->
      <field_item>
          <key>Petrograph. Typ:</key>
          <value>Quartiarer Sand + Kies</value>
      </field_item>
  </field_region>
  ```

</details>

<details>
  <summary>Nesting forms and using form headings</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_01.png)

  ```xml
  <field_region>
    <field_heading>
        <marker>14.</marker>
        Transport Information
    </field_heading>
    <field_region>
        <field_heading>
            Land transport ... (Germany)
        </field_heading>
        <field_item>
            <key>GGVS/GGVE class:</key>
            <value>8</value>
        </field_item>
        <field_item>
            <key>ADR/RID class:</key>
            <value>8</value>
        </field_item>
        <!--...-->
    </field_region>
    <field_item>
        <key>River transport ADN/ADNR</key>
        <value>not examined</value>
    </field_item>
    <field_region>
        <field_heading>
            Sea transport IMDG
        </field_heading>
        <!--...-->
    </field_region>
    <!--...-->
    <text>
        The transport ... considered.
    </text>
    <text>
        THESE TRANSPORT ... PACK!
    </text>
  </field_region>
  ```

</details>

<details>
  <summary>Fillable form</summary>

  <!-- blank line after <summary> is important -->

  <table><tr><td>

  ```xml
  <field_region>
      <field_item>
          <key>Description</key>
          <value>A.A. Cat</value>
      </field_item>
      <field_item>
          <key>Quant.</key>
          <value></value>
      </field_item>
      <field_item>
          <key>Un</key>
          <value></value>
      </field_item>
      <field_item>
          <key>Measure</key>
          <value></value>
      </field_item>
      <field_item>
          <key>Price (in currency)</key>
          <value></value>
      </field_item>
      <field_item>
          <key>Un</key>
          <value></value>
      </field_item>
      <field_item>
          <key>Total</key>
          <value></value>
      </field_item>
      <text></text>
      <field_region>
          <field_item>
              <key>Delivery Cost</key>
              <value></value>
          </field_item>
          <field_item>
              <key>Maintenance</key>
              <value></value>
          </field_item>
          <!--...-->
      </field_region>
      <field_region>
          <field_item>
              <key>Date and time of delivery:</key>
              <value></value>
          </field_item>
          <!--...-->
          <field_item>
              <key>Guarantee</key>
              <value></value>
          </field_item>
          <text>
              Delivery Suppl...Finance Department
          </text>
      </field_region>
      <!--...-->
  </field_region>
  ```

  </td><td style="vertical-align: top;">

  ![Form Example](examples/form/form_02.png)

  </td></tr></table>
</details>

<details>
  <summary>Use of form headings</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_03.png)

  ```xml
  <field_region>
    <field_heading>Information about you</field_heading>
    <field_item>
        <key>
            \*Family Name (Last Name)
        </key>
        <value>staar</value>
    </field_item>
    <field_item>
        <key>\*Given Name (First Name)</key>
        <value>peter</value>
    </field_item>
    <field_item>
        <key>\*Middle Name (if applicable)</key>
        <value>WJ</value>
    </field_item>
    <field_item>
        <key>I am in the United States as a:</key>
        <text><checkbox class="unselected"/> Visitor</text>
        <text><checkbox class="unselected"/> Student</text>
        <text><checkbox class="unselected"/> Permanent Resident</text>
        <text><checkbox class="unselected"/> Other (Specify)</text>
        <value></value>
    </field_item>
    <field_item>
        <key>Country of Citizenship</key>
        <value></value>
    </field_item>
    <field_item>
        <key>\*Date of Birth</key>
        <value></value>
    </field_item>
    <field_item>
        <key>Alien Registration Number (A-Number) (if any)</key>
        <value>A-</value>
    </field_item>
    <field_heading>Information About Your Address</field_heading>
    <text>\*Present Physical Address ()No Po Boxes</text>
    <field_item>
        <key>\*Street ... Name</key>
        <value></value>
    </field_item>
    <field_item>
        <key>Apt.</key>
        <checkbox class="unselected"/>
    </field_item>
    <field_item>
        <key>Ste.</key>
        <checkbox class="unselected"/>
    </field_item>
    <!--...-->

  </field_region>
  ```

</details>

<details>
  <summary>High density form</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_07.png)

  ```xml
  <field_region>
      <field_heading>M31</field_heading>
      <field_heading level="2">REDDITI DI CAPITALE SOGGETTI AD IMPOSIZIONE SOSTITUTIVA</field_heading>
      <field_item>
        <marker>1</marker>
          <key>Tipo</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>Codice Stato estero</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>3</marker>
          <key>Ammontare reddito</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>4</marker>
          <key>Aliquota %</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>5</marker>
          <key>Credito IVCA</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>6</marker>
          <key>Proventi particolari</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>7</marker>
          <key>Opzione tassazione ordinaria</key>
          <value></value>
      </field_item>
      <field_heading>M32</field_heading>
      <field_heading level="2">PROVENTI DELLE OBBLIGAZIONI NON ASSOGGETTATI A IMPOSTA SOSTITUTIVA</field_heading>
      <field_item>
          <marker>1</marker>
          <key>Ammontare reddito</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>Aliquota %</key>
          <value></value>
      </field_item>
      <field_heading>M33</field_heading>
      <field_heading level="2">PROVENTI DERIVANTI DA DEPOSITI IN GARANZIA</field_heading>
      <field_item>
          <marker>1</marker>
          <key>Ammontare reddito</key>
          <value>,00</value>
      </field_item>
      <!--...-->
  </field_region>
  ```

</details>

<details>
  <summary>Classical duality between tables and explicit key-values</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_06.png)

  ```xml
  <field_region>
      <field_item>
          <key>Adjusted CVSS v3.1 Score</key>
          <value>10.0</value>
      </field_item>
      <field_item>
          <key>Vector</key>
          <value>AV:N/AC:L/PR:N/UI:N/S:U/C:N/I:L/A:H</value>
      </field_item>
      <field_item>
          <key>Likelihood</key>
          <value>Very High</value>
      </field_item>
      <field_item>
          <key>Impact</key>
          <value>Catastrophic</value>
      </field_item>
      <field_heading>
        Affected Systems
      </field_heading>
      <table>
      <ched/><text>IP Address</text><ched/><text>Port</text><ched/><text>Service</text><ched/><text>Version</text><nl/>
      <fcel/><text>10.0.0.101</text><fcel/><text>80/tcp, 8088/tcp</text><fcel/><text>Werkzeug</text><fcel/><text>3.0.1</text><nl/>
      <fcel/><text>10.0.0.102</text><fcel/><text>80/tcp, 8088/tcp</text><fcel/><text>Werkzeug</text><fcel/><text>3.0.1</text><nl/>
      <fcel/><text>10.0.0.103</text><fcel/><text>80/tcp, 8088/tcp</text><fcel/><text>Werkzeug</text><fcel/><text>3.0.1</text><nl/>
      </table>
  </field_region>
  ```

</details>

<details>
  <summary>Values without Keys</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_08.png)

  ```xml
  <heading>QUADRO W - Investimenti e...</heading>
  <heading level="2">SEZIONE I - DATI RELATIVI...</heading>
  <field_region>
      <field_heading>W1</field_heading>
      <field_item>
          <marker>1</marker>
          <key>CODICE TITOLO POSSESSO</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>TIPO CONTRIBUENTE - IVAFE</key>
          <value></value>
      </field_item>
      <!--...-->
      <field_heading>W2</field_heading>
      <field_item>
          <marker>1</marker>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <value></value>
      </field_item>
      <field_item>
          <marker>3</marker>
          <value></value>
      </field_item>
      <!--...-->
  </field_region>
  ```

</details>

<details>
  <summary>Another complex form deconstructed into field items</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_09.png)

  <table><tr><td>

  ```xml
  <heading>QUADRO C - Redditi di lavoro...</heading>
  <field_region>
      <field_heading>SEZIONE I - RE...</field_heading>
      <field_item>
          <key>Casi particolari</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_item>
        <key>Codice Stato estero</key>
        <value></value>
      </field_item>
      <field_heading level="2">C1</field_heading>
      <field_item>
          <marker>1</marker>
          <key>TIPO</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>INDETERMINATO/DETERMINATO</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_item>
          <marker>3</marker>
          <key>REDDITO (punti 1,2,3 CU 2025)</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>4</marker>
          <key>ALTRI DATI</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_heading level="2">C2</field_heading>
      <field_item>
          <marker>1</marker>
          <key>TIPO</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>INDETERMINATO/DETERMINATO</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_item>
          <marker>3</marker>
          <key>REDDITO (punti 1,2,3 CU 2025)</key>
          <value>,00</value>
      </field_item>
      <!--...-->
  ```

  </td><td style="vertical-align: top;">

  ```xml
      <!--...-->
      <field_item>
          <marker>4</marker>
          <key>ALTRI DATI</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_heading level="2">C3</field_heading>
      <field_item>
          <marker>1</marker>
          <key>TIPO</key>
          <value></value>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>INDETERMINATO/DETERMINATO</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_item>
          <marker>3</marker>
          <key>REDDITO (punti 1,2,3 CU 2025)</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>4</marker>
          <key>ALTRI DATI</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_heading level="2">C4</field_heading>
      <field_heading level="3">SOMME PER PREMI...
      </field_heading>
      <field_item>
          <marker>1</marker>
          <key>TIPOLOGIA LIMITE</key>
          <checkbox class="unselected"/>
      </field_item>
      <field_item>
          <marker>2</marker>
          <key>SOMME A TASSAZIONE ORDINARIA</key>
          <value>,00</value>
      </field_item>
      <field_item>
          <marker>3</marker>
          <key>SOMME A IMPOSTA SOSTITUTIVA</key>
          <value>,00</value>
      </field_item>
      <!--...-->
  </field_region>
  ```

  </td></tr></table>
</details>

<details>
  <summary>Middle section of a form with A and B choices</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_19_water_damage.png)

  ```xml
  <field_region>
      <field_heading>COCHER LES CASES CONCERNEES</field_heading>
      <field_item>
          <key>La cause du sinistre se situe-t-elle chez vous ?</key>
          <text><checkbox class="unselected"/><marker>A</marker> oui</text>
          <text><checkbox class="unselected"/><marker>A</marker> non</text>
          <text><checkbox class="unselected"/><marker>B</marker> oui</text>
          <text><checkbox class="unselected"/><marker>B</marker> non</text>
      </field_item>
      <field_item>
          <key>Êtes-vous assuré en dégâts des eaux ?</key>
          <text><checkbox class="unselected"/><marker>A</marker> oui</text>
          <text><checkbox class="unselected"/><marker>A</marker> non</text>
          <text><checkbox class="unselected"/><marker>B</marker> oui</text>
          <text><checkbox class="unselected"/><marker>B</marker> non</text>
      </field_item>
      <field_item>
          <key>Si vous êtes occupant et que vous allez déménager avez-vous donné ou reçu congé ?</key>
          <text><checkbox class="unselected"/><marker>A</marker> avant le sinistre</text>
          <text><checkbox class="unselected"/><marker>A</marker> après le sinistre</text>
          <text><checkbox class="unselected"/><marker>B</marker> avant le sinistre</text>
          <text><checkbox class="unselected"/><marker>B</marker> après le sinistre</text>
      </field_item>
      <field_heading>NATURE DES DOMMAGES peinture et/ou papier peint</field_heading>
      <field_item>
          <key>revêtements (sol, mur, plafond)</key>
          <text><checkbox class="unselected"/><marker>A</marker> collés</text>
          <text><checkbox class="unselected"/><marker>A</marker> agrafés ou cloués</text>
          <text><checkbox class="unselected"/><marker>B</marker> collés</text>
          <text><checkbox class="unselected"/><marker>B</marker> agrafés ou cloués</text>
      </field_item>
      <field_item>
          <key>Ces aménagements ont-ils été exécutés à vos frais ?</key>
          <text><checkbox class="unselected"/><marker>A</marker> oui</text>
          <text><checkbox class="unselected"/><marker>A</marker> non</text>
          <text><checkbox class="unselected"/><marker>B</marker> oui</text>
          <text><checkbox class="unselected"/><marker>B</marker> non</text>
      </field_item>
      <field_item>
          <key>Autres dommages immobiliers (carrelage, parquet, plâtrerie...)</key>
          <text><checkbox class="unselected"/><marker>A</marker></text>
          <text><checkbox class="unselected"/><marker>B</marker></text>
      </field_item>
      <field_item>
          <key>Objets mobiliers</key>
          <text><checkbox class="unselected"/><marker>A</marker></text>
          <text><checkbox class="unselected"/><marker>B</marker></text>
      </field_item>
      <field_item>
          <key>Matériels ou marchandises</key>
          <text><checkbox class="unselected"/><marker>A</marker></text>
          <text><checkbox class="unselected"/><marker>B</marker></text>
      </field_item>
      <field_item>
          <key>Autres dommages</key>
          <value><marker>A</marker><hint>(à préciser)</hint></value>
          <value><marker>B</marker><hint>(à préciser)</hint></value>
      </field_item>
  </field_region>
  ```

</details>

<details>
  <summary>Tabular form with strong 2D value relationship</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_17_tabular_form_with_many_elements.png)

  ```xml
  <field_region>
    <table>
    <srow/><text>Beiträge zur Altersvorsorge</text>                                       <srow/>                                                           <srow/><text>52</text>                  <ecel/><nl/>
    <ecel/>                                                                               <ched/><text>Steuerpflichtige Person / Ehemann / Person A</text>  <ched/><text>Ehefrau / Person B</text>  <ecel/><nl/>
    <fcel/><text>Arbeitnehmeranteil laut Nr. 23 a / b der Lohnsteuerbescheinigung</text>  <fcel/><text>*FORM1*,-</text>                                     <fcel/><text>*FORM2*,-</text>           <fcel/><text>e</text><nl/>
    <fcel/><text>Beiträge zur landwirtschaftlichen Alterskasse; zu berufsständ...</text>  <fcel/><text>*FORM3*,-</text>                                     <fcel/><text>*FORM4*,-</text>           <ecel/><nl/>
    <fcel/><text>Beiträge zu gesetzlichen Rentenversicherungen...</text>                  <fcel/><text>*FORM5*,-</text>                                     <fcel/><text>*FORM6*,-</text>           <ecel/><nl/>
    <fcel/><text>Erstattete Beiträge und / oder steuerfreie Zuschüsse zu den...</text>    <fcel/><text>*FORM7*,-</text>                                     <fcel/><text>*FORM8*,-</text>           <fcel/><text>e</text><nl/>
    <!--...-->
    </table>
  </field_region>
  <!--...-->
  ```

  *FORMS referred above:
  *FORM1*: <field_item><key>300</key><value></value><hint>EUR</hint></field_item>
  *FORM2*: <field_item><key>400</key><value></value><hint>EUR</hint></field_item>
  *FORM4*: <field_item><key>401</key><value></value></field_item>
  *FORM5*: <field_item><key>302</key><value></value></field_item>
  *FORM3*: <field_item><key>301</key><value></value></field_item>
  *FORM6*: <field_item><key>402</key><value></value></field_item>
  *FORM7*: <field_item><key>309</key><value></value></field_item>
  *FORM8*: <field_item><key>409</key><value></value></field_item>

</details>

<details>
  <summary>Mix table and form elements</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_15_large_key.png)

  ```xml
  <!--...-->
  <heading>Part III</heading>
  <text>Figure Your Credit</text>
  <text>10</text>
  <table>
    <ched/><text>If you checked (in Part l):</text><ched/><text>Enter</text><nl/>
    <fcel/><text>Box 1, 2, 4, or 7</text><fcel/><text>$5,000</text><nl/>
    <fcel/><text>Box 3, 5, or 6</text><fcel/><text>$7,500</text><nl/>
    <fcel/><text>Box 8 or 9</text><fcel/><text>$3,750</text><nl/>
  </table>
  <field_region><field_item><key>10</key><value></value></field_item></field_region>
  <text>11 If you checked (in Part I):</text>
  <list>
      <ldiv/>
      <text>Box 6, add $5,000 to the taxable...</text>
      <ldiv/>
      <text>Box 2, 4, or 9, enter your taxable...</text>
      <ldiv/>
      <text>BBox 5, add your taxable disabilit...</text>
  </list>
  <field_region><field_item><key>11</key><value>.</value></field_item></field_region>
  <picture><label value="logo"/></picture>
  <text>For more details on what to include on line 11...</text>
  <text>12 If you completed line 11, enter the smaller...</text>
  <field_region><field_item><key>12</key><value>74,992</value></field_item></field_region>
  <!--...-->
  ```

</details>

<details>
  <summary>Key-value pair in the wild</summary>

  <!-- blank line after <summary> is important -->

  ![Form Example](examples/form/form_20_key_value_pair_in_the_wild.png)

  ```xml
  <!--...-->
  <field_region>
    <field_item>
      <key>Source</key>
      <value>www.pansi.org.uk and ... projections).</value>
    </field_item>
  </field_region>
  <!--...-->
  ```

</details>

Detailed examples can be seen here: [Form Examples](/examples/form/form-examples.md)

### Tracks

A `<track>` captures a sequence of cue blocks, each of which may carry [`<voice>`](#voice) attributions and may be aligned with a timeline — for example, a media transcript (subtitles, captions, or diarized speech associated with an audio or video recording) or a conversation. It is a [semantic element](#semantic-elements) and may begin with an [element head](#element-head).

The body of a `<track>` may begin with a single `<cover>` — a representative image for the track as a whole (podcast artwork, a poster, a title card). It has the same shape as `<frame>` (an optional element head followed by an optional [`<src>`](#src)).

The rest of the body is a sequence of *cue blocks*. Each cue block is introduced by a `<bdiv/>` delimiter and spans everything between two sibling `<bdiv/>` elements (or until `</track>`).

A cue block consists of, in order (see [Timing](#timing) for what its times mean):

- an optional **start time**: a run of `<hours value="H"/>`, `<minutes value="M"/>`, `<seconds value="S"/>`, `<msecs value="MS"/>` in that order. Only `<seconds>` is required; `<hours>`, `<minutes>` and `<msecs>` each default to `0` when omitted. `<seconds>` anchors the run, so two consecutive runs stay unambiguous.
- an optional **end time**, after a start time: the same run shape.
- an optional `<chapter>` — a chapter or section title (see [Chapters](#chapters) below), handled like [`<text>`](#text): it may carry its own element head and inline [formatting](#formatting).
- an optional `<frame>` — a still image for the cue block, with an optional element head and an optional [`<src>`](#src): with a start time, the still at that time. Typically a video frame, but equally a slide, a keyframe, or any representative still for that moment. (For a track-wide image, use `<cover>` instead.)
- an optional `<audio>` — the recording of the cue block, with the same shape as `<frame>`. With a start time, it is the recording over the cue block's interval `[start, end]`: a temporal crop of the track's audio. The timestamps, not the clip, are authoritative. Without a start time, it is the recording of the cue block, with no time of its own (for example, one audio file per utterance).
- an optional **transcript**: a sequence of turns. A turn is an optional [`<voice>`](#voice) (the attribution, e.g. a speaker or a role in a conversation) followed by its content, which can be a virtual [`<text>`](#text) or any semantic element sequence. A turn runs until the next `<voice>` or the end of the cue block, and its attribution covers all of its content. An empty `<voice/>` ends the current turn. The content after it is unattributed. How unattributed content is interpreted (for example as an unknown speaker, a sound description, or a continuation of the last named speaker) is application-defined.

Minimal cue block (start time and one line of text) — `<hours>`, `<minutes>` and `<msecs>` omitted:

```xml
<track>
  <bdiv/>
  <seconds value="2"/>
  Hello, and welcome.
</track>
```

Start and end time, two attributed turns:

```xml
<track>
  <bdiv/>
  <minutes value="0"/><seconds value="2"/><msecs value="500"/>
  <minutes value="0"/><seconds value="7"/>
  <voice>John</voice>Hi Mary!
  <voice><italic>Mary</italic></voice><bold>Hello</bold> John!
</track>
```

Cue block with a video frame and an audio clip:

```xml
<track>
  <bdiv/>
  <minutes value="1"/><seconds value="4"/>
  <minutes value="1"/><seconds value="9"/>
  <frame><src uri="assets/frames/00-01-04.jpg"/></frame>
  <audio><src uri="assets/clips/00-01-04.opus"/></audio>
  <voice>Narrator</voice>The results are shown on screen.
</track>
```

Per-cue `<frame>` and `<audio>` reference standalone fragments (a still, a clip) — typically archive `assets/` or a `data:` URI. The complete recording a track's timestamps refer to is carried separately, as `audio/{N}.*` / `video/{N}.*` in a [DocLang archive](#annex-b-normative-doclang-archive-format).

Crossing the hour mark, and an unattributed turn:

```xml
<track>
  <label value="lecture"/>
  <bdiv/>
  <minutes value="59"/><seconds value="58"/><msecs value="450"/>
  <hours value="1"/><minutes value="0"/><seconds value="1"/><msecs value="210"/>
  So that concludes the first part.
  Take a five minute break.
</track>
```

The kind of a track —for example whether it is audio-only or video— is not modelled explicitly. A producer that wants to record it may do so informally with a [`<label>`](#label) in the track's element head (`audio`, `video`, `podcast`, `screencast`, `conversation` etc.); label values are open and not validated. For instance:

```xml
<track>
  <label value="audio"/>
  <bdiv/>
  <seconds value="0"/>
  <seconds value="2"/>
  <voice>Host</voice>
  Welcome back to the show.
</track>
```

A conversation without timing, with turns as virtual [`<text>`](#text)s or as semantic elements:

```xml
<track>
  <label value="conversation"/>
  <bdiv/>
  <voice>user</voice>
  How is compound interest computed?
  <bdiv/>
  <voice>assistant</voice>
  <text>After <formula>n</formula> years at rate <formula>r</formula>, a principal <formula>P</formula> grows to:</text>
  <formula>A = P(1 + r)^n</formula>
  <bdiv/>
  <voice>user</voice>
  And in Python?
  <bdiv/>
  <voice>assistant</voice>
  <code><label value="Python"/><content>def compound(p, r, n): return p * (1 + r) ** n</content></code>
</track>
```

#### Chapters

A cue block may carry a `<chapter>` — a chapter or section title. A `<chapter>` **marks a boundary at its cue block's start time and nothing else**: the chapter runs from that instant until the next cue block that carries a `<chapter>` (or `</track>`). The cue block's own end time bounds its transcript and audio, not the chapter. The stretch before the first `<chapter>` is unchaptered. In a cue block without a start time, a `<chapter>` marks a boundary at its cue block's position in the track.

Chapters therefore form a **flat partition** of the timeline: no nesting, no overlap, no explicit chapter end. "Which chapter is active at time *T*?" is answered by the last `<chapter>` at or before *T*.

```xml
<track>
  <bdiv/>
  <minutes value="0"/><seconds value="0"/>
  <chapter>Introduction</chapter>
  Welcome, everyone.
  <bdiv/>
  <minutes value="0"/><seconds value="40"/>
  Still in the introduction; this cue block starts no chapter.
  <bdiv/>
  <minutes value="1"/><seconds value="30"/>
  <chapter><italic>Part 1</italic> — Background</chapter>
  Let's start with some history.
</track>
```

Because only the start time counts, a chapter boundary may fall inside an earlier, still-open cue block. Given a cue block with `<chapter>A</chapter>` starting at `01:00` and one with `<chapter>B</chapter>` starting at `01:15`, chapter A is `[01:00, 01:15)` and B begins at `01:15` — even if A's cue block carries transcript out to `01:30`.

#### Timing

A cue block with a start time covers the inclusive interval `[start, end]` of the track's timeline — e.g., for a recording, the stretch played back between those times. Without an end time, it is the single instant `[start, start]` — for example, the timestamp of a `<frame>` or a point annotation. A cue block without a start time has no position on the timeline.

A transcript without timing — for example one whose timing is unknown or was not kept — is a track whose cue blocks have no start times:

```xml
<track>
  <bdiv/>
  <chapter>Introduction</chapter>
  <voice>John</voice>Hi Mary!
  <voice>Mary</voice>Hello John!
  <bdiv/>
  <frame><src uri="assets/slides/1.png"/></frame>
  <audio><src uri="assets/clips/2.opus"/></audio>
  <voice>John</voice>Let's look at the first slide.
</track>
```

#### Track rules

- A `<track>` body may open with one `<cover>`; the first cue block, and every non-empty `<track>` body, then begins with a `<bdiv/>`. There must be no text before the first cue block.
- The parts of a cue block come in the order listed above; an end time can only occur when a start time is present.
- There must be no text between a `<bdiv/>` and its start time.
- `<minutes>` and `<seconds>` are integers in `[0, 59]`, `<msecs>` in `[0, 999]`, and `<hours>` any non-negative integer.
- An end time must not be earlier than its start time.
- A cue block with a start time and an `<audio>` must have an end time.
- `<cover>`, `<bdiv>`, `<chapter>`, `<frame>`, `<audio>`, `<voice>`, and the timestamp elements may only appear inside a `<track>`.

DocLang does not check the times of different cue blocks against each other. For recommendations, see [Annex C](#annex-c-informative-recommendations); how consumers interpret a track that does not follow them is application-defined.

### Split structure

We can capture content that is split (e.g. across columns or across pages) using the `<thread thread_id="N"/>` element, where `N` is a unique identifier.

The basic structure is shown below, e.g. for a `text` tag:

```xml
<text>
  <thread thread_id="1"/>
  This text item starts here
</text>
<!--...-->
<text>
  <thread thread_id="1"/>
  and continues here.
</text>
```

<details>
  <summary>Cross-column structure example</summary>

  <img src="examples/cross_column/cross_column.png" width="700">

Each block that has location information is a top-level tag of the corresponding label, e.g. "text".

Elements which belong to the same document component must have the same thread ID and same host element type (e.g. all
under `<text>`, not mixed `<text>` and `<picture>`).

```xml
<!-- ... -->
<text>
  <thread thread_id="1"/>
  <location value="10"/><location value="20"/>
  <location value="30"/><location value="40"/>
  where <formula>\tau_{x,y,z}</formula> are the Pauli matrices acting
  on Nambu space. We consider a circular-shaped boundary, the nor-
</text>

<picture>
  <caption>
    <location value="20"/><location value="30"/>
    <location value="40"/><location value="50"/>
    FIG. 3. The modules of the inner product of two MES spinors
    <formula><!-- ... --></formula>
    <!-- ... -->
  </caption>
  <!-- ... -->
</picture>

<text>
  <thread thread_id="1"/>
  <location value="30"/><location value="40"/>
  <location value="50"/><location value="60"/>
  mal direction of the boundary tangent for arbitrary angle <formula>\theta</formula> is
  <formula><!-- ... --></formula>
  <!-- ... -->
</text>
```
</details>

<details>
  <summary>Cross-page structure example</summary>

  <!-- blank line after <summary> is important -->

![cross-page-00](./examples/cross_page/cross_page_00.png)

The scenario in the above figure is represented as follows:

```xml
<!--...-->
<text>
    <location value="10"/><location value="20"/>
    <location value="30"/><location value="40"/>
    <![CDATA[Our multi-faceted DE&I program includes the following initiatives:]]>
</text>

<list>
    <thread thread_id="1"/>
    <ldiv/>
    <text>
        <location value="15"/><location value="25"/>
        <location value="35"/><location value="45"/>
        Mentorships and internship programs featuring diverse employees and students
    </text>
    <!--...-->
    <ldiv/>
    <text>
        <location value="20"/><location value="30"/>
        <location value="40"/><location value="50"/>
        Build Science, Technology, Engineering and Mathematics (STEM) employee candidate pipeline via involvement with:
        <list>
            <ldiv/>
            <text>
                <location value="25"/><location value="35"/>
                <location value="45"/><location value="55"/>
                Historically Black Colleges and Universities (HBCUs) site visits and career fairs
            </text>
            <!--...-->
            <ldiv/>
            <text>
                <location value="30"/><location value="40"/>
                <location value="50"/><location value="60"/>
                San Diego Squared (STEM-focused nonprofit organization connecting underrepresented student to the power
                of STEM by providing access to education, mentorship and resources to develop STEM careers)
            </text>
        </list>
    </text>
</list>

<page_footer>
    <location value="35"/><location value="45"/>
    <location value="55"/><location value="65"/>
    16 Neurocrine Biosciences
</page_footer>

<page_break/>

<list>
    <thread thread_id="1"/>
    <ldiv/>
    <text>
        <location value="40"/><location value="50"/>
        <location value="60"/><location value="70"/>
        <![CDATA[Build upon DE&I employee education initiatives including: ...]]>
    </text>
    <!--...-->
</list>
<!--...-->
```
</details>

<!-- commented out as h_thread is in planned status
     note: this is split over several comments because comments cannot be nested in XML and the first comment end tag closes the outer comment.

<details>
  <summary>Split table example</summary>

The table shown on the left may be split across pages, e.g. as shown on the middle. The figure on the right visualizes
the thread elements (more details further below):

<table style="min-width: 1800px">
    <tr>
        <td>
            Original table:
            <br />
            <img src="./examples/split_tables/original_table.png" height="900" width="644" />
        </td>
        <td>
            Table split across pages:
            <br />
            <img src="./examples/split_tables/split_table.png" height="900" width="644" />
        </td>
        <td>
            Table threads:
            <br />
            <img src="./examples/split_tables/table_threads.png" height="900" width="644" />
        </td>
    </tr>
</table>

The scenario in the above figure is represented below.

- We introduce a new horizontal thread element, `h_thread`, which is used to capture table content that spans pages sidewise,
similarly to the usual thread elements `thread`.
- Only the content that is visible within the page is included in the table element (e.g. see "2025 d").
- When thread linking is resolvable through `ucel`/`lcel` or `h_thread`, the `thread` element is not used, as it would be redundant.
- When thread linking must be captured, we capture it the earliest possible, i.e. we don't wait for the bottom-most cell
to be reached to add the thread for "Europe" in the example above.

```xml
<!--...-->
<!--
<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="1"/>

  <ecel/>                                      <ecel/>                        <ecel/><nl/>
  <ecel/>                                      <ched/><text>Continent</text>  <ched/><text>Country</text><nl/>
  <rhed/><text><thread thread_id="2"/></text>  <rhed/><text>Asia</text>       <rhed/><text>Japan</text><nl/>
</table>
<page_break/>

<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="2"/>

  <rhed/><text><thread thread_id="2"/>G7 member</text>  <rhed/><text><thread thread_id="3"/>Europe</text>  <rhed/><text>France</text><nl/>
  <ucel/>                                               <ucel/>                                            <rhed/><text>Germany</text><nl/>
  <ucel/>                                               <ucel/>                                            <rhed/><text>Italy</text><nl/>
</table>
<page_break/>

<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="3"/>

  <rhed/><text><thread thread_id="2"/></text>  <rhed/><text><thread thread_id="3"/></text>  <rhed/><text>United Kingdom</text><nl/>
  <ucel/>                                      <rhed/><text>North America</text>            <rhed/><text>Canada</text><nl/>
  <ucel/>                                      <ucel/>                                      <rhed/><text>United States</text><nl/>
</table>
<page_break/>

<table>
  <h_thread h_thread_id="1"/>

  <ched/><text><h_thread h_thread_id="4"/>2025 d<text>  <lcel/>                                <lcel/><nl/>
  <ched/><text>GDP (PPP) per capita in USD</text>       <ched/><text>Currency</text>            <ched/><text><h_thread h_thread_id="5"/>Key l</text><nl/>
  <fcel/><text>46,097</text>                            <fcel/><text>Japanese yen (JPY)</text>  <fcel/><text>Shigeru Ishiba</text><nl/>
</table>
<page_break/>

<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="2"/>

  <fcel/><text>54,465</text>  <fcel/><text>Euro (EUR)</text>  <fcel/><text>Emmanuel Macron</text><nl/>
  <fcel/><text>62,830</text>  <fcel/><text>Euro (EUR)</text>  <fcel/><text>Friedrich Merz</text><nl/>
  <fcel/><text>53,115</text>  <fcel/><text>Euro (EUR)</text>  <fcel/><text>Giorgia Meloni</text><nl/>
</table>
<page_break/>

<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="3"/>

  <fcel/><text>52,518</text>  <fcel/><text>Pound sterling (GBP)</text>        <fcel/><text>Keir Starmer</text><nl/>
  <fcel/><text>62,830</text>  <fcel/><text>Canadian dollar</text>             <fcel/><text>Mark Carney</text><nl/>
  <fcel/><text>53,115</text>  <fcel/><text>United States dollar (USD)</text>  <fcel/><text>Donald Trump</text><nl/>
</table>
<page_break/>

<table>
  <thread thread_id="1"/>
  <h_thread h_thread_id="1"/>

  <ched/><text><h_thread h_thread_id="4"/>etails</text>  <lcel/>                                     <lcel/><nl/>
  <ched/><text><h_thread h_thread_id="5"/>eader</text>   <ched/><text>Population in millions</text>  <ched/><text>Area in km2</text><nl/>
  <fcel/><text>Prime Minister</text>                     <fcel/><text>125.1</text>                   <fcel/><text>377,975</text><nl/>
</table>
<page_break/>
<!--...-->
<!--
```
</details>

-->

### References

#### Cross-references

Cross-references can be captured using the `<xref>` element as part of the element head, for pointing to a thread based on the `thread_id`.

<details>
  <summary>Inline cross-reference example</summary>

  ![Cross-Reference Example](examples/refs/xref.png)

  ```xml
  <picture>
    <thread thread_id="1"/>
    <!--...-->
  </picture>
  <!--...-->
  <text>
    ... is shown in <text><xref thread_id="1"/>Figure 3</text>. The desired balance...
  </text>
  ```

</details>

#### Hyperlinks

Hyperlinks can be captured using the [`<href>`](#href) element as part of the element head, for linking to a resource identified by an IRI reference (see [IRI references](#iri-references)).

Basic example:

```xml
<text>
  Visit our <text><href uri="https://www.example.com"/>website</text> for more information.
</text>
```

Hyperlink from a non-text element:
```xml
<text>Click on the image below:</text>
<picture>
  <href uri="https://www.example.com"/>  <!-- the target IRI reference -->
  <src uri="https://www.example.com/image.jpg"/>  <!-- the image source IRI reference -->
</picture>
```

### Formatting

Formatting may be preserved through nested tags or escape sequences:

- Bold, italic, underline, strikethrough, handwriting
- Superscript, subscript
- Text direction markers

Examples of basic formatting:

```xml
<text>
  This text contains <bold>bold</bold>, <italic>italic</italic>,
  <underline>underlined</underline>, and <strikethrough>struck-through</strikethrough> text.
</text>
```

Nested formatting:

```xml
<text>
  You can combine <bold><italic>bold and italic</italic></bold> or
  <underline><bold>underlined and bold</bold></underline> text.
</text>
```

Handwriting formatting (for handwritten annotations or text):

```xml
<text>
  The printed text says "Sign here:" followed by
  <handwriting>John Smith</handwriting> in handwritten form.
</text>
```

Superscript and subscript:

```xml
<text>
  1<superscript>st</superscript> question: What is the formula for water?
  Answer: H<subscript>2</subscript>O.
</text>
```

For recommendations on when to use superscript and subscript rather than a formula or a Unicode character, see [Representing scripts, symbols and math](#representing-scripts-symbols-and-math).

### Redactions

A text redaction is captured with [`<redaction>`](#redaction), optionally containing what remains visible, e.g. asterisks or block glyphs:

```xml
<text>
  The contract was signed by <redaction/> on behalf of the company.
</text>
```

### Page break with continuation

Page breaks are complex components that interrupt the flow of a document. They can interrupt paragraphs, tables, lists, etc. In general, we follow two rules,

1. If content spans across one (or more) page breaks, add `<thread thread_id="N"/>` to each fragment, reusing the same `thread_id`.
2. For the follow up content of the page, we follow a reading order and close all open elements before the `<page_break/>` element is introduced.

An easy example is below,

```xml
<doclang>
  <text>
    <thread thread_id="1"/>
    <caption>Some caption</caption>
    This paragraph spans across
  </text>
  <page_break/>
  <text><thread thread_id="1"/>multiple pages.</text>
</doclang>
```

Often, we have more complicated page breaks, in which a (nested) list is split across pages and further interrupted by other semantic elements (think page footers). In this case, we demand that all elements of the first page are added and/or closed **before** the page break and then opened again in the appropriate way after the page break, with the intent that the content in between the page breaks is a valid DocLang tree.

A more complicated example is shown below in which we break the content of a list-item,

```xml
<doclang>
  <list class="ordered">
    <thread thread_id="1"/>
    <ldiv/>
    <text>First item</text>
    <ldiv/>
    <text><thread thread_id="2"/>Second </text>
    <!--...-->
  </list>
  <page_footer>...</page_footer>
  <page_break/>
  <list class="ordered">
    <thread thread_id="1"/>
    <ldiv/>
    <text><thread thread_id="2"/>item</text>
  </list>
  <!--...-->
</doclang>
```

Above, `<thread thread_id="1"/>` captures that the list itself is split, while `<thread thread_id="2"/>` captures that a particular
list item is split.

### Custom vocabularies

The examples below illustrate custom vocabulary use, namely for capturing a chemistry picture in simplified molecular-input line-entry system (SMILES) representation.

For details, see [custom metadata](#custom) and vocabulary guidelines in [Recommendations](#annex-c-informative-recommendations).

For shared/interoperable documents, using a formal XML namespace is recommended:

```xml
<picture>
  <label value="chemistry_structure"/>
  <custom xmlns:acme="https://example.com/ns/doclang/custom/chemistry/1">
    <acme:smiles>C1=CC=C(C=C1)C(=O)O</acme:smiles>
  </custom>
  <src uri="molecule.svg"/>
</picture>
```

For local/private usage where formal namespaces are not used, a collision-resistant project prefix can be used:

```xml
<picture>
  <label value="chemistry_structure"/>
  <custom>
    <acme_smiles>C1=CC=C(C=C1)C(=O)O</acme_smiles>
  </custom>
  <src uri="molecule.svg"/>
</picture>
```

## Annexes

<!-- NOTE: do not edit Reference manually; updates to be made using generate_reference.py -->
### Annex A (normative): Reference

#### Special elements

This category comprises elements with specialized document-level function.

##### `<doclang>`

The document root element. Starts with an optional [`<head>`](#head) followed by a sequence of applicable elements.

###### Allowed context

Exists exactly once, as root element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `xmlns` | Optional; default: "https://www.doclang.ai/ns/v0" | {"https://www.doclang.ai/ns/v0"} | The DocLang specification version namespace. |
| `version` | Optional; if omitted, the version is unspecified | "MAJOR.MINOR" of a published DocLang specification version | The DocLang specification version the DocLang instance is supposed to validate against, in "MAJOR.MINOR" format, i.e. first two positions of Semantic Versioning. If omitted, the version is unspecified (see [Omitted version](#omitted-version)). |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

###### Example

```xml
<doclang>
  <!-- content -->
</doclang>
```

##### `<head>`

Includes doc-level metadata.

###### Allowed context

Can only be first child of [`<doclang>`](#doclang).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Not allowed |
| Primary semantic elements | Not allowed |

##### `<page_break>`

Indicates a page break. A paginated document may be divided into pages using the `<page_break/>` empty element. Any page content, as split by `<page_break/>`, forms a valid DocLang [document body](#head-and-body-areas), i.e. would be a valid DocLang instance if wrapped in a `doclang` root element.

###### Allowed context

Can only be child of [`<doclang>`](#doclang).

###### Attributes

None

###### Allowed content types

None (empty element).

###### Example

```xml
<doclang>
  <!-- first page content -->
  <page_break/>
  <!-- second page content -->
</doclang>
```

#### Semantic elements

*Semantic elements* capture core document components with specific meaning and functional role (e.g. a paragraph, a table, a list etc.) and may optionally begin with a [element head](#element-head). They are generally meant to be read as separate blocks, such as a paragraph, although some can also be nested within text. Semantic elements that can appear on the top level within [`<doclang>`](#doclang) are called *primary*, while those that can only appear within other semantic elements are called *secondary*.

##### `<text>`

Represents a piece of cohesive text as that would appear in a paragraph. A list item, a cell of a [`<table>`](#table), [`<index>`](#index) or [`<tabular>`](#tabular), or a transcript turn of a [`<track>`](#track)'s cue block, may also consist of raw text, optionally preceded by an element head, without wrapping [`<text>`](#text) tags. Such content is called a *virtual [`<text>`](#text)* and is interpreted exactly as if it were wrapped in [`<text>`](#text) tags.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<heading>`

Captures a document heading.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `level` | Optional; default "1" | Positive integer | The heading depth (1 = top-level). |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<footnote>`

Captures footnote content.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<page_header>`

Captures page header content (material repeated at the top of a page).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<page_footer>`

Captures page footer content (material repeated at the bottom of a page).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<field_region>`

Serves for scoping of field items, for example encapsulating a whole form.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<list>`

Captures a list. List items are started by the respective structural elements ([`<ldiv>`](#ldiv)). A non-empty [`<list>`](#list) element body must begin with such a structural element. A list item can be any semantic element sequence or a virtual [`<text>`](#text).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `class` | Optional; default: "unordered" | {"unordered", "ordered"} | The list type. |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | TRUE, also on list item level in case of virtual [`<text>`](#text) |
| Raw text | Only on list item level, in case of virtual [`<text>`](#text) |
| Primary semantic elements | Allowed |

##### `<table>`

Captures a table in an OTSL-based format. Table cells are started by the respective structural elements ([`<fcel>`](#fcel) etc). A non-empty [`<table>`](#table) element body must begin with such a structural element. A table cell can be any semantic element sequence or a virtual [`<text>`](#text).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | TRUE, also on cell level in case of virtual [`<text>`](#text) |
| Raw text | Only on cell level, in case of virtual [`<text>`](#text) |
| Primary semantic elements | Allowed |

##### `<index>`

Captures an index, e.g. for a table of contents or glossary, in an OTSL-based format. Index cells are started by the respective structural elements ([`<fcel>`](#fcel) etc). A non-empty [`<index>`](#index) element body must begin with such a structural element. A cell can be any semantic element sequence or a virtual [`<text>`](#text).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | TRUE, also on cell level in case of virtual [`<text>`](#text) |
| Raw text | Only on cell level, in case of virtual [`<text>`](#text) |
| Primary semantic elements | Allowed |

##### `<formula>`

Raw LaTeX formula content, i.e. without any LaTeX-specific wrapping such as `$ ... $`, `$$ ... $$`,  `\( ... \)`, `\[ ... \]`, `\begin{math} ... \end{math}` or `\begin{equation} ... \end{equation}`.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<code>`

Captures a code snippet, either as a standalone block or inlined within a semantic element. For language classification, use a [`<label>`](#label)in the element head (see [Recommendations](#annex-c-informative-recommendations)).

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<picture>`

The element body begins with a picture-specific sequence, followed by content allowed in any other semantic element body. The picture-specific sequence is:<ul><li>an optional [`<src>`](#src) element</li><li>an optional [`<tabular>`](#tabular) element (only allowed for `<picture class="chart">`)</li></ul>

###### Allowed context

Any context that allows semantic elements.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `class` | Optional; default: "undefined" | {"undefined", "chart"} | The picture type. |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<marker>`

Captures the visible glyph or identifier (e.g. number) of a marker, e.g. in the context of a list item.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<group>`

Container for encapsulating multiple semantic elements.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<surface>`

Represents a physical surface, such as a sheet of paper, a screen or a sign, e.g. each of the two pages of a book spread.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

###### Example

```xml
<doclang>
  <surface>
    <location value="40"/><location value="62"/><location value="250"/><location value="48"/>
    <location value="262"/><location value="470"/><location value="38"/><location value="478"/>
    <page_header>Chapter 3</page_header>
    <text>The left page of the book spread...</text>
    <page_footer>41</page_footer>
  </surface>
  <surface>
    <location value="262"/><location value="48"/><location value="474"/><location value="60"/>
    <location value="478"/><location value="476"/><location value="262"/><location value="470"/>
    <page_header>Chapter 3</page_header>
    <text>...continues on the right page.</text>
    <page_footer>42</page_footer>
  </surface>
</doclang>
```

##### `<field_heading>`

Field heading within a `<field_region>; analogous to [`<heading>`](#heading) but scoped to field structures.

###### Allowed context

Can only be descendant of [`<field_region>`](#field_region).

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `level` | Optional; default "1" | Positive integer | The field heading depth (1 = top-level). |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<field_item>`

Scoping of a field key (optional) and any corresponding values.

###### Allowed context

Can only be descendant of [`<field_region>`](#field_region).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<key>`

The key of a field (may correspond to  0-N field values).

###### Allowed context

Can only be descendant of [`<field_item>`](#field_item).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<value>`

A value of a field (may correspond to 0 or 1 field key).

###### Allowed context

Can only be descendant of [`<field_item>`](#field_item).

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `class` | Optional; default: "read_only" | {"read_only", "fillable"} | The value type. |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<hint>`

A hint regarding a field.

###### Allowed context

Can only be descendant of [`<field_region>`](#field_region).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<caption>`

Optional part of the element head for capturing an associated caption. Unlike [`<description>`](#description) or [`<summary>`](#summary), [`<caption>`](#caption) is an actual document component, which can have its own location information etc. For example, a caption shown underneath a chart. An element head may contain multiple captions, e.g. a figure with both a title above and a note below, or the same caption in several languages.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<track>`

Captures a sequence of cue blocks, which may carry [`<voice>`](#voice) attributions and be aligned with a timeline, e.g. a media transcript (subtitles, captions, or diarized speech) or a conversation. The body may open with a single [`<cover>`](#cover) (a track-wide image), then a sequence of cue blocks, each introduced by a [`<bdiv>`](#bdiv) delimiter; a non-empty [`<track>`](#track) body must begin with a [`<cover>`](#cover) or a [`<bdiv>`](#bdiv). A cue block carries an optional start time and, after it, an optional end time (each a run of [`<hours>`](#hours)/[`<minutes>`](#minutes)/[`<seconds>`](#seconds)/[`<msecs>`](#msecs)), an optional [`<chapter>`](#chapter), an optional [`<frame>`](#frame), an optional [`<audio>`](#audio), and an optional transcript: a sequence of turns, each an optional [`<voice>`](#voice) followed by any semantic element sequence or a virtual [`<text>`](#text), as in a list item.

###### Allowed context

Any context that allows semantic elements.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | TRUE, also on turn level in case of virtual [`<text>`](#text) |
| Raw text | Only on turn level, in case of virtual [`<text>`](#text) |
| Primary semantic elements | [`<cover>`](#cover) before the first cue block; within cue blocks, [`<chapter>`](#chapter), [`<frame>`](#frame), [`<audio>`](#audio), [`<voice>`](#voice), and, in the transcript, any |

###### Example

```xml
<doclang>
  <track>
    <bdiv/>
    <minutes value="0"/><seconds value="2"/><msecs value="500"/>
    <minutes value="0"/><seconds value="5"/>
    <voice>Alice</voice>
    Good morning.
    <voice>Bob</voice>
    Morning - did you see the report?
    <bdiv/>
    <minutes value="59"/><seconds value="58"/><msecs value="450"/>
    <hours value="1"/><minutes value="0"/><seconds value="1"/><msecs value="210"/>
    <frame><src uri="assets/frames/00-59-58.jpg"/></frame>
    Wrapping up as we pass the hour.
  </track>
</doclang>
```

##### `<cover>`

A representative image for a [`<track>`](#track) as a whole — for example podcast artwork, a poster, or a title card. Appears once, before the first cue block. Same shape as [`<frame>`](#frame): an optional element head followed by an optional [`<src>`](#src).

###### Allowed context

Can only appear inside a [`<track>`](#track), before the first [`<bdiv>`](#bdiv).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<frame>`

The still image of the recording at a [`<track>`](#track) cue block's start time (without a start time, a still for that cue block). Shaped like [`<picture>`](#picture): an optional element head followed by an optional [`<src>`](#src).

###### Allowed context

Can only appear inside a [`<track>`](#track) cue block.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<audio>`

The recording over a [`<track>`](#track) cue block's interval `[start, end]` — a temporal crop of the track's audio. With a start time, it requires the cue block to carry an end time too (without, it is the recording of the cue block, with no time of its own); the timestamps, not the clip, are authoritative. Same shape as [`<frame>`](#frame).

###### Allowed context

Can only appear inside a [`<track>`](#track) cue block.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Not allowed |
| Primary semantic elements | Allowed |

##### `<voice>`

Attribution of a transcript turn (e.g. a speaker or a role in a conversation) within a [`<track>`](#track) cue block. Handled like [`<text>`](#text) (may carry its own element head and inline formatting).

###### Allowed context

Can only appear inside a [`<track>`](#track) cue block.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

##### `<chapter>`

A chapter or section title for a [`<track>`](#track). It marks a chapter boundary at the start time of the cue block that carries it (without a start time, at that cue block's position); the chapter runs until the next [`<chapter>`](#chapter) (or `</track>`), and the region before the first [`<chapter>`](#chapter) is unchaptered. Only the start time matters — the cue block's end time bounds its transcript, not the chapter. Chapters form a flat partition (no nesting, no overlap). Handled like [`<text>`](#text) (may carry its own element head and inline formatting).

###### Allowed context

Can only appear inside a [`<track>`](#track) cue block, after the start (and optional end) timestamp and before any [`<frame>`](#frame).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Allowed |
| Raw text | Allowed |
| Primary semantic elements | Allowed |

#### Property elements

*Property elements* are non-semantic elements that help define useful traits of a semantic element, forming the main building blocks of the [element head](#element-head). Property elements that can appear on the top level of the element head are called *primary*, while those that can only appear within other property elements are called *secondary*. The various property elements are further specified in the following subsections.

##### `<label>`

Optional part of the element head; serves for providing a detailed label for the respective element.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Optional; default: "undefined" | Different value domains may be recommended per host element (not to be validated). | A label for concretely specifying a subclass type for the host element. |

###### Allowed content types

None (empty element).

##### `<thread>`

Optional part of the element head; serves for establishing a logical document component. This can be useful for capturing fragmented components, e.g. spanning multiple bounding boxes (e.g. cross-column) or pages, or for defining anchors for cross references. To capture a fragmented component, we define separate instances of the respective element and use a [`<thread>`](#thread) with the same `thread_id` attribute for all of them

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `thread_id` | Required | Positive integer | The ID of the thread. All [`<thread>`](#thread) elements that share a given `thread_id` must be under the same host element type (e.g. all under [`<text>`](#text), not mixed [`<text>`](#text) and [`<picture>`](#picture)). |

###### Allowed content types

None (empty element).

##### `<xref>`

Optional part of the element head; serves for capturing an outgoing cross-reference from this component.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `thread_id` | Required | Positive integer | The ID of the referenced thread. This must be defined by at least one [`<thread>`](#thread) in the DocLang instance. |

###### Allowed content types

None (empty element).

##### `<href>`

Optional part of the element head; captures the IRI reference of the resource that this component links to.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `uri` | Required | IRI reference (see [IRI references](#iri-references)) | An IRI reference to the target resource. |

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Not allowed |
| Primary semantic elements | Not allowed |

##### `<description>`

Optional part of the element head for capturing a derived textual account of what the host component is or what it shows. Unlike [`<caption>`](#caption), [`<description>`](#description) is meta-information and not an actual document component. For example, a picture description inferred by a model.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<summary>`

Optional part of the element head for capturing a derived textual distillation of what the host component conveys. Unlike [`<caption>`](#caption), [`<summary>`](#summary) is meta-information and not part of the original document content.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<custom>`

Optional part of the element head; custom metadata, e.g. for application-specific purposes. See [Recommendations](#annex-c-informative-recommendations) for naming and namespacing guidance for custom vocabularies.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Not allowed |
| Primary semantic elements | Not allowed |

##### `<location>`

Optional part of the element head; coordinate system is the top-left corner of the page. When present, appears in sequence of either 4 or 8 [`<location>`](#location) instances. 4 instances represent an upright bounding box x0, y0, x1, y1. The following must then hold: `x0_norm<=x1_norm` and `y0_norm<=y1_norm`(i.e. first top-left point then bottom-right point), whereby `*_norm` is the respective coordinate normalized to its effective resolution. 8 instances represent a quadrilateral x0, y0, x1, y1, x2, y2, x3, y3, i.e. its four corner points, starting with the top-left corner of the content as read upright and going clockwise. The content is understood as an upright rectangle mapped onto the quadrilateral by a perspective (homographic) transformation, which this way also captures e.g. rotation, slant and perspective. The quadrilateral must be strictly convex (i.e. not self-intersecting, and with no three corners on a line). Location values can lie outside the page, i.e. be negative or not less than their effective resolution, e.g. for corners of a quadrilateral that the transformation moves off the page.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `resolution` | Optional; defaults to `default_resolution@width` or `default_resolution@height` depending on whether location refers to x or y, otherwise "512" if respective `default_resolution` not explicitly specified | Positive integer | Axis boundary (exclusive) of the page for the respective `location@value`. |
| `value` | Required | Integer | Coordinate w.r.t. top-left corner; negative or not less than the effective resolution for a point outside the page. |

###### Allowed content types

None (empty element).

##### `<layer>`

The conceptual layer of the host element within its closest [`<surface>`](#surface) ancestor, if any, otherwise within the DocLang instance.

###### Allowed context

Can only be part of the [element head](#element-head) of a semantic element.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Optional; default: "body" | {"body", "background", "furniture"} | The layer value: "body" is for the main content, "background" is for watermarks and other background components, while "furniture" is the fallback for any supplementary components not contributing to the main content, such as navigation or decorations. |

###### Allowed content types

None (empty element).

#### Payload elements

Payload elements are low-level elements that help define the effective content of another element.

##### `<src>`

The source of the element's media: an image in [`<picture>`](#picture), [`<frame>`](#frame) and [`<cover>`](#cover), or an audio clip in [`<audio>`](#audio).

###### Allowed context

Can only be part of the picture-specific element body sequence of [`<picture>`](#picture), or come right after the element head of [`<frame>`](#frame), [`<cover>`](#cover) or [`<audio>`](#audio).

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `uri` | Required | IRI reference (see [IRI references](#iri-references)) | An IRI reference to the source resource. May use a `data:` URI (RFC 2397) with base64-encoded payload, e.g. `uri="data:image/png;base64,…"`. Relative references are allowed too, e.g. `uri="assets/chart.svg"`. |

###### Allowed content types

None (empty element).

##### `<tabular>`

Structured tabular data. Uses the same cell model as [`<table>`](#table), but without an element head of its own.

###### Allowed context

Can only be part of the picture-specific element body sequence of [`<picture class="chart">`](#picture).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Only on cell level, in case of virtual [`<text>`](#text) |
| Raw text | Only on cell level, in case of virtual [`<text>`](#text) |
| Primary semantic elements | Allowed |

##### `<checkbox>`

Empty element representing checkbox selection state.

###### Allowed context

Any context that allows raw text content.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `class` | Optional; default: "unselected" | {"unselected", "selected"} | The checkbox type. |

###### Allowed content types

None (empty element).

##### `<redaction>`

Indicates a text redaction. Optionally contains what remains visible, e.g. asterisks or block glyphs.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<content>`

Whitespace-preserving text container. Retains all whitespace within the element (equivalent to `xml:space="preserve"`), enabling use in whitespace-sensitive scenarios such as code blocks. XML special characters may alternatively be conveyed via CDATA.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<hours>`

Hours component of a [`<track>`](#track) cue timestamp. Optional within a timestamp run (defaults to 0).

###### Allowed context

Can only be part of a timestamp run in a [`<track>`](#track) cue block.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Required | Non-negative integer | Hours component of a track cue timestamp. |

###### Allowed content types

None (empty element).

##### `<minutes>`

Minutes component of a [`<track>`](#track) cue timestamp. Optional within a timestamp run (defaults to 0).

###### Allowed context

Can only be part of a timestamp run in a [`<track>`](#track) cue block.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Required | Integer within [0, 59] | Minutes component of a track cue timestamp. |

###### Allowed content types

None (empty element).

##### `<seconds>`

Seconds component of a [`<track>`](#track) cue timestamp.

###### Allowed context

Can only be part of a timestamp run in a [`<track>`](#track) cue block.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Required | Integer within [0, 59] | Seconds component of a track cue timestamp. |

###### Allowed content types

None (empty element).

##### `<msecs>`

Milliseconds component of a [`<track>`](#track) cue timestamp. Optional within a timestamp run (defaults to 0).

###### Allowed context

Can only be part of a timestamp run in a [`<track>`](#track) cue block.

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `value` | Required | Integer within [0, 999] | Milliseconds component of a track cue timestamp. |

###### Allowed content types

None (empty element).

#### Formatting elements

Formatting elements modify the styling and presentation within semantic or other formatting elements.

##### `<bold>`

Indicates bold formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<italic>`

Indicates italic formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<underline>`

Indicates underlined formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<strikethrough>`

Indicates struck-through formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<superscript>`

Indicates superscript formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<subscript>`

Indicates subscript formatting.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<handwriting>`

Indicates handwritten text.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

##### `<rtl>`

Indicates right-to-left direction.

###### Allowed context

Any context that allows raw text content.

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Allowed |
| Primary semantic elements | Not allowed |

#### Structural elements

Structural elements define boundaries within explicitly structured components like tables and lists.

##### `<fcel>`

Indicates the beginning of a full / regular cell.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<ecel>`

Indicates the beginning of an empty cell.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<ched>`

Indicates the beginning of a column header cell.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<rhed>`

Indicates the beginning of a row header cell.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<corn>`

Indicates the beginning of a corner cell, typically the top-left header intersection.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<srow>`

Indicates the beginning of a section row header.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<lcel>`

Left-merge extension token; extends the previous cell horizontally (colspan continuation).

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<ucel>`

Upward-merge extension token; extends the cell above vertically (rowspan continuation)

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<xcel>`

Cross/combined span extension token; used where both horizontal and vertical spanning intersect.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<nl>`

Denotes the end of a table row.

###### Allowed context

Can only be child of [`<table>`](#table), [`<index>`](#index), or [`<tabular>`](#tabular)

###### Attributes

None

###### Allowed content types

None (empty element).

##### `<ldiv>`

Indicates the beginning of a list item. It can either be empty or contain a [`<marker>`](#marker).

###### Allowed context

Can only be child of [`<list>`](#list).

###### Attributes

None

###### Allowed content types

| Content type | Allowed / Not allowed |
| --- | --- |
| Element head | Not allowed |
| Raw text | Not allowed |
| Primary semantic elements | Only [`<marker>`](#marker) |

##### `<bdiv>`

Indicates the beginning of a [`<track>`](#track) cue block.

###### Allowed context

Can only be a child of [`<track>`](#track).

###### Attributes

None

###### Allowed content types

None (empty element).

#### Document head elements

This category comprises the document-level metadata elements that are the building blocks of [`<head>`](#head).

##### `<default_resolution>`

Defines the default resolution for the DocLang instance.

###### Allowed context

Can only be child of [`<head>`](#head).

###### Attributes

| Attribute | Required / Optional | Allowed values | Description |
|-----------|----------|----------------|-------------|
| `width` | Optional; default "512" | Non-negative integer | Default document width in pixels. |
| `height` | Optional; default "512" | Non-negative integer | Default document height in pixels. |

###### Allowed content types

None (empty element).

### Annex B (normative): DocLang archive format

A **DocLang archive** is a [ZIP](https://pkware.cachefly.net/webdocs/APPNOTE/APPNOTE-6.3.10.TXT) file using the [Open Packaging Conventions (OPC)](https://www.ecma-international.org/publications-and-standards/standards/ecma-376/) container model. Recommended extension: **`.dclx`**.

An archive is a **package** of **parts** (files in the ZIP). Each part has a path (e.g. `/document.xml`) and a content type declared in `[Content_Types].xml`. The package root relationship file `_rels/.rels` identifies the main DocLang instance part and, optionally, the original source.

#### Layout

The following layout identifies the required parts and reserved optional paths of a DocLang archive. ZIP entry names are shown relative to the archive root.

```text
[Content_Types].xml     # required — OPC content types
_rels/
  .rels                # required — identifies the main document and, optionally, the original source
document.xml           # required — valid DocLang instance
pages/                 # optional — page images, e.g. 1.png, 2.png
audio/                 # optional — whole-track audio, e.g. 2.mp3, 4.ogg
video/                 # optional — whole-track video, e.g. 3.mp4, 4.mkv
assets/                # optional — files referenced from markup
annotations/           # optional — annotations and derived DocLang documents
  properties.csv       # optional — properties attached to document elements
  instances.csv        # optional — located annotation occurrences
  entities.csv         # optional — entity records
  relations.csv        # optional — semantic relation records
  summary.dclg         # optional — document summary
  toc.dclg             # optional — table of contents
  concepts.dclg        # optional — document concepts
  references.dclg      # optional — bibliographic references
governance/            # optional — governance-related information
```

Optional paths do not require explicit directory entries in the ZIP. An archive MAY omit any optional part or directory, subject to the requirements for related parts specified below.

Since `document.xml` is at the package root, relative references in the markup (see [IRI references](#iri-references)) resolve from the archive root. The relative reference of a [`<src>`](#src) MUST resolve to a part of the archive. Every part SHOULD be one of the parts defined in this annex, the target of a relationship, or a part referenced by a relative reference in the markup.

#### Reserved paths

The paths listed below are reserved for their specified purposes. Producers MUST NOT use them for unrelated application data.

| Path or prefix | Reserved purpose |
|----------------|------------------|
| `[Content_Types].xml` | OPC content-type declarations. |
| `_rels/` | OPC relationship parts, as defined by OPC. |
| `document.xml` | The main DocLang instance. |
| `pages/` | Raster images aligned with document pages. |
| `audio/` | Complete audio recordings aligned with document tracks. |
| `video/` | Complete video recordings aligned with document tracks. |
| `assets/` | Payloads referenced by URI from DocLang markup. |
| `annotations/` | DocLang annotation tables and derived DocLang documents. |
| `governance/` | Governance-related information associated with the document or package. |

Reserved names are case-sensitive. For example, `Pages/1.png` does not identify the page image `pages/1.png`.

The `annotations/` namespace is reserved for DocLang-defined annotation parts. Unrecognized names within this namespace MUST NOT be interpreted as one of the annotation roles defined below.

Application-specific parts MAY be included outside reserved paths. Applications SHOULD use a distinct prefix identifying their vocabulary or producer to avoid naming collisions.

The presence of an unrecognized part does not, by itself, make an archive non-conforming. Readers MAY ignore unrecognized parts. Editors SHOULD preserve unrecognized parts when rewriting an archive unless their removal is explicitly requested.

Every part remains subject to the OPC content-type declaration requirements.

#### Package parts

##### `[Content_Types].xml` (required)

Declares content types for package parts. MUST include an `<Override>` for `/document.xml` with content type `application/vnd.doclang.document+xml`, and a `<Default>` (or per-part `<Override>`) for **every** extension present in the package. SHOULD declare defaults for common image extensions used under `pages/` (`png`, `jpg`, `jpeg`, `webp`), for audio/video extensions used under `audio/` / `video/` (e.g. `mp3` → `audio/mpeg`, `m4a` → `audio/mp4`, `ogg`/`opus` → `audio/ogg`, `wav` → `audio/wav`, `flac` → `audio/flac`, `mp4` → `video/mp4`, `webm` → `video/webm`, `mkv` → `video/x-matroska`, `mov` → `video/quicktime`), and for `.rels` parts. This media type may be registered with the Internet Assigned Numbers Authority (IANA) in a future revision; conformance does not depend on registration.

Example:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="png" ContentType="image/png"/>
  <Default Extension="mp3" ContentType="audio/mpeg"/>
  <Default Extension="mp4" ContentType="video/mp4"/>
  <Override PartName="/document.xml" ContentType="application/vnd.doclang.document+xml"/>
</Types>
```

##### `_rels/.rels` (required)

Package-level relationships. MUST contain exactly one relationship of type `http://doclang.ai/ns/package/2026/relationships/document` targeting `document.xml`. MAY contain one relationship of type `http://doclang.ai/ns/package/2026/relationships/source` and, only together with it, one of type `http://doclang.ai/ns/package/2026/relationships/source-metadata` (see [Original source](#original-source-optional)).

Example:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1"
    Type="http://doclang.ai/ns/package/2026/relationships/document"
    Target="document.xml"/>
</Relationships>
```

##### `document.xml` (required)

The main part: a valid DocLang instance. Top-level `<page_break/>` elements separate pages; `<location>` coordinates are page-relative.

##### `pages/` (optional)

Optional raster images for review. Name files `{N}.{png|jpg|jpeg|webp}` with 1-based `N`. Gaps are allowed.

##### `audio/` (optional)

##### `video/` (optional)

Optional whole-track media. Name files `{N}.{ext}` where `N` is the 1-based position of the corresponding [`<track>`](#track) in document reading order (counting every `<track>`, including nested ones). A track has a whole-track audio recording when `audio/{N}.*` is present, and a whole-track video recording when `video/{N}.*` is present — either, both, or neither. At most one file per track per modality. Gaps are allowed; `N` MUST NOT exceed the number of `<track>` elements in the DocLang instance.

##### `assets/` (optional)

Optional payloads referenced by relative references in DocLang markup.

This directory may contain picture images, track covers, cue frames, audio clips, and other referenced payloads. Filenames and subdirectory names within `assets/` are application-defined. For example, `<src uri="assets/pictures/chart.svg"/>` identifies the part `assets/pictures/chart.svg`.

Asset filenames do not establish an association with a document element: the association is established by the relative reference. In particular, there is no positional correspondence between an asset filename and the position of a `<picture>`, `<cover>`, `<frame>`, or `<audio>` element.

Whole-track recordings use `audio/` and `video/` as specified above. Per-cue media fragments are referenced independently through `<src>`. DocLang does not reserve separate top-level `pictures/`, `frames/`, `covers/`, or `tracks/` directories.

##### `annotations/` (optional)

Optional annotations and derived documents associated with the main DocLang instance.

Annotation parts supplement `document.xml`; they do not replace it or change its reading order. A reader that does not support annotation parts MAY process the main document independently.

The following part names are reserved:

| Part | Definition | Representation |
|------|------------|----------------|
| `annotations/properties.csv` | Records properties assigned to elements in the main document, such as language or classification labels. | CSV table. |
| `annotations/instances.csv` | Records located annotation occurrences in the main document, such as mentions of named entities or terms. | CSV table. |
| `annotations/entities.csv` | Records entities associated with the document, potentially aggregating multiple occurrences. | CSV table. |
| `annotations/relations.csv` | Records named semantic relations between annotated subjects. | CSV table. |
| `annotations/summary.dclg` | Provides a derived summary of the main document. | DocLang instance. |
| `annotations/toc.dclg` | Provides a table of contents referring to elements in the main document. | DocLang instance with the additional constraints below. |
| `annotations/concepts.dclg` | Describes concepts associated with the main document. | DocLang instance. |
| `annotations/references.dclg` | Provides bibliographic references associated with the main document. | DocLang instance. |

Each part is optional. The presence of one part does not require the presence of the others.

CSV parts MUST be declared with content type `text/csv`. DocLang sidecar parts MUST be declared with content type `application/vnd.doclang.document+xml`.

###### Annotation CSV headers

Each annotation CSV part MUST contain a header record whose field names and order match the corresponding header below exactly. Field names are case-sensitive. Every subsequent record MUST contain the same number of fields as the header. A table with no data records MAY consist of its header alone.

`annotations/properties.csv`:

```csv
type,xpath,label,confidence
```

| Header | Definition |
|--------|------------|
| `type` | The category of property assigned to the document element, such as language or classification. |
| `xpath` | The absolute element path in `document.xml` identifying the element to which the property applies. |
| `label` | The value assigned to the property, such as `en` for a language property. |
| `confidence` | The producer's numerical confidence score for assigning this property value to the identified element. |

`annotations/instances.csv`:

```csv
type,subtype,xpath,conf,ehash,ihash,char_i,char_j,name,original
```

| Header | Definition |
|--------|------------|
| `type` | The primary category of the annotation occurrence, such as a named entity or term. |
| `subtype` | A finer classification within `type`, or an empty value when no finer classification is assigned. |
| `xpath` | The absolute element path in `document.xml` identifying the element whose text contains the occurrence. |
| `conf` | The producer's numerical confidence score for this annotation occurrence. |
| `ehash` | An unsigned 64-bit hash identifying the entity associated with the occurrence, shared with that entity's `ehash` in `annotations/entities.csv` when present. |
| `ihash` | An unsigned 64-bit hash identifying this particular occurrence, allowing occurrences of the same entity to be distinguished. |
| `char_i` | The inclusive start offset of the occurrence in the text associated with `xpath`. |
| `char_j` | The exclusive end offset of the occurrence in the same text and offset convention as `char_i`. |
| `name` | The producer's normalized name for the entity represented by the occurrence. |
| `original` | The occurrence's source text before the normalization used to produce `name`. |

`annotations/entities.csv`:

```csv
type,subtype,name,ehash,count
```

| Header | Definition |
|--------|------------|
| `type` | The primary category of the entity, such as a named entity or term. |
| `subtype` | A finer classification within `type`, or an empty value when no finer classification is assigned. |
| `name` | The producer's normalized name for the entity represented by the record. |
| `ehash` | An unsigned 64-bit hash identifying the named entity across its annotation occurrences. |
| `count` | The number of occurrences attributed to this entity by the producer's aggregation procedure. |

`annotations/relations.csv`:

```csv
name,conf,hash_i,hash_j
```

| Header | Definition |
|--------|------------|
| `name` | The name of the semantic relation asserted between the two endpoints. |
| `conf` | The producer's numerical confidence score for the asserted relation. |
| `hash_i` | An unsigned 64-bit hash identifying the first endpoint of the relation. |
| `hash_j` | An unsigned 64-bit hash identifying the second endpoint of the relation. |

This annex defines the CSV part names, roles, header layouts, and field meanings. Confidence scales, name normalization, hash generation and collision handling, whether relation endpoints identify entities or occurrences, entity aggregation procedures, and the text extraction, offset units, and index origin used for `char_i` and `char_j` remain unspecified in this revision. The occurrence span uses the half-open interval `[char_i, char_j)`.

Semantic relations in `annotations/relations.csv` are distinct from OPC relationships. OPC relationship parts describe package relationships; they do not represent the document's semantic relation annotations.

###### Derived DocLang documents

Each `.dclg` annotation part MUST be a valid DocLang instance with its own `<doclang>` root.

A sidecar's role is established by its reserved package path. For example, `annotations/summary.dclg` contains a document-level derived summary; it is distinct from a `<summary>` property attached to an element in `document.xml`.

Except for the table-of-contents constraints below, this annex imposes no additional role-specific element structure on these documents.

###### Table of contents

The body of `annotations/toc.dclg` MUST contain only `<heading>` elements. Each heading MUST contain an `<href>` identifying its target in the main document.

The `href@uri` MUST begin with `#`, followed by a percent-encoded absolute element path. For this sidecar role, the path is evaluated against `document.xml`, rather than against the table-of-contents document.

Paths identify elements by name and 1-based position among siblings with the same name. For example, `#%2Fdoclang%5B1%5D%2Fheading%5B2%5D` identifies `/doclang[1]/heading[2]` in the main document.

Each target MUST resolve to an existing element. Heading order in the sidecar defines the table-of-contents order.

###### Consistency with the main document

Annotations and derived documents refer to a particular revision of the main document. Structural edits may invalidate element paths; textual edits may invalidate occurrence locations or derived content.

When modifying the main document, producers SHOULD update or remove affected annotation parts. Table-of-contents targets MUST continue to resolve in the resulting archive.

##### `governance/` (optional)

The root-level `governance/` directory is reserved for governance-related information associated with the document or package. This revision does not prescribe filenames, subdirectories, formats, or required parts within this directory.

Readers MAY ignore governance parts they do not recognize. Each part MUST have a content type declared through the package's OPC metadata.

##### Original source (optional)

An archive MAY carry the original document from which the main DocLang instance was produced (e.g. a PDF, a word-processing document or an audio recording), its bytes unmodified (no base64 encoding). Its part is identified by the package relationship of type `http://doclang.ai/ns/package/2026/relationships/source` in `_rels/.rels`. Consumers MUST locate the original source through this relationship and MUST NOT rely on the part's path. The relationship MUST target a part of the archive (not an external resource), and that part MUST have a content type in `[Content_Types].xml`, through a `<Default>` for its extension or an `<Override>` for its path.

Producers SHOULD store the original source:

- as `/source.<ext>`, where `<ext>` is the extension of the original file name, or its last two extensions (e.g. `/source.tar.gz`), so that a `<Default>` for the last extension declares its content type;
- as `/source`, with an `<Override>`, when the original has no reliable extension;
- or, when the archive already contains the same bytes (e.g. converting a single MP3 file whose bytes are also `audio/1.mp3`, or an asset), by targeting that part, without a second copy.

The name of the part is only a storage name: it does not convey the original file name. A producer MAY record the original file name in a **source descriptor**: an XML part identified by the package relationship of type `http://doclang.ai/ns/package/2026/relationships/source-metadata`, which MUST NOT be present without the `source` relationship. The descriptor has the content type `application/vnd.doclang.source-metadata+xml`, and its root element is `source` in the namespace `http://doclang.ai/ns/package/2026/source-metadata`, with an optional `name` attribute holding the original file name. Consumers SHOULD ignore attributes and child elements of the descriptor that they do not recognize. Recommended part name: `/source-metadata.xml`. Without a descriptor, the original file name is unknown.

Example, for an archive produced from a single recording `episode-12.mp3`, whose bytes are also the whole-track audio of the first track. `_rels/.rels`:

```xml
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1"
    Type="http://doclang.ai/ns/package/2026/relationships/document"
    Target="document.xml"/>
  <Relationship Id="rId2"
    Type="http://doclang.ai/ns/package/2026/relationships/source"
    Target="audio/1.mp3"/>
  <Relationship Id="rId3"
    Type="http://doclang.ai/ns/package/2026/relationships/source-metadata"
    Target="source-metadata.xml"/>
</Relationships>
```

`[Content_Types].xml`:

```xml
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <!-- … -->
  <Default Extension="mp3" ContentType="audio/mpeg"/>
  <Override PartName="/source-metadata.xml" ContentType="application/vnd.doclang.source-metadata+xml"/>
</Types>
```

`source-metadata.xml`:

```xml
<source xmlns="http://doclang.ai/ns/package/2026/source-metadata" name="episode-12.mp3"/>
```

#### Page alignment

Review tools split markup (excluding `<head>`) on `<page_break/>`; segment *N* corresponds to page *N*. Page count is determined by markup: the number of `<page_break/>` elements plus one. Page images are optional and individual gaps are allowed, but page files must not exceed this count (e.g. two `<page_break/>` elements define three pages, so `4.png` is out of bounds).

#### Track alignment

The *N*-th [`<track>`](#track) in the DocLang instance aligns with `audio/{N}.*` and/or `video/{N}.*` when present. A cue block's timestamps are then playback offsets into that file, measured from its start (`00:00:00.000`). Per-cue [`<frame>`](#frame) and [`<audio>`](#audio) fragments are independent references (via [`<src>`](#src)) and are not derived from the whole-track files. A track with neither an `audio/` nor a `video/` entry is simply a transcript whose timestamps refer to a recording the archive does not carry. Cue blocks without a start time have no offset into the whole-track files.

### Annex C (informative): Recommendations

This appendix is informative and does not define conformance requirements.

#### Recommended labels

##### Pictures

For the `label@value` of `<picture>` elements, we recommend using the values defined below:

| Context | Recommended values |
| --- | --- |
| `<picture class="chart">` | `bar_chart`, `box_plot`, `flow_chart`, `line_chart`, `pie_chart`, `scatter_plot` |
| else, i.e. `<picture class="undefined">` (default) | `full_page_image`, `page_thumbnail`, `photograph`, `chemistry_structure`, `bar_code`, `icon`, `logo`, `qr_code`, `signature`, `stamp`, `engineering_drawing`, `screenshot_from_computer`, `screenshot_from_manual`, `geographical_map`, `topographical_map`, `calendar`, `crossword_puzzle`, `music` |

Additional special cases:
- `other`: use when the picture was examined but does not fit any of the recommended values from above (e.g. a chart that is not bar/box/flow/line/pie/scatter).
- `undefined`: use when classification has not been performed (default [`label@value`](#label)).

Note: [`picture@class="undefined"`](#picture) (default picture type) and `label@value="undefined"` (unclassified subclass) are independent.

##### Code

For the `label@value` of `<code>` elements, we recommend using the values defined below:

| Context | Recommended values |
| --- | --- |
| `<code>` | [Linguist](https://github.com/github-linguist/linguist/blob/v9.5.0/lib/linguist/languages.yml) v9.5.0 language keys (e.g. `Python`) |

Additional special cases:
- `other`: use when the code was examined but does not match any of the recommended values from above.
- `undefined`: use when classification has not been performed (default [`label@value`](#label)).

#### Representing scripts, symbols and math

Text that is raised, lowered or mathematical can often be written in several equivalent ways in DocLang. Producers SHOULD use one representation per case, following this principle:

- A [`<formula>`](#formula) is a mathematical expression written in full LaTeX: a span containing a variable, an operator or a relation, judged on the whole span rather than on the scripted token alone. An expression SHOULD be captured as one formula: it SHOULD NOT be split into several formulas, nor combined with [`<superscript>`](#superscript), [`<subscript>`](#subscript) or Unicode math characters.
- Everything else is typography: [`<superscript>`](#superscript) or [`<subscript>`](#subscript) when the source raises or lowers it, and a plain Unicode character for a symbol that is a character of its own (`°`, `™`, `μ`). Producers SHOULD NOT use Unicode superscript and subscript characters (`²`, `₂`, `ⁿ`).

| Case | Recommended | How to tell |
| --- | --- | --- |
| Expression: `2x+b`, `∠ABC = 90°`, `f(x)=x²` | one `<formula>`, all LaTeX: `<formula>\angle ABC = 90^{\circ}</formula>`; not split, as in `<formula>2x</formula><superscript>2</superscript>` | contains a variable, an operator or a relation |
| Variable with a script: `x²`, `Iₙ`, `R²` | `<formula>x^{2}</formula>`, `<formula>I_{n}</formula>` | a single letter with a script, used as a symbol rather than as chemistry, a unit or a mark |
| Bare letter as a quantity: `x` in "for small x" | `<formula>x</formula>` | it stands for a quantity |
| Bare letter as a label: `a)`, `(b)`, `A` starting a list item | [`<marker>`](#marker) for the label of a list item, otherwise plain text | it starts or names an item |
| Bare letter otherwise: a name such as `option B`, or a letter whose role is unclear | plain text | neither a quantity nor a label |
| Greek letters | as math, in LaTeX inside the `<formula>` (`<formula>\alpha</formula>`, `<formula>\sigma = 0.3</formula>`); otherwise the Unicode character (`α-helix`, `5 μm`, `TNF-α`, labels such as `α)`) | as for any other letter |
| Scientific notation: `3 × 10⁻⁵` | `<formula>3 \times 10^{-5}</formula>` | a number, `×` and a power of ten; a unit after it stays text |
| Chemistry: `CO₂`, `H₂O`, `Ca²⁺` | `CO<subscript>2</subscript>`, `Ca<superscript>2+</superscript>` | upright element symbols; a chemical equation with `+` and `→` is a formula |
| Isotopes: `¹³C` | `<superscript>13</superscript>C` | as chemistry |
| Units: `km²`, `cm⁻¹`, `kg m⁻³` | `km<superscript>2</superscript>` | an upright unit after a number or a slash |
| Marks, e.g. reference, cross-reference, footnote or significance marks: `Smith¹`, `2.71ᵇ` | `Smith<superscript>1</superscript>`, `2.71<superscript>b</superscript>` | marks a word, a name or a value |
| Ordinals: `30th`, `1er` | following the source wherever possible: `30<superscript>th</superscript>` if raised, `30th` if not | how the source writes it |
| Degrees: `90°`, `37 °C` | `90°`, `37 °C`; not look-alike characters (`◦`, `˚`, `º`, `∘`) or a raised `o` | a number followed by a degree sign |
| `℃`, `℉` | `°C`, `°F` | always |
| Tolerances: `20 °C ± 5 °C` | plain text | numbers with units and no variable |
| `™`, `®`, `©` | the character; not `<superscript>TM</superscript>` | always |

Whether a letter is italic or upright, or a script raised in the source, can only be judged from the rendered source. Where the source is not available, as for a document converted from markup, producers SHOULD rely on the context instead.

Example:

```xml
<text>
  We measured <formula>x^{2}</formula> and <formula>2x^{2} + b</formula>
  for the parameter <formula>\alpha</formula> with <formula>p &lt; 0.05</formula>
  at 37 °C, using 3 mg of <superscript>13</superscript>C-labelled CO<subscript>2</subscript>
  per km<superscript>2</superscript> in the α-helix study by Smith<superscript>1</superscript>
  for the 2<superscript>nd</superscript> time with Teflon™.
</text>
```

#### Custom vocabulary naming and namespacing

Content inside [`<custom>`](#custom) is implementation-defined and not governed by this document.
To improve interoperability and reduce naming collisions, the following recommendations apply:

- Producers of shared custom vocabularies SHOULD use formal XML namespaces with stable namespace URIs.
- Processors SHOULD treat the namespace URI as the namespace identifier and MUST NOT assume semantic meaning from prefix names alone.
- For private or local use where formal namespaces are not used, producers SHOULD use collision-resistant element names prefixed with a stable organization or project identifier (e.g. `acme_`).
- Producers SHOULD avoid ambiguous generic names such as `item`, `meta`, or `data` unless these are clearly scoped by namespace or equivalent prefixing.
- Producers SHOULD document custom vocabularies (intended meaning, value domains, and versioning policy) when documents are shared across tools or organizations.

#### Track timing

For the times of a [`<track>`](#track)'s cue blocks, producers SHOULD:

- assign a start time either to every cue block of a given track, or to none;
- in a track whose cue blocks have start times, put the cue blocks in non-decreasing order of start time and make the chapters begin at strictly increasing times.

#### Locations

For the [`<location>`](#location)s of an element head, producers SHOULD:

- make the area described overlap the page;
- keep the values of a bounding box (4 locations) within the page.

#### Token vocabulary

Below is a list of tokens that can be used for a DocLang-compliant tokenizer.

The token vocabulary trades off size and inference cost:
- For frequent elements such as `<location>` (often paired with semantic elements), the vocabulary defines one token per concrete instance — e.g. `<location value="0"/>`, `<location value="1"/>`, ..., `<location value="511"/>` — to reduce inference overhead.
  As [`<location>`](#location) values can lie outside the page (e.g. corners of a quadrilateral), a tokenizer MAY also define such tokens for a margin of values on either side of the page, e.g. `<location value="-51"/>`, ..., `<location value="562"/>` for a margin of 10% at resolution 512; how wide a margin to cover is a trade-off for model developers to make within their constraints, such as vocabulary size.
- For rare elements such as `<thread>`, the vocabulary uses separate tokens — e.g. `<thread thread_id="`, the id, `"/>` — to limit vocabulary growth at the cost of slightly more inference work.

| Token | Description |
| --- | --- |
| `<doclang>` | [`doclang`](#doclang) start |
| `</doclang>` | [`doclang`](#doclang) end |
| `<page_break/>` | [`page_break`](#page_break) |
| `"/>` | end of self-closing element with attributes |
| `<text>` | [`text`](#text) start |
| `</text>` | [`text`](#text) end |
| `<heading>` | level-1 [`heading`](#heading) start |
| `<heading level="2">` | level-2 [`heading`](#heading) start |
| `<heading level="3">` | level-3 [`heading`](#heading) start |
| `<heading level="4">` | level-4 [`heading`](#heading) start |
| `<heading level="5">` | level-5 [`heading`](#heading) start |
| `<heading level="6">` | level-6 [`heading`](#heading) start |
| `</heading>` | [`heading`](#heading) end |
| `<footnote>` | [`footnote`](#footnote) start |
| `</footnote>` | [`footnote`](#footnote) end |
| `<page_header>` | [`page_header`](#page_header) start |
| `</page_header>` | [`page_header`](#page_header) end |
| `<page_footer>` | [`page_footer`](#page_footer) start |
| `</page_footer>` | [`page_footer`](#page_footer) end |
| `<field_region>` | [`field_region`](#field_region) start |
| `</field_region>` | [`field_region`](#field_region) end |
| `<list>` | unordered [`list`](#list) start |
| `<list class="ordered">` | ordered [`list`](#list) start |
| `</list>` | [`list`](#list) end |
| `<table>` | [`table`](#table) start |
| `</table>` | [`table`](#table) end |
| `<index>` | [`index`](#index) start |
| `</index>` | [`index`](#index) end |
| `<formula>` | [`formula`](#formula) start |
| `</formula>` | [`formula`](#formula) end |
| `<code><label value="` | start of [`code`](#code) with [`label`](#label) |
| `</code>` | [`code`](#code) end |
| `<picture><label value="` | start of [`picture`](#picture) with [`label`](#label) |
| `<picture class="chart"><label value="` | start of chart [`picture`](#picture) with [`label`](#label) |
| `</picture>` | [`picture`](#picture) end |
| `<marker>` | [`marker`](#marker) start |
| `</marker>` | [`marker`](#marker) end |
| `<group>` | [`group`](#group) start |
| `</group>` | [`group`](#group) end |
| `<surface>` | [`surface`](#surface) start |
| `</surface>` | [`surface`](#surface) end |
| `<field_heading>` | level-1 [`field_heading`](#field_heading) start |
| `<field_heading level="2">` | level-2 [`field_heading`](#field_heading) start |
| `<field_heading level="3">` | level-3 [`field_heading`](#field_heading) start |
| `<field_heading level="4">` | level-4 [`field_heading`](#field_heading) start |
| `<field_heading level="5">` | level-5 [`field_heading`](#field_heading) start |
| `<field_heading level="6">` | level-6 [`field_heading`](#field_heading) start |
| `</field_heading>` | [`field_heading`](#field_heading) end |
| `<field_item>` | [`field_item`](#field_item) start |
| `</field_item>` | [`field_item`](#field_item) end |
| `<key>` | [`key`](#key) start |
| `</key>` | [`key`](#key) end |
| `<value>` | read-only [`value`](#value) start |
| `<value class="fillable">` | fillable [`value`](#value) start |
| `</value>` | [`value`](#value) end |
| `<hint>` | [`hint`](#hint) start |
| `</hint>` | [`hint`](#hint) end |
| `<caption>` | [`caption`](#caption) start |
| `</caption>` | [`caption`](#caption) end |
| `<description>` | [`description`](#description) start |
| `</description>` | [`description`](#description) end |
| `<summary>` | [`summary`](#summary) start |
| `</summary>` | [`summary`](#summary) end |
| `<thread thread_id="` | [`thread`](#thread) with `thread_id` attribute start |
| `<xref thread_id="` | [`xref`](#xref) with `thread_id` attribute start |
| `<href uri="` | [`href`](#href) with `uri` attribute start |
| `<custom>` | [`custom`](#custom) start |
| `</custom>` | [`custom`](#custom) end |
| `<layer value="` | [`layer`](#layer) with `value` attribute start |
| `<src uri="` | [`src`](#src) with `uri` attribute start |
| `<tabular>` | [`tabular`](#tabular) start |
| `</tabular>` | [`tabular`](#tabular) end |
| `<checkbox class="unselected"/>` | unselected [`checkbox`](#checkbox) |
| `<checkbox class="selected"/>` | selected [`checkbox`](#checkbox) |
| `<redaction/>` | [`redaction`](#redaction) |
| `<content>` | [`content`](#content) start |
| `</content>` | [`content`](#content) end |
| `<![CDATA[` | CDATA section start |
| `]]>` | CDATA section end |
| `<bold>` | [`bold`](#bold) start |
| `</bold>` | [`bold`](#bold) end |
| `<italic>` | [`italic`](#italic) start |
| `</italic>` | [`italic`](#italic) end |
| `<underline>` | [`underline`](#underline) start |
| `</underline>` | [`underline`](#underline) end |
| `<strikethrough>` | [`strikethrough`](#strikethrough) start |
| `</strikethrough>` | [`strikethrough`](#strikethrough) end |
| `<superscript>` | [`superscript`](#superscript) start |
| `</superscript>` | [`superscript`](#superscript) end |
| `<subscript>` | [`subscript`](#subscript) start |
| `</subscript>` | [`subscript`](#subscript) end |
| `<handwriting>` | [`handwriting`](#handwriting) start |
| `</handwriting>` | [`handwriting`](#handwriting) end |
| `<rtl>` | [`rtl`](#rtl) start |
| `</rtl>` | [`rtl`](#rtl) end |
| `<fcel/>` | [`fcel`](#fcel) |
| `<ecel/>` | [`ecel`](#ecel) |
| `<ched/>` | [`ched`](#ched) |
| `<rhed/>` | [`rhed`](#rhed) |
| `<corn/>` | [`corn`](#corn) |
| `<srow/>` | [`srow`](#srow) |
| `<lcel/>` | [`lcel`](#lcel) |
| `<ucel/>` | [`ucel`](#ucel) |
| `<xcel/>` | [`xcel`](#xcel) |
| `<nl/>` | [`nl`](#nl) |
| `<ldiv/>` | [`ldiv`](#ldiv) |
| `<ldiv><marker>` | start of [`ldiv`](#ldiv) with [`marker`](#marker) |
| `</marker></ldiv>` | end of [`ldiv`](#ldiv) with [`marker`](#marker) |
| `<track>` | [`track`](#track) start |
| `</track>` | [`track`](#track) end |
| `<bdiv/>` | [`bdiv`](#bdiv) cue-block delimiter |
| `<cover>` | [`cover`](#cover) start |
| `</cover>` | [`cover`](#cover) end |
| `<frame>` | [`frame`](#frame) start |
| `</frame>` | [`frame`](#frame) end |
| `<audio>` | [`audio`](#audio) start |
| `</audio>` | [`audio`](#audio) end |
| `<voice>` | [`voice`](#voice) start |
| `</voice>` | [`voice`](#voice) end |
| `<chapter>` | [`chapter`](#chapter) start |
| `</chapter>` | [`chapter`](#chapter) end |
| `<hours value="` | [`hours`](#hours) with `value` attribute start (out-of-range values) |
| `<minutes value="` | [`minutes`](#minutes) with `value` attribute start (out-of-range values) |
| `<seconds value="` | [`seconds`](#seconds) with `value` attribute start (out-of-range values) |
| `<msecs value="` | [`msecs`](#msecs) with `value` attribute start (out-of-range values) |
| `<location value="0"/>`, `<location value="1"/>`, ..., `<location value="511"/>` | [`location`](#location) tokens with values from 0 to 511 |
| `<hours value="0"/>`, `<hours value="1"/>`, ..., `<hours value="23"/>` | [`hours`](#hours) tokens with values from 0 to 23 |
| `<minutes value="0"/>`, `<minutes value="1"/>`, ..., `<minutes value="59"/>` | [`minutes`](#minutes) tokens with values from 0 to 59 |
| `<seconds value="0"/>`, `<seconds value="1"/>`, ..., `<seconds value="59"/>` | [`seconds`](#seconds) tokens with values from 0 to 59 |
| `<msecs value="0"/>`, `<msecs value="10"/>`, ..., `<msecs value="990"/>` | [`msecs`](#msecs) tokens with values in multiples of 10 from 0 to 990 |

### Annex D (informative): Future extensions

These features are considered for future versions of Doclang.

#### Horizontal threading

Horizontal threading enables linking related content across the horizontal axis in page or table layouts. The `h_thread` element supports this by explicitly connecting content (like table rows or columns) that spans multiple pages, ensuring these threads remain structured and traceable.

#### Explicitly wrapped repetitive items

Repetitive structures currently rely on a bare delimiter plus unwrapped content: `<ldiv/>` for [list](#list) items, cell tokens for [table](#table) cells, and `<bdiv/>` for [track](#track) cue blocks. A future revision may allow each item to alternatively be written as an explicit wrapper element carrying its own element head, in a way that stays backward compatible with the delimiter form and remains consistent across all three modalities.

#### Multi-part track media

The [archive format](#annex-b-normative-doclang-archive-format) carries at most one whole-track file per [`<track>`](#track) per modality (`audio/{N}.*`, `video/{N}.*`). A future revision may add a backward-compatible form for media split into ordered segments (e.g. an `audio/{N}/` directory plus a small manifest giving each segment's start offset), for very long recordings or capture that was paused and resumed.

#### Metadata

##### `<head>`

Document-level metadata is contained in the optional `<head>` element.

Below we list the reserved core metadata elements to be used within `<head>`:

- `title`
- each `author` element can optionally begin with one or more `affiliation` elements
- `date`
- `page_size`, the actual page size. An element without the `page_no` attribute defines the default size for all pages, when `page_no` is specified it is counted from 1.
- `language`, Identifies the (human) language of the document, e.g., English, German, French, Spanish, Japanese. The content MUST be an [ISO 639-3](https://iso639-3.sil.org/about) language identifier. Optional attributes: `classifier` (the tool/method used, e.g., fastText) and `score` (confidence in [0, 1]). Multiple `language` entries MAY be provided.
- `generated_by`, upstream pipeline information, e.g. vision language model (VLM) ID
- `topic`, topic that the document is most likely to fall in such as Science and Technology, Legal, etc. The topics should preferrably come from some taxonomy. Classifier defines the classifier used for classifying into the given topic and score is the confidence score of classifier and 0<=Scores<=1. This can be one or more.
- `summary`, a summary of the document (document-level; distinct from element-head [`<summary>`](#summary) on individual components)
- `document_hash`, Hash of the source document, whereas hash_function defines the algorithm used to compute the hash, e.g., SHA2. This can be one or more.

Here is an example:

```xml
<doclang>
  <head>
    <!-- reserved elements -->
    <title>My Company's Annual Report</title>
    <author_info>
      <author>Author 1 Name</author>
      <author>
        <affiliation>Affiliation A</affiliation>
        <affiliation>Affiliation B</affiliation>
        Author 2 Name
      </author>
    </author_info>
    <date>2024-01-01</date>
    <language classifier="fastText" score="0.7">eng</language>
    <language classifier="fastText" score="0.2">spa</language>
    <topic topic_taxonomy="taxonomy" score="0.5">Technology</topic>
    <topic topic_taxonomy="taxonomy" score="0.5">Math</topic>
    <document_hash hash_function="sha256sum">75f2db0c6124527bf6dd48440f95fc864a5108d28517633f937923a7d8199185</document_hash>
    <summary>This is a summary of the document</summary>
    <generated_by>example_vlm_org/example_vlm_name</generated_by>
    <default_resolution width="512" height="512"/>
    <page_size width="612" height="792"/>
    <page_size page_no="4" width="792" height="612"/>

      <!-- examples of custom elements -->
    <my_company_hap_filter_hate>0.1</my_company_hap_filter_hate>
    <my_company_hap_filter_abuse>0.1</my_company_hap_filter_abuse>
    <my_company_hap_filter_profanity>0.1</my_company_hap_filter_profanity>
  </head>
  <!-- document content -->
</doclang>
```

###### Governance and compliance metadata

In addition to the core metadata elements, publishers can optionally provide metadata pertaining to governance and compliance.
These elements allow the communication of acceptable use, policy, licensing, contact information and compliance requirements.

Governance and compliance metadata MUST be expressed at the document level inside `<head>` and MAY be overridden at component level for finer-grained control.

###### Standards reference and interpretation

The standards referenced throughout this Governance and Compliance section are provided to support alignment, interpretation, and interoperability.
They are **informative**, not normative, unless explicitly stated otherwise.

These references are intended to:
- Clarify regulatory or industry concepts reflected by the metadata elements
- Assist implementers in mapping DocLang governance signals to existing compliance programs
- Avoid re-defining legal or regulatory obligations within this document

DocLang governance metadata does **not** claim conformance to any listed framework by itself.
Rather, it provides structured, machine-readable signals that downstream systems MAY use to support compliance, risk management, and audit workflows.

The following standards and regulations are commonly referenced:

| Standard / Regulation | Scope and relevance |
|---|---|
| **GDPR (EU General Data Protection Regulation)** | Governs processing of personal data, including lawful basis, purpose limitation, data minimization, retention, data subject rights, and cross-border transfer obligations. |
| **EU AI Act** | Establishes obligations related to AI system risk categories, data governance, transparency, and human oversight for AI systems placed on or used within the EU. |
| **ISO/IEC 27001** | International standard for information security management systems (ISMS), covering access control, asset management, logging, and security controls. |
| **ISO/IEC 27701** | Extension to ISO/IEC 27001 focused on privacy information management (PIMS), including controller/processor roles and personal data handling. |
| **ISO/IEC 23894** | Guidance on AI risk management, including lifecycle governance, human oversight, and accountability for AI systems. |
| **HIPAA (Health Insurance Portability and Accountability Act)** | U.S. regulation governing protected health information (PHI), including privacy, security, and breach notification requirements. |
| **PCI DSS (Payment Card Industry Data Security Standard)** | Security standard for handling payment card data, including storage, processing, and transmission controls. |
| **FedRAMP** | U.S. government program defining security requirements for cloud services used by federal agencies. |

Where multiple standards are referenced for a single metadata element, the intent is to indicate conceptual alignment rather than impose cumulative obligations.
Implementers SHOULD consult authoritative sources and legal counsel to determine applicability within their specific legal and regulatory context.

###### Governance narrative and flow

Governance metadata is intended to travel with the DocLang instance and provide downstream systems with machine-readable constraints.
The diagram below illustrates how the four governance areas map to common document-to-AI workflows.

<img src="resources/governance_workflow.png">

###### Naming and terminology conventions

This section uses the following terminology consistently:

- **RAG** refers to retrieval-augmented generation workflows that embed/index content and retrieve it at inference time.
- **Extraction** refers to producing structured outputs (fields/records) derived from document content.
- **Training** refers to using content for model training, fine-tuning, evaluation, or benchmarking.
- **Artifacts** refers to derived outputs created by processing the DocLang instance (e.g., extracted datasets, embeddings/indexes, caches, training datasets).

Where an element carries an enumerated value (e.g., `pii_status`, `rag_embedding_scope`), implementations SHOULD use a controlled vocabulary.
Where an element carries a boolean, implementations SHOULD use explicit `true` / `false` values.

###### Governance overview

Governance metadata is intended to be machine-actionable: it should enable downstream systems (including AI systems) to determine what is permitted, under what constraints, and with what obligations.

###### Licensing and rights

- `licenses` Indicate one or more licenses covering use of the DocLang instance.

###### Data classification and privacy posture

- `data_classification` One or more data classifications can be given for the document content.
  In general, data classification is not globally standardized. Organizations usually define a classification system suitable for their respective mission.
  These elements allow an organization to classify document sensitivity in their own terms.

###### Acceptable use and purpose limitation

- `acceptable_use` Organizations may express acceptable use cases for the provided document data.

###### Stewardship and contact

- `stewardship` Provides the name of a person and/or organization with governance responsibility at the owning organization.

###### Access control policy

- `access_policy` Provides the ability to express access policy as well as enumerate roles allowed to access the data.
  Similar to data classification, there are no standards specifying role semantics.
  This element allows organizations to describe access policy and roles in their own terms.

###### Retention and deletion

- `retention_policy` Allows organizations to state retention objectives.

###### Compliance frameworks

- `compliance_requirements` States the compliance frameworks (regulatory or industrial) governing the lifecycle and use of the documents.

###### Privacy and personally identifiable information (PII) controls

This subsection defines governance signals related to personal data detection, sensitivity, and permitted handling.
Implementations SHOULD use these elements to drive privacy-aware processing (e.g., redaction, restricted access, minimization).

The following optional elements MAY be provided to describe personal data presence, sensitivity, permitted processing, and privacy-related obligations.
Unless otherwise required by an implementation, these elements are intended to be expressed at the document level inside `<head>`.

| Element | Purpose | Standards alignment (non-exhaustive) |
|---|---|---|
| `pii_status` | Indicates whether the DocLang instance contains PII. | ISO 27701; ISO 27001 A.5/A.8; GDPR Art. 4(1), 5(1) |
| `pii_sensitivity_level` | Classifies the sensitivity level of detected PII. | ISO 27701; GDPR Art. 9–10 |
| `pii_source_type` | Identifies the origin/source of PII (e.g., provided by user, derived, third-party). | GDPR Art. 13–14 |
| `controller_processor_role` | Defines the organizational role for processing (controller/processor or equivalent). | GDPR Art. 24–28 |
| `pii_processing_purpose` | Specifies the purpose of processing (purpose limitation). | GDPR Art. 5(1)(b), Art. 6 |
| `pii_lawful_basis` | Records lawful basis for processing. | GDPR Art. 6(1) |
| `special_category_condition` | Condition for processing special-category data (if applicable). | GDPR Art. 9(2) |
| `pii_minimisation_status` | Indicates whether minimisation has been applied (data minimisation / privacy by design). | GDPR Art. 5(1)(c), Art. 25 |
| `pii_transformation_level` | Indicates transformation applied to PII (e.g., redacted, masked, pseudonymized). | GDPR Recital 26; GDPR Art. 4(5) |
| `reidentification_risk` | Expresses assessed risk of re-identification where transformations are used. | ISO 27701; GDPR Recital 26 |
| `access_control_level` | Required access tier/controls for handling this DocLang instance. | ISO 27001 A.9; GDPR Art. 32 |
| `ai_use_restriction` | Indicates allowed AI uses or prohibitions for the content of this DocLang instance. | GDPR Art. 5(1)(b–c) |
| `cross_border_transfer_status` | Indicates whether cross-border transfers occur/are allowed. | GDPR Art. 44–49 |
| `transfer_mechanism` | Indicates transfer mechanism where applicable (e.g., adequacy, SCCs). | GDPR Art. 45–47 |
| `retention_category` | Indicates retention category for personal data contained in the DocLang instance. | GDPR Art. 5(1)(e) |
| `dsr_impact_flag` | Signals potential impact on the handling of data subject rights (DSR). | GDPR Art. 12–23 |
| `dpia_required` | Indicates whether a data protection impact assessment (DPIA) is required for intended processing. | GDPR Art. 35–36 |
| `children_pii_present` | Flags whether children’s data is present. | GDPR Art. 8 |
| `automated_decisioning_relevance` | Indicates whether automated decision-making/profiling obligations apply. | GDPR Art. 22 |
| `logging_monitoring_enabled` | Indicates whether logging/monitoring is enabled for access and processing (accountability/auditability). | ISO 27001 A.12/A.16; GDPR Art. 5(2) |

Implementations SHOULD define controlled vocabularies (and, where applicable, boolean conventions) for these elements.
If an organization already has established internal taxonomies for classification, purpose, lawful basis, access tiers, or transfer mechanisms, those SHOULD be used consistently.

###### Data extraction controls

This subsection defines governance signals that constrain automated extraction, transformation, and downstream use of extracted fields.
Implementations SHOULD use these elements to ensure purpose limitation and auditability of extraction.

The following optional elements MAY be provided to express constraints and obligations related to automated or manual data extraction from the DocLang instance.
These elements are intended to guide downstream systems that perform field extraction, transformation, enrichment, or export.
Unless otherwise required by an implementation, these elements SHOULD be expressed at the document level inside `<head>`, and MAY be overridden at component level for finer-grained control.

| Element | Purpose | Standards alignment (non-exhaustive) |
|---|---|---|
| `extraction_permitted` | Indicates whether automated data extraction is permitted at all. | GDPR Art. 5(1)(a,b); ISO 27701 |
| `extraction_scope` | Defines which parts or components of the DocLang instance may be extracted (e.g., full document, tables only, specific sections). | GDPR Art. 5(1)(b,c) |
| `extraction_purpose` | Specifies the allowed purpose(s) for extracted data. | GDPR Art. 5(1)(b); ISO 27701 |
| `extraction_granularity` | Indicates permitted level of granularity (e.g., aggregate only, field-level, record-level). | GDPR Art. 5(1)(c) |
| `pii_extraction_allowed` | Indicates whether PII may be included in extracted outputs. | GDPR Art. 6; ISO 27701 |
| `sensitive_data_extraction_allowed` | Indicates whether special-category or sensitive data may be extracted. | GDPR Art. 9–10 |
| `extraction_transformation_required` | Specifies required transformations during extraction (e.g., redaction, masking, pseudonymization). | GDPR Art. 25; Recital 26 |
| `extraction_output_constraints` | Constrains allowed output formats or destinations for extracted data. | ISO 27001 A.8; GDPR Art. 32 |
| `downstream_sharing_permitted` | Indicates whether extracted data may be shared with downstream systems or third parties. | GDPR Art. 5(1)(a,b); Art. 28 |
| `downstream_usage_restrictions` | Specifies restrictions on how extracted data may be used downstream. | GDPR Art. 5(1)(b) |
| `extraction_audit_required` | Indicates whether extraction activities must be logged and auditable. | GDPR Art. 5(2); ISO 27001 A.12 |
| `extraction_audit_retention` | Specifies retention period for extraction audit logs. | GDPR Art. 5(1)(e) |
| `human_in_the_loop_required` | Indicates whether human review/approval is required before or after extraction. | ISO 23894; ISO 27701 |
| `automated_decisioning_dependency` | Indicates whether extracted data feeds automated decision-making systems. | GDPR Art. 22 |

Implementations SHOULD define controlled vocabularies for scope, purpose, granularity, transformations, and output constraints.
Where extraction interacts with PII, these elements SHOULD be interpreted in conjunction with the Privacy and PII controls defined above.

###### RAG and retrieval controls

This subsection defines governance signals that constrain whether and how document content may be embedded, indexed, chunked, retrieved, and presented to models during retrieval-augmented generation.
Implementations SHOULD use these elements to control exposure, leakage risk, and attribution requirements.

The following optional elements MAY be provided to govern whether and how document content may be embedded, indexed, retrieved, and surfaced to models or users as part of retrieval-augmented generation (RAG) workflows.
These elements are intended to control exposure risk, attribution, and downstream use of retrieved content.
Unless otherwise required by an implementation, these elements SHOULD be expressed at the document level inside `<head>`, and MAY be overridden at component level for finer-grained control.

| Element | Purpose | Standards alignment (non-exhaustive) |
|---|---|---|
| `rag_permitted` | Indicates whether the DocLang instance may be used in RAG workflows at all. | GDPR Art. 5(1)(a,b); ISO 27701 |
| `rag_indexing_allowed` | Indicates whether the document content may be indexed or embedded for retrieval. | GDPR Art. 5(1)(b,c); ISO 27001 A.8 |
| `rag_embedding_scope` | Defines which parts or components of the DocLang instance may be embedded (e.g., full document, summaries only, specific sections). | GDPR Art. 5(1)(b,c) |
| `rag_chunking_constraints` | Specifies constraints on chunking strategy (e.g., max size, boundaries, semantic-only). | ISO 23894; privacy-by-design principles |
| `rag_query_restrictions` | Defines restrictions on the types of queries that may retrieve this content. | GDPR Art. 5(1)(b) |
| `rag_output_attribution_required` | Indicates whether attribution or citation is required when content is retrieved or surfaced. | ISO 27001 A.18; copyright best practice |
| `rag_output_transformation_required` | Specifies required transformations on retrieved content (e.g., summarization, redaction). | GDPR Art. 25; Recital 26 |
| `rag_pii_exposure_allowed` | Indicates whether retrieved content may expose PII. | GDPR Art. 6; Art. 32 |
| `rag_sensitive_data_exposure_allowed` | Indicates whether special-category or sensitive data may be exposed via retrieval. | GDPR Art. 9–10 |
| `rag_downstream_sharing_permitted` | Indicates whether retrieved content may be shared beyond the immediate RAG response. | GDPR Art. 5(1)(a,b); Art. 28 |
| `rag_caching_allowed` | Indicates whether retrieved content may be cached for performance or reuse. | ISO 27001 A.8; GDPR Art. 5(1)(e) |
| `rag_cache_retention` | Specifies retention period for cached embeddings or retrieved content. | GDPR Art. 5(1)(e) |
| `rag_audit_required` | Indicates whether retrieval events must be logged and auditable. | GDPR Art. 5(2); ISO 27001 A.12 |
| `rag_audit_retention` | Specifies retention period for RAG access and retrieval logs. | GDPR Art. 5(1)(e) |
| `rag_model_scope` | Restricts which models or model classes may access this content via RAG. | ISO 23894; internal governance |

Implementations SHOULD define controlled vocabularies for embedding scope, chunking constraints, query restrictions, and model scope.
Where RAG interacts with PII or sensitive data, these elements SHOULD be interpreted in conjunction with the Privacy and PII controls defined above.

###### Document training controls

This subsection defines governance signals that constrain whether and how document content may be used for training, fine-tuning, or evaluation of models.
Implementations SHOULD use these elements to ensure licensing compliance, privacy protection, provenance tracking, and alignment with regulatory and contractual obligations.

The following optional elements MAY be provided to govern whether and how document content may be used for model training, fine-tuning, evaluation, or benchmarking.
These elements are intended to ensure licensing compliance, privacy protection, provenance tracking, and alignment with regulatory and contractual obligations.
Unless otherwise required by an implementation, these elements SHOULD be expressed at the document level inside `<head>`, and MAY be overridden at component level for finer-grained control.

| Element | Purpose | Standards alignment (non-exhaustive) |
|---|---|---|
| `training_permitted` | Indicates whether the DocLang instance may be used for any form of model training or fine-tuning. | GDPR Art. 5(1)(a,b); ISO 27701 |
| `training_scope` | Defines which parts or components of the DocLang instance may be used for training (e.g., full document, summaries only, specific sections). | GDPR Art. 5(1)(b,c) |
| `training_purpose` | Specifies the intended purpose of training (e.g., general models, domain-specific models, evaluation only). | GDPR Art. 5(1)(b) |
| `training_model_type` | Restricts the types or classes of models that may be trained using this content. | ISO 23894; internal governance |
| `training_data_retention` | Specifies retention period for training datasets derived from this DocLang instance. | GDPR Art. 5(1)(e) |
| `training_dataset_reuse_allowed` | Indicates whether derived training datasets may be reused beyond the initial training purpose. | GDPR Art. 5(1)(b) |
| `training_derivative_sharing_permitted` | Indicates whether trained models or derivatives may be shared with third parties. | GDPR Art. 28; licensing obligations |
| `training_pii_included` | Indicates whether training data may include PII. | GDPR Art. 6; ISO 27701 |
| `training_sensitive_data_included` | Indicates whether special-category or sensitive data may be included in training. | GDPR Art. 9–10 |
| `training_transformation_required` | Specifies required transformations prior to training (e.g., anonymization, pseudonymization). | GDPR Art. 25; Recital 26 |
| `training_provenance_required` | Indicates whether provenance metadata must be retained for training records. | ISO 27001 A.12; AI accountability best practice |
| `training_audit_required` | Indicates whether training usage must be logged and auditable. | GDPR Art. 5(2); ISO 27001 A.12 |
| `training_audit_retention` | Specifies retention period for training-related audit logs. | GDPR Art. 5(1)(e) |
| `model_output_usage_constraints` | Specifies constraints on use of models trained on this content (e.g., internal-only, non-commercial). | Licensing and intellectual property (IP) best practice |
| `right_to_be_forgotten_applicability` | Indicates whether erasure obligations apply to trained models or datasets. | GDPR Art. 17; emerging AI guidance |

Implementations SHOULD define controlled vocabularies for training scope, purpose, model type, and transformation requirements.
Where training involves personal or sensitive data, these elements SHOULD be interpreted in conjunction with the Privacy and PII controls defined above.

###### Minimal and full governance profiles

Implementations may adopt either a minimal governance profile (recommended baseline) or a full governance profile (richer control surface).
These profiles are informative and provided to encourage consistent adoption.

**Minimal profile (recommended baseline)**

| Area | Recommended elements |
|---|---|
| Licensing & compliance | `licenses`, `compliance_requirements` |
| Classification & access | `data_classification`, `access_policy` (or `access_control_level` where used), `retention_policy` |
| PII | `pii_status`, `pii_sensitivity_level` (when `pii_status` is `present`) |
| Extraction | `extraction_permitted`, `pii_extraction_allowed` |
| RAG | `rag_permitted`, `rag_indexing_allowed`, `rag_pii_exposure_allowed` |
| Training | `training_permitted`, `training_pii_included` |

**Full profile (expanded control surface)**

The full profile includes the minimal profile plus additional elements from the PII, Extraction, RAG, and Training subsections to express:
- purpose limitation and lawful basis
- component-level scope constraints
- transformation requirements (redaction/masking/pseudonymization)
- caching/index retention and auditability
- model scope restrictions and provenance requirements

Producers SHOULD avoid emitting elements with ambiguous free-text values when a controlled vocabulary is available.

###### Example

Example use of the governance and compliance elements is shown below:

```xml
<doclang>
  <head>
    <!-- reserved elements -->
    <title>My Company's Annual Report</title>
    <author_info>
      <author>Author 1 Name</author>
    </author_info>
    <date>2024-01-01</date>
    <language classifier="fastText" score="0.7">eng</language>
    <topic topic_taxonomy="taxonomy" score="0.5">Technology</topic>
    <document_hash hash_function="sha256sum">75f2db0c6124527bf6dd48440f95fc864a5108d28517633f937923a7d8199185</document_hash>
    <summary>This is a summary of the document</summary>
    <generated_by>example_vlm_org/example_vlm_name</generated_by>

    <licenses>
      <license>https://www.apache.org/licenses/LICENSE-2.0</license>
    </licenses>

    <data_classification>
      <data_class>confidential</data_class>
      <data_class>personal information</data_class>
    </data_classification>

    <acceptable_use>
      <purpose>General-purpose language models</purpose>
      <purpose>Sales and marketing</purpose>
    </acceptable_use>

    <stewardship>
      <steward>
        <name>Charles Owens</name>
        <contact>abc@some.org</contact>
        <org>Dataset Organization</org>
      </steward>
    </stewardship>

    <access_policy>
      <policy>
        <ref>http://www.some.org/policies/AC-2345</ref>
        <roles>
          <role>viewer</role>
          <role>reader</role>
        </roles>
      </policy>
    </access_policy>

    <retention_policy>
      <policy>
        <ref>http://www.some.org/policies/AC-2345</ref>
        <retention_period unit="year">5</retention_period>
        <deletion_method>permanent secure deletion</deletion_method>
        <documentation>record deletion event, date, method and personnel responsible</documentation>
      </policy>
    </retention_policy>

    <compliance_requirements>
      <compliance_req>GDPR</compliance_req>
      <compliance_req>HIPAA</compliance_req>
      <compliance_req>FedRAMP</compliance_req>
      <compliance_req>PCI DSS</compliance_req>
      <compliance_req>EU AI Act</compliance_req>
    </compliance_requirements>

  </head>
  <!-- document content -->
</doclang>
```

###### Consolidated example (PII + extraction + RAG + training)

The following example illustrates a single `<head>` that combines Privacy and PII controls, Data extraction controls, RAG and retrieval controls, and Document training controls.
Implementations MAY choose to interpret these as organization-wide defaults for the DocLang instance, and MAY override at component level for finer-grained control.

```xml
<doclang>
  <head>
    <!-- core metadata (illustrative) -->
    <title>Customer Support Case File</title>
    <date>2025-01-15</date>
    <language classifier="fastText" score="0.92">eng</language>
    <generated_by>example_pipeline/doc_ingest_v2</generated_by>

    <!-- licensing / classification / compliance (existing governance elements) -->
    <licenses>
      <license>https://www.apache.org/licenses/LICENSE-2.0</license>
    </licenses>

    <data_classification>
      <data_class>confidential</data_class>
      <data_class>personal information</data_class>
    </data_classification>

    <acceptable_use>
      <purpose>Customer support automation</purpose>
      <purpose>Internal analytics</purpose>
    </acceptable_use>

    <compliance_requirements>
      <compliance_req>GDPR</compliance_req>
      <compliance_req>ISO/IEC 27001</compliance_req>
      <compliance_req>ISO/IEC 27701</compliance_req>
    </compliance_requirements>

    <!-- Privacy and PII controls -->
    <pii_status>present</pii_status>
    <pii_sensitivity_level>medium</pii_sensitivity_level>
    <pii_source_type>user_provided</pii_source_type>
    <controller_processor_role>controller</controller_processor_role>
    <pii_processing_purpose>case_resolution</pii_processing_purpose>
    <pii_lawful_basis>legitimate_interest</pii_lawful_basis>
    <pii_minimisation_status>applied</pii_minimisation_status>
    <pii_transformation_level>pseudonymized</pii_transformation_level>
    <reidentification_risk>low</reidentification_risk>
    <access_control_level>restricted</access_control_level>
    <ai_use_restriction>no_general_training</ai_use_restriction>
    <cross_border_transfer_status>not_permitted</cross_border_transfer_status>
    <retention_category>support_case_records</retention_category>
    <dsr_impact_flag>true</dsr_impact_flag>
    <dpia_required>false</dpia_required>
    <logging_monitoring_enabled>true</logging_monitoring_enabled>

    <!-- Data extraction controls -->
    <extraction_permitted>true</extraction_permitted>
    <extraction_scope>tables_and_forms_only</extraction_scope>
    <extraction_purpose>case_metrics</extraction_purpose>
    <extraction_granularity>field_level</extraction_granularity>
    <pii_extraction_allowed>false</pii_extraction_allowed>
    <sensitive_data_extraction_allowed>false</sensitive_data_extraction_allowed>
    <extraction_transformation_required>redact</extraction_transformation_required>
    <extraction_output_constraints>internal_systems_only</extraction_output_constraints>
    <downstream_sharing_permitted>false</downstream_sharing_permitted>
    <extraction_audit_required>true</extraction_audit_required>
    <extraction_audit_retention unit="day">90</extraction_audit_retention>
    <human_in_the_loop_required>true</human_in_the_loop_required>

    <!-- RAG and retrieval controls -->
    <rag_permitted>true</rag_permitted>
    <rag_indexing_allowed>true</rag_indexing_allowed>
    <rag_embedding_scope>summaries_only</rag_embedding_scope>
    <rag_chunking_constraints>max_512_tokens</rag_chunking_constraints>
    <rag_query_restrictions>support_intent_only</rag_query_restrictions>
    <rag_output_attribution_required>true</rag_output_attribution_required>
    <rag_output_transformation_required>summarize_and_redact</rag_output_transformation_required>
    <rag_pii_exposure_allowed>false</rag_pii_exposure_allowed>
    <rag_sensitive_data_exposure_allowed>false</rag_sensitive_data_exposure_allowed>
    <rag_downstream_sharing_permitted>false</rag_downstream_sharing_permitted>
    <rag_caching_allowed>true</rag_caching_allowed>
    <rag_cache_retention unit="day">30</rag_cache_retention>
    <rag_audit_required>true</rag_audit_required>
    <rag_audit_retention unit="day">90</rag_audit_retention>
    <rag_model_scope>enterprise_internal_models</rag_model_scope>

    <!-- Document training controls -->
    <training_permitted>false</training_permitted>
    <training_scope>none</training_scope>
    <training_purpose>none</training_purpose>
    <training_model_type>none</training_model_type>
    <training_dataset_reuse_allowed>false</training_dataset_reuse_allowed>
    <training_derivative_sharing_permitted>false</training_derivative_sharing_permitted>
    <training_pii_included>false</training_pii_included>
    <training_sensitive_data_included>false</training_sensitive_data_included>
    <training_provenance_required>true</training_provenance_required>
    <training_audit_required>true</training_audit_required>
    <training_audit_retention unit="day">365</training_audit_retention>
    <model_output_usage_constraints>internal_only</model_output_usage_constraints>
    <right_to_be_forgotten_applicability>true</right_to_be_forgotten_applicability>

  </head>
  <!-- document content -->
</doclang>
```

Notes:

- The example uses illustrative values. Implementations SHOULD define controlled vocabularies for enums such as `pii_status`, `pii_sensitivity_level`, `extraction_scope`, `rag_embedding_scope`, and `training_model_type`.
- When `training_permitted` is `false`, implementations SHOULD treat training-related fields as either omitted or set to explicit "none" values.
- Where retention elements include a `unit` attribute, producers MUST use consistent units and pre-normalized values.

### Annex E (informative): Security considerations

This annex is informative. DocLang instances and archives may come from untrusted sources, including generative models. This annex lists the main risks for consumers and how to reduce them.

#### Handling IRI references

These apply to the `uri` attribute of [`<href>`](#href) and [`<src>`](#src) (see [IRI references](#iri-references)).

- **Path traversal:** a relative reference such as `../../secret.txt` can point outside the archive or outside the folder of a standalone instance. Consumers SHOULD NOT resolve an IRI reference to a location outside the archive, or, for a standalone instance, outside a location they trust (by default, the folder of the instance).
- **Schemes:** consumers SHOULD follow or load only IRI references with schemes they explicitly allow (e.g. `https` and `data`), and SHOULD NOT run `javascript:` IRI references or load `file:` IRI references.
- **Remote resources:** loading a remote [`<src>`](#src) tells its server that the document was opened, and can be used to reach internal network services (server-side request forgery (SSRF)). Consumers SHOULD NOT load remote resources automatically unless the user or the deployment allows it.
- **`data:` URIs:** a `data:` URI can be very large. Consumers SHOULD limit the size of the data they decode.
- **Displayed links:** non-ASCII characters can make a link look like a different one (e.g. a Cyrillic `а` in place of a Latin `a`), and bidirectional control characters can change the order in which it is displayed. Consumers that display links SHOULD use the same safeguards as web browsers, e.g. showing internationalized host names in their ASCII form.
- **Inconsistent parsing:** an IRI reference can be converted to a URI reference ([8], section 3.1) or normalized in different ways, and invalid values may be repaired in different ways. Consumers SHOULD check an IRI reference in the same form in which they then use it to access the resource.

#### XML processing

DocLang instances need no document type declaration (DTD). Consumers SHOULD reject a DTD or ignore it, SHOULD NOT load external entities (XML external entity (XXE) attacks), and SHOULD limit entity expansion.

#### Archives

These apply to [DocLang archives](#annex-b-normative-doclang-archive-format).

- **Size:** a small archive can expand to a very large size. Consumers SHOULD limit the total uncompressed size, the number of parts and the compression ratio.
- **Extraction:** consumers that extract parts to a file system SHOULD reject part names that would land outside the target folder (e.g. names containing `..` segments). The same applies to the original file name in a source descriptor: consumers SHOULD NOT use it as a file path without checking it.
- **Duplicate names:** part names are compared without regard to case. Consumers SHOULD reject archives that contain two parts whose names differ only in case.
- **Original source:** the original source can be in any format (e.g. a word-processing document with macros). Consumers SHOULD treat it with the same care as any other file from the same origin.

#### Content

- **Rendering:** consumers that convert DocLang to other formats (e.g. HTML) SHOULD escape text content and SHOULD NOT copy markup from [`<custom>`](#custom) or from attribute values into the output without checking it.
- **Language models:** text in a DocLang instance can contain instructions aimed at a language model that reads it (prompt injection). Consumers that pass DocLang to a language model SHOULD treat its content as data, not as instructions.

<!--

##### Component-level metadata

Metadata elements are meant to capture information that is not directly part of the document *content*, but rather:

- deriveable from the document
  - either directly, e.g. a summary of a certain component
  - or in combination with other context, e.g. from external knowledge sources
- or reflects properties of the upstream pipeline, e.g. the VLM that generated the DocLang instance.

As applications can have varying requirements, this document defines a set of reserved metadata elements for common use
cases, but also allows for custom metadata elements to be added.
To avoid collisions, custom metadata SHOULD always be properly namespaced, as illustrated in the examples further below.

## Bibliography

The following lists the documents which are cited informatively in this document, as well as other information resources. For dated references, only the edition cited applies. For undated references, the latest edition of the referenced document (including any amendments) applies.

1. W3C HTML5 Specification
2. SmolDocling: An ultra-compact vision-language model for end-to-end multi-modal document conversion
3. DoclingDocument API Specification
-->

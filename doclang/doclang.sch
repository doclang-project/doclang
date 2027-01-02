<?xml version="1.0" encoding="UTF-8"?>

<!-- ============================================ -->
<!-- This schema is meant to enable validation of DocLang documents in line with the DocLang specification. -->
<!-- In case of discrepancies, the authoritative source is the specification. -->
<!-- ============================================ -->

<sch:schema xmlns:sch="http://purl.oclc.org/dsdl/schematron"
            xmlns:dl="https://www.doclang.ai/ns/v0"
            queryBinding="xslt3">

  <sch:title>DocLang Schematron Validation Rules (XSLT 3.0)</sch:title>

  <sch:ns prefix="dl" uri="https://www.doclang.ai/ns/v0"/>

  <!-- ============================================ -->
  <!-- NOTE: Element head order is enforced by XSD element_head group -->
  <!-- Schematron only validates structural tokens (ldiv for lists, cell tokens for tables, bdiv for tracks) -->
  <!-- ============================================ -->

  <!-- ============================================ -->
  <!-- Document-level metadata -->
  <!-- ============================================ -->

  <sch:pattern id="document-head">
    <sch:rule context="dl:doclang/dl:head">
      <!-- Extension metadata is open. Summary also has a document-level use. -->
      <sch:let name="reserved" value="('doclang', 'head', 'page_break', 'text', 'heading', 'footnote',
                    'page_header', 'page_footer', 'field_region', 'list', 'table', 'index',
                    'formula', 'code', 'picture', 'marker', 'group', 'surface',
                    'field_heading', 'field_item', 'key', 'value', 'hint', 'caption',
                    'track', 'cover', 'frame', 'audio', 'voice', 'chapter',
                    'label', 'thread', 'xref', 'href', 'description', 'custom',
                    'location', 'layer', 'src', 'tabular', 'checkbox', 'redaction',
                    'content', 'hours', 'minutes', 'seconds', 'msecs', 'bold',
                    'italic', 'underline', 'strikethrough', 'superscript', 'subscript', 'handwriting',
                    'rtl', 'fcel', 'ecel', 'ched', 'rhed', 'corn',
                    'srow', 'lcel', 'ucel', 'xcel', 'nl', 'ldiv',
                    'bdiv')"/>
      <sch:assert test="empty(text()[normalize-space()]) and empty(*[local-name() = $reserved])">
        The document head can contain metadata only.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- List items start with ldiv after the optional head. -->
  <sch:pattern id="list-structure">
    <sch:rule context="dl:list">
      <sch:let name="first-non-header" value="*[not(self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom)][1]"/>

      <sch:assert test="(not($first-non-header) or $first-non-header[self::dl:ldiv])
                        and empty(text()[normalize-space()][not(preceding-sibling::dl:ldiv)])">
        List must have ldiv as first element after optional element head (property elements: label, thread, xref, href, layer, location, caption, description, summary, custom).
        Found: <sch:value-of select="if ($first-non-header) then name($first-non-header) else 'nothing'"/>
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- TRACK: Must start with bdiv (after optional element head) -->
  <!-- ============================================ -->

  <sch:pattern id="track-structure">
    <sch:rule context="dl:track">
      <sch:let name="first-non-header" value="*[not(self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom)][1]"/>
      <sch:let name="text-before-first-bdiv" value="text()[not(preceding-sibling::dl:bdiv)][normalize-space(.) != '']"/>

      <sch:assert test="not($first-non-header) or $first-non-header[self::dl:bdiv or (self::dl:cover and following-sibling::dl:bdiv)]">
        Track must have bdiv (optionally preceded by a single cover) as first element after the optional element head (property elements: label, thread, xref, href, layer, location, caption, description, summary, custom).
        Found: <sch:value-of select="if ($first-non-header) then name($first-non-header) else 'nothing'"/>
      </sch:assert>

      <sch:assert test="empty($text-before-first-bdiv)">
        Track must not contain non-whitespace text before its first cue block (bdiv).
        Found: '<sch:value-of select="normalize-space(string-join($text-before-first-bdiv, ''))"/>'
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- TABLE: Must start with cell token (after optional element head) -->
  <!-- ============================================ -->

  <sch:pattern id="table-structure">
    <sch:rule context="dl:table | dl:index | dl:tabular">
      <sch:let name="first-non-header" value="*[not(self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom)][1]"/>

      <sch:let name="cells" value="dl:fcel | dl:ecel | dl:ched | dl:rhed | dl:corn | dl:srow | dl:lcel | dl:ucel | dl:xcel"/>
      <sch:let name="after-rows" value="dl:nl/following-sibling::node()[self::* or self::text()[normalize-space()]][1]"/>
      <sch:assert test="(empty($first-non-header) or $first-non-header intersect $cells)
                        and (not(self::dl:tabular) or empty(*[1] except $cells))
                        and empty(text()[normalize-space()][empty($cells) or . &lt;&lt; $cells[1]])
                        and empty($after-rows except $cells)">
        Grid content must follow a cell token in its own row.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- TABLE: Rectangular grid validation -->
  <!-- Ensures all rows have the same number of columns -->
  <!-- ============================================ -->

  <sch:pattern id="table-rectangular-grid">
    <sch:rule context="dl:table[dl:nl] | dl:index[dl:nl] | dl:tabular[dl:nl]">
      <!-- Define cell-starting tokens (tokens that begin a new cell) -->
      <sch:let name="cell-tokens" value="dl:fcel | dl:ecel | dl:ched | dl:rhed | dl:corn | dl:srow | dl:lcel | dl:ucel | dl:xcel"/>

      <!-- Count cells in first row (before first nl) -->
      <sch:let name="first-nl" value="dl:nl[1]"/>
      <sch:let name="first-row-cells" value="count($cell-tokens[following-sibling::dl:nl[1] is $first-nl])"/>

      <!-- Check that all subsequent rows have the same number of cells -->
      <sch:let name="last-width" value="count(dl:nl[last()]/following-sibling::* intersect $cell-tokens)"/>
      <sch:assert test="$last-width = (0, $first-row-cells) and
                        (every $nl in dl:nl[position() > 1] satisfies
                        count($cell-tokens[preceding-sibling::dl:nl[1] is $nl/preceding-sibling::dl:nl[1] and
                                          following-sibling::dl:nl[1] is $nl]) = $first-row-cells)">
        Table, index and tabular must follow the rectangular rule: all rows must have the same number of cells.
        First row has <sch:value-of select="$first-row-cells"/> cells, but at least one other row has a different count.
        Each row should have the same count of cell-starting tokens (fcel, ecel, ched, rhed, corn, srow, lcel, ucel, xcel) before each nl element.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- ELEMENT HEAD: Text must not precede property elements -->
  <!-- Property elements: label, thread, xref, href, layer, location, caption, description, summary, custom (per XSD element_head group) -->
  <!-- This rule applies to regular semantic elements AND virtual <text> in lists/tables -->
  <!-- ============================================ -->

  <sch:pattern id="element-head-placement">
    <sch:rule context="dl:text | dl:heading | dl:code | dl:formula | dl:caption | dl:description | dl:summary |
                       dl:page_header | dl:page_footer | dl:footnote | dl:picture | dl:marker | dl:hint |
                       dl:field_region | dl:field_heading | dl:field_item | dl:key | dl:value |
                       dl:group | dl:surface | dl:voice | dl:chapter | dl:cover | dl:frame | dl:audio">
      <sch:let name="header-elements" value="dl:label | dl:thread | dl:xref | dl:href | dl:layer | dl:location | dl:caption | dl:description | dl:summary | dl:custom"/>

      <sch:let name="text-before-header" value="text()[following-sibling::*[self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom]]"/>

      <sch:assert test="every $t in $text-before-header satisfies normalize-space($t) = ''">
        Property elements in the element head (label, thread, xref, href, layer, location, caption, description, summary, custom) must appear before any non-whitespace text content.
        Found non-whitespace text before element head: '<sch:value-of select="normalize-space(string-join($text-before-header, ''))"/>'
      </sch:assert>
    </sch:rule>

    <!-- containers: only their own head (before the first body element) is checked here; -->
    <!-- the heads of their items, cells and cue blocks are checked by the virtual text rules -->
    <sch:rule context="dl:list | dl:table | dl:index | dl:track">
      <sch:let name="first-body" value="*[not(self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom)][1]"/>

      <sch:let name="text-before-header" value="text()[following-sibling::*[self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom]
                                                      [not($first-body) or . &lt;&lt; $first-body]]"/>

      <sch:assert test="every $t in $text-before-header satisfies normalize-space($t) = ''">
        Property elements in the element head (label, thread, xref, href, layer, location, caption, description, summary, custom) must appear before any non-whitespace text content.
        Found non-whitespace text before element head: '<sch:value-of select="normalize-space(string-join($text-before-header, ''))"/>'
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- ELEMENT HEAD: xref and href are mutually exclusive -->
  <!-- ============================================ -->

  <sch:pattern id="xref-href-mutual-exclusivity">
    <sch:rule context="*[dl:xref and dl:href]">
      <sch:let name="delimiters" value="dl:ldiv | dl:fcel | dl:ecel | dl:ched | dl:rhed | dl:corn | dl:srow |
                                           dl:lcel | dl:ucel | dl:xcel | dl:nl | dl:bdiv | dl:voice"/>
      <sch:assert test="every $x in dl:xref, $h in dl:href satisfies
                        exists($delimiters[(. &gt;&gt; $x and . &lt;&lt; $h) or (. &gt;&gt; $h and . &lt;&lt; $x)])">
        A single element head cannot contain both xref and href.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- XREF: referenced thread_id must be defined by at least one thread element -->
  <!-- ============================================ -->

  <sch:pattern id="xref-thread-defined">
    <sch:rule context="dl:xref">
      <sch:let name="thread-id" value="replace(normalize-space(@thread_id), '^\+?0*([1-9])', '$1')"/>
      <sch:assert test="exists(//dl:thread[not(ancestor::dl:custom)][replace(normalize-space(@thread_id), '^\+?0*([1-9])', '$1') = $thread-id])">
        Element xref references thread_id="<sch:value-of select="@thread_id"/>" but no thread element defines that id.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- LOCATION: values are any integers; values outside [0, axis_limit) lie outside the page -->
  <!-- axis_limit precedence: location@resolution, head/default_resolution axis, fallback 512 -->
  <!-- ============================================ -->

  <!-- ============================================ -->
  <!-- LOCATION BLOCK: a run of consecutive location siblings; 4 (bounding box) or 8 (quadrilateral) -->
  <!-- (an element may hold several element heads, e.g. a list item's or table cell's, hence one block per run) -->
  <!-- ============================================ -->

  <sch:pattern id="location-block">
    <sch:rule context="dl:location[not(preceding-sibling::*[1][self::dl:location])]">
      <sch:let name="stop" value="following-sibling::*[not(self::dl:location)][1]"/>
      <sch:let name="block" value="(., following-sibling::dl:location[empty($stop) or . &lt;&lt; $stop])"/>

      <!-- each value normalized by its effective resolution: location@resolution, else head/default_resolution, else 512 -->
      <sch:let name="doc-default-width" value="if (/dl:doclang/dl:head[1]/dl:default_resolution[1]/@width)
                                               then number(/dl:doclang/dl:head[1]/dl:default_resolution[1]/@width)
                                               else 512"/>
      <sch:let name="doc-default-height" value="if (/dl:doclang/dl:head[1]/dl:default_resolution[1]/@height)
                                                then number(/dl:doclang/dl:head[1]/dl:default_resolution[1]/@height)
                                                else 512"/>
      <sch:let name="limits" value="for $i in 1 to count($block) return
                                    if ($block[$i]/@resolution) then number($block[$i]/@resolution)
                                    else if ($i mod 2 = 1) then $doc-default-width else $doc-default-height"/>
      <sch:let name="norm" value="for $i in 1 to count($block) return number($block[$i]/@value) div $limits[$i]"/>

      <sch:assert test="every $limit in $limits satisfies $limit gt 0">
        Normalization requires a positive effective resolution on each used axis.
      </sch:assert>

      <sch:assert test="count($block) = (4, 8)">
        Location block must consist of either 4 or 8 consecutive location elements.
        Found <sch:value-of select="count($block)"/>.
      </sch:assert>

      <!-- bounding box: x0_norm <= x1_norm and y0_norm <= y1_norm -->
      <sch:assert test="count($block) ne 4 or ($norm[1] le $norm[3] and $norm[2] le $norm[4])">
        Location block of 4 must satisfy x0_norm &lt;= x1_norm and y0_norm &lt;= y1_norm,
        where *_norm is each coordinate normalized by its effective resolution.
        Found (normalized): x0=<sch:value-of select="$norm[1]"/>, y0=<sch:value-of select="$norm[2]"/>,
        x1=<sch:value-of select="$norm[3]"/>, y1=<sch:value-of select="$norm[4]"/>.
      </sch:assert>

      <!-- quadrilateral: strictly convex, corners in clockwise order; in page coordinates (y pointing down)
           every turn from one edge to the next has a positive cross product -->
      <sch:let name="turns" value="if (count($block) ne 8) then () else
                                     for $a in 1 to 4, $b in ($a mod 4) + 1, $c in ($b mod 4) + 1 return
                                       ($norm[2 * $b - 1] - $norm[2 * $a - 1]) * ($norm[2 * $c] - $norm[2 * $b])
                                       - ($norm[2 * $b] - $norm[2 * $a]) * ($norm[2 * $c - 1] - $norm[2 * $b - 1])"/>
      <sch:assert test="every $turn in $turns satisfies $turn gt 0">
        Location block of 8 must describe a strictly convex quadrilateral with its corners in clockwise order
        (not self-intersecting, no three corners on a line), whereby each coordinate is normalized by its effective resolution.
        Found corners (normalized):
        (<sch:value-of select="$norm[1]"/>, <sch:value-of select="$norm[2]"/>),
        (<sch:value-of select="$norm[3]"/>, <sch:value-of select="$norm[4]"/>),
        (<sch:value-of select="$norm[5]"/>, <sch:value-of select="$norm[6]"/>),
        (<sch:value-of select="$norm[7]"/>, <sch:value-of select="$norm[8]"/>).
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- THREAD: same thread_id must not span different host element types -->
  <!-- Host type is the parent semantic element (list, list-item, table, table-cell, text, picture, etc.) -->
  <!-- ============================================ -->

  <sch:pattern id="thread-host-type-consistency">
    <sch:rule context="dl:doclang">
      <sch:let name="threads" value="//dl:thread[not(ancestor::dl:custom)]"/>
      <sch:let name="thread-ids" value="distinct-values($threads ! replace(normalize-space(@thread_id), '^\+?0*([1-9])', '$1'))"/>
      <sch:let name="cell-token-names" value="('fcel','ecel','ched','rhed','corn','srow','lcel','ucel','xcel')"/>
      <sch:assert test="every $tid in $thread-ids satisfies
                        count(distinct-values(
                          for $t in $threads[replace(normalize-space(@thread_id), '^\+?0*([1-9])', '$1') = $tid]
                          return
                            if ($t/parent::dl:list) then
                              (if ($t/preceding-sibling::dl:ldiv) then 'list-item' else 'list')
                            else if ($t/parent::dl:track and $t/preceding-sibling::dl:bdiv) then 'turn'
                            else if ($t/parent::dl:table or $t/parent::dl:index or $t/parent::dl:tabular) then
                              (if ($t/preceding-sibling::*[local-name() = $cell-token-names]) then 'table-cell' else local-name($t/parent::*))
                            else local-name($t/parent::*)
                        )) = 1">
        All thread elements with the same thread_id must use the same host element type
        (e.g. all text, not text and picture). Check thread_id values for mixed types.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- VIRTUAL TEXT IN LISTS: Element head must precede content -->
  <!-- A list item (content between <ldiv> siblings) acts as a virtual <text> -->
  <!-- and must follow the same element head rules -->
  <!-- ============================================ -->

  <sch:pattern id="list-virtual-text-element-head">
    <sch:rule context="dl:list/dl:ldiv">
      <sch:let name="next-ldiv" value="following-sibling::dl:ldiv[1]"/>

      <sch:let name="item-content" value="if ($next-ldiv)
                                          then following-sibling::node()[following-sibling::dl:ldiv[1] is $next-ldiv]
                                          else following-sibling::node()"/>

      <sch:let name="header-elements" value="$item-content[self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom]"/>

      <!-- compared by position in the document (not by value: e.g. empty elements would all be equal) -->
      <sch:let name="text-before-header" value="$item-content[self::text()][normalize-space(.) != ''][. &lt;&lt; $header-elements[last()]]"/>

      <sch:assert test="empty($text-before-header)">
        In list items (virtual text), property elements in the element head (label, thread, xref, href, layer, location, caption, description, summary, custom) must appear before any non-whitespace text content.
        Found non-whitespace text before element head: '<sch:value-of select="normalize-space(string-join($text-before-header, ''))"/>'
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- VIRTUAL TEXT IN TABLES: Element head must precede content -->
  <!-- A table cell (content after cell-starting tokens) acts as a virtual <text> -->
  <!-- and must follow the same element head rules -->
  <!-- ============================================ -->

  <sch:pattern id="table-virtual-text-element-head">
    <sch:rule context="dl:table/dl:fcel | dl:table/dl:ecel | dl:table/dl:ched |
                       dl:table/dl:rhed | dl:table/dl:corn | dl:table/dl:srow |
                       dl:table/dl:lcel | dl:table/dl:ucel | dl:table/dl:xcel |
                       dl:index/dl:fcel | dl:index/dl:ecel | dl:index/dl:ched |
                       dl:index/dl:rhed | dl:index/dl:corn | dl:index/dl:srow |
                       dl:index/dl:lcel | dl:index/dl:ucel | dl:index/dl:xcel |
                       dl:tabular/dl:fcel | dl:tabular/dl:ecel | dl:tabular/dl:ched |
                       dl:tabular/dl:rhed | dl:tabular/dl:corn | dl:tabular/dl:srow |
                       dl:tabular/dl:lcel | dl:tabular/dl:ucel | dl:tabular/dl:xcel">
      <sch:let name="next-token" value="following-sibling::*[self::dl:fcel or self::dl:ecel or self::dl:ched or
                                                              self::dl:rhed or self::dl:corn or self::dl:srow or
                                                              self::dl:lcel or self::dl:ucel or self::dl:xcel or
                                                              self::dl:nl][1]"/>

      <sch:let name="cell-content" value="if ($next-token)
                                          then following-sibling::node()[following-sibling::*[. is $next-token]]
                                          else following-sibling::node()[not(following-sibling::dl:nl)]"/>

      <sch:let name="header-elements" value="$cell-content[self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom]"/>

      <!-- compared by position in the document (not by value: e.g. empty elements would all be equal) -->
      <sch:let name="text-before-header" value="$cell-content[self::text()][normalize-space(.) != ''][. &lt;&lt; $header-elements[last()]]"/>

      <sch:assert test="empty($text-before-header)">
        In table and index cells (virtual text), property elements in the element head (label, thread, xref, href, layer, location, caption, description, summary, custom) must appear before any non-whitespace text content.
        Found non-whitespace text before element head: '<sch:value-of select="normalize-space(string-join($text-before-header, ''))"/>'
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- FIELD STRUCTURE: placement and key cardinality -->
  <!-- Enforces Appendix A field ancestry constraints -->
  <!-- ============================================ -->
  <sch:pattern id="field-structure-placement">
    <sch:rule context="dl:hint">
      <sch:assert test="exists(ancestor::dl:field_region)">
        A hint must be a descendant of field_region.
      </sch:assert>
    </sch:rule>

    <sch:rule context="dl:field_heading">
      <sch:assert test="exists(ancestor::dl:field_region)">
        field_heading and field_item must be descendants of field_region.
      </sch:assert>
    </sch:rule>

    <sch:rule context="dl:field_item">
      <sch:assert test="exists(ancestor::dl:field_region)">
        field_heading and field_item must be descendants of field_region.
      </sch:assert>
    </sch:rule>

    <sch:rule context="dl:key">
      <sch:assert test="exists(ancestor::dl:field_item)">
        key and value must be descendants of field_item.
      </sch:assert>
    </sch:rule>

    <sch:rule context="dl:value">
      <sch:assert test="exists(ancestor::dl:field_item)">
        key and value must be descendants of field_item.
      </sch:assert>
    </sch:rule>

    <sch:rule context="dl:field_item">
      <sch:let name="own-key-count" value="count(.//dl:key[not(ancestor::dl:custom)][ancestor::dl:field_item[1] is current()])"/>
      <sch:assert test="$own-key-count le 1">
        A field_item may contain at most one own descendant key.
        Keys that belong to nested field_item descendants are excluded from this count.
        Found own-key-count=<sch:value-of select="$own-key-count"/>.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- PICTURE BODY: src first when present; tabular only for chart, immediately after src -->
  <!-- ============================================ -->

  <sch:pattern id="picture-body">
    <sch:rule context="dl:picture">
      <sch:let name="first-body" value="*[not(self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom)][1]"/>

      <sch:assert test="empty(dl:tabular) or @class = 'chart'">
        Element tabular is only allowed in picture with class="chart".
      </sch:assert>

      <sch:assert test="empty(dl:src) or dl:src[1] is $first-body">
        Element src must be the first element of the picture body when present.
      </sch:assert>

      <sch:assert test="empty(dl:tabular) or (not(dl:src) and dl:tabular[1] is $first-body) or (dl:src and dl:tabular[1] is dl:src/following-sibling::*[1])">
        Element tabular must immediately follow src when src is present, otherwise it may be the first body element.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- TRACK CUE BLOCK: no text before its start timestamp, when it has one -->
  <!-- The cue block is the run of siblings after a <bdiv/> up to the next <bdiv/> -->
  <!-- ============================================ -->

  <sch:pattern id="track-cue-block">
    <sch:rule context="dl:track/dl:bdiv">
      <sch:let name="next-bdiv" value="following-sibling::dl:bdiv[1]"/>
      <sch:let name="cue-content" value="if ($next-bdiv)
                                         then following-sibling::node()[following-sibling::dl:bdiv[1] is $next-bdiv]
                                         else following-sibling::node()"/>
      <sch:let name="prefix" value="$cue-content[self::dl:hours or self::dl:minutes or self::dl:seconds or self::dl:msecs
                                               or self::dl:chapter or self::dl:frame or self::dl:audio]"/>
      <sch:assert test="empty($cue-content[self::text()][normalize-space()][. &lt;&lt; $prefix[last()]])">
        Transcript text must follow the cue timestamps, chapter, frame and audio.
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- VIRTUAL TEXT IN TRACKS: Element head must precede content -->
  <!-- A transcript turn (content after a <bdiv/> or a <voice>, up to the next of either) -->
  <!-- acts as a virtual <text> and must follow the same element head rules -->
  <!-- ============================================ -->

  <sch:pattern id="track-virtual-text-element-head">
    <sch:rule context="dl:track/dl:bdiv | dl:track/dl:voice">
      <sch:let name="next-turn" value="following-sibling::*[self::dl:bdiv or self::dl:voice][1]"/>
      <sch:let name="turn-content" value="if ($next-turn)
                                          then following-sibling::node()[. &lt;&lt; $next-turn]
                                          else following-sibling::node()"/>

      <sch:let name="header-elements" value="$turn-content[self::dl:label or self::dl:thread or self::dl:xref or self::dl:href or self::dl:layer or self::dl:location or self::dl:caption or self::dl:description or self::dl:summary or self::dl:custom]"/>

      <!-- compared by position in the document (not by value: e.g. empty elements would all be equal) -->
      <sch:let name="text-before-header" value="$turn-content[self::text()][normalize-space(.) != ''][. &lt;&lt; $header-elements[last()]]"/>

      <sch:assert test="empty($text-before-header)">
        In transcript turns (virtual text), property elements in the element head (label, thread, xref, href, layer, location, caption, description, summary, custom) must appear before any non-whitespace text content.
        Found non-whitespace text before element head: '<sch:value-of select="normalize-space(string-join($text-before-header, ''))"/>'
      </sch:assert>
    </sch:rule>
  </sch:pattern>

  <!-- ============================================ -->
  <!-- TRACK CUE BLOCK: end timestamp must not precede the start timestamp -->
  <!-- ============================================ -->

  <sch:pattern id="track-cue-block-timestamp-order">
    <sch:rule context="dl:track/dl:bdiv">
      <sch:let name="next-bdiv" value="following-sibling::dl:bdiv[1]"/>
      <sch:let name="cue" value="if ($next-bdiv)
                                 then following-sibling::*[following-sibling::dl:bdiv[1] is $next-bdiv]
                                 else following-sibling::*"/>
      <!-- <seconds> is the per-run anchor (the only mandatory component) -->
      <sch:let name="secs" value="$cue[self::dl:seconds]"/>

      <sch:let name="s1" value="$secs[1]"/>
      <sch:let name="m1" value="$s1/preceding-sibling::*[1][self::dl:minutes]"/>
      <sch:let name="h1" value="if ($m1) then $m1/preceding-sibling::*[1][self::dl:hours] else $s1/preceding-sibling::*[1][self::dl:hours]"/>
      <sch:let name="ms1" value="$s1/following-sibling::*[1][self::dl:msecs]"/>
      <sch:let name="start-ms" value="3600000 * (if ($h1) then number($h1/@value) else 0)
                                      + 60000 * (if ($m1) then number($m1/@value) else 0)
                                      + 1000 * number($s1/@value)
                                      + (if ($ms1) then number($ms1/@value) else 0)"/>

      <sch:let name="s2" value="$secs[2]"/>
      <sch:let name="m2" value="$s2/preceding-sibling::*[1][self::dl:minutes]"/>
      <sch:let name="h2" value="if ($m2) then $m2/preceding-sibling::*[1][self::dl:hours] else $s2/preceding-sibling::*[1][self::dl:hours]"/>
      <sch:let name="ms2" value="$s2/following-sibling::*[1][self::dl:msecs]"/>
      <sch:let name="end-ms" value="3600000 * (if ($h2) then number($h2/@value) else 0)
                                    + 60000 * (if ($m2) then number($m2/@value) else 0)
                                    + 1000 * number($s2/@value)
                                    + (if ($ms2) then number($ms2/@value) else 0)"/>

      <sch:assert test="count($secs) != 2 or $end-ms ge $start-ms">
        A track cue block end timestamp must not be earlier than its start timestamp.
        Found start=<sch:value-of select="$start-ms"/>ms, end=<sch:value-of select="$end-ms"/>ms.
      </sch:assert>
    </sch:rule>
  </sch:pattern>



  <!-- ============================================ -->
  <!-- TRACK CUE BLOCK: an <audio> clip spans [start, end], so a cue block with a start time and an <audio> needs an end time -->
  <!-- ============================================ -->

  <sch:pattern id="track-audio-requires-end">
    <sch:rule context="dl:track/dl:bdiv">
      <sch:let name="next-bdiv" value="following-sibling::dl:bdiv[1]"/>
      <sch:let name="cue" value="if ($next-bdiv)
                                 then following-sibling::*[following-sibling::dl:bdiv[1] is $next-bdiv]
                                 else following-sibling::*"/>

      <sch:assert test="not($cue[self::dl:audio]) or count($cue[self::dl:seconds]) != 1">
        A track cue block with a start time and an audio clip must also carry an end time; the clip spans the cue block's interval [start, end].
      </sch:assert>
    </sch:rule>
  </sch:pattern>

</sch:schema>

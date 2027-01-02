#ifndef DOCLANG_H
#define DOCLANG_H

#include <stddef.h>
#include <stdint.h>

#include <doclang_version.h>

#ifdef _WIN32
#ifdef DCLG_BUILDING
#define DCLG_API __declspec(dllexport)
#else
#define DCLG_API __declspec(dllimport)
#endif
#else
#define DCLG_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#define DCLG_ABI_VERSION 0

  typedef int32_t dclg_status;
#define DCLG_OK 0
#define DCLG_INVALID_ARGUMENT 1
#define DCLG_VERSION_MISMATCH 2
#define DCLG_INVALID_XML 3
#define DCLG_OUT_OF_MEMORY 4
#define DCLG_INTERNAL_ERROR 5
#define DCLG_OUT_OF_RANGE 6
#define DCLG_STALE_CURSOR 7
#define DCLG_INVALID_DCLX_DOCUMENT 8
#define DCLG_IO_ERROR 9
#define DCLG_STALE_DCLX_DOCUMENT 10

  typedef struct dclg_document dclg_document;
  typedef struct dclg_buffer dclg_buffer;

  DCLG_API uint32_t dclg_abi_version(void);

  /* Borrowed thread-local UTF-8 message. Copy before the next status call. */
  DCLG_API const char* dclg_last_error(void);

  /* Pass the header's ABI, major and minor constants. A failure clears *out.
     A new document has no XML. Serialize access through all aliases. */
  DCLG_API dclg_status dclg_document_create(uint32_t abi, uint32_t major, uint32_t minor,
                                            dclg_document** out);
  DCLG_API dclg_status dclg_document_retain(dclg_document* document);
  DCLG_API void dclg_document_release(dclg_document* document);

  /* Borrow exactly size bytes for the call. A parse failure clears the document. */
  DCLG_API dclg_status dclg_document_read_xml(dclg_document* document, const char* xml,
                                              size_t size);

  /* Transfer one immutable snapshot, independent of subsequent reads or release.
     On failure *out is NULL. The length excludes any terminating zero. */
  DCLG_API dclg_status dclg_document_xml(const dclg_document* document, dclg_buffer** out);
  DCLG_API const char* dclg_buffer_data(const dclg_buffer* buffer);
  DCLG_API size_t dclg_buffer_size(const dclg_buffer* buffer);
  DCLG_API void dclg_buffer_release(dclg_buffer* buffer);

  /* Lengths are byte counts. Borrow inputs through the call and views through their owner. */
  typedef struct dclg_span
  {
    const char* data;
    size_t size;
  } dclg_span;
  typedef struct dclg_version
  {
    uint32_t major, minor;
  } dclg_version;
  DCLG_API dclg_status dclg_version_parse(dclg_span text, dclg_version* out);
  DCLG_API dclg_status dclg_version_format(dclg_version value, dclg_buffer** out);

/* Vocabulary IDs are scoped by family. Zero means unknown on lookup. */
#define DCLG_ELEMENT 1
#define DCLG_ATTRIBUTE 2
#define DCLG_OTSL 3
  DCLG_API dclg_status dclg_vocabulary_lookup(uint32_t family, dclg_span spelling, uint32_t* out);
  DCLG_API dclg_status dclg_vocabulary_name(uint32_t family, uint32_t id, const char** out);

  typedef uint32_t dclg_element_tag;
#define DCLG_ELEMENT_AUDIO 1
#define DCLG_ELEMENT_BDIV 2
#define DCLG_ELEMENT_BOLD 3
#define DCLG_ELEMENT_CAPTION 4
#define DCLG_ELEMENT_CHAPTER 5
#define DCLG_ELEMENT_CHECKBOX 6
#define DCLG_ELEMENT_CHED 7
#define DCLG_ELEMENT_CODE 8
#define DCLG_ELEMENT_CONTENT 9
#define DCLG_ELEMENT_CORN 10
#define DCLG_ELEMENT_COVER 11
#define DCLG_ELEMENT_CUSTOM 12
#define DCLG_ELEMENT_DEFAULT_RESOLUTION 13
#define DCLG_ELEMENT_DESCRIPTION 14
#define DCLG_ELEMENT_DOCLANG 15
#define DCLG_ELEMENT_ECEL 16
#define DCLG_ELEMENT_FCEL 17
#define DCLG_ELEMENT_FIELD_HEADING 18
#define DCLG_ELEMENT_FIELD_ITEM 19
#define DCLG_ELEMENT_FIELD_REGION 20
#define DCLG_ELEMENT_FOOTNOTE 21
#define DCLG_ELEMENT_FORMULA 22
#define DCLG_ELEMENT_FRAME 23
#define DCLG_ELEMENT_GROUP 24
#define DCLG_ELEMENT_HANDWRITING 25
#define DCLG_ELEMENT_HEAD 26
#define DCLG_ELEMENT_HEADING 27
#define DCLG_ELEMENT_HINT 28
#define DCLG_ELEMENT_HREF 29
#define DCLG_ELEMENT_HOURS 30
#define DCLG_ELEMENT_INDEX 31
#define DCLG_ELEMENT_ITALIC 32
#define DCLG_ELEMENT_KEY 33
#define DCLG_ELEMENT_LABEL 34
#define DCLG_ELEMENT_LAYER 35
#define DCLG_ELEMENT_LCEL 36
#define DCLG_ELEMENT_LDIV 37
#define DCLG_ELEMENT_LIST 38
#define DCLG_ELEMENT_LOCATION 39
#define DCLG_ELEMENT_MARKER 40
#define DCLG_ELEMENT_META 41
#define DCLG_ELEMENT_MINUTES 42
#define DCLG_ELEMENT_MSECS 43
#define DCLG_ELEMENT_NL 44
#define DCLG_ELEMENT_PAGE_BREAK 45
#define DCLG_ELEMENT_PAGE_FOOTER 46
#define DCLG_ELEMENT_PAGE_HEADER 47
#define DCLG_ELEMENT_PICTURE 48
#define DCLG_ELEMENT_RHED 49
#define DCLG_ELEMENT_RTL 50
#define DCLG_ELEMENT_SECONDS 51
#define DCLG_ELEMENT_SRC 52
#define DCLG_ELEMENT_SROW 53
#define DCLG_ELEMENT_STRIKETHROUGH 54
#define DCLG_ELEMENT_SUBSCRIPT 55
#define DCLG_ELEMENT_SUMMARY 56
#define DCLG_ELEMENT_SUPERSCRIPT 57
#define DCLG_ELEMENT_TABLE 58
#define DCLG_ELEMENT_TABULAR 59
#define DCLG_ELEMENT_TEXT 60
#define DCLG_ELEMENT_THREAD 61
#define DCLG_ELEMENT_TRACK 62
#define DCLG_ELEMENT_UCEL 63
#define DCLG_ELEMENT_UNDERLINE 64
#define DCLG_ELEMENT_VALUE 65
#define DCLG_ELEMENT_VOICE 66
#define DCLG_ELEMENT_XCEL 67
#define DCLG_ELEMENT_XREF 68
#define DCLG_ELEMENT_REDACTION 69
#define DCLG_ELEMENT_SURFACE 70
  typedef uint32_t dclg_attribute_name;
#define DCLG_ATTRIBUTE_CLASS 1
#define DCLG_ATTRIBUTE_HEIGHT 2
#define DCLG_ATTRIBUTE_LEVEL 3
#define DCLG_ATTRIBUTE_RESOLUTION 4
#define DCLG_ATTRIBUTE_THREAD_ID 5
#define DCLG_ATTRIBUTE_URI 6
#define DCLG_ATTRIBUTE_VALUE 7
#define DCLG_ATTRIBUTE_VERSION 8
#define DCLG_ATTRIBUTE_WIDTH 9
#define DCLG_ATTRIBUTE_XMLNS 10
  typedef uint32_t dclg_otsl_token;
#define DCLG_OTSL_FC 1
#define DCLG_OTSL_EC 2
#define DCLG_OTSL_CH 3
#define DCLG_OTSL_RH 4
#define DCLG_OTSL_CO 5
#define DCLG_OTSL_SR 6
#define DCLG_OTSL_LC 7
#define DCLG_OTSL_UC 8
#define DCLG_OTSL_XC 9
#define DCLG_OTSL_NL 10

  DCLG_API dclg_status dclg_document_empty(dclg_document** out);
  /* New instances default to 0.12. Parsed XML without version has present=0. */
  DCLG_API dclg_status dclg_document_empty_version(dclg_version version, dclg_document** out);
  DCLG_API dclg_status dclg_document_valid(const dclg_document* doc, uint8_t* out);
  DCLG_API dclg_status dclg_document_version(const dclg_document* doc, dclg_version* out,
                                             uint8_t* present);
  DCLG_API dclg_status dclg_document_last_error(const dclg_document* doc, dclg_buffer** out);
  DCLG_API dclg_status dclg_document_at(dclg_document* doc, dclg_span xpath, dclg_span mode,
                                        dclg_buffer** out);
  typedef struct dclg_box
  {
    float x0, y0, x1, y1;
  } dclg_box;
  DCLG_API dclg_status dclg_document_bounding_box(dclg_document* doc, dclg_span xpath,
                                                  dclg_box* out, uint8_t* present);
  /* Four raw (x,y) pairs, clockwise from the content's upright top left.
     A box or absent location block gives present=0. See dclg_element_view
     for each coordinate's effective resolution. */
  typedef struct dclg_quad
  {
    int64_t points[4][2];
  } dclg_quad;
  DCLG_API dclg_status dclg_document_quad(const dclg_document* doc, dclg_span xpath, dclg_quad* out,
                                          uint8_t* present);
  /* A null points argument clears only a quad. Null resolutions retain an
     existing quad's scales or use document defaults for a new quad. */
  DCLG_API dclg_status dclg_document_set_quad(dclg_document* doc, dclg_span xpath,
                                              const dclg_quad* points,
                                              const dclg_quad* resolutions);
  DCLG_API dclg_status dclg_document_page_number(dclg_document* doc, dclg_span xpath, size_t* out,
                                                 uint8_t* present);

  typedef struct dclg_cursor dclg_cursor;
  typedef struct dclg_item dclg_item;
  typedef struct dclg_nodes dclg_nodes;
  typedef struct dclg_item_view
  {
    dclg_span name, xml, text, xpath;
    int32_t page;
    int32_t bbox[4];
    uint8_t has_xpath, has_page, has_bbox;
  } dclg_item_view;
  typedef struct dclg_node_view
  {
    dclg_span xpath, parent_xpath, name, text;
    int32_t page;
    dclg_box bbox;
    uint8_t truncated, has_bbox;
  } dclg_node_view;
  /* A null XPath starts at the root. A null item on success means exhaustion. */
  DCLG_API dclg_status dclg_document_children(const dclg_document* doc, dclg_cursor** out);
  DCLG_API dclg_status dclg_document_items(const dclg_document* doc, const dclg_span* xpath,
                                           dclg_cursor** out);
  DCLG_API dclg_status dclg_document_items_on_page(const dclg_document* doc, int32_t page,
                                                   dclg_cursor** out);
  DCLG_API dclg_status dclg_cursor_next(dclg_cursor* cursor, dclg_item** out);
  DCLG_API void dclg_cursor_release(dclg_cursor* cursor);
  DCLG_API dclg_status dclg_item_get(const dclg_item* item, dclg_item_view* out);
  DCLG_API void dclg_item_release(dclg_item* item);

  DCLG_API dclg_status dclg_document_nodes(dclg_document* doc, const dclg_span* xpath, size_t limit,
                                           size_t max_text_chars, dclg_nodes** out);
  DCLG_API size_t dclg_nodes_size(const dclg_nodes* nodes);
  DCLG_API dclg_status dclg_nodes_get(const dclg_nodes* nodes, size_t index, dclg_node_view* out);
  DCLG_API void dclg_nodes_release(dclg_nodes* nodes);

  typedef struct dclg_node dclg_node;
  /* Detached nodes are copied on insertion. Typed operations require the matching constructor. */
  DCLG_API dclg_status dclg_node_retain(dclg_node* value);
  DCLG_API void dclg_node_release(dclg_node* value);
  DCLG_API dclg_status dclg_node_element(dclg_span name, dclg_node** out);
  DCLG_API dclg_status dclg_node_from_xml(dclg_span fragment, dclg_node** out);
  DCLG_API dclg_status dclg_text_create(dclg_span text, dclg_node** out);
  DCLG_API dclg_status dclg_formula_create(dclg_span text, dclg_node** out);
  DCLG_API dclg_status dclg_heading_create(dclg_span text, size_t level, dclg_node** out);
  DCLG_API dclg_status dclg_footnote_create(dclg_span text, dclg_node** out);
  DCLG_API dclg_status dclg_field_region_create(dclg_node** out);
  DCLG_API dclg_status dclg_field_item_create(dclg_node** out);
  DCLG_API dclg_status dclg_picture_create(dclg_span src, dclg_node** out);
  DCLG_API dclg_status dclg_list_create(dclg_span kind, dclg_node** out);
  DCLG_API dclg_status dclg_table_create(size_t rows, size_t columns, dclg_node** out);
  DCLG_API dclg_status dclg_node_name(const dclg_node* self, dclg_buffer** out);
  DCLG_API dclg_status dclg_node_to_xml(const dclg_node* self, dclg_buffer** out);
  DCLG_API dclg_status dclg_node_set_attribute(dclg_node* self, dclg_span name, dclg_span value);
  DCLG_API dclg_status dclg_node_remove_attribute(dclg_node* self, dclg_span name);
  /* Replace text, CDATA and literal content. Keep the head and reject styled or structural
   * children. */
  DCLG_API dclg_status dclg_node_set_text(dclg_node* self, dclg_span text_value);
  DCLG_API dclg_status dclg_node_append_text(dclg_node* self, dclg_span text_value);
  DCLG_API dclg_status dclg_node_append_child(dclg_node* self, const dclg_node* content);
  DCLG_API dclg_status dclg_document_append_child(dclg_document* self, dclg_span xpath,
                                                  const dclg_node* content, dclg_buffer** out);
  DCLG_API dclg_status dclg_node_prepend_child(dclg_node* self, const dclg_node* content);
  DCLG_API dclg_status dclg_document_prepend_child(dclg_document* self, dclg_span xpath,
                                                   const dclg_node* content, dclg_buffer** out);
  DCLG_API dclg_status dclg_node_insert_before(dclg_node* self, dclg_span xpath,
                                               const dclg_node* content);
  DCLG_API dclg_status dclg_document_insert_before(dclg_document* self, dclg_span xpath,
                                                   const dclg_node* content, dclg_buffer** out);
  DCLG_API dclg_status dclg_node_insert_after(dclg_node* self, dclg_span xpath,
                                              const dclg_node* content);
  DCLG_API dclg_status dclg_document_insert_after(dclg_document* self, dclg_span xpath,
                                                  const dclg_node* content, dclg_buffer** out);
  /* Return an owned, detached copy of a non-root element, released with dclg_node_release. */
  DCLG_API dclg_status dclg_document_node_at(const dclg_document* self, dclg_span xpath,
                                             dclg_node** out);
  /* Copy content into the selected non-root element's position. Return its new XPath. */
  DCLG_API dclg_status dclg_document_replace(dclg_document* self, dclg_span xpath,
                                             const dclg_node* content, dclg_buffer** out);
  /* Head properties are copied from the host's leading head. A level of
     zero denotes a non-heading. A missing thread has ID zero. A present
     empty description is distinct from an absent one. */
  typedef struct dclg_head dclg_head;
  typedef struct dclg_head_view
  {
    dclg_span label, description, content_layer, source_uri;
    size_t heading_level, thread_id;
    uint8_t has_level, has_label, has_description, has_layer, has_source_uri;
  } dclg_head_view;
  /* Immutable semantic snapshots. The source document may be released or
     changed while the snapshot is retained. Strings in a view borrow the
     corresponding index, element, cursor or headings handle. */
  typedef struct dclg_index dclg_index;
  typedef struct dclg_element dclg_element;
  typedef struct dclg_elements dclg_elements;
  typedef struct dclg_headings dclg_headings;
  typedef struct dclg_index_limits
  {
    size_t struct_size, max_elements, max_bytes;
  } dclg_index_limits;
  typedef struct dclg_index_summary
  {
    uint64_t document_id;
    size_t revision, count, bytes, thread_count, diagnostic_count;
    uint8_t complete;
  } dclg_index_summary;
  typedef struct dclg_element_view
  {
    dclg_span xpath, parent_xpath, container_xpath, surface_xpath, tag, kind, text, marker,
        diagnostic;
    dclg_head_view head;
    /* Zero-based order and half-open raw byte range. Pages start at one.
       length is the unclipped Unicode code-point count. Virtual ordinals
       start at one. Their xpath identifies the physical delimiter. */
    size_t order, page, last_page, ordinal, length, byte_start, byte_end;
    size_t run_count, caption_count, location_count;
    double locations[8], resolutions[8];
    float bbox[4];
    uint8_t is_virtual, container_virtual, truncated, has_bytes, furniture;
  } dclg_element_view;
  typedef struct dclg_text_run
  {
    dclg_span xpath;
    size_t start, end;
  } dclg_text_run;
  DCLG_API dclg_status dclg_index_limits_init(size_t size, dclg_index_limits* out);
  DCLG_API dclg_status dclg_document_index(const dclg_document* doc,
                                           const dclg_index_limits* limits, dclg_index** out);
  DCLG_API dclg_status dclg_index_info(const dclg_index* index, dclg_index_summary* out);
  DCLG_API dclg_status dclg_index_diagnostic(const dclg_index* index, size_t i, dclg_span* out);
  DCLG_API dclg_status dclg_index_at(const dclg_index* index, dclg_span xpath, uint8_t is_virtual,
                                     dclg_element** out);
  /* Complete reading of a virtual item at its delimiter XPath, including
     inline formulas. The returned UTF-8 span borrows from the index.
     Element text, runs and span_matches keep their own-text offsets. */
  DCLG_API dclg_status dclg_index_item_text(const dclg_index* index, dclg_span xpath,
                                            dclg_span* out);
  DCLG_API dclg_status dclg_index_span_matches(const dclg_index* index, dclg_span xpath,
                                               uint8_t is_virtual, size_t begin, size_t end,
                                               dclg_span value, uint8_t* out);
  DCLG_API void dclg_index_release(dclg_index* index);
  DCLG_API dclg_status dclg_element_get(const dclg_element* element, dclg_element_view* out);
  DCLG_API dclg_status dclg_element_run(const dclg_element* element, size_t i, dclg_text_run* out);
  DCLG_API dclg_status dclg_element_caption(const dclg_element* element, size_t i, dclg_span* out);
  DCLG_API void dclg_element_release(dclg_element* element);

  /* Null filter means unlimited. Non-null input requires struct_size.
     Empty selectors and page zero match all. The two presence bits enable
     explicit zero limits. start is the first global order to consider. */
  typedef struct dclg_element_filter
  {
    size_t struct_size;
    dclg_span within, container, tag, kind;
    size_t start, page, limit, max_text_chars;
    uint8_t has_limit, has_max_text_chars;
  } dclg_element_filter;
  typedef struct dclg_element_status
  {
    uint64_t document_id;
    size_t revision, emitted, next_start;
    uint8_t complete, traversal_truncated, text_truncated;
    dclg_span diagnostic;
  } dclg_element_status;
  DCLG_API dclg_status dclg_document_elements(const dclg_document* doc,
                                              const dclg_element_filter* filter,
                                              dclg_elements** out);
  DCLG_API dclg_status dclg_index_elements(const dclg_index* index,
                                           const dclg_element_filter* filter, dclg_elements** out);
  /* Success with null output indicates end or pause. Inspect status and
     resume a paused iterator with a positive number of additional records. */
  DCLG_API dclg_status dclg_elements_next(dclg_elements* cursor, dclg_element** out);
  DCLG_API dclg_status dclg_elements_info(const dclg_elements* cursor, dclg_element_status* out);
  DCLG_API dclg_status dclg_elements_resume(dclg_elements* cursor, size_t limit);
  DCLG_API void dclg_elements_release(dclg_elements* cursor);

  typedef struct dclg_thread_view
  {
    dclg_span host, text;
    size_t thread_id, first_page, last_page, count;
    uint8_t consistent;
  } dclg_thread_view;
  typedef struct dclg_fragment_view
  {
    dclg_span xpath;
    size_t order, page;
    uint8_t is_virtual;
  } dclg_fragment_view;
  DCLG_API dclg_status dclg_index_thread(const dclg_index* index, size_t i, dclg_thread_view* out);
  DCLG_API dclg_status dclg_index_thread_at(const dclg_index* index, dclg_span host, size_t id,
                                            size_t* out);
  DCLG_API dclg_status dclg_index_fragment(const dclg_index* index, size_t i, size_t j,
                                           dclg_fragment_view* out);

  /* A grid retains its index. All row, column, fragment and position
     numbers are zero-based. Each token (including a covered position) has
     one cell view. Its borrowed spans remain valid until grid release. */
  typedef struct dclg_grid dclg_grid;
  typedef struct dclg_grid_summary
  {
    size_t rows, columns, count, fragment_count, diagnostic_count;
    uint8_t combined, complete;
  } dclg_grid_summary;
  typedef struct dclg_cell_view
  {
    dclg_span xpath, fragment_xpath, token, header_role, text, anchor_xpath;
    size_t row, column, local_row, local_column, row_span, column_span, anchor_row, anchor_column,
        page, component_count;
    uint8_t covered, has_anchor, ambiguous;
  } dclg_cell_view;
  DCLG_API dclg_status dclg_index_table_at(const dclg_index* index, dclg_span xpath,
                                           uint8_t combined, dclg_grid** out);
  DCLG_API dclg_status dclg_grid_info(const dclg_grid* grid, dclg_grid_summary* out);
  DCLG_API dclg_status dclg_grid_fragment(const dclg_grid* grid, size_t i, dclg_span* out);
  DCLG_API dclg_status dclg_grid_diagnostic(const dclg_grid* grid, size_t i, dclg_span* out);
  DCLG_API dclg_status dclg_grid_cell(const dclg_grid* grid, size_t i, dclg_cell_view* out);
  /* Returns an independently owned virtual record, with its head and text runs. */
  DCLG_API dclg_status dclg_grid_element(const dclg_grid* grid, size_t i, dclg_element** out);
  DCLG_API dclg_status dclg_grid_component(const dclg_grid* grid, size_t i, size_t j,
                                           dclg_span* out);
  /* With resolve=1 the result names the merged anchor. With zero the
     result names the original position, even in an ambiguous region. */
  DCLG_API dclg_status dclg_grid_find(const dclg_grid* grid, size_t row, size_t column,
                                      uint8_t resolve, size_t* out);
  /* Query the required count with NULL and zero capacity. A second call
     fills the caller's array of position indices in source order. */
  DCLG_API dclg_status dclg_grid_headers(const dclg_grid* grid, size_t row, size_t column,
                                         size_t* positions, size_t capacity, size_t* count);
  DCLG_API void dclg_grid_release(dclg_grid* grid);

  typedef struct dclg_heading_options
  {
    size_t struct_size;
    uint8_t with_fields, with_furniture, with_tables, with_pictures;
  } dclg_heading_options;
  /* Set base.struct_size to sizeof(dclg_heading_options_v2) and pass &base.
     Keep the original structure intact, including its trailing padding. */
  typedef struct dclg_heading_options_v2
  {
    dclg_heading_options base;
    uint8_t with_nested;
  } dclg_heading_options_v2;
  typedef struct dclg_heading_view
  {
    dclg_span xpath, parent_xpath, label, target, tag;
    size_t level, depth, page;
    uint8_t has_level;
  } dclg_heading_view;
  DCLG_API dclg_status dclg_document_headings(const dclg_document* doc,
                                              const dclg_heading_options* options,
                                              dclg_headings** out);
  DCLG_API dclg_status dclg_index_headings(const dclg_index* index,
                                           const dclg_heading_options* options,
                                           dclg_headings** out);
  DCLG_API dclg_status dclg_headings_count(const dclg_headings* headings, size_t* out);
  DCLG_API dclg_status dclg_headings_get(const dclg_headings* headings, size_t i,
                                         dclg_heading_view* out);
  DCLG_API void dclg_headings_release(dclg_headings* headings);

  DCLG_API dclg_status dclg_document_element_head(const dclg_document* doc, dclg_span xpath,
                                                  dclg_head** out);
  DCLG_API dclg_status dclg_head_get(const dclg_head* head, dclg_head_view* out);
  DCLG_API void dclg_head_release(dclg_head* head);
  DCLG_API dclg_status dclg_document_set_label(dclg_document* doc, dclg_span xpath,
                                               const dclg_span* value);
  DCLG_API dclg_status dclg_canonical_path(dclg_span xpath, dclg_buffer** out);
  DCLG_API dclg_status dclg_document_revision(const dclg_document* doc, size_t* out);

  /* One atomic, source-relative property batch. A null value removes a
     description or label. A heading value is a positive decimal integer. */
#define DCLG_EDIT_LEVEL 1
#define DCLG_EDIT_DESCRIPTION 2
#define DCLG_EDIT_LABEL 3
  typedef struct dclg_edit
  {
    dclg_span xpath;
    uint32_t property;
    const dclg_span* value;
  } dclg_edit;
  typedef struct dclg_edit_options
  {
    size_t struct_size, expected_revision;
    uint8_t check_revision, keep_inverse, reserialize;
  } dclg_edit_options;
  typedef struct dclg_change_view
  {
    dclg_span xpath, before, after;
    uint32_t property;
    uint8_t had_value, has_value;
  } dclg_change_view;
  typedef struct dclg_edit_summary
  {
    size_t revision_before, revision_after, count;
    uint8_t has_inverse, annotations_stale, sidecars_stale;
  } dclg_edit_summary;
  typedef struct dclg_changes dclg_changes;
  DCLG_API dclg_status dclg_document_apply_edits(dclg_document* doc, const dclg_edit* edits,
                                                 size_t count, const dclg_edit_options* options,
                                                 dclg_changes** out);
  /* Spans from a view are owned by the corresponding head or change set. */
  DCLG_API dclg_status dclg_changes_info(const dclg_changes* changes, dclg_edit_summary* out);
  DCLG_API dclg_status dclg_changes_get(const dclg_changes* changes, size_t index,
                                        dclg_change_view* out);
  DCLG_API dclg_status dclg_document_undo(dclg_document* doc, const dclg_changes* changes);
  DCLG_API void dclg_changes_release(dclg_changes* changes);

  /* XPath setters target existing elements. A heading level must be positive. */
  DCLG_API dclg_status dclg_document_set_heading_level(dclg_document* self, dclg_span xpath,
                                                       size_t level);
  /* A null pointer removes the host description. An empty span sets empty text. */
  DCLG_API dclg_status dclg_document_set_description(dclg_document* self, dclg_span xpath,
                                                     const dclg_span* description);
  /* Copy the table body and select class "chart". NULL clears only the tabular data. */
  DCLG_API dclg_status dclg_document_set_picture_tabular(dclg_document* self, dclg_span xpath,
                                                         const dclg_node* table);
  /* The class is "chart" or "undefined". A null label preserves it, an empty label removes it. */
  DCLG_API dclg_status dclg_document_set_picture_classification(dclg_document* self,
                                                                dclg_span xpath,
                                                                dclg_span picture_class,
                                                                const dclg_span* label);
  DCLG_API dclg_status dclg_document_erase(dclg_document* self, dclg_span xpath);
  DCLG_API dclg_status dclg_picture_set_src(dclg_node* self, dclg_span value);
  DCLG_API dclg_status dclg_picture_set_caption(dclg_node* self, dclg_span value);
  DCLG_API dclg_status dclg_picture_set_tabular(dclg_node* self, const dclg_node* table);
  DCLG_API dclg_status dclg_list_item_count(const dclg_node* self, size_t* out);
  DCLG_API dclg_status dclg_list_append_item(dclg_node* self, const dclg_node* content);
  DCLG_API dclg_status dclg_list_insert_item(dclg_node* self, size_t index,
                                             const dclg_node* content);
  DCLG_API dclg_status dclg_list_append_item_text(dclg_node* self, dclg_span value);
  DCLG_API dclg_status dclg_list_insert_item_text(dclg_node* self, size_t index, dclg_span value);
  DCLG_API dclg_status dclg_list_append_to_item(dclg_node* self, size_t index,
                                                const dclg_node* content);
  DCLG_API dclg_status dclg_list_delete_item(dclg_node* self, size_t index);
  DCLG_API dclg_status dclg_table_set_caption(dclg_node* self, dclg_span value);
  DCLG_API dclg_status dclg_table_row_count(const dclg_node* self, size_t* out);
  DCLG_API dclg_status dclg_table_insert_row(dclg_node* self, size_t index);
  DCLG_API dclg_status dclg_table_delete_row(dclg_node* self, size_t index);
  DCLG_API dclg_status dclg_table_column_count(const dclg_node* self, size_t* out);
  DCLG_API dclg_status dclg_table_insert_column(dclg_node* self, size_t index);
  DCLG_API dclg_status dclg_table_delete_column(dclg_node* self, size_t index);
  DCLG_API dclg_status dclg_table_append_to_cell(dclg_node* self, size_t row, size_t column,
                                                 const dclg_node* content);
  DCLG_API dclg_status dclg_table_clear_cell(dclg_node* self, size_t row, size_t column);
  DCLG_API dclg_status dclg_table_set_cell(dclg_node* self, size_t row, size_t column,
                                           const dclg_node* content);

/* Invalid content is a successful report. Views borrow immutable strings from the report. */
#define DCLG_ALLOW_EMPTY_NAMESPACE 1
#define DCLG_XSD_ONLY 2
#define DCLG_SCHEMATRON_ONLY 4
#define DCLG_APPEND_CHILD 1
#define DCLG_PREPEND_CHILD 2
#define DCLG_BEFORE 3
#define DCLG_AFTER 4
#define DCLG_REPLACE 5
  typedef struct dclg_report dclg_report;
  typedef struct dclg_report_view
  {
    dclg_span scope, first_error;
    size_t xsd_count, schematron_count;
    uint8_t ok;
  } dclg_report_view;
  typedef struct dclg_xsd_issue
  {
    int32_t line;
    dclg_span message;
  } dclg_xsd_issue;
  typedef struct dclg_schematron_issue
  {
    dclg_span assertion, location, message;
  } dclg_schematron_issue;
  /* Initialize to { sizeof(dclg_validation_options), 0, {NULL, 0}, 0 }.
     An empty spec_version selects the declared or latest supported version.
     Setting tolerant allows a documented, incomplete fallback for an unknown declaration. */
  typedef struct dclg_validation_options
  {
    size_t struct_size;
    uint32_t flags;
    dclg_span spec_version;
    uint8_t tolerant;
  } dclg_validation_options;
  typedef struct dclg_validation_info
  {
    dclg_span declared_version, requested_version, effective_version;
    size_t issue_count;
    uint8_t has_declaration, loaded, complete, xsd_checked, rules_checked;
  } dclg_validation_info;
  typedef struct dclg_issue
  {
    dclg_span code, severity, phase, spec_version, part, xpath, message;
    int32_t line, column;
  } dclg_issue;
  DCLG_API dclg_status dclg_validate_xml_with(dclg_span xml, const dclg_validation_options* options,
                                              dclg_report** out);
  DCLG_API dclg_status dclg_document_validate_with(const dclg_document* doc,
                                                   const dclg_validation_options* options,
                                                   dclg_report** out);
  DCLG_API dclg_status dclg_report_info(const dclg_report* report, dclg_validation_info* out);
  DCLG_API dclg_status dclg_report_issue(const dclg_report* report, size_t index, dclg_issue* out);
  DCLG_API dclg_status dclg_validate_xml(dclg_span xml, uint32_t options, dclg_report** out);
  DCLG_API dclg_status dclg_document_validate(const dclg_document* doc, uint32_t options,
                                              dclg_report** out);
  DCLG_API dclg_status dclg_node_validate_local(const dclg_node* node, dclg_report** out);
  DCLG_API dclg_status dclg_node_validate_in(const dclg_node* node, const dclg_document* doc,
                                             uint32_t kind, dclg_span xpath, dclg_report** out);
  DCLG_API dclg_status dclg_report_get(const dclg_report* report, dclg_report_view* out);
  DCLG_API dclg_status dclg_report_xsd(const dclg_report* report, size_t index,
                                       dclg_xsd_issue* out);
  DCLG_API dclg_status dclg_report_schematron(const dclg_report* report, size_t index,
                                              dclg_schematron_issue* out);
  DCLG_API void dclg_report_release(dclg_report* report);

  /* DCLX handles own a document reference. Use the document retain, release and edit calls. */
  typedef dclg_document dclx_document;
  typedef struct dclg_archive_limits
  {
    size_t struct_size;
    size_t max_archive_bytes, max_entries, max_entry_bytes, max_total_bytes, max_compression_ratio;
  } dclg_archive_limits;
#define DCLG_ALLOW_STALE_ANNOTATIONS 1
#define DCLG_ALLOW_STALE_SIDECARS 2
#define DCLG_SUMMARY 1
#define DCLG_TABLE_OF_CONTENTS 2
#define DCLG_CONCEPTS 3
#define DCLG_REFERENCES 4

  DCLG_API dclg_status dclx_document_create(uint32_t abi, uint32_t major, uint32_t minor,
                                            dclx_document** out);
  DCLG_API dclg_status dclg_archive_limits_init(size_t size, dclg_archive_limits* out);
  DCLG_API dclg_status dclx_document_read(dclx_document* dclx, dclg_span path,
                                          const dclg_archive_limits* limits);
  DCLG_API dclg_status dclx_document_read_bytes(dclx_document* dclx, dclg_span zip,
                                                const dclg_archive_limits* limits);
  DCLG_API dclg_status dclx_document_write(dclx_document* dclx, dclg_span path, uint32_t flags);
  DCLG_API dclg_status dclx_document_write_bytes(dclx_document* dclx, uint32_t flags,
                                                 dclg_buffer** out);
  /* Copy untouched ZIP members to a fresh destination. NULL options use
     normal review checks and raw copying. Set verify to 1 to also check the
     CRC of copied entries. The caller owns a returned buffer. */
  typedef struct dclx_update_options
  {
    size_t struct_size;
    uint32_t flags;
    uint8_t verify;
  } dclx_update_options;
  DCLG_API dclg_status dclx_document_write_updated(dclx_document* dclx, dclg_span destination,
                                                   const dclx_update_options* options);
  DCLG_API dclg_status dclx_document_write_updated_bytes(dclx_document* dclx,
                                                         const dclx_update_options* options,
                                                         dclg_buffer** out);
  DCLG_API dclg_status dclx_document_stale(const dclx_document* dclx, uint32_t* out);
  DCLG_API dclg_status dclx_document_source_path(const dclx_document* dclx, dclg_buffer** out);
  DCLG_API dclg_status dclx_document_has_archive(const dclx_document* dclx, uint8_t* out);
  DCLG_API dclg_status dclx_document_has_annotations(const dclx_document* dclx, uint8_t* out);
  /* An absent relationship or member returns a null handle. The metadata
     snapshot owns the spans in its view until dclx_part_info_release. */
  typedef struct dclg_strings dclg_strings;
  typedef struct dclx_part_info dclx_part_info;
  typedef struct dclx_part_view
  {
    dclg_span part_path, mimetype, name, metadata_path;
    size_t size, compressed_size;
    uint32_t crc32;
    uint16_t compression_method;
    uint8_t has_name, has_metadata, stored;
  } dclx_part_view;
  DCLG_API dclg_status dclx_document_source_info(const dclx_document* dclx, dclx_part_info** out);
  DCLG_API dclg_status dclx_document_part_info(const dclx_document* dclx, dclg_span part,
                                               dclx_part_info** out);
  DCLG_API dclg_status dclx_part_info_get(const dclx_part_info* info, dclx_part_view* out);
  DCLG_API void dclx_part_info_release(dclx_part_info* info);
  /* A null name pointer omits the descriptor. Destination must not exist. */
  DCLG_API dclg_status dclx_document_set_named_source(dclx_document* dclx, dclg_span data,
                                                      dclg_span mimetype, const dclg_span* name);
  DCLG_API dclg_status dclx_document_bind_source(dclx_document* dclx, dclg_span part,
                                                 const dclg_span* name);
  DCLG_API dclg_status dclx_document_extract_source(const dclx_document* dclx,
                                                    dclg_span destination);
  DCLG_API dclg_status dclx_document_page_images(const dclx_document* dclx, dclg_strings** out);
  DCLG_API dclg_status dclx_document_resolve_src(const dclx_document* dclx, dclg_span uri,
                                                 dclg_buffer** out);
  DCLG_API dclg_status dclx_document_has_source(const dclx_document* dclx, uint8_t* out);
  DCLG_API dclg_status dclx_document_get_source(const dclx_document* dclx, dclg_buffer** data,
                                                dclg_buffer** mimetype);
  DCLG_API dclg_status dclx_document_set_source(dclx_document* dclx, dclg_span data,
                                                dclg_span mimetype);
  DCLG_API dclg_status dclx_document_clear_source(dclx_document* dclx);
  DCLG_API dclg_status dclx_document_part(const dclx_document* dclx, dclg_span path,
                                          dclg_buffer** out);
  DCLG_API dclg_status dclx_document_part_text(const dclx_document* dclx, dclg_span path,
                                               dclg_buffer** out);
  DCLG_API dclg_status dclx_document_set_part(dclx_document* dclx, dclg_span path, dclg_span data,
                                              dclg_span content_type);
  DCLG_API dclg_status dclx_document_remove_part(dclx_document* dclx, dclg_span path);
#define DCLG_TOC_WITH_TABLES 1
#define DCLG_TOC_WITH_PICTURES 2
#define DCLG_TOC_FORCE 4
#define DCLG_TOC_WITH_NESTED 8
  /* Pass zero for titles and body headings only. On success, *created is 1 if the
     TOC was written, 0 if an existing TOC was kept. */
  DCLG_API dclg_status dclx_document_create_toc(dclx_document* dclx, uint32_t flags,
                                                uint8_t* created);
  DCLG_API dclg_status dclx_document_set_role(dclx_document* dclx, uint32_t role,
                                              const dclg_document* value);
  DCLG_API dclg_status dclx_document_get_role(const dclx_document* dclx, uint32_t role,
                                              dclg_document** out);
  DCLG_API dclg_status dclx_document_clear_role(dclx_document* dclx, uint32_t role);

  DCLG_API dclg_status dclx_document_archive_paths(const dclx_document* dclx, dclg_strings** out);
  DCLG_API dclg_status dclx_document_annotation_paths(dclg_strings** out);
  DCLG_API size_t dclg_strings_size(const dclg_strings* strings);
  DCLG_API dclg_status dclg_strings_get(const dclg_strings* strings, size_t index, dclg_span* out);
  DCLG_API void dclg_strings_release(dclg_strings* strings);

  typedef struct dclx_document_report dclx_document_report;
  typedef struct dclx_document_issue
  {
    dclg_span code, path, message;
  } dclx_document_issue;
  /* Complete archive report with part-specific dclg_issue records. The version
     override applies only to document.xml. Both XML phases are required.
     Pass NULL for the defaults. Release with dclg_report_release. */
  DCLG_API dclg_status dclx_document_validate_with(const dclx_document* dclx,
                                                   const dclg_validation_options* options,
                                                   dclg_report** out);
  DCLG_API dclg_status dclx_document_validate(const dclx_document* dclx,
                                              dclx_document_report** out);
  DCLG_API size_t dclx_document_report_size(const dclx_document_report* report);
  DCLG_API dclg_status dclx_document_report_get(const dclx_document_report* report, size_t index,
                                                dclx_document_issue* out);
  /* Advisory findings do not contribute to the error count. */
  DCLG_API size_t dclx_document_report_warning_count(const dclx_document_report* report);
  DCLG_API dclg_status dclx_document_report_warning(const dclx_document_report* report,
                                                    size_t index, dclx_document_issue* out);
  DCLG_API void dclx_document_report_release(dclx_document_report* report);

  /* The byte counts cover the supplied UTF-8, including embedded zeros. */
  DCLG_API dclg_status dclg_hash(dclg_span text, uint64_t* out);
  typedef struct dclg_table_position
  {
    size_t row, column;
    uint8_t present;
  } dclg_table_position;
  DCLG_API dclg_status dclx_document_table_coordinates(dclx_document* doc, dclg_span xpath,
                                                       dclg_table_position* out);

  typedef struct dclg_overview
  {
    /* Release the owned path with dclg_buffer_release. */
    dclg_buffer* source_path;
    uint8_t valid;
    uint8_t has_archive;
    uint8_t has_annotations;
    size_t properties;
    size_t instances;
    size_t entities;
    size_t relations;
    uint8_t has_references;
    uint8_t has_summary;
    uint8_t has_toc;
    uint8_t has_concepts;
  } dclg_overview;
  DCLG_API dclg_status dclx_document_overview(const dclx_document* doc, dclg_overview* out);

  /* Each set call replaces a whole table, copying all fields before committing.
     Pass NULL with count zero to clear a table. Append and update also copy their
     inputs. Indexes refer to the full, unfiltered table, starting at zero.
     Query views remain valid until their owning result is released. */

  /* Null filter selects all rows. Use dclg_*_filter_init(sizeof(filter), &filter) for filtered
     queries. Row spans borrow from an independent snapshot, even if the DCLX document is edited or
     released. */
  typedef struct dclg_properties dclg_properties;
  typedef struct dclg_property_filter
  {
    size_t struct_size;
    dclg_span type;
    dclg_span label;
    dclg_span xpath;
    float min_conf;
  } dclg_property_filter;
  DCLG_API dclg_status dclg_property_filter_init(size_t size, dclg_property_filter* out);
  typedef struct dclg_property_view
  {
    dclg_span type;
    dclg_span xpath;
    dclg_span label;
    float confidence;
  } dclg_property_view;
  DCLG_API dclg_status dclx_document_set_properties(dclx_document* doc,
                                                    const dclg_property_view* rows, size_t count);
  DCLG_API dclg_status dclx_document_append_property(dclx_document* doc,
                                                     const dclg_property_view* row);
  DCLG_API dclg_status dclx_document_update_property(dclx_document* doc, size_t index,
                                                     const dclg_property_view* row);
  DCLG_API dclg_status dclx_document_delete_property(dclx_document* doc, size_t index);
  DCLG_API dclg_status dclx_document_query_properties(const dclx_document* dclx,
                                                      const dclg_property_filter* filter,
                                                      dclg_properties** out);
  DCLG_API size_t dclg_properties_size(const dclg_properties* result);
  DCLG_API dclg_status dclg_properties_get(const dclg_properties* records, size_t index,
                                           dclg_property_view* out);
  DCLG_API void dclg_properties_release(dclg_properties* records);

  typedef struct dclg_instances dclg_instances;
  typedef struct dclg_instance_filter
  {
    size_t struct_size;
    dclg_span type;
    dclg_span subtype;
    dclg_span name;
    dclg_span name_contains;
    dclg_span xpath;
    float min_conf;
    uint64_t entity_hash;
  } dclg_instance_filter;
  DCLG_API dclg_status dclg_instance_filter_init(size_t size, dclg_instance_filter* out);
  typedef struct dclg_instance_view
  {
    dclg_span type;
    dclg_span subtype;
    dclg_span xpath;
    float conf;
    uint64_t ehash;
    uint64_t ihash;
    uint64_t char_i;
    uint64_t char_j;
    dclg_span name;
    dclg_span original;
  } dclg_instance_view;
  DCLG_API dclg_status dclx_document_set_instances(dclx_document* doc,
                                                   const dclg_instance_view* rows, size_t count);
  DCLG_API dclg_status dclx_document_append_instance(dclx_document* doc,
                                                     const dclg_instance_view* row);
  DCLG_API dclg_status dclx_document_update_instance(dclx_document* doc, size_t index,
                                                     const dclg_instance_view* row);
  DCLG_API dclg_status dclx_document_delete_instance(dclx_document* doc, size_t index);
  DCLG_API dclg_status dclx_document_query_instances(const dclx_document* dclx,
                                                     const dclg_instance_filter* filter,
                                                     dclg_instances** out);
  DCLG_API size_t dclg_instances_size(const dclg_instances* result);
  DCLG_API dclg_status dclg_instances_get(const dclg_instances* records, size_t index,
                                          dclg_instance_view* out);
  DCLG_API void dclg_instances_release(dclg_instances* records);

  typedef struct dclg_entities dclg_entities;
  typedef struct dclg_entity_filter
  {
    size_t struct_size;
    dclg_span type;
    dclg_span subtype;
    dclg_span name;
    dclg_span name_contains;
    size_t min_count;
  } dclg_entity_filter;
  DCLG_API dclg_status dclg_entity_filter_init(size_t size, dclg_entity_filter* out);
  typedef struct dclg_entity_view
  {
    dclg_span type;
    dclg_span subtype;
    dclg_span name;
    uint64_t ehash;
    uint32_t count;
  } dclg_entity_view;
  DCLG_API dclg_status dclx_document_set_entities(dclx_document* doc, const dclg_entity_view* rows,
                                                  size_t count);
  DCLG_API dclg_status dclx_document_append_entity(dclx_document* doc, const dclg_entity_view* row);
  DCLG_API dclg_status dclx_document_update_entity(dclx_document* doc, size_t index,
                                                   const dclg_entity_view* row);
  DCLG_API dclg_status dclx_document_delete_entity(dclx_document* doc, size_t index);
  DCLG_API dclg_status dclx_document_query_entities(const dclx_document* dclx,
                                                    const dclg_entity_filter* filter,
                                                    dclg_entities** out);
  DCLG_API size_t dclg_entities_size(const dclg_entities* result);
  DCLG_API dclg_status dclg_entities_get(const dclg_entities* records, size_t index,
                                         dclg_entity_view* out);
  DCLG_API void dclg_entities_release(dclg_entities* records);

  typedef struct dclg_relations dclg_relations;
  typedef struct dclg_relation_filter
  {
    size_t struct_size;
    dclg_span name;
    dclg_span name_contains;
    float min_conf;
    uint64_t hash_i;
    uint64_t hash_j;
  } dclg_relation_filter;
  DCLG_API dclg_status dclg_relation_filter_init(size_t size, dclg_relation_filter* out);
  typedef struct dclg_relation_view
  {
    dclg_span name;
    float conf;
    uint64_t hash_i;
    uint64_t hash_j;
  } dclg_relation_view;
  DCLG_API dclg_status dclx_document_set_relations(dclx_document* doc,
                                                   const dclg_relation_view* rows, size_t count);
  DCLG_API dclg_status dclx_document_append_relation(dclx_document* doc,
                                                     const dclg_relation_view* row);
  DCLG_API dclg_status dclx_document_update_relation(dclx_document* doc, size_t index,
                                                     const dclg_relation_view* row);
  DCLG_API dclg_status dclx_document_delete_relation(dclx_document* doc, size_t index);
  DCLG_API dclg_status dclx_document_query_relations(const dclx_document* dclx,
                                                     const dclg_relation_filter* filter,
                                                     dclg_relations** out);
  DCLG_API size_t dclg_relations_size(const dclg_relations* result);
  DCLG_API dclg_status dclg_relations_get(const dclg_relations* records, size_t index,
                                          dclg_relation_view* out);
  DCLG_API void dclg_relations_release(dclg_relations* records);

  /* Thread IDs are positive decimal strings. Each result owns its spans until release. */
  typedef struct dclg_thread_ids dclg_thread_ids;
  typedef struct dclg_thread_info dclg_thread_info;
  typedef struct dclg_thread_target
  {
    dclg_span xpath;
    uint8_t is_virtual;
  } dclg_thread_target;
  typedef struct dclg_thread_info_view
  {
    dclg_span thread_id, host, diagnostic;
    size_t first_page, last_page, member_count, incoming_count;
  } dclg_thread_info_view;
  DCLG_API dclg_status dclg_document_thread_ids(const dclg_document* doc, dclg_thread_ids** out);
  DCLG_API size_t dclg_thread_ids_size(const dclg_thread_ids* ids);
  DCLG_API dclg_status dclg_thread_ids_get(const dclg_thread_ids* ids, size_t index,
                                           dclg_span* out);
  DCLG_API void dclg_thread_ids_release(dclg_thread_ids* ids);
  DCLG_API dclg_status dclg_document_thread_info(const dclg_document* doc, dclg_span id,
                                                 dclg_thread_info** out);
  DCLG_API dclg_status dclg_thread_info_get(const dclg_thread_info* info,
                                            dclg_thread_info_view* out);
  /* incoming selects the ordered xref sources (1) or members (0). */
  DCLG_API dclg_status dclg_thread_info_target(const dclg_thread_info* info, uint8_t incoming,
                                               size_t index, dclg_thread_target* out);
  DCLG_API void dclg_thread_info_release(dclg_thread_info* info);

  /* XML structural edits. NULL options mean exact UTF-8, immediate commit, no inverse.
     Zero-initialize the options and set struct_size to sizeof(dclg_structure_options). */
  typedef struct dclg_structure_options
  {
    size_t struct_size, expected_revision;
    uint8_t has_expected_revision, keep_inverse, reserialize, preview, strict, repair;
  } dclg_structure_options;
  typedef struct dclg_structure_edit dclg_structure_edit;
  typedef struct dclg_structure_edit_view
  {
    size_t revision_before, revision_after;
    uint8_t changed, preview, has_inverse;
    dclg_span thread_id, conflict;
    size_t affected_count, group_count, part_count, inserted_count, removed_count, member_count,
        incoming_count;
  } dclg_structure_edit_view;
#define DCLG_EDIT_THREAD_IDS 1
#define DCLG_EDIT_GROUP_PATHS 2
#define DCLG_EDIT_ARCHIVE_PARTS 3
#define DCLG_EDIT_INSERTED 4
#define DCLG_EDIT_REMOVED 5
#define DCLG_EDIT_CONFLICT_MEMBERS 6
#define DCLG_EDIT_CONFLICT_XREFS 7
  /* An unresolved merge or a dangling-reference conflict returns OK with a nonempty
     conflict, changed=0 and the implicated members/xrefs. No revision is consumed. */
  DCLG_API dclg_status dclg_structure_edit_get(const dclg_structure_edit* edit,
                                               dclg_structure_edit_view* out);
  /* Select DCLG_EDIT_*. Each returned string is an owned buffer. is_virtual may be NULL. */
  DCLG_API dclg_status dclg_structure_edit_at(const dclg_structure_edit* edit, uint32_t field,
                                              size_t index, uint8_t* is_virtual, dclg_buffer** out);
  /* A removed target returns OK with a NULL output. */
  DCLG_API dclg_status dclg_structure_edit_translate(const dclg_structure_edit* edit,
                                                     dclg_thread_target target, dclg_buffer** out);
  DCLG_API void dclg_structure_edit_release(dclg_structure_edit* edit);
  DCLG_API dclg_status dclg_document_undo_structure(dclg_document* doc,
                                                    const dclg_structure_edit* edit);
  DCLG_API dclg_status dclg_document_set_thread_id(dclg_document* doc, dclg_thread_target target,
                                                   dclg_span id,
                                                   const dclg_structure_options* options,
                                                   dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_clear_thread(dclg_document* doc, dclg_thread_target target,
                                                  const dclg_structure_options* options,
                                                  dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_set_xref(dclg_document* doc, dclg_thread_target target,
                                              dclg_span id, const dclg_structure_options* options,
                                              dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_clear_xref(dclg_document* doc, dclg_thread_target target,
                                                const dclg_structure_options* options,
                                                dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_connect(dclg_document* doc, const dclg_thread_target* targets,
                                             size_t count, const dclg_span* merge_into,
                                             const dclg_structure_options* options,
                                             dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_rename_thread(dclg_document* doc, dclg_span old_id,
                                                   dclg_span new_id,
                                                   const dclg_structure_options* options,
                                                   dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_delete_thread(dclg_document* doc, dclg_span id,
                                                   const dclg_structure_options* options,
                                                   dclg_structure_edit** out);

  /* Inclusive, complete sibling blocks. Page breaks stay at the document root. */
  DCLG_API dclg_status dclg_document_group_range(dclg_document* doc, dclg_span start_xpath,
                                                 dclg_span end_xpath,
                                                 const dclg_structure_options* options,
                                                 dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_ungroup(dclg_document* doc, dclg_span group_xpath,
                                             uint8_t whole_thread,
                                             const dclg_structure_options* options,
                                             dclg_structure_edit** out);

  /* The structure snapshot owns all returned spans. A zero-sized parent XPath
     denotes a root section. Predicates avoid constructing absolute paths. */
  typedef struct dclg_structure dclg_structure;
  typedef struct dclg_structure_view
  {
    size_t section_count, max_depth;
    uint8_t is_flat, is_nested;
  } dclg_structure_view;
  typedef struct dclg_section_link
  {
    dclg_span xpath, parent_xpath, explicit_parent_xpath, implicit_reason, diagnostic;
    size_t level, depth, page;
    uint8_t has_level;
  } dclg_section_link;
  DCLG_API dclg_status dclg_document_is_flat(const dclg_document* doc, uint8_t* out);
  DCLG_API dclg_status dclg_document_is_nested(const dclg_document* doc, uint8_t* out);
  DCLG_API dclg_status dclg_document_structure(const dclg_document* doc, dclg_structure** out);
  DCLG_API dclg_status dclg_structure_get(const dclg_structure* data, dclg_structure_view* out);
  DCLG_API dclg_status dclg_structure_section(const dclg_structure* data, size_t index,
                                              dclg_section_link* out);
  DCLG_API void dclg_structure_release(dclg_structure* data);

  /* Reorganize body sections only. Repair permits reinterpreting conflicts by
     level. Strict nesting rejects any implicit boundary before publication. */
  DCLG_API dclg_status dclg_document_set_flat(dclg_document* doc,
                                              const dclg_structure_options* options,
                                              dclg_structure_edit** out);
  DCLG_API dclg_status dclg_document_set_nested(dclg_document* doc,
                                                const dclg_structure_options* options,
                                                dclg_structure_edit** out);

#ifdef __cplusplus
}
#endif

#endif

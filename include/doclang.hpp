#ifndef DOCLANG_HPP
#define DOCLANG_HPP

#include <doclang.h>

#include <algorithm>
#include <array>
#include <compare>
#include <cstdint>
#include <memory>
#include <vector>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace doclang
{
  class Error : public std::runtime_error
  {
  public:

    Error(dclg_status status, const char* message);
    dclg_status status() const noexcept;

  private:

    dclg_status code;
  };

  class InvalidArgument : public Error
  {
  public:

    using Error::Error;
  };

  class VersionMismatch : public Error
  {
  public:

    using Error::Error;
  };

  class InvalidXml : public Error
  {
  public:

    using Error::Error;
  };

  class OutOfRange : public Error
  {
  public:

    using Error::Error;
  };
  class StaleCursor : public Error
  {
  public:

    using Error::Error;
  };

  class InvalidDclxDocument : public Error
  {
  public:

    using Error::Error;
  };
  class IoError : public Error
  {
  public:

    using Error::Error;
  };
  class StaleDclxDocument : public Error
  {
  public:

    using Error::Error;
  };

  inline Error::Error(dclg_status status, const char* message)
      : std::runtime_error(message), code(status)
  {
  }

  inline dclg_status Error::status() const noexcept
  {
    return code;
  }

  namespace detail
  {
    inline void check(dclg_status status)
    {
      switch(status)
        {
        case DCLG_OK:
          return;
        case DCLG_INVALID_ARGUMENT:
          throw InvalidArgument(status, dclg_last_error());
        case DCLG_VERSION_MISMATCH:
          throw VersionMismatch(status, dclg_last_error());
        case DCLG_INVALID_XML:
          throw InvalidXml(status, dclg_last_error());
        case DCLG_OUT_OF_RANGE:
          throw OutOfRange(status, dclg_last_error());
        case DCLG_STALE_CURSOR:
          throw StaleCursor(status, dclg_last_error());
        case DCLG_INVALID_DCLX_DOCUMENT:
          throw InvalidDclxDocument(status, dclg_last_error());
        case DCLG_IO_ERROR:
          throw IoError(status, dclg_last_error());
        case DCLG_STALE_DCLX_DOCUMENT:
          throw StaleDclxDocument(status, dclg_last_error());
        case DCLG_OUT_OF_MEMORY:
          throw std::bad_alloc();
        default:
          throw Error(status, dclg_last_error());
        }
    }
  }

  namespace detail
  {
    inline dclg_span span(std::string_view s)
    {
      return { s.data(), s.size() };
    }
    inline std::string copy(dclg_span s)
    {
      return std::string(s.data ? s.data : "", s.size);
    }
    inline std::string string_result(dclg_buffer* raw)
    {
      const std::unique_ptr<dclg_buffer, decltype(&dclg_buffer_release)> snapshot(
          raw, dclg_buffer_release);
      return std::string(dclg_buffer_data(snapshot.get()), dclg_buffer_size(snapshot.get()));
    }
    template <class T, auto Release> struct Releaser
    {
      void operator()(T* ptr) const noexcept
      {
        Release(ptr);
      }
    };
    template <class T, auto Release> using Owner = std::unique_ptr<T, Releaser<T, Release>>;
  }
  enum class ElementTag : std::uint32_t
  {
    audio = DCLG_ELEMENT_AUDIO,
    bdiv = DCLG_ELEMENT_BDIV,
    bold = DCLG_ELEMENT_BOLD,
    caption = DCLG_ELEMENT_CAPTION,
    chapter = DCLG_ELEMENT_CHAPTER,
    checkbox = DCLG_ELEMENT_CHECKBOX,
    ched = DCLG_ELEMENT_CHED,
    code = DCLG_ELEMENT_CODE,
    content = DCLG_ELEMENT_CONTENT,
    corn = DCLG_ELEMENT_CORN,
    cover = DCLG_ELEMENT_COVER,
    custom = DCLG_ELEMENT_CUSTOM,
    default_resolution = DCLG_ELEMENT_DEFAULT_RESOLUTION,
    description = DCLG_ELEMENT_DESCRIPTION,
    doclang = DCLG_ELEMENT_DOCLANG,
    ecel = DCLG_ELEMENT_ECEL,
    fcel = DCLG_ELEMENT_FCEL,
    field_heading = DCLG_ELEMENT_FIELD_HEADING,
    field_item = DCLG_ELEMENT_FIELD_ITEM,
    field_region = DCLG_ELEMENT_FIELD_REGION,
    footnote = DCLG_ELEMENT_FOOTNOTE,
    formula = DCLG_ELEMENT_FORMULA,
    frame = DCLG_ELEMENT_FRAME,
    group = DCLG_ELEMENT_GROUP,
    handwriting = DCLG_ELEMENT_HANDWRITING,
    head = DCLG_ELEMENT_HEAD,
    heading = DCLG_ELEMENT_HEADING,
    hint = DCLG_ELEMENT_HINT,
    href = DCLG_ELEMENT_HREF,
    hours = DCLG_ELEMENT_HOURS,
    index = DCLG_ELEMENT_INDEX,
    italic = DCLG_ELEMENT_ITALIC,
    key = DCLG_ELEMENT_KEY,
    label = DCLG_ELEMENT_LABEL,
    layer = DCLG_ELEMENT_LAYER,
    lcel = DCLG_ELEMENT_LCEL,
    ldiv = DCLG_ELEMENT_LDIV,
    list = DCLG_ELEMENT_LIST,
    location = DCLG_ELEMENT_LOCATION,
    marker = DCLG_ELEMENT_MARKER,
    meta = DCLG_ELEMENT_META,
    minutes = DCLG_ELEMENT_MINUTES,
    msecs = DCLG_ELEMENT_MSECS,
    nl = DCLG_ELEMENT_NL,
    page_break = DCLG_ELEMENT_PAGE_BREAK,
    page_footer = DCLG_ELEMENT_PAGE_FOOTER,
    page_header = DCLG_ELEMENT_PAGE_HEADER,
    picture = DCLG_ELEMENT_PICTURE,
    rhed = DCLG_ELEMENT_RHED,
    rtl = DCLG_ELEMENT_RTL,
    seconds = DCLG_ELEMENT_SECONDS,
    src = DCLG_ELEMENT_SRC,
    srow = DCLG_ELEMENT_SROW,
    strikethrough = DCLG_ELEMENT_STRIKETHROUGH,
    subscript = DCLG_ELEMENT_SUBSCRIPT,
    summary = DCLG_ELEMENT_SUMMARY,
    superscript = DCLG_ELEMENT_SUPERSCRIPT,
    table = DCLG_ELEMENT_TABLE,
    tabular = DCLG_ELEMENT_TABULAR,
    text = DCLG_ELEMENT_TEXT,
    thread = DCLG_ELEMENT_THREAD,
    track = DCLG_ELEMENT_TRACK,
    ucel = DCLG_ELEMENT_UCEL,
    underline = DCLG_ELEMENT_UNDERLINE,
    value = DCLG_ELEMENT_VALUE,
    voice = DCLG_ELEMENT_VOICE,
    xcel = DCLG_ELEMENT_XCEL,
    xref = DCLG_ELEMENT_XREF,
    redaction = DCLG_ELEMENT_REDACTION,
    surface = DCLG_ELEMENT_SURFACE,
  };
  inline std::optional<ElementTag> element_tag_from_string(std::string_view input)
  {
    uint32_t code = 0;
    detail::check(dclg_vocabulary_lookup(DCLG_ELEMENT, detail::span(input), &code));
    if(!code)
      {
        return std::nullopt;
      }
    return static_cast<ElementTag>(code);
  }
  inline std::string_view xml_name(ElementTag value)
  {
    const char* raw = nullptr;
    detail::check(dclg_vocabulary_name(DCLG_ELEMENT, static_cast<uint32_t>(value), &raw));
    return raw;
  }
  enum class AttributeName : std::uint32_t
  {
    class_ = DCLG_ATTRIBUTE_CLASS,
    height = DCLG_ATTRIBUTE_HEIGHT,
    level = DCLG_ATTRIBUTE_LEVEL,
    resolution = DCLG_ATTRIBUTE_RESOLUTION,
    thread_id = DCLG_ATTRIBUTE_THREAD_ID,
    uri = DCLG_ATTRIBUTE_URI,
    value = DCLG_ATTRIBUTE_VALUE,
    version = DCLG_ATTRIBUTE_VERSION,
    width = DCLG_ATTRIBUTE_WIDTH,
    xmlns = DCLG_ATTRIBUTE_XMLNS,
  };
  inline std::optional<AttributeName> attribute_name_from_string(std::string_view input)
  {
    uint32_t code = 0;
    detail::check(dclg_vocabulary_lookup(DCLG_ATTRIBUTE, detail::span(input), &code));
    if(!code)
      {
        return std::nullopt;
      }
    return static_cast<AttributeName>(code);
  }
  inline std::string_view xml_name(AttributeName value)
  {
    const char* raw = nullptr;
    detail::check(dclg_vocabulary_name(DCLG_ATTRIBUTE, static_cast<uint32_t>(value), &raw));
    return raw;
  }
  enum class OtslToken : std::uint32_t
  {
    fc = DCLG_OTSL_FC,
    ec = DCLG_OTSL_EC,
    ch = DCLG_OTSL_CH,
    rh = DCLG_OTSL_RH,
    co = DCLG_OTSL_CO,
    sr = DCLG_OTSL_SR,
    lc = DCLG_OTSL_LC,
    uc = DCLG_OTSL_UC,
    xc = DCLG_OTSL_XC,
    nl = DCLG_OTSL_NL,
  };
  inline std::optional<OtslToken> otsl_token_from_string(std::string_view input)
  {
    uint32_t code = 0;
    detail::check(dclg_vocabulary_lookup(DCLG_OTSL, detail::span(input), &code));
    if(!code)
      {
        return std::nullopt;
      }
    return static_cast<OtslToken>(code);
  }
  inline std::string_view xml_name(OtslToken value)
  {
    const char* raw = nullptr;
    detail::check(dclg_vocabulary_name(DCLG_OTSL, static_cast<uint32_t>(value), &raw));
    return raw;
  }

  struct Version
  {
    std::uint32_t major, minor;
    static Version parse(std::string_view text);
    std::string to_string() const;
    auto operator<=>(const Version&) const = default;
  };
  inline Version Version::parse(std::string_view text)
  {
    dclg_version v{};
    detail::check(dclg_version_parse(detail::span(text), &v));
    return { v.major, v.minor };
  }
  inline std::string Version::to_string() const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_version_format({ major, minor }, &raw));
    return detail::string_result(raw);
  }

  using BoundingBox = std::array<float, 4>;
  using Quad = std::array<std::pair<std::int64_t, std::int64_t>, 4>;
  struct Item
  {
    std::string name, xml, text;
    std::optional<std::string> xpath;
    std::optional<int> page;
    std::optional<std::array<int, 4>> bbox;
  };
  struct NodeRecord
  {
    std::string xpath, parent_xpath, name, text;
    bool truncated;
    int page;
    std::optional<BoundingBox> bbox;
  };
  class Cursor
  {
  public:

    explicit Cursor(dclg_cursor* owned);
    std::optional<Item> next();

  private:

    detail::Owner<dclg_cursor, dclg_cursor_release> handle;
  };
  inline Cursor::Cursor(dclg_cursor* owned) : handle(owned)
  {
    if(!owned)
      {
        throw InvalidArgument(DCLG_INVALID_ARGUMENT, "cannot adopt a null cursor");
      }
  }
  inline std::optional<Item> Cursor::next()
  {
    dclg_item* raw = nullptr;
    detail::check(dclg_cursor_next(handle.get(), &raw));
    if(!raw)
      {
        return std::nullopt;
      }
    detail::Owner<dclg_item, dclg_item_release> owner(raw);
    dclg_item_view v{};
    detail::check(dclg_item_get(raw, &v));
    Item item;
    item.name = detail::copy(v.name);
    item.xml = detail::copy(v.xml);
    item.text = detail::copy(v.text);
    if(v.has_xpath)
      {
        item.xpath = detail::copy(v.xpath);
      }
    if(v.has_page)
      {
        item.page = v.page;
      }
    if(v.has_bbox)
      {
        item.bbox = std::to_array(v.bbox);
      }
    return item;
  }
  namespace detail
  {
    inline BoundingBox box(dclg_box b)
    {
      return { b.x0, b.y0, b.x1, b.y1 };
    }
  }

  namespace detail
  {
    template <typename Create, typename... Args> dclg_node* make_node(Create create, Args... args)
    {
      dclg_node* out = nullptr;
      check(create(args..., &out));
      return out;
    }
  }

  struct XsdIssue
  {
    int line;
    std::string message;
  };
  struct SchematronIssue
  {
    std::string assertion, location, message;
  };
  struct Issue
  {
    std::string code, severity, phase, spec_version, part, xpath, message;
    std::int32_t line = 0, column = 0;
  };
  struct ValidationReport
  {
    bool ok() const noexcept;
    std::string first_error() const;
    std::pair<bool, std::string> is_valid() const;
    std::string scope;
    std::string first_message;
    std::vector<XsdIssue> xsd_errors;
    std::vector<SchematronIssue> schematron_errors;
    std::vector<Issue> issues;
    std::optional<std::string> declared_version, requested_version, effective_version;
    bool loaded = false, complete = false, xsd_checked = false, rules_checked = false;
  };
  struct ValidationOptions
  {
    bool allow_empty_namespace = false;
    bool xsd_only = false;
    bool schematron_only = false;
    std::string spec_version;
    bool strict = true;
  };
  enum class InsertionKind : std::uint32_t
  {
    append_child = DCLG_APPEND_CHILD,
    prepend_child = DCLG_PREPEND_CHILD,
    before = DCLG_BEFORE,
    after = DCLG_AFTER,
    replace = DCLG_REPLACE
  };
  struct InsertionSite
  {
    InsertionKind kind;
    std::string xpath;
    static InsertionSite append_child(std::string path);
    static InsertionSite prepend_child(std::string path);
    static InsertionSite before(std::string path);
    static InsertionSite after(std::string path);
    static InsertionSite replace(std::string path);
  };
  class DoclangDocument;

  class Node
  {
  public:

    static Node element(std::string_view name);
    static Node element(ElementTag tag);
    static Node from_xml(std::string_view xml);
    static Node adopt(dclg_node* owned);
    dclg_node* get() const noexcept;

    /* attributes */
    void set_attribute(AttributeName name, std::string_view value);
    void remove_attribute(AttributeName name);
    std::string name() const;
    std::string to_xml() const;

    /* validation */
    ValidationReport validate_local() const;
    std::pair<bool, std::string> is_valid() const;
    ValidationReport validate_in(const DoclangDocument& document, const InsertionSite& site) const;
    std::pair<bool, std::string> is_valid_in(const DoclangDocument& document,
                                             const InsertionSite& site) const;

    /* editing */
    void set_attribute(std::string_view name, std::string_view value);
    void remove_attribute(std::string_view name);
    void set_text(std::string_view text_value);
    void append_text(std::string_view text_value);
    void append_child(const Node& content);
    void prepend_child(const Node& content);
    void insert_before(std::string_view xpath, const Node& content);
    void insert_after(std::string_view xpath, const Node& content);

  protected:

    explicit Node(dclg_node* owned);

  private:

    std::shared_ptr<dclg_node> handle;
  };

  inline Node::Node(dclg_node* owned) : handle(owned, dclg_node_release)
  {
    if(!owned)
      {
        throw InvalidArgument(DCLG_INVALID_ARGUMENT, "cannot adopt null node");
      }
  }
  inline Node Node::adopt(dclg_node* owned)
  {
    return Node(owned);
  }
  inline Node Node::element(ElementTag tag)
  {
    return element(xml_name(tag));
  }
  inline dclg_node* Node::get() const noexcept
  {
    return handle.get();
  }
  inline void Node::set_attribute(AttributeName key, std::string_view value)
  {
    set_attribute(xml_name(key), value);
  }
  inline void Node::remove_attribute(AttributeName key)
  {
    remove_attribute(xml_name(key));
  }
  class Text : public Node
  {
  public:

    explicit Text(std::string_view text = "");
  };
  class Formula : public Node
  {
  public:

    explicit Formula(std::string_view text = "");
  };
  class Heading : public Node
  {
  public:

    explicit Heading(std::string_view text = "", std::size_t level = 1);
  };
  class Footnote : public Node
  {
  public:

    explicit Footnote(std::string_view text = "");
  };
  class FieldRegion : public Node
  {
  public:

    FieldRegion();
  };
  class FieldItem : public Node
  {
  public:

    FieldItem();
  };
  class Picture : public Node
  {
  public:

    explicit Picture(std::string_view src = "");
    void set_src(std::string_view value);
    void set_caption(std::string_view value);
    void set_tabular(const Node& table);
  };
  class List : public Node
  {
  public:

    explicit List(std::string_view kind = "unordered");
    std::size_t item_count() const;
    void append_item(const Node& content);
    void insert_item(std::size_t index, const Node& content);
    void append_item_text(std::string_view value);
    void insert_item_text(std::size_t index, std::string_view value);
    void append_to_item(std::size_t index, const Node& content);
    void delete_item(std::size_t index);
  };
  class Table : public Node
  {
  public:

    Table(std::size_t rows, std::size_t columns);
    void set_caption(std::string_view value);
    std::size_t row_count() const;
    void insert_row(std::size_t index);
    void delete_row(std::size_t index);
    std::size_t column_count() const;
    void insert_column(std::size_t index);
    void delete_column(std::size_t index);
    void append_to_cell(std::size_t row, std::size_t column, const Node& content);
    void clear_cell(std::size_t row, std::size_t column);
    void set_cell(std::size_t row, std::size_t column, const Node& content);
  };

  struct ElementHead
  {
    /* value comparison */
    bool operator==(const ElementHead& other) const = default;

    /* snapshot */
    std::optional<std::size_t> heading_level, thread_id;
    std::string label, content_layer;
    std::optional<std::string> description, source_uri;
    bool has_level = false, has_label = false, has_layer = false;
  };

  enum class EditProperty : std::uint32_t
  {
    level = DCLG_EDIT_LEVEL,
    description = DCLG_EDIT_DESCRIPTION,
    label = DCLG_EDIT_LABEL
  };
  struct Edit
  {
    /* constructors */
    static Edit heading_level(std::string_view xpath, std::size_t level);
    static Edit description(std::string_view xpath, std::optional<std::string> value);
    static Edit label(std::string_view xpath, std::optional<std::string> value);
    /* edit inputs */
    std::string xpath;
    EditProperty property;
    std::optional<std::string> value;
  };
  inline Edit Edit::heading_level(std::string_view xpath, std::size_t level)
  {
    return { std::string(xpath), EditProperty::level, std::to_string(level) };
  }
  inline Edit Edit::description(std::string_view xpath, std::optional<std::string> value)
  {
    return { std::string(xpath), EditProperty::description, std::move(value) };
  }
  inline Edit Edit::label(std::string_view xpath, std::optional<std::string> value)
  {
    return { std::string(xpath), EditProperty::label, std::move(value) };
  }
  struct EditOptions
  {
    std::optional<std::size_t> expected_revision;
    bool keep_inverse = false;
    bool exact = true;
  };
  struct Change
  {
    std::string xpath;
    EditProperty property;
    std::optional<std::string> before, after;
  };
  class EditReport
  {
  public:

    /* snapshots */
    std::size_t revision_before = 0, revision_after = 0;
    bool annotations_stale = false, sidecars_stale = false, has_inverse = false;
    std::vector<Change> changes;

  private:

    friend class DoclangDocument;
    /* original bytes and identity stay owned by the core */
    detail::Owner<dclg_changes, dclg_changes_release> data;
  };
  inline std::string canonical_path(std::string_view xpath)
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_canonical_path(detail::span(xpath), &raw));
    return detail::string_result(raw);
  }

  struct IndexLimits
  {
    std::optional<std::size_t> max_elements, max_bytes;
  };
  struct IndexSummary
  {
    std::uint64_t document_id;
    std::size_t revision, count, bytes, thread_count;
    bool complete;
  };
  struct TextRun
  {
    /* value comparison */
    bool operator==(const TextRun& other) const = default;

    /* snapshot */
    std::string xpath;
    std::size_t start, end;
  };
  struct Element
  {
    /* value comparison */
    bool operator==(const Element& other) const = default;

    /* snapshot */
    std::string xpath, parent_xpath, container_xpath, surface_xpath, tag, kind, text, marker,
        diagnostic;
    ElementHead head;
    std::size_t order = 0, page = 0, last_page = 0, ordinal = 0, length = 0;
    bool is_virtual = false, container_virtual = false, truncated = false, furniture = false;
    std::optional<std::pair<std::size_t, std::size_t>> byte_range;
    std::vector<double> locations, resolutions;
    std::optional<BoundingBox> bbox;
    std::vector<TextRun> runs;
    std::vector<std::string> captions;
  };
  struct ElementFilter
  {
    std::string within, container, tag, kind;
    std::size_t start = 0, page = 0;
    std::optional<std::size_t> limit, max_text_chars;
  };
  struct ElementStatus
  {
    /* value comparison */
    bool operator==(const ElementStatus& other) const = default;

    /* snapshot */
    std::uint64_t document_id;
    std::size_t revision, emitted, next_start;
    bool complete, traversal_truncated, text_truncated;
    std::string diagnostic;
  };
  struct HeadingOptions
  {
    bool with_fields = false, with_furniture = false, with_tables = false, with_pictures = false,
         with_nested = false;
  };
  struct HeadingEntry
  {
    /* value comparison */
    bool operator==(const HeadingEntry& other) const = default;

    /* snapshot */
    std::string xpath, parent_xpath, label, target, tag;
    std::size_t level, depth, page;
    bool has_level;
  };
  struct Fragment
  {
    /* value comparison */
    bool operator==(const Fragment& other) const = default;

    /* snapshot */
    std::string xpath;
    std::size_t order, page;
    bool is_virtual;
  };
  struct LogicalThread
  {
    /* value comparison */
    bool operator==(const LogicalThread& other) const = default;

    /* snapshot */
    std::string host, text;
    std::size_t thread_id, first_page, last_page;
    bool consistent;
    std::vector<Fragment> fragments;
  };

  class ElementCursor
  {
  public:

    /* iteration */
    std::optional<Element> next();
    ElementStatus status() const;
    void resume(std::size_t limit);

  private:

    friend class DoclangDocument;
    friend class DocumentIndex;
    explicit ElementCursor(dclg_elements* owned);

  private:

    /* cursor ownership */
    detail::Owner<dclg_elements, dclg_elements_release> handle;
  };
  struct Cell
  {
    /* value comparison */
    bool operator==(const Cell&) const = default;

    /* derived reading and original virtual block */
    std::string xpath, fragment_xpath, token, header_role, text;
    std::optional<std::string> anchor_xpath;
    std::optional<std::size_t> anchor_row, anchor_column;
    std::size_t row = 0, column = 0, local_row = 0, local_column = 0, row_span = 0, column_span = 0,
                page = 0;
    bool covered = false, ambiguous = false;
    std::vector<std::string> components;
    Element element;
  };
  struct TableInfo
  {
    std::size_t rows, columns, count;
    bool combined, complete;
  };
  class TableView
  {
  public:

    /* access by physical position and logical anchor */
    TableInfo info() const;
    std::vector<std::string> diagnostics() const;
    std::vector<std::string> fragments() const;
    std::vector<Cell> cells() const;
    Cell position_at(std::size_t row, std::size_t column) const;
    Cell cell_at(std::size_t row, std::size_t column) const;
    std::vector<Cell> headers_at(std::size_t row, std::size_t column) const;

  private:

    /* conversion */
    friend class DocumentIndex;
    explicit TableView(dclg_grid* raw);
    Cell cell(std::size_t i) const;
    Cell find(std::size_t row, std::size_t column, bool resolve) const;
    dclg_grid_summary summary() const;

  private:

    /* ownership */
    detail::Owner<dclg_grid, dclg_grid_release> handle;
  };

  class DocumentIndex
  {
  public:

    /* immutable snapshot */
    IndexSummary info() const;
    std::vector<std::string> diagnostics() const;
    std::string item_text(std::string_view xpath) const;
    Element at(std::string_view xpath, bool is_virtual = false) const;
    bool span_matches(std::string_view xpath, std::size_t begin, std::size_t end,
                      std::string_view value, bool is_virtual = false) const;
    ElementCursor iter_elements(const ElementFilter& filter = {}) const;
    std::vector<HeadingEntry> headings(HeadingOptions options = {}) const;
    TableView table_at(std::string_view xpath, bool combined = false) const;
    std::vector<LogicalThread> threads() const;
    LogicalThread thread_at(std::string_view host, std::size_t id) const;

  private:

    friend class DoclangDocument;
    explicit DocumentIndex(dclg_index* owned);
    LogicalThread thread(std::size_t i) const;

  private:

    /* snapshot ownership */
    detail::Owner<dclg_index, dclg_index_release> handle;
  };
  namespace detail
  {
    inline ElementHead copy_head(const dclg_head_view& view)
    {
      ElementHead result;
      if(view.heading_level)
        {
          result.heading_level = view.heading_level;
        }
      result.has_level = view.has_level;
      if(view.thread_id)
        {
          result.thread_id = view.thread_id;
        }
      result.has_label = view.has_label;
      result.label = detail::copy(view.label);
      result.has_layer = view.has_layer;
      result.content_layer = detail::copy(view.content_layer);
      if(view.has_source_uri)
        {
          result.source_uri = detail::copy(view.source_uri);
        }
      if(view.has_description)
        {
          result.description = detail::copy(view.description);
        }
      return result;
    }

    inline Element element_result(dclg_element* raw)
    {
      Owner<dclg_element, dclg_element_release> owner(raw);
      dclg_element_view v{};
      check(dclg_element_get(raw, &v));
      Element item;
      item.xpath = copy(v.xpath);
      item.parent_xpath = copy(v.parent_xpath);
      item.container_xpath = copy(v.container_xpath);
      item.surface_xpath = copy(v.surface_xpath);
      item.tag = copy(v.tag);
      item.kind = copy(v.kind);
      item.text = copy(v.text);
      item.marker = copy(v.marker);
      item.diagnostic = copy(v.diagnostic);
      item.head = copy_head(v.head);
      item.order = v.order;
      item.page = v.page;
      item.last_page = v.last_page;
      item.ordinal = v.ordinal;
      item.length = v.length;
      item.is_virtual = v.is_virtual;
      item.container_virtual = v.container_virtual;
      item.truncated = v.truncated;
      item.furniture = v.furniture;
      if(v.has_bytes)
        {
          item.byte_range = std::pair{ v.byte_start, v.byte_end };
        }
      if(v.location_count)
        {
          item.locations.assign(v.locations, v.locations + v.location_count);
          item.resolutions.assign(v.resolutions, v.resolutions + v.location_count);
          item.bbox = BoundingBox{ v.bbox[0], v.bbox[1], v.bbox[2], v.bbox[3] };
        }
      item.runs.reserve(v.run_count);
      for(std::size_t i = 0; i < v.run_count; ++i)
        {
          dclg_text_run run{};
          check(dclg_element_run(raw, i, &run));
          item.runs.push_back({ copy(run.xpath), run.start, run.end });
        }
      item.captions.reserve(v.caption_count);
      for(std::size_t i = 0; i < v.caption_count; ++i)
        {
          dclg_span path{};
          check(dclg_element_caption(raw, i, &path));
          item.captions.push_back(copy(path));
        }
      return item;
    }
    inline dclg_element_filter selectors(const ElementFilter& f)
    {
      return { sizeof(dclg_element_filter),
               span(f.within),
               span(f.container),
               span(f.tag),
               span(f.kind),
               f.start,
               f.page,
               f.limit.value_or(0),
               f.max_text_chars.value_or(0),
               f.limit.has_value(),
               f.max_text_chars.has_value() };
    }
    template <class Handle, class Get>
    inline std::vector<HeadingEntry> read_headings(Handle* handle, Get get, HeadingOptions opts)
    {
      dclg_heading_options_v2 options{ { sizeof(options), opts.with_fields, opts.with_furniture,
                                         opts.with_tables, opts.with_pictures },
                                       opts.with_nested };
      dclg_headings* raw = nullptr;
      check(get(handle, &options.base, &raw));
      Owner<dclg_headings, dclg_headings_release> owner(raw);
      std::size_t count = 0;
      check(dclg_headings_count(raw, &count));
      std::vector<HeadingEntry> entries;
      entries.reserve(count);
      for(std::size_t i = 0; i < count; ++i)
        {
          dclg_heading_view v{};
          check(dclg_headings_get(raw, i, &v));
          entries.push_back({ copy(v.xpath), copy(v.parent_xpath), copy(v.label), copy(v.target),
                              copy(v.tag), v.level, v.depth, v.page, v.has_level != 0 });
        }
      return entries;
    }
  }
  inline ElementCursor::ElementCursor(dclg_elements* owned) : handle(owned)
  {
  }
  inline std::optional<Element> ElementCursor::next()
  {
    dclg_element* raw = nullptr;
    detail::check(dclg_elements_next(handle.get(), &raw));
    if(!raw)
      {
        return {};
      }
    return detail::element_result(raw);
  }
  inline ElementStatus ElementCursor::status() const
  {
    dclg_element_status v{};
    detail::check(dclg_elements_info(handle.get(), &v));
    return { v.document_id,
             v.revision,
             v.emitted,
             v.next_start,
             v.complete != 0,
             v.traversal_truncated != 0,
             v.text_truncated != 0,
             detail::copy(v.diagnostic) };
  }
  inline void ElementCursor::resume(std::size_t limit)
  {
    detail::check(dclg_elements_resume(handle.get(), limit));
  }
  inline DocumentIndex::DocumentIndex(dclg_index* owned) : handle(owned)
  {
  }
  inline IndexSummary DocumentIndex::info() const
  {
    dclg_index_summary v{};
    detail::check(dclg_index_info(handle.get(), &v));
    return { v.document_id, v.revision, v.count, v.bytes, v.thread_count, v.complete != 0 };
  }
  inline std::vector<std::string> DocumentIndex::diagnostics() const
  {
    dclg_index_summary v{};
    detail::check(dclg_index_info(handle.get(), &v));
    std::vector<std::string> result;
    for(std::size_t i = 0; i < v.diagnostic_count; ++i)
      {
        dclg_span s{};
        detail::check(dclg_index_diagnostic(handle.get(), i, &s));
        result.push_back(detail::copy(s));
      }
    return result;
  }
  inline std::string DocumentIndex::item_text(std::string_view xpath) const
  {
    dclg_span text{};
    detail::check(dclg_index_item_text(handle.get(), detail::span(xpath), &text));
    return detail::copy(text);
  }
  inline Element DocumentIndex::at(std::string_view xpath, bool is_virtual) const
  {
    dclg_element* raw = nullptr;
    detail::check(dclg_index_at(handle.get(), detail::span(xpath), is_virtual, &raw));
    return detail::element_result(raw);
  }
  inline bool DocumentIndex::span_matches(std::string_view xpath, std::size_t begin,
                                          std::size_t end, std::string_view value,
                                          bool is_virtual) const
  {
    std::uint8_t match = 0;
    detail::check(dclg_index_span_matches(handle.get(), detail::span(xpath), is_virtual, begin, end,
                                          detail::span(value), &match));
    return match != 0;
  }
  inline ElementCursor DocumentIndex::iter_elements(const ElementFilter& filter) const
  {
    dclg_elements* raw = nullptr;
    auto options = detail::selectors(filter);
    detail::check(dclg_index_elements(handle.get(), &options, &raw));
    return ElementCursor(raw);
  }
  inline std::vector<HeadingEntry> DocumentIndex::headings(HeadingOptions options) const
  {
    return detail::read_headings(handle.get(), dclg_index_headings, options);
  }
  inline TableView DocumentIndex::table_at(std::string_view xpath, bool combined) const
  {
    dclg_grid* raw = nullptr;
    detail::check(dclg_index_table_at(handle.get(), detail::span(xpath), combined, &raw));
    return TableView(raw);
  }
  inline TableView::TableView(dclg_grid* raw) : handle(raw)
  {
  }
  inline dclg_grid_summary TableView::summary() const
  {
    dclg_grid_summary v{};
    detail::check(dclg_grid_info(handle.get(), &v));
    return v;
  }
  inline TableInfo TableView::info() const
  {
    auto v = summary();
    return { v.rows, v.columns, v.count, v.combined != 0, v.complete != 0 };
  }
  inline std::vector<std::string> TableView::diagnostics() const
  {
    std::vector<std::string> result;
    auto count = summary().diagnostic_count;
    for(std::size_t i = 0; i < count; ++i)
      {
        dclg_span span{};
        detail::check(dclg_grid_diagnostic(handle.get(), i, &span));
        result.push_back(detail::copy(span));
      }
    return result;
  }
  inline std::vector<std::string> TableView::fragments() const
  {
    std::vector<std::string> result;
    auto count = summary().fragment_count;
    for(std::size_t i = 0; i < count; ++i)
      {
        dclg_span span{};
        detail::check(dclg_grid_fragment(handle.get(), i, &span));
        result.push_back(detail::copy(span));
      }
    return result;
  }
  inline Cell TableView::cell(std::size_t i) const
  {
    dclg_cell_view v{};
    detail::check(dclg_grid_cell(handle.get(), i, &v));
    Cell cell;
    cell.xpath = detail::copy(v.xpath);
    cell.fragment_xpath = detail::copy(v.fragment_xpath);
    cell.token = detail::copy(v.token);
    cell.header_role = detail::copy(v.header_role);
    cell.text = detail::copy(v.text);
    if(v.has_anchor)
      {
        cell.anchor_xpath = detail::copy(v.anchor_xpath);
        cell.anchor_row = v.anchor_row;
        cell.anchor_column = v.anchor_column;
      }
    cell.row = v.row;
    cell.column = v.column;
    cell.local_row = v.local_row;
    cell.local_column = v.local_column;
    cell.page = v.page;
    cell.row_span = v.row_span;
    cell.column_span = v.column_span;
    cell.covered = v.covered;
    cell.ambiguous = v.ambiguous;
    cell.components.reserve(v.component_count);
    for(std::size_t j = 0; j < v.component_count; ++j)
      {
        dclg_span path{};
        detail::check(dclg_grid_component(handle.get(), i, j, &path));
        cell.components.push_back(detail::copy(path));
      }
    dclg_element* raw = nullptr;
    detail::check(dclg_grid_element(handle.get(), i, &raw));
    cell.element = detail::element_result(raw);
    return cell;
  }
  inline std::vector<Cell> TableView::cells() const
  {
    auto count = summary().count;
    std::vector<Cell> result;
    result.reserve(count);
    for(std::size_t i = 0; i < count; ++i)
      {
        result.push_back(cell(i));
      }
    return result;
  }
  inline Cell TableView::find(std::size_t row, std::size_t column, bool resolve) const
  {
    std::size_t id = 0;
    detail::check(dclg_grid_find(handle.get(), row, column, resolve, &id));
    return cell(id);
  }
  inline Cell TableView::position_at(std::size_t row, std::size_t column) const
  {
    return find(row, column, false);
  }
  inline Cell TableView::cell_at(std::size_t row, std::size_t column) const
  {
    return find(row, column, true);
  }
  inline std::vector<Cell> TableView::headers_at(std::size_t row, std::size_t column) const
  {
    std::size_t count = 0;
    detail::check(dclg_grid_headers(handle.get(), row, column, nullptr, 0, &count));
    std::vector<Cell> result;
    if(count)
      {
        std::vector<std::size_t> positions(count);
        detail::check(dclg_grid_headers(handle.get(), row, column, positions.data(),
                                        positions.size(), &count));
        result.reserve(count);
        for(auto id : positions)
          {
            result.push_back(cell(id));
          }
      }
    return result;
  }
  inline LogicalThread DocumentIndex::thread(std::size_t i) const
  {
    dclg_thread_view v{};
    detail::check(dclg_index_thread(handle.get(), i, &v));
    LogicalThread result{ detail::copy(v.host), detail::copy(v.text), v.thread_id, v.first_page,
                          v.last_page,          v.consistent != 0,    {} };
    result.fragments.reserve(v.count);
    for(std::size_t j = 0; j < v.count; ++j)
      {
        dclg_fragment_view f{};
        detail::check(dclg_index_fragment(handle.get(), i, j, &f));
        result.fragments.push_back({ detail::copy(f.xpath), f.order, f.page, f.is_virtual != 0 });
      }
    return result;
  }
  inline LogicalThread DocumentIndex::thread_at(std::string_view host, std::size_t id) const
  {
    std::size_t i = 0;
    detail::check(dclg_index_thread_at(handle.get(), detail::span(host), id, &i));
    return thread(i);
  }
  inline std::vector<LogicalThread> DocumentIndex::threads() const
  {
    std::vector<LogicalThread> result;
    auto count = info().thread_count;
    result.reserve(count);
    for(std::size_t i = 0; i < count; ++i)
      {
        result.push_back(thread(i));
      }
    return result;
  }

  struct ThreadTarget
  {
    std::string xpath;
    bool is_virtual = false;
    ThreadTarget() = default;
    ThreadTarget(std::string path, bool item = false) : xpath(std::move(path)), is_virtual(item)
    {
    }
    ThreadTarget(const char* path) : xpath(path)
    {
    }
    bool operator==(const ThreadTarget&) const = default;
  };
  struct ThreadInfo
  {
    std::string thread_id, host, diagnostic;
    std::size_t first_page = 0, last_page = 0;
    std::vector<ThreadTarget> members, incoming;
  };

  struct StructureOptions
  {
    std::optional<std::size_t> expected_revision;
    bool keep_inverse = false, exact = true, preview = false, strict = false, repair = false;
  };
  namespace detail
  {
    inline dclg_thread_target thread_target(const ThreadTarget& target)
    {
      return { span(target.xpath), target.is_virtual };
    }
    inline dclg_structure_options structure_options(StructureOptions opts)
    {
      return { sizeof(dclg_structure_options),
               opts.expected_revision.value_or(0),
               opts.expected_revision.has_value(),
               opts.keep_inverse,
               !opts.exact,
               opts.preview,
               opts.strict,
               opts.repair };
    }
  }
  class StructureEdit
  {
  public:

    /* summary */
    std::size_t revision_before = 0, revision_after = 0;
    bool changed = false, preview = false, has_inverse = false;
    std::string thread_id, conflict;

    /* lists and path translation */
    std::vector<std::string> affected_ids() const;
    std::vector<std::string> group_paths() const;
    std::vector<std::string> affected_parts() const;
    std::vector<std::string> inserted_paths() const;
    std::vector<std::string> removed_paths() const;
    std::vector<ThreadTarget> members() const;
    std::vector<ThreadTarget> incoming() const;
    std::optional<std::string> translate(const ThreadTarget& target) const;

  private:

    friend class DoclangDocument;
    explicit StructureEdit(dclg_structure_edit* raw);
    std::vector<std::string> strings(std::uint32_t field, std::size_t count) const;
    std::vector<ThreadTarget> targets(std::uint32_t field, std::size_t count) const;

  private:

    detail::Owner<dclg_structure_edit, dclg_structure_edit_release> data;
    dclg_structure_edit_view summary{};
  };
  inline StructureEdit::StructureEdit(dclg_structure_edit* raw) : data(raw)
  {
    detail::check(dclg_structure_edit_get(raw, &summary));
    revision_before = summary.revision_before;
    revision_after = summary.revision_after;
    changed = summary.changed;
    preview = summary.preview;
    has_inverse = summary.has_inverse;
    thread_id = detail::copy(summary.thread_id);
    conflict = detail::copy(summary.conflict);
  }
  inline std::vector<std::string> StructureEdit::strings(std::uint32_t field,
                                                         std::size_t count) const
  {
    std::vector<std::string> result;
    result.reserve(count);
    for(std::size_t i = 0; i < count; ++i)
      {
        dclg_buffer* raw = nullptr;
        detail::check(dclg_structure_edit_at(data.get(), field, i, nullptr, &raw));
        result.push_back(detail::string_result(raw));
      }
    return result;
  }
  inline std::vector<ThreadTarget> StructureEdit::targets(std::uint32_t field,
                                                          std::size_t count) const
  {
    std::vector<ThreadTarget> result;
    result.reserve(count);
    for(std::size_t i = 0; i < count; ++i)
      {
        dclg_buffer* raw = nullptr;
        std::uint8_t item = 0;
        detail::check(dclg_structure_edit_at(data.get(), field, i, &item, &raw));
        result.emplace_back(detail::string_result(raw), item != 0);
      }
    return result;
  }
  inline std::vector<std::string> StructureEdit::affected_ids() const
  {
    return strings(DCLG_EDIT_THREAD_IDS, summary.affected_count);
  }
  inline std::vector<std::string> StructureEdit::group_paths() const
  {
    return strings(DCLG_EDIT_GROUP_PATHS, summary.group_count);
  }
  inline std::vector<std::string> StructureEdit::affected_parts() const
  {
    return strings(DCLG_EDIT_ARCHIVE_PARTS, summary.part_count);
  }
  inline std::vector<std::string> StructureEdit::inserted_paths() const
  {
    return strings(DCLG_EDIT_INSERTED, summary.inserted_count);
  }
  inline std::vector<std::string> StructureEdit::removed_paths() const
  {
    return strings(DCLG_EDIT_REMOVED, summary.removed_count);
  }
  inline std::vector<ThreadTarget> StructureEdit::members() const
  {
    return targets(DCLG_EDIT_CONFLICT_MEMBERS, summary.member_count);
  }
  inline std::vector<ThreadTarget> StructureEdit::incoming() const
  {
    return targets(DCLG_EDIT_CONFLICT_XREFS, summary.incoming_count);
  }
  inline std::optional<std::string> StructureEdit::translate(const ThreadTarget& target) const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_structure_edit_translate(data.get(), detail::thread_target(target), &raw));
    if(!raw)
      {
        return std::nullopt;
      }
    return detail::string_result(raw);
  }

  struct SectionLink
  {
    std::string xpath, parent_xpath, explicit_parent_xpath, implicit_reason, diagnostic;
    std::size_t level, depth, page;
    bool has_level;
  };
  struct DocumentStructure
  {
    std::size_t section_count, max_depth;
    bool is_flat, is_nested;
    std::vector<SectionLink> sections;
  };

  // Copies retain the same mutable document. Serialize calls across all aliases.
  class DoclangDocument
  {
  public:

    DoclangDocument();
    explicit DoclangDocument(std::string_view xml);
    DoclangDocument(const DoclangDocument& other);
    DoclangDocument(DoclangDocument&& other) noexcept;
    DoclangDocument& operator=(DoclangDocument other) noexcept;
    virtual ~DoclangDocument() noexcept;

    /* C interoperability */
    static DoclangDocument adopt(dclg_document* owned);
    static std::optional<DoclangDocument> adopt_optional(dclg_document* owned);
    dclg_document* get() const noexcept;

    /* XML */
    void read_xml(std::string_view xml);
    std::string xml() const;
    /* validation */
    ValidationReport validate(ValidationOptions options = {}) const;
    std::pair<bool, std::string> is_valid(ValidationOptions options = {}) const;
    std::vector<SchematronIssue> schematron_errors(bool allow_empty_namespace = false) const;
    /* editing */
    std::string append_child(std::string_view xpath, const Node& content);
    std::string prepend_child(std::string_view xpath, const Node& content);
    std::string insert_before(std::string_view xpath, const Node& content);
    std::string insert_after(std::string_view xpath, const Node& content);
    std::string replace(std::string_view xpath, const Node& content);
    DocumentIndex document_index(IndexLimits limits = {}) const;
    ElementCursor iter_elements(const ElementFilter& filter = {}) const;
    std::vector<HeadingEntry> headings(HeadingOptions options = {}) const;
    std::size_t revision() const;
    ElementHead element_head(std::string_view xpath) const;
    std::size_t heading_level(std::string_view xpath) const;
    std::optional<std::string> description(std::string_view xpath) const;
    std::string label(std::string_view xpath) const;
    bool has_label(std::string_view xpath) const;
    std::optional<std::string> source_uri(std::string_view xpath) const;
    std::string content_layer(std::string_view xpath) const;
    std::optional<std::size_t> thread_id(std::string_view xpath) const;
    /* section headings */
    DocumentStructure structure() const;
    bool is_flat() const;
    bool is_nested() const;
    StructureEdit set_flat(StructureOptions options = {});
    StructureEdit set_nested(StructureOptions options = {});

    /* range groups */
    StructureEdit group_range(std::string_view start_xpath, std::string_view end_xpath,
                              StructureOptions options = {});
    StructureEdit ungroup(std::string_view group_xpath, bool whole_thread = false,
                          StructureOptions options = {});

    /* thread membership and references */
    StructureEdit set_thread_id(const ThreadTarget& xpath, std::string_view id,
                                StructureOptions options = {});
    StructureEdit set_thread_id(const ThreadTarget& xpath, std::size_t id,
                                StructureOptions options = {});
    StructureEdit clear_thread(const ThreadTarget& xpath, StructureOptions options = {});
    StructureEdit set_xref(const ThreadTarget& xpath, std::string_view id,
                           StructureOptions options = {});
    StructureEdit set_xref(const ThreadTarget& xpath, std::size_t id,
                           StructureOptions options = {});
    StructureEdit clear_xref(const ThreadTarget& xpath, StructureOptions options = {});
    StructureEdit rename_thread(std::string_view old_id, std::string_view new_id,
                                StructureOptions options = {});
    StructureEdit rename_thread(std::size_t old_id, std::size_t new_id,
                                StructureOptions options = {});
    StructureEdit delete_thread(std::string_view id, StructureOptions options = {});
    StructureEdit delete_thread(std::size_t id, StructureOptions options = {});
    StructureEdit connect(const std::vector<ThreadTarget>& xpaths,
                          std::optional<std::string_view> merge_into = std::nullopt,
                          StructureOptions options = {});
    StructureEdit connect(const std::vector<ThreadTarget>& xpaths, std::size_t merge_into,
                          StructureOptions options = {});
    void undo(const StructureEdit& report);
    std::vector<std::string> thread_ids() const;
    ThreadInfo thread_info(std::string_view id) const;
    ThreadInfo thread_info(std::size_t id) const;
    void set_label(std::string_view xpath, std::optional<std::string_view> value);
    EditReport apply_edits(const std::vector<Edit>& edits, EditOptions options = {});
    void undo(const EditReport& report);
    void set_heading_level(std::string_view xpath, std::size_t level);
    void set_description(std::string_view xpath, std::optional<std::string_view> text);
    void set_picture_tabular(std::string_view xpath, const std::optional<Node>& table);
    void set_picture_classification(std::string_view xpath, std::string_view picture_class,
                                    std::optional<std::string_view> label = std::nullopt);
    void erase(std::string_view xpath);
    static DoclangDocument empty(std::optional<Version> version = std::nullopt);
    bool valid() const;
    std::optional<Version> version() const;
    std::string last_error() const;
    std::string at(std::string_view xpath, std::string_view mode = "auto") const;
    Node node_at(std::string_view xpath) const;
    std::optional<BoundingBox> bounding_box(std::string_view xpath) const;
    std::optional<Quad> quad(std::string_view xpath) const;
    void set_quad(std::string_view xpath, const std::optional<Quad>& points,
                  const std::optional<Quad>& resolutions = std::nullopt);
    std::optional<std::size_t> page_number(std::string_view xpath) const;
    /* traversal */
    Cursor children() const;
    Cursor iterate_items(std::optional<std::string_view> xpath = std::nullopt) const;
    Cursor iterate_items_on_page(int page) const;
    std::vector<NodeRecord> iter_nodes(std::optional<std::string_view> xpath = std::nullopt,
                                       std::size_t limit = 1000,
                                       std::size_t max_text_chars = 65536) const;

  private:

    explicit DoclangDocument(dclg_document* owned);

  private:

    dclg_document* handle;
  };

  inline DoclangDocument::DoclangDocument() : handle(nullptr)
  {
    detail::check(
        dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &handle));
  }

  inline DoclangDocument::DoclangDocument(std::string_view xml) : DoclangDocument()
  {
    read_xml(xml);
  }

  inline DoclangDocument::DoclangDocument(dclg_document* owned) : handle(owned)
  {
    if(not handle)
      {
        throw InvalidArgument(DCLG_INVALID_ARGUMENT, "cannot adopt a null document");
      }
  }

  inline DoclangDocument DoclangDocument::adopt(dclg_document* owned)
  {
    return DoclangDocument(owned);
  }

  inline std::optional<DoclangDocument> DoclangDocument::adopt_optional(dclg_document* owned)
  {
    if(not owned)
      {
        return std::nullopt;
      }
    return adopt(owned);
  }

  inline dclg_document* DoclangDocument::get() const noexcept
  {
    return handle;
  }

  inline DoclangDocument::DoclangDocument(const DoclangDocument& other) : handle(other.handle)
  {
    if(handle)
      {
        detail::check(dclg_document_retain(handle));
      }
  }

  inline DoclangDocument::DoclangDocument(DoclangDocument&& other) noexcept
      : handle(std::exchange(other.handle, nullptr))
  {
  }

  inline DoclangDocument& DoclangDocument::operator=(DoclangDocument other) noexcept
  {
    std::swap(handle, other.handle);
    return *this;
  }

  inline DoclangDocument::~DoclangDocument() noexcept
  {
    dclg_document_release(handle);
  }

  inline void DoclangDocument::read_xml(std::string_view xml)
  {
    detail::check(dclg_document_read_xml(handle, xml.data(), xml.size()));
  }

  inline std::string DoclangDocument::xml() const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_document_xml(handle, &raw));
    return detail::string_result(raw);
  }

  inline DoclangDocument DoclangDocument::empty(std::optional<Version> version)
  {
    dclg_document* raw = nullptr;
    detail::check(version ? dclg_document_empty_version({ version->major, version->minor }, &raw)
                          : dclg_document_empty(&raw));
    return adopt(raw);
  }
  inline bool DoclangDocument::valid() const
  {
    uint8_t value = 0;
    detail::check(dclg_document_valid(handle, &value));
    return value != 0;
  }
  inline std::optional<Version> DoclangDocument::version() const
  {
    dclg_version v{};
    uint8_t present = 0;
    detail::check(dclg_document_version(handle, &v, &present));
    if(!present)
      {
        return std::nullopt;
      }
    return Version{ v.major, v.minor };
  }
  inline std::string DoclangDocument::last_error() const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_document_last_error(handle, &raw));
    return detail::string_result(raw);
  }
  inline std::string DoclangDocument::at(std::string_view xpath, std::string_view mode) const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_document_at(handle, detail::span(xpath), detail::span(mode), &raw));
    return detail::string_result(raw);
  }
  inline std::optional<BoundingBox> DoclangDocument::bounding_box(std::string_view xpath) const
  {
    dclg_box b{};
    uint8_t present = 0;
    detail::check(dclg_document_bounding_box(handle, detail::span(xpath), &b, &present));
    if(!present)
      {
        return std::nullopt;
      }
    return detail::box(b);
  }
  inline std::optional<Quad> DoclangDocument::quad(std::string_view xpath) const
  {
    dclg_quad raw{};
    uint8_t present = 0;
    detail::check(dclg_document_quad(handle, detail::span(xpath), &raw, &present));
    if(!present)
      {
        return std::nullopt;
      }
    Quad points{};
    for(std::size_t i = 0; i < points.size(); ++i)
      {
        points[i] = { raw.points[i][0], raw.points[i][1] };
      }
    return points;
  }
  inline void DoclangDocument::set_quad(std::string_view xpath, const std::optional<Quad>& points,
                                        const std::optional<Quad>& resolutions)
  {
    auto convert = [](const std::optional<Quad>& values, dclg_quad& out) -> const dclg_quad* {
      if(!values)
        {
          return nullptr;
        }
      for(std::size_t i = 0; i < values->size(); ++i)
        {
          out.points[i][0] = (*values)[i].first;
          out.points[i][1] = (*values)[i].second;
        }
      return &out;
    };
    dclg_quad raw{}, scales{};
    detail::check(dclg_document_set_quad(handle, detail::span(xpath), convert(points, raw),
                                         convert(resolutions, scales)));
  }
  inline std::optional<std::size_t> DoclangDocument::page_number(std::string_view xpath) const
  {
    std::size_t number = 0;
    uint8_t present = 0;
    detail::check(dclg_document_page_number(handle, detail::span(xpath), &number, &present));
    if(!present)
      {
        return std::nullopt;
      }
    return number;
  }
  inline Cursor DoclangDocument::children() const
  {
    dclg_cursor* raw = nullptr;
    detail::check(dclg_document_children(handle, &raw));
    return Cursor(raw);
  }
  inline Cursor DoclangDocument::iterate_items(std::optional<std::string_view> xpath) const
  {
    dclg_cursor* raw = nullptr;
    const auto path = detail::span(xpath.value_or(""));
    detail::check(dclg_document_items(handle, xpath ? &path : nullptr, &raw));
    return Cursor(raw);
  }
  inline Cursor DoclangDocument::iterate_items_on_page(int page) const
  {
    dclg_cursor* raw = nullptr;
    detail::check(dclg_document_items_on_page(handle, page, &raw));
    return Cursor(raw);
  }
  inline std::vector<NodeRecord> DoclangDocument::iter_nodes(std::optional<std::string_view> xpath,
                                                             std::size_t limit,
                                                             std::size_t max_text_chars) const
  {
    dclg_nodes* raw = nullptr;
    const auto path = detail::span(xpath.value_or(""));
    detail::check(
        dclg_document_nodes(handle, xpath ? &path : nullptr, limit, max_text_chars, &raw));
    detail::Owner<dclg_nodes, dclg_nodes_release> owner(raw);
    const auto count = dclg_nodes_size(raw);
    std::vector<NodeRecord> rows;
    rows.reserve(count);
    for(size_t i = 0; i < count; ++i)
      {
        dclg_node_view v{};
        detail::check(dclg_nodes_get(raw, i, &v));
        rows.push_back({ detail::copy(v.xpath), detail::copy(v.parent_xpath), detail::copy(v.name),
                         detail::copy(v.text), v.truncated != 0, v.page,
                         v.has_bbox ? std::optional(detail::box(v.bbox)) : std::nullopt });
      }
    return rows;
  }

  inline Node Node::element(std::string_view name)
  {
    return adopt(detail::make_node(dclg_node_element, detail::span(name)));
  }
  inline Node Node::from_xml(std::string_view fragment)
  {
    return adopt(detail::make_node(dclg_node_from_xml, detail::span(fragment)));
  }
  inline Text::Text(std::string_view text)
      : Node(detail::make_node(dclg_text_create, detail::span(text)))
  {
  }
  inline Formula::Formula(std::string_view text)
      : Node(detail::make_node(dclg_formula_create, detail::span(text)))
  {
  }
  inline Heading::Heading(std::string_view text, std::size_t level)
      : Node(detail::make_node(dclg_heading_create, detail::span(text), level))
  {
  }
  inline Footnote::Footnote(std::string_view text)
      : Node(detail::make_node(dclg_footnote_create, detail::span(text)))
  {
  }
  inline FieldRegion::FieldRegion() : Node(detail::make_node(dclg_field_region_create))
  {
  }
  inline FieldItem::FieldItem() : Node(detail::make_node(dclg_field_item_create))
  {
  }
  inline Picture::Picture(std::string_view src)
      : Node(detail::make_node(dclg_picture_create, detail::span(src)))
  {
  }
  inline List::List(std::string_view kind)
      : Node(detail::make_node(dclg_list_create, detail::span(kind)))
  {
  }
  inline Table::Table(std::size_t rows, std::size_t columns)
      : Node(detail::make_node(dclg_table_create, rows, columns))
  {
  }
  inline std::string Node::name() const
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_node_name(get(), &out));
    return detail::string_result(out);
  }
  inline std::string Node::to_xml() const
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_node_to_xml(get(), &out));
    return detail::string_result(out);
  }
  inline void Node::set_attribute(std::string_view name, std::string_view value)
  {
    detail::check(dclg_node_set_attribute(get(), detail::span(name), detail::span(value)));
  }
  inline void Node::remove_attribute(std::string_view name)
  {
    detail::check(dclg_node_remove_attribute(get(), detail::span(name)));
  }
  inline void Node::set_text(std::string_view text_value)
  {
    detail::check(dclg_node_set_text(get(), detail::span(text_value)));
  }
  inline void Node::append_text(std::string_view text_value)
  {
    detail::check(dclg_node_append_text(get(), detail::span(text_value)));
  }
  inline void Node::append_child(const Node& content)
  {
    detail::check(dclg_node_append_child(get(), content.get()));
  }
  inline std::string DoclangDocument::append_child(std::string_view xpath, const Node& content)
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_document_append_child(get(), detail::span(xpath), content.get(), &out));
    return detail::string_result(out);
  }
  inline void Node::prepend_child(const Node& content)
  {
    detail::check(dclg_node_prepend_child(get(), content.get()));
  }
  inline std::string DoclangDocument::prepend_child(std::string_view xpath, const Node& content)
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_document_prepend_child(get(), detail::span(xpath), content.get(), &out));
    return detail::string_result(out);
  }
  inline void Node::insert_before(std::string_view xpath, const Node& content)
  {
    detail::check(dclg_node_insert_before(get(), detail::span(xpath), content.get()));
  }
  inline std::string DoclangDocument::insert_before(std::string_view xpath, const Node& content)
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_document_insert_before(get(), detail::span(xpath), content.get(), &out));
    return detail::string_result(out);
  }
  inline void Node::insert_after(std::string_view xpath, const Node& content)
  {
    detail::check(dclg_node_insert_after(get(), detail::span(xpath), content.get()));
  }
  inline std::string DoclangDocument::insert_after(std::string_view xpath, const Node& content)
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_document_insert_after(get(), detail::span(xpath), content.get(), &out));
    return detail::string_result(out);
  }
  inline Node DoclangDocument::node_at(std::string_view xpath) const
  {
    dclg_node* out = nullptr;
    detail::check(dclg_document_node_at(get(), detail::span(xpath), &out));
    return Node::adopt(out);
  }
  inline std::string DoclangDocument::replace(std::string_view xpath, const Node& content)
  {
    dclg_buffer* out = nullptr;
    detail::check(dclg_document_replace(get(), detail::span(xpath), content.get(), &out));
    return detail::string_result(out);
  }
  inline DocumentIndex DoclangDocument::document_index(IndexLimits limits) const
  {
    dclg_index_limits opts{};
    detail::check(dclg_index_limits_init(sizeof(opts), &opts));
    if(limits.max_bytes)
      {
        opts.max_bytes = *limits.max_bytes;
      }
    if(limits.max_elements)
      {
        opts.max_elements = *limits.max_elements;
      }
    dclg_index* raw = nullptr;
    detail::check(dclg_document_index(get(), &opts, &raw));
    return DocumentIndex(raw);
  }
  inline ElementCursor DoclangDocument::iter_elements(const ElementFilter& filter) const
  {
    dclg_elements* raw = nullptr;
    auto options = detail::selectors(filter);
    detail::check(dclg_document_elements(get(), &options, &raw));
    return ElementCursor(raw);
  }
  inline std::vector<HeadingEntry> DoclangDocument::headings(HeadingOptions options) const
  {
    return detail::read_headings(get(), dclg_document_headings, options);
  }
  inline std::size_t DoclangDocument::revision() const
  {
    std::size_t value = 0;
    detail::check(dclg_document_revision(get(), &value));
    return value;
  }
  inline ElementHead DoclangDocument::element_head(std::string_view xpath) const
  {
    dclg_head* raw = nullptr;
    detail::check(dclg_document_element_head(get(), detail::span(xpath), &raw));
    detail::Owner<dclg_head, dclg_head_release> owner(raw);
    dclg_head_view view{};
    detail::check(dclg_head_get(raw, &view));
    return detail::copy_head(view);
  }
  inline std::size_t DoclangDocument::heading_level(std::string_view xpath) const
  {
    auto head = element_head(xpath);
    if(!head.heading_level)
      {
        throw InvalidArgument(DCLG_INVALID_ARGUMENT, "expected a heading or scoped field_heading");
      }
    return *head.heading_level;
  }
  inline std::optional<std::string> DoclangDocument::description(std::string_view xpath) const
  {
    return element_head(xpath).description;
  }
  inline std::string DoclangDocument::label(std::string_view xpath) const
  {
    return element_head(xpath).label;
  }
  inline bool DoclangDocument::has_label(std::string_view xpath) const
  {
    return element_head(xpath).has_label;
  }
  inline std::optional<std::string> DoclangDocument::source_uri(std::string_view xpath) const
  {
    return element_head(xpath).source_uri;
  }
  inline std::string DoclangDocument::content_layer(std::string_view xpath) const
  {
    return element_head(xpath).content_layer;
  }
  inline std::optional<std::size_t> DoclangDocument::thread_id(std::string_view xpath) const
  {
    return element_head(xpath).thread_id;
  }
  inline std::vector<std::string> DoclangDocument::thread_ids() const
  {
    dclg_thread_ids* raw = nullptr;
    detail::check(dclg_document_thread_ids(get(), &raw));
    detail::Owner<dclg_thread_ids, dclg_thread_ids_release> owner(raw);
    const auto count = dclg_thread_ids_size(raw);
    std::vector<std::string> ids;
    ids.reserve(count);
    for(std::size_t i = 0; i < count; ++i)
      {
        dclg_span id{};
        detail::check(dclg_thread_ids_get(raw, i, &id));
        ids.push_back(detail::copy(id));
      }
    return ids;
  }
  inline ThreadInfo DoclangDocument::thread_info(std::string_view id) const
  {
    dclg_thread_info* raw = nullptr;
    detail::check(dclg_document_thread_info(get(), detail::span(id), &raw));
    detail::Owner<dclg_thread_info, dclg_thread_info_release> owner(raw);
    dclg_thread_info_view info{};
    detail::check(dclg_thread_info_get(raw, &info));
    ThreadInfo result;
    result.thread_id = detail::copy(info.thread_id);
    result.host = detail::copy(info.host);
    result.diagnostic = detail::copy(info.diagnostic);
    result.first_page = info.first_page;
    result.last_page = info.last_page;
    auto read = [&](auto& output, bool incoming, std::size_t count) {
      output.reserve(count);
      for(std::size_t i = 0; i < count; ++i)
        {
          dclg_thread_target t{};
          detail::check(dclg_thread_info_target(raw, incoming, i, &t));
          output.emplace_back(detail::copy(t.xpath), t.is_virtual != 0);
        }
    };
    read(result.members, false, info.member_count);
    read(result.incoming, true, info.incoming_count);
    return result;
  }
  inline ThreadInfo DoclangDocument::thread_info(std::size_t id) const
  {
    return thread_info(std::to_string(id));
  }
  inline StructureEdit DoclangDocument::set_thread_id(const ThreadTarget& xpath,
                                                      std::string_view id, StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_set_thread_id(get(), detail::thread_target(xpath), detail::span(id),
                                              &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::set_thread_id(const ThreadTarget& xpath, std::size_t id,
                                                      StructureOptions options)
  {
    return set_thread_id(xpath, std::to_string(id), options);
  }
  inline StructureEdit DoclangDocument::clear_thread(const ThreadTarget& xpath,
                                                     StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_clear_thread(get(), detail::thread_target(xpath), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::set_xref(const ThreadTarget& xpath, std::string_view id,
                                                 StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(
        dclg_document_set_xref(get(), detail::thread_target(xpath), detail::span(id), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::set_xref(const ThreadTarget& xpath, std::size_t id,
                                                 StructureOptions options)
  {
    return set_xref(xpath, std::to_string(id), options);
  }
  inline StructureEdit DoclangDocument::clear_xref(const ThreadTarget& xpath,
                                                   StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_clear_xref(get(), detail::thread_target(xpath), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::rename_thread(std::string_view old_id,
                                                      std::string_view new_id,
                                                      StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_rename_thread(get(), detail::span(old_id), detail::span(new_id),
                                              &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::rename_thread(std::size_t old_id, std::size_t new_id,
                                                      StructureOptions options)
  {
    return rename_thread(std::to_string(old_id), std::to_string(new_id), options);
  }
  inline StructureEdit DoclangDocument::delete_thread(std::string_view id, StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_delete_thread(get(), detail::span(id), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::delete_thread(std::size_t id, StructureOptions options)
  {
    return delete_thread(std::to_string(id), options);
  }
  inline StructureEdit DoclangDocument::connect(const std::vector<ThreadTarget>& xpaths,
                                                std::optional<std::string_view> merge_into,
                                                StructureOptions options)
  {
    std::vector<dclg_thread_target> targets;
    targets.reserve(xpaths.size());
    for(const auto& entry : xpaths)
      {
        targets.push_back(detail::thread_target(entry));
      }
    auto id = detail::span(merge_into.value_or(""));
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_connect(get(), targets.data(), targets.size(),
                                        merge_into ? &id : nullptr, &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::connect(const std::vector<ThreadTarget>& xpaths,
                                                std::size_t merge_into, StructureOptions options)
  {
    return connect(xpaths, std::to_string(merge_into), options);
  }
  inline void DoclangDocument::undo(const StructureEdit& report)
  {
    detail::check(dclg_document_undo_structure(get(), report.data.get()));
  }
  inline StructureEdit DoclangDocument::group_range(std::string_view start_xpath,
                                                    std::string_view end_xpath,
                                                    StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_group_range(get(), detail::span(start_xpath),
                                            detail::span(end_xpath), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::ungroup(std::string_view group_xpath, bool whole_thread,
                                                StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(
        dclg_document_ungroup(get(), detail::span(group_xpath), whole_thread, &opts, &raw));
    return StructureEdit(raw);
  }

  inline bool DoclangDocument::is_flat() const
  {
    std::uint8_t value = 0;
    detail::check(dclg_document_is_flat(get(), &value));
    return value != 0;
  }
  inline bool DoclangDocument::is_nested() const
  {
    std::uint8_t value = 0;
    detail::check(dclg_document_is_nested(get(), &value));
    return value != 0;
  }
  inline DocumentStructure DoclangDocument::structure() const
  {
    dclg_structure* raw = nullptr;
    detail::check(dclg_document_structure(get(), &raw));
    detail::Owner<dclg_structure, dclg_structure_release> owner(raw);
    dclg_structure_view info{};
    detail::check(dclg_structure_get(raw, &info));
    DocumentStructure result{
      info.section_count, info.max_depth, info.is_flat != 0, info.is_nested != 0, {}
    };
    result.sections.reserve(info.section_count);
    for(std::size_t i = 0; i < info.section_count; ++i)
      {
        dclg_section_link s{};
        detail::check(dclg_structure_section(raw, i, &s));
        result.sections.push_back({ detail::copy(s.xpath), detail::copy(s.parent_xpath),
                                    detail::copy(s.explicit_parent_xpath),
                                    detail::copy(s.implicit_reason), detail::copy(s.diagnostic),
                                    s.level, s.depth, s.page, s.has_level != 0 });
      }
    return result;
  }
  inline StructureEdit DoclangDocument::set_flat(StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_set_flat(get(), &opts, &raw));
    return StructureEdit(raw);
  }
  inline StructureEdit DoclangDocument::set_nested(StructureOptions options)
  {
    auto opts = detail::structure_options(options);
    dclg_structure_edit* raw = nullptr;
    detail::check(dclg_document_set_nested(get(), &opts, &raw));
    return StructureEdit(raw);
  }

  inline void DoclangDocument::set_label(std::string_view xpath,
                                         std::optional<std::string_view> value)
  {
    auto span = detail::span(value.value_or(""));
    detail::check(dclg_document_set_label(get(), detail::span(xpath), value ? &span : nullptr));
  }
  inline EditReport DoclangDocument::apply_edits(const std::vector<Edit>& edits,
                                                 EditOptions options)
  {
    std::vector<dclg_span> values(edits.size());
    std::vector<dclg_edit> batch;
    batch.reserve(edits.size());
    for(std::size_t i = 0; i < edits.size(); ++i)
      {
        auto& e = edits[i];
        if(e.value)
          {
            values[i] = detail::span(*e.value);
          }
        batch.push_back({ detail::span(e.xpath), static_cast<std::uint32_t>(e.property),
                          e.value ? &values[i] : nullptr });
      }
    dclg_edit_options opts{ sizeof(opts), options.expected_revision.value_or(0),
                            options.expected_revision.has_value(), options.keep_inverse,
                            !options.exact };
    dclg_changes* raw = nullptr;
    detail::check(dclg_document_apply_edits(get(), batch.data(), batch.size(), &opts, &raw));
    EditReport result;
    result.data.reset(raw);
    dclg_edit_summary summary{};
    detail::check(dclg_changes_info(raw, &summary));
    result.revision_before = summary.revision_before;
    result.revision_after = summary.revision_after;
    result.has_inverse = summary.has_inverse;
    result.annotations_stale = summary.annotations_stale;
    result.sidecars_stale = summary.sidecars_stale;
    result.changes.reserve(summary.count);
    for(std::size_t i = 0; i < summary.count; ++i)
      {
        dclg_change_view v{};
        detail::check(dclg_changes_get(raw, i, &v));
        Change item{};
        item.xpath = detail::copy(v.xpath);
        item.property = static_cast<EditProperty>(v.property);
        if(v.had_value)
          {
            item.before = detail::copy(v.before);
          }
        if(v.has_value)
          {
            item.after = detail::copy(v.after);
          }
        result.changes.push_back(std::move(item));
      }
    return result;
  }
  inline void DoclangDocument::undo(const EditReport& report)
  {
    detail::check(dclg_document_undo(get(), report.data.get()));
  }
  inline void DoclangDocument::set_heading_level(std::string_view xpath, std::size_t level)
  {
    detail::check(dclg_document_set_heading_level(get(), detail::span(xpath), level));
  }
  inline void DoclangDocument::set_description(std::string_view xpath,
                                               std::optional<std::string_view> text)
  {
    const auto value = detail::span(text.value_or(""));
    detail::check(
        dclg_document_set_description(get(), detail::span(xpath), text ? &value : nullptr));
  }
  inline void DoclangDocument::set_picture_tabular(std::string_view xpath,
                                                   const std::optional<Node>& table)
  {
    detail::check(dclg_document_set_picture_tabular(get(), detail::span(xpath),
                                                    table ? table->get() : nullptr));
  }
  inline void DoclangDocument::set_picture_classification(std::string_view xpath,
                                                          std::string_view picture_class,
                                                          std::optional<std::string_view> label)
  {
    const auto value = detail::span(label.value_or(""));
    detail::check(dclg_document_set_picture_classification(
        get(), detail::span(xpath), detail::span(picture_class), label ? &value : nullptr));
  }
  inline void DoclangDocument::erase(std::string_view xpath)
  {
    detail::check(dclg_document_erase(get(), detail::span(xpath)));
  }
  inline void Picture::set_src(std::string_view value)
  {
    detail::check(dclg_picture_set_src(get(), detail::span(value)));
  }
  inline void Picture::set_caption(std::string_view value)
  {
    detail::check(dclg_picture_set_caption(get(), detail::span(value)));
  }
  inline void Picture::set_tabular(const Node& table)
  {
    detail::check(dclg_picture_set_tabular(get(), table.get()));
  }
  inline std::size_t List::item_count() const
  {
    size_t out = 0;
    detail::check(dclg_list_item_count(get(), &out));
    return out;
  }
  inline void List::append_item(const Node& content)
  {
    detail::check(dclg_list_append_item(get(), content.get()));
  }
  inline void List::insert_item(std::size_t index, const Node& content)
  {
    detail::check(dclg_list_insert_item(get(), index, content.get()));
  }
  inline void List::append_item_text(std::string_view value)
  {
    detail::check(dclg_list_append_item_text(get(), detail::span(value)));
  }
  inline void List::insert_item_text(std::size_t index, std::string_view value)
  {
    detail::check(dclg_list_insert_item_text(get(), index, detail::span(value)));
  }
  inline void List::append_to_item(std::size_t index, const Node& content)
  {
    detail::check(dclg_list_append_to_item(get(), index, content.get()));
  }
  inline void List::delete_item(std::size_t index)
  {
    detail::check(dclg_list_delete_item(get(), index));
  }
  inline void Table::set_caption(std::string_view value)
  {
    detail::check(dclg_table_set_caption(get(), detail::span(value)));
  }
  inline std::size_t Table::row_count() const
  {
    size_t out = 0;
    detail::check(dclg_table_row_count(get(), &out));
    return out;
  }
  inline void Table::insert_row(std::size_t index)
  {
    detail::check(dclg_table_insert_row(get(), index));
  }
  inline void Table::delete_row(std::size_t index)
  {
    detail::check(dclg_table_delete_row(get(), index));
  }
  inline std::size_t Table::column_count() const
  {
    size_t out = 0;
    detail::check(dclg_table_column_count(get(), &out));
    return out;
  }
  inline void Table::insert_column(std::size_t index)
  {
    detail::check(dclg_table_insert_column(get(), index));
  }
  inline void Table::delete_column(std::size_t index)
  {
    detail::check(dclg_table_delete_column(get(), index));
  }
  inline void Table::append_to_cell(std::size_t row, std::size_t column, const Node& content)
  {
    detail::check(dclg_table_append_to_cell(get(), row, column, content.get()));
  }
  inline void Table::clear_cell(std::size_t row, std::size_t column)
  {
    detail::check(dclg_table_clear_cell(get(), row, column));
  }
  inline void Table::set_cell(std::size_t row, std::size_t column, const Node& content)
  {
    detail::check(dclg_table_set_cell(get(), row, column, content.get()));
  }

  inline bool ValidationReport::ok() const noexcept
  {
    return first_message.empty() && xsd_errors.empty() and schematron_errors.empty();
  }
  inline std::string ValidationReport::first_error() const
  {
    return first_message;
  }
  inline std::pair<bool, std::string> ValidationReport::is_valid() const
  {
    return { ok(), first_error() };
  }
  inline InsertionSite InsertionSite::append_child(std::string path)
  {
    return { InsertionKind::append_child, std::move(path) };
  }
  inline InsertionSite InsertionSite::prepend_child(std::string path)
  {
    return { InsertionKind::prepend_child, std::move(path) };
  }
  inline InsertionSite InsertionSite::before(std::string path)
  {
    return { InsertionKind::before, std::move(path) };
  }
  inline InsertionSite InsertionSite::after(std::string path)
  {
    return { InsertionKind::after, std::move(path) };
  }
  inline InsertionSite InsertionSite::replace(std::string path)
  {
    return { InsertionKind::replace, std::move(path) };
  }

  namespace detail
  {
    inline std::uint32_t flags(ValidationOptions o)
    {
      return (o.allow_empty_namespace ? DCLG_ALLOW_EMPTY_NAMESPACE : 0)
             | (o.xsd_only ? DCLG_XSD_ONLY : 0) | (o.schematron_only ? DCLG_SCHEMATRON_ONLY : 0);
    }
    inline dclg_validation_options selection(const ValidationOptions& o)
    {
      return { sizeof(dclg_validation_options), flags(o), span(o.spec_version),
               static_cast<uint8_t>(!o.strict) };
    }
    inline ValidationReport report(dclg_report* raw)
    {
      Owner<dclg_report, dclg_report_release> owner(raw);
      dclg_report_view info{};
      check(dclg_report_get(raw, &info));
      ValidationReport result;
      result.scope = copy(info.scope);
      result.first_message = copy(info.first_error);
      dclg_validation_info context{};
      check(dclg_report_info(raw, &context));
      if(context.has_declaration)
        {
          result.declared_version = copy(context.declared_version);
        }
      if(context.requested_version.size)
        {
          result.requested_version = copy(context.requested_version);
        }
      if(context.effective_version.size)
        {
          result.effective_version = copy(context.effective_version);
        }
      result.loaded = context.loaded;
      result.complete = context.complete;
      result.xsd_checked = context.xsd_checked;
      result.rules_checked = context.rules_checked;
      result.issues.reserve(context.issue_count);
      for(std::size_t j = 0; j < context.issue_count; ++j)
        {
          dclg_issue i{};
          check(dclg_report_issue(raw, j, &i));
          result.issues.push_back({ copy(i.code), copy(i.severity), copy(i.phase),
                                    copy(i.spec_version), copy(i.part), copy(i.xpath),
                                    copy(i.message), i.line, i.column });
        }
      result.xsd_errors.reserve(info.xsd_count);
      for(std::size_t i = 0; i < info.xsd_count; ++i)
        {
          dclg_xsd_issue issue{};
          check(dclg_report_xsd(raw, i, &issue));
          result.xsd_errors.push_back({ issue.line, copy(issue.message) });
        }
      result.schematron_errors.reserve(info.schematron_count);
      for(std::size_t i = 0; i < info.schematron_count; ++i)
        {
          dclg_schematron_issue issue{};
          check(dclg_report_schematron(raw, i, &issue));
          result.schematron_errors.push_back(
              { copy(issue.assertion), copy(issue.location), copy(issue.message) });
        }
      return result;
    }
  }
  inline ValidationReport validate_xml(std::string_view xml, ValidationOptions options = {})
  {
    dclg_report* raw = nullptr;
    auto config = detail::selection(options);
    detail::check(dclg_validate_xml_with(detail::span(xml), &config, &raw));
    return detail::report(raw);
  }
  inline ValidationReport DoclangDocument::validate(ValidationOptions options) const
  {
    dclg_report* raw = nullptr;
    auto config = detail::selection(options);
    detail::check(dclg_document_validate_with(handle, &config, &raw));
    return detail::report(raw);
  }
  inline std::pair<bool, std::string> DoclangDocument::is_valid(ValidationOptions options) const
  {
    return validate(options).is_valid();
  }
  inline std::vector<SchematronIssue>
  DoclangDocument::schematron_errors(bool allow_empty_namespace) const
  {
    return validate({ .allow_empty_namespace = allow_empty_namespace, .schematron_only = true })
        .schematron_errors;
  }
  inline ValidationReport Node::validate_local() const
  {
    dclg_report* raw = nullptr;
    detail::check(dclg_node_validate_local(get(), &raw));
    return detail::report(raw);
  }
  inline std::pair<bool, std::string> Node::is_valid() const
  {
    return validate_local().is_valid();
  }
  inline ValidationReport Node::validate_in(const DoclangDocument& doc,
                                            const InsertionSite& site) const
  {
    dclg_report* raw = nullptr;
    detail::check(dclg_node_validate_in(get(), doc.get(), static_cast<uint32_t>(site.kind),
                                        detail::span(site.xpath), &raw));
    return detail::report(raw);
  }
  inline std::pair<bool, std::string> Node::is_valid_in(const DoclangDocument& doc,
                                                        const InsertionSite& site) const
  {
    return validate_in(doc, site).is_valid();
  }

  struct ArchiveLimits : dclg_archive_limits
  {
    ArchiveLimits();
  };
  inline ArchiveLimits::ArchiveLimits()
  {
    detail::check(dclg_archive_limits_init(sizeof(dclg_archive_limits), this));
  }
  struct WriteOptions
  {
    bool allow_stale_annotations = false;
    bool allow_stale_sidecars = false;
  };
  struct UpdateOptions
  {
    bool verify = false;
    bool allow_stale_annotations = false;
    bool allow_stale_sidecars = false;
  };
  enum class Role : std::uint32_t
  {
    summary = DCLG_SUMMARY,
    table_of_contents = DCLG_TABLE_OF_CONTENTS,
    concepts = DCLG_CONCEPTS,
    references = DCLG_REFERENCES
  };
  struct DclxIssue
  {
    std::string code, path, message;
  };
  struct PartInfo
  {
    std::string part_path, mimetype;
    std::optional<std::string> name, metadata_path;
    std::size_t size = 0;
    std::optional<std::size_t> compressed_size;
    std::optional<std::uint32_t> crc32;
    std::optional<std::uint16_t> compression_method;
  };
  struct DclxReport
  {
    bool ok() const noexcept;
    std::vector<DclxIssue> errors;
    std::vector<DclxIssue> warnings;
  };
  inline bool DclxReport::ok() const noexcept
  {
    return errors.empty();
  }

  struct DclxOverview
  {
    std::string source_path;
    bool valid{};
    bool has_archive{};
    bool has_annotations{};
    std::size_t properties{};
    std::size_t instances{};
    std::size_t entities{};
    std::size_t relations{};
    bool has_references{};
    bool has_summary{};
    bool has_toc{};
    bool has_concepts{};
  };
  struct PropertyRecord
  {
    std::string type{};
    std::string xpath{};
    std::string label{};
    float confidence{};
    bool operator==(const PropertyRecord& other) const = default;
  };
  struct PropertyFilter
  {
    std::string type{};
    std::string label{};
    std::string xpath{};
    float min_conf{};
  };
  struct InstanceRecord
  {
    std::string type{};
    std::string subtype{};
    std::string xpath{};
    float conf{};
    std::uint64_t ehash{};
    std::uint64_t ihash{};
    std::uint64_t char_i{};
    std::uint64_t char_j{};
    std::string name{};
    std::string original{};
    bool operator==(const InstanceRecord& other) const = default;
  };
  struct InstanceFilter
  {
    std::string type{};
    std::string subtype{};
    std::string name{};
    std::string name_contains{};
    std::string xpath{};
    float min_conf{};
    std::uint64_t entity_hash{};
  };
  struct EntityRecord
  {
    std::string type{};
    std::string subtype{};
    std::string name{};
    std::uint64_t ehash{};
    std::uint32_t count{};
    bool operator==(const EntityRecord& other) const = default;
  };
  struct EntityFilter
  {
    std::string type{};
    std::string subtype{};
    std::string name{};
    std::string name_contains{};
    std::size_t min_count{};
  };
  struct RelationRecord
  {
    std::string name{};
    float conf{};
    std::uint64_t hash_i{};
    std::uint64_t hash_j{};
    bool operator==(const RelationRecord& other) const = default;
  };
  struct RelationFilter
  {
    std::string name{};
    std::string name_contains{};
    float min_conf{};
    std::uint64_t hash_i{};
    std::uint64_t hash_j{};
  };

  class DoclangXDocument : public DoclangDocument
  {
  public:

    using DoclangDocument::get;
    DoclangXDocument();
    explicit DoclangXDocument(std::string_view xml);
    explicit DoclangXDocument(const DoclangDocument& document);

    /* loading and saving */
    void read(std::string_view path, const ArchiveLimits& limits = {});
    void read_bytes(std::string_view data, const ArchiveLimits& limits = {});
    void write(std::string_view path, WriteOptions options = {});
    void write_updated(std::string_view destination, UpdateOptions options = {});
    std::string write_updated_bytes(UpdateOptions options = {});
    std::string write_bytes(WriteOptions options = {});
    bool annotations_stale() const;
    bool sidecars_stale() const;
    bool has_archive() const;
    bool has_annotations() const;
    std::string source_path() const;

    /* original source */
    bool has_source() const;
    std::optional<std::pair<std::string, std::string>> get_source() const;
    void set_source(std::string_view data, std::string_view mimetype,
                    std::optional<std::string_view> name = {});
    void bind_source(std::string_view part, std::optional<std::string_view> name = {});
    std::optional<PartInfo> source_info() const;
    std::optional<PartInfo> part_info(std::string_view path) const;
    void extract_source(std::string_view destination) const;
    std::vector<std::string> page_images() const;
    std::optional<std::string> resolve_src(std::string_view uri) const;
    void clear_source();

    /* parts */
    std::vector<std::string> archive_paths() const;
    static std::vector<std::string> annotation_paths();
    std::optional<std::string> get_part_bytes(std::string_view path) const;
    std::optional<std::string> get_part_text(std::string_view path) const;
    void set_part_bytes(std::string_view path, std::string_view data,
                        std::string_view content_type);
    void set_part_text(std::string_view path, std::string_view data, std::string_view content_type);
    void remove_part(std::string_view path);

    /* sidecars and DCLX diagnostics */
    // Returns false when a TOC already exists and force is false.
    bool create_toc(bool with_tables = false, bool with_pictures = false, bool force = false,
                    bool with_nested = false);
    void set(Role role, const DoclangDocument& value);
    std::optional<DoclangDocument> get(Role role) const;
    void clear(Role role);
    ValidationReport validate_archive(ValidationOptions options = {}) const;
    DclxReport validate_dclx() const;

    /* annotation tables */
    static std::uint64_t hash(std::string_view value);
    DclxOverview overview() const;
    std::optional<std::pair<std::size_t, std::size_t>>
    table_coordinates(std::string_view xpath) const;
    std::vector<PropertyRecord> properties() const;
    std::vector<PropertyRecord> query_properties(const PropertyFilter& filter = {}) const;
    std::vector<InstanceRecord> instances() const;
    std::vector<InstanceRecord> query_instances(const InstanceFilter& filter = {}) const;
    std::vector<EntityRecord> entities() const;
    std::vector<EntityRecord> query_entities(const EntityFilter& filter = {}) const;
    std::vector<RelationRecord> relations() const;
    std::vector<RelationRecord> query_relations(const RelationFilter& filter = {}) const;

    void set_properties(const std::vector<PropertyRecord>& rows);
    void append_property(const PropertyRecord& row);
    void update_property(std::size_t index, const PropertyRecord& row);
    void delete_property(std::size_t index);
    void set_instances(const std::vector<InstanceRecord>& rows);
    void append_instance(const InstanceRecord& row);
    void update_instance(std::size_t index, const InstanceRecord& row);
    void delete_instance(std::size_t index);
    void set_entities(const std::vector<EntityRecord>& rows);
    void append_entity(const EntityRecord& row);
    void update_entity(std::size_t index, const EntityRecord& row);
    void delete_entity(std::size_t index);
    void set_relations(const std::vector<RelationRecord>& rows);
    void append_relation(const RelationRecord& row);
    void update_relation(std::size_t index, const RelationRecord& row);
    void delete_relation(std::size_t index);

  private:

    static DoclangDocument create_dclx();
    std::uint32_t stale_flags() const;
  };

  namespace detail
  {
    inline uint32_t write_flags(WriteOptions opts)
    {
      return (opts.allow_stale_annotations ? DCLG_ALLOW_STALE_ANNOTATIONS : 0)
             | (opts.allow_stale_sidecars ? DCLG_ALLOW_STALE_SIDECARS : 0);
    }
    inline dclx_update_options update_options(UpdateOptions opts)
    {
      return { sizeof(dclx_update_options),
               write_flags({ opts.allow_stale_annotations, opts.allow_stale_sidecars }),
               static_cast<uint8_t>(opts.verify) };
    }
    inline std::vector<std::string> names(dclg_strings* raw)
    {
      Owner<dclg_strings, dclg_strings_release> owner(raw);
      std::vector<std::string> values;
      const auto n = dclg_strings_size(raw);
      values.reserve(n);
      for(size_t i = 0; i < n; ++i)
        {
          dclg_span value{};
          check(dclg_strings_get(raw, i, &value));
          values.push_back(copy(value));
        }
      return values;
    }
  }
  inline DoclangDocument DoclangXDocument::create_dclx()
  {
    dclx_document* raw = nullptr;
    detail::check(
        dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &raw));
    return DoclangDocument::adopt(raw);
  }
  inline DoclangXDocument::DoclangXDocument() : DoclangDocument(create_dclx())
  {
  }
  inline DoclangXDocument::DoclangXDocument(std::string_view xml) : DoclangXDocument()
  {
    read_xml(xml);
  }
  inline DoclangXDocument::DoclangXDocument(const DoclangDocument& doc)
      : DoclangXDocument(doc.xml())
  {
  }
  inline void DoclangXDocument::read(std::string_view path, const ArchiveLimits& limits)
  {
    detail::check(dclx_document_read(get(), detail::span(path), &limits));
  }
  inline void DoclangXDocument::read_bytes(std::string_view data, const ArchiveLimits& limits)
  {
    detail::check(dclx_document_read_bytes(get(), detail::span(data), &limits));
  }
  inline void DoclangXDocument::write(std::string_view path, WriteOptions options)
  {
    detail::check(dclx_document_write(get(), detail::span(path), detail::write_flags(options)));
  }
  inline std::string DoclangXDocument::write_bytes(WriteOptions options)
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclx_document_write_bytes(get(), detail::write_flags(options), &raw));
    return detail::string_result(raw);
  }
  inline void DoclangXDocument::write_updated(std::string_view destination, UpdateOptions options)
  {
    auto opts = detail::update_options(options);
    detail::check(dclx_document_write_updated(get(), detail::span(destination), &opts));
  }
  inline std::string DoclangXDocument::write_updated_bytes(UpdateOptions options)
  {
    auto opts = detail::update_options(options);
    dclg_buffer* raw = nullptr;
    detail::check(dclx_document_write_updated_bytes(get(), &opts, &raw));
    return detail::string_result(raw);
  }
  inline uint32_t DoclangXDocument::stale_flags() const
  {
    uint32_t flags = 0;
    detail::check(dclx_document_stale(get(), &flags));
    return flags;
  }
  inline bool DoclangXDocument::annotations_stale() const
  {
    return stale_flags() & DCLG_ALLOW_STALE_ANNOTATIONS;
  }
  inline bool DoclangXDocument::sidecars_stale() const
  {
    return stale_flags() & DCLG_ALLOW_STALE_SIDECARS;
  }
  inline std::string DoclangXDocument::source_path() const
  {
    dclg_buffer* path = nullptr;
    detail::check(dclx_document_source_path(get(), &path));
    return detail::string_result(path);
  }
  inline bool DoclangXDocument::has_annotations() const
  {
    uint8_t value = 0;
    detail::check(dclx_document_has_annotations(get(), &value));
    return value != 0;
  }
  inline bool DoclangXDocument::has_source() const
  {
    uint8_t value = 0;
    detail::check(dclx_document_has_source(get(), &value));
    return value != 0;
  }
  inline bool DoclangXDocument::has_archive() const
  {
    uint8_t value = 0;
    detail::check(dclx_document_has_archive(get(), &value));
    return value != 0;
  }

  inline std::optional<std::pair<std::string, std::string>> DoclangXDocument::get_source() const
  {
    dclg_buffer* data = nullptr;
    dclg_buffer* type = nullptr;
    detail::check(dclx_document_get_source(get(), &data, &type));
    if(!data)
      {
        return std::nullopt;
      }
    detail::Owner<dclg_buffer, dclg_buffer_release> mime(type);
    auto value = detail::string_result(data);
    return std::pair(std::move(value), detail::string_result(mime.release()));
  }
  namespace detail
  {
    inline std::optional<PartInfo> part_info(dclx_part_info* raw)
    {
      if(!raw)
        {
          return {};
        }
      Owner<dclx_part_info, dclx_part_info_release> owner(raw);
      dclx_part_view v{};
      check(dclx_part_info_get(raw, &v));
      PartInfo i;
      i.part_path = copy(v.part_path);
      i.mimetype = copy(v.mimetype);
      i.size = v.size;
      if(v.has_name)
        {
          i.name = copy(v.name);
        }
      if(v.has_metadata)
        {
          i.metadata_path = copy(v.metadata_path);
        }
      if(v.stored)
        {
          i.compressed_size = v.compressed_size;
          i.crc32 = v.crc32;
          i.compression_method = v.compression_method;
        }
      return i;
    }
  }
  inline std::optional<PartInfo> DoclangXDocument::source_info() const
  {
    dclx_part_info* raw = nullptr;
    detail::check(dclx_document_source_info(get(), &raw));
    return detail::part_info(raw);
  }
  inline std::optional<PartInfo> DoclangXDocument::part_info(std::string_view path) const
  {
    dclx_part_info* raw = nullptr;
    detail::check(dclx_document_part_info(get(), detail::span(path), &raw));
    return detail::part_info(raw);
  }
  inline void DoclangXDocument::set_source(std::string_view data, std::string_view mime,
                                           std::optional<std::string_view> name)
  {
    auto value = detail::span(name.value_or(""));
    detail::check(dclx_document_set_named_source(get(), detail::span(data), detail::span(mime),
                                                 name ? &value : nullptr));
  }
  inline void DoclangXDocument::bind_source(std::string_view part,
                                            std::optional<std::string_view> name)
  {
    auto value = detail::span(name.value_or(""));
    detail::check(dclx_document_bind_source(get(), detail::span(part), name ? &value : nullptr));
  }
  inline void DoclangXDocument::extract_source(std::string_view path) const
  {
    detail::check(dclx_document_extract_source(get(), detail::span(path)));
  }
  inline std::vector<std::string> DoclangXDocument::page_images() const
  {
    dclg_strings* raw = nullptr;
    detail::check(dclx_document_page_images(get(), &raw));
    return detail::names(raw);
  }
  inline std::optional<std::string> DoclangXDocument::resolve_src(std::string_view uri) const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclx_document_resolve_src(get(), detail::span(uri), &raw));
    if(!raw)
      {
        return {};
      }
    return detail::string_result(raw);
  }
  inline void DoclangXDocument::clear_source()
  {
    detail::check(dclx_document_clear_source(get()));
  }
  inline std::vector<std::string> DoclangXDocument::archive_paths() const
  {
    dclg_strings* raw = nullptr;
    detail::check(dclx_document_archive_paths(get(), &raw));
    return detail::names(raw);
  }
  inline std::vector<std::string> DoclangXDocument::annotation_paths()
  {
    dclg_strings* raw = nullptr;
    detail::check(dclx_document_annotation_paths(&raw));
    return detail::names(raw);
  }
  inline std::optional<std::string> DoclangXDocument::get_part_bytes(std::string_view path) const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclx_document_part(get(), detail::span(path), &raw));
    if(!raw)
      {
        return std::nullopt;
      }
    return detail::string_result(raw);
  }
  inline std::optional<std::string> DoclangXDocument::get_part_text(std::string_view path) const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclx_document_part_text(get(), detail::span(path), &raw));
    if(!raw)
      {
        return std::nullopt;
      }
    return detail::string_result(raw);
  }

  inline void DoclangXDocument::set_part_bytes(std::string_view path, std::string_view data,
                                               std::string_view content_type)
  {
    detail::check(dclx_document_set_part(get(), detail::span(path), detail::span(data),
                                         detail::span(content_type)));
  }
  inline void DoclangXDocument::set_part_text(std::string_view path, std::string_view data,
                                              std::string_view content_type)
  {
    set_part_bytes(path, data, content_type);
  }
  inline void DoclangXDocument::remove_part(std::string_view path)
  {
    detail::check(dclx_document_remove_part(get(), detail::span(path)));
  }
  inline bool DoclangXDocument::create_toc(bool with_tables, bool with_pictures, bool force,
                                           bool with_nested)
  {
    const uint32_t flags
        = (with_tables ? DCLG_TOC_WITH_TABLES : 0) | (with_pictures ? DCLG_TOC_WITH_PICTURES : 0)
          | (force ? DCLG_TOC_FORCE : 0) | (with_nested ? DCLG_TOC_WITH_NESTED : 0);
    uint8_t created = 0;
    detail::check(dclx_document_create_toc(get(), flags, &created));
    return created != 0;
  }
  inline void DoclangXDocument::set(Role role, const DoclangDocument& value)
  {
    detail::check(dclx_document_set_role(get(), static_cast<uint32_t>(role), value.get()));
  }
  inline std::optional<DoclangDocument> DoclangXDocument::get(Role role) const
  {
    dclg_document* raw = nullptr;
    detail::check(dclx_document_get_role(get(), static_cast<uint32_t>(role), &raw));
    return DoclangDocument::adopt_optional(raw);
  }
  inline void DoclangXDocument::clear(Role role)
  {
    detail::check(dclx_document_clear_role(get(), static_cast<uint32_t>(role)));
  }
  inline ValidationReport DoclangXDocument::validate_archive(ValidationOptions options) const
  {
    dclg_report* raw = nullptr;
    auto config = detail::selection(options);
    detail::check(dclx_document_validate_with(get(), &config, &raw));
    return detail::report(raw);
  }
  inline DclxReport DoclangXDocument::validate_dclx() const
  {
    dclx_document_report* raw = nullptr;
    detail::check(dclx_document_validate(get(), &raw));
    detail::Owner<dclx_document_report, dclx_document_report_release> owner(raw);
    DclxReport report;
    const auto count = dclx_document_report_size(raw);
    report.errors.reserve(count);
    for(size_t i = 0; i < count; ++i)
      {
        dclx_document_issue issue{};
        detail::check(dclx_document_report_get(raw, i, &issue));
        report.errors.push_back(
            { detail::copy(issue.code), detail::copy(issue.path), detail::copy(issue.message) });
      }
    for(size_t i = 0; i < dclx_document_report_warning_count(raw); ++i)
      {
        dclx_document_issue issue{};
        detail::check(dclx_document_report_warning(raw, i, &issue));
        report.warnings.push_back(
            { detail::copy(issue.code), detail::copy(issue.path), detail::copy(issue.message) });
      }
    return report;
  }

  inline std::uint64_t DoclangXDocument::hash(std::string_view value)
  {
    std::uint64_t out = 0;
    detail::check(dclg_hash(detail::span(value), &out));
    return out;
  }
  inline DclxOverview DoclangXDocument::overview() const
  {
    dclg_overview data{};
    detail::check(dclx_document_overview(get(), &data));
    return { detail::string_result(data.source_path),
             data.valid != 0,
             data.has_archive != 0,
             data.has_annotations != 0,
             data.properties,
             data.instances,
             data.entities,
             data.relations,
             data.has_references != 0,
             data.has_summary != 0,
             data.has_toc != 0,
             data.has_concepts != 0 };
  }
  inline std::optional<std::pair<std::size_t, std::size_t>>
  DoclangXDocument::table_coordinates(std::string_view xpath) const
  {
    dclg_table_position pos{};
    detail::check(dclx_document_table_coordinates(get(), detail::span(xpath), &pos));
    if(!pos.present)
      {
        return std::nullopt;
      }
    return std::pair{ pos.row, pos.column };
  }
  namespace detail
  {
    inline std::vector<PropertyRecord> copy_records(dclg_properties* raw)
    {
      Owner<dclg_properties, dclg_properties_release> owner(raw);
      const auto n = dclg_properties_size(raw);
      std::vector<PropertyRecord> rows;
      rows.reserve(n);
      for(std::size_t i = 0; i < n; ++i)
        {
          dclg_property_view v{};
          check(dclg_properties_get(raw, i, &v));
          rows.push_back({ copy(v.type), copy(v.xpath), copy(v.label), v.confidence });
        }
      return rows;
    }
  }
  inline std::vector<PropertyRecord> DoclangXDocument::properties() const
  {
    dclg_properties* raw = nullptr;
    detail::check(dclx_document_query_properties(get(), nullptr, &raw));
    return detail::copy_records(raw);
  }
  inline std::vector<PropertyRecord>
  DoclangXDocument::query_properties(const PropertyFilter& filter) const
  {
    const dclg_property_filter input{ sizeof(dclg_property_filter), detail::span(filter.type),
                                      detail::span(filter.label), detail::span(filter.xpath),
                                      filter.min_conf };
    dclg_properties* raw = nullptr;
    detail::check(dclx_document_query_properties(get(), &input, &raw));
    return detail::copy_records(raw);
  }
  namespace detail
  {
    inline std::vector<InstanceRecord> copy_records(dclg_instances* raw)
    {
      Owner<dclg_instances, dclg_instances_release> owner(raw);
      const auto n = dclg_instances_size(raw);
      std::vector<InstanceRecord> rows;
      rows.reserve(n);
      for(std::size_t i = 0; i < n; ++i)
        {
          dclg_instance_view v{};
          check(dclg_instances_get(raw, i, &v));
          rows.push_back({ copy(v.type), copy(v.subtype), copy(v.xpath), v.conf, v.ehash, v.ihash,
                           v.char_i, v.char_j, copy(v.name), copy(v.original) });
        }
      return rows;
    }
  }
  inline std::vector<InstanceRecord> DoclangXDocument::instances() const
  {
    dclg_instances* raw = nullptr;
    detail::check(dclx_document_query_instances(get(), nullptr, &raw));
    return detail::copy_records(raw);
  }
  inline std::vector<InstanceRecord>
  DoclangXDocument::query_instances(const InstanceFilter& filter) const
  {
    const dclg_instance_filter input{ sizeof(dclg_instance_filter),
                                      detail::span(filter.type),
                                      detail::span(filter.subtype),
                                      detail::span(filter.name),
                                      detail::span(filter.name_contains),
                                      detail::span(filter.xpath),
                                      filter.min_conf,
                                      filter.entity_hash };
    dclg_instances* raw = nullptr;
    detail::check(dclx_document_query_instances(get(), &input, &raw));
    return detail::copy_records(raw);
  }
  namespace detail
  {
    inline std::vector<EntityRecord> copy_records(dclg_entities* raw)
    {
      Owner<dclg_entities, dclg_entities_release> owner(raw);
      const auto n = dclg_entities_size(raw);
      std::vector<EntityRecord> rows;
      rows.reserve(n);
      for(std::size_t i = 0; i < n; ++i)
        {
          dclg_entity_view v{};
          check(dclg_entities_get(raw, i, &v));
          rows.push_back({ copy(v.type), copy(v.subtype), copy(v.name), v.ehash, v.count });
        }
      return rows;
    }
  }
  inline std::vector<EntityRecord> DoclangXDocument::entities() const
  {
    dclg_entities* raw = nullptr;
    detail::check(dclx_document_query_entities(get(), nullptr, &raw));
    return detail::copy_records(raw);
  }
  inline std::vector<EntityRecord>
  DoclangXDocument::query_entities(const EntityFilter& filter) const
  {
    const dclg_entity_filter input{ sizeof(dclg_entity_filter),         detail::span(filter.type),
                                    detail::span(filter.subtype),       detail::span(filter.name),
                                    detail::span(filter.name_contains), filter.min_count };
    dclg_entities* raw = nullptr;
    detail::check(dclx_document_query_entities(get(), &input, &raw));
    return detail::copy_records(raw);
  }
  namespace detail
  {
    inline std::vector<RelationRecord> copy_records(dclg_relations* raw)
    {
      Owner<dclg_relations, dclg_relations_release> owner(raw);
      const auto n = dclg_relations_size(raw);
      std::vector<RelationRecord> rows;
      rows.reserve(n);
      for(std::size_t i = 0; i < n; ++i)
        {
          dclg_relation_view v{};
          check(dclg_relations_get(raw, i, &v));
          rows.push_back({ copy(v.name), v.conf, v.hash_i, v.hash_j });
        }
      return rows;
    }
  }
  inline std::vector<RelationRecord> DoclangXDocument::relations() const
  {
    dclg_relations* raw = nullptr;
    detail::check(dclx_document_query_relations(get(), nullptr, &raw));
    return detail::copy_records(raw);
  }
  inline std::vector<RelationRecord>
  DoclangXDocument::query_relations(const RelationFilter& filter) const
  {
    const dclg_relation_filter input{ sizeof(dclg_relation_filter),
                                      detail::span(filter.name),
                                      detail::span(filter.name_contains),
                                      filter.min_conf,
                                      filter.hash_i,
                                      filter.hash_j };
    dclg_relations* raw = nullptr;
    detail::check(dclx_document_query_relations(get(), &input, &raw));
    return detail::copy_records(raw);
  }

  namespace detail
  {
    inline dclg_property_view record_view(const PropertyRecord& row)
    {
      return { span(row.type), span(row.xpath), span(row.label), row.confidence };
    }
  }

  inline void DoclangXDocument::set_properties(const std::vector<PropertyRecord>& rows)
  {
    std::vector<dclg_property_view> views;
    views.reserve(rows.size());
    for(const auto& row : rows)
      {
        views.push_back(detail::record_view(row));
      }
    detail::check(dclx_document_set_properties(get(), views.data(), views.size()));
  }
  inline void DoclangXDocument::append_property(const PropertyRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_append_property(get(), &view));
  }
  inline void DoclangXDocument::update_property(std::size_t index, const PropertyRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_update_property(get(), index, &view));
  }
  inline void DoclangXDocument::delete_property(std::size_t index)
  {
    detail::check(dclx_document_delete_property(get(), index));
  }

  namespace detail
  {
    inline dclg_instance_view record_view(const InstanceRecord& row)
    {
      return { span(row.type), span(row.subtype), span(row.xpath), row.conf,
               row.ehash,      row.ihash,         row.char_i,      row.char_j,
               span(row.name), span(row.original) };
    }
  }

  inline void DoclangXDocument::set_instances(const std::vector<InstanceRecord>& rows)
  {
    std::vector<dclg_instance_view> views;
    views.reserve(rows.size());
    for(const auto& row : rows)
      {
        views.push_back(detail::record_view(row));
      }
    detail::check(dclx_document_set_instances(get(), views.data(), views.size()));
  }
  inline void DoclangXDocument::append_instance(const InstanceRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_append_instance(get(), &view));
  }
  inline void DoclangXDocument::update_instance(std::size_t index, const InstanceRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_update_instance(get(), index, &view));
  }
  inline void DoclangXDocument::delete_instance(std::size_t index)
  {
    detail::check(dclx_document_delete_instance(get(), index));
  }

  namespace detail
  {
    inline dclg_entity_view record_view(const EntityRecord& row)
    {
      return { span(row.type), span(row.subtype), span(row.name), row.ehash, row.count };
    }
  }

  inline void DoclangXDocument::set_entities(const std::vector<EntityRecord>& rows)
  {
    std::vector<dclg_entity_view> views;
    views.reserve(rows.size());
    for(const auto& row : rows)
      {
        views.push_back(detail::record_view(row));
      }
    detail::check(dclx_document_set_entities(get(), views.data(), views.size()));
  }
  inline void DoclangXDocument::append_entity(const EntityRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_append_entity(get(), &view));
  }
  inline void DoclangXDocument::update_entity(std::size_t index, const EntityRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_update_entity(get(), index, &view));
  }
  inline void DoclangXDocument::delete_entity(std::size_t index)
  {
    detail::check(dclx_document_delete_entity(get(), index));
  }

  namespace detail
  {
    inline dclg_relation_view record_view(const RelationRecord& row)
    {
      return { span(row.name), row.conf, row.hash_i, row.hash_j };
    }
  }

  inline void DoclangXDocument::set_relations(const std::vector<RelationRecord>& rows)
  {
    std::vector<dclg_relation_view> views;
    views.reserve(rows.size());
    for(const auto& row : rows)
      {
        views.push_back(detail::record_view(row));
      }
    detail::check(dclx_document_set_relations(get(), views.data(), views.size()));
  }
  inline void DoclangXDocument::append_relation(const RelationRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_append_relation(get(), &view));
  }
  inline void DoclangXDocument::update_relation(std::size_t index, const RelationRecord& row)
  {
    const auto view = detail::record_view(row);
    detail::check(dclx_document_update_relation(get(), index, &view));
  }
  inline void DoclangXDocument::delete_relation(std::size_t index)
  {
    detail::check(dclx_document_delete_relation(get(), index));
  }

}

#endif

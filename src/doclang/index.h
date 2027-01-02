//-*-C++-*-
#ifndef DOCLANG_NATIVE_INDEX_H_
#define DOCLANG_NATIVE_INDEX_H_
#include <doclang/index_source.h>
#include <deque>
#include <map>
#include <limits>
namespace doclang::native
{
  struct element_filter
  {
    std::string within, container, tag, kind;
    std::size_t start = 0, page = 0;
    std::optional<std::size_t> limit, max_text_chars;
  };
  struct element_status
  {
    std::uint64_t identity = 0;
    std::size_t revision = 0, emitted = 0, next_start = 0;
    bool complete = false, traversal_truncated = false, text_truncated = false;
    std::string diagnostic;
  };
  struct logical_thread
  {
    std::size_t id = 0, first_page = 1, last_page = 1;
    std::string host, text;
    std::vector<std::size_t> fragments;
    bool consistent = true;
  };
  class document_index
  {
  public:

    /* revision snapshot */
    explicit document_index(const dclg_document& source, const index_limits& limits);
    document_index(const document_index&) = delete;
    document_index& operator=(const document_index&) = delete;
    const element_record& at(std::string_view path, bool virtual_item = false) const;
    const std::string& item_text(std::string_view path) const;
    const std::vector<std::size_t>* selection(const element_filter& filter) const;
    std::vector<heading_entry> headings(heading_options options = {}) const;
    const logical_thread& thread_at(std::string_view host, std::size_t id) const;
    bool span_matches(std::string_view path, std::size_t begin, std::size_t end,
                      std::string_view value, bool virtual_item = false) const;

  private:

    /* secondary keys */
    void add_thread(const element_record& row);

  public:

    /* fully detached data */
    std::uint64_t identity;
    std::size_t revision, bytes;
    std::deque<element_record> records;
    std::vector<logical_thread> threads;
    std::vector<std::string> diagnostics;

  private:

    /* views into non-relocating records */
    std::unordered_map<std::string_view, std::size_t> physical, virtuals;
    std::unordered_map<std::string_view, std::vector<std::size_t>> by_kind, by_tag, by_container;
    std::unordered_map<std::size_t, std::vector<std::size_t>> by_page;
    std::map<std::pair<std::string, std::size_t>, std::size_t> by_thread;
    std::unordered_map<std::size_t, std::size_t> first_host;
    // Only mixed items whose complete reading differs need a second string.
    std::unordered_map<std::size_t, std::string> item_readings;
  };
  inline std::size_t element_bytes(const element_record& row)
  {
    std::size_t size = sizeof(row) + row.xpath.size() + row.parent_xpath.size()
                       + row.surface_xpath.size() + row.container_xpath.size() + row.kind.size()
                       + row.tag.size() + row.text.size() + row.marker.size()
                       + row.head.label.size() + row.head.layer.size() + row.diagnostic.size()
                       + (row.locations.size() + row.resolutions.size()) * sizeof(double);
    if(row.head.src)
      {
        size += row.head.src->size();
      }
    if(row.head.description)
      {
        size += row.head.description->size();
      }
    for(const auto& run : row.runs)
      {
        size += sizeof(run) + run.xpath.size();
      }
    for(auto& path : row.captions)
      {
        size += sizeof(path) + path.size();
      }
    return size + 4 * sizeof(std::size_t) + sizeof(std::string_view);
  }
  inline std::string thread_host(const element_record& row)
  {
    if(row.kind == "cell")
      {
        return "table-cell";
      }
    if(row.kind == "list_item")
      {
        return "list-item";
      }
    if(row.kind == "turn")
      {
        return "turn";
      }
    return row.tag;
  }
  inline void document_index::add_thread(const element_record& row)
  {
    auto id = *row.head.thread;
    auto host = thread_host(row);
    auto [entry, created] = by_thread.try_emplace({ host, id }, threads.size());
    if(created)
      {
        threads.push_back({ id, row.page, row.page, host });
        bytes += sizeof(logical_thread) + host.size();
        auto [first, unique] = first_host.try_emplace(id, entry->second);
        if(!unique)
          {
            threads[first->second].consistent = false;
            threads.back().consistent = false;
            diagnostics.push_back(row.xpath + ": thread " + std::to_string(id)
                                  + " mixes host types");
          }
      }
    auto& thread = threads[entry->second];
    thread.last_page = row.last_page;
    if(!thread.fragments.empty())
      {
        thread.text += '\n';
      }
    thread.text += row.text;
    thread.fragments.push_back(row.order);
    bytes += sizeof(std::size_t) + 1 + row.text.size();
  }
  inline document_index::document_index(const dclg_document& source, const index_limits& limits)
      : identity(source.identity()), revision(source.generation()), bytes(0)
  {
    index_detail::reader stream(source, limits);
    bytes = stream.positions->bytes();
    if(!stream.positions->diagnostic.empty())
      {
        diagnostics.push_back(stream.positions->diagnostic);
      }
    std::string complete;
    while(auto value = stream.next(&complete))
      {
        bytes += element_bytes(*value);
        if(value->virtual_item && complete != value->text)
          {
            bytes += sizeof(decltype(item_readings)::value_type) + complete.size();
            item_readings.emplace(value->order, std::move(complete));
          }
        check_index_size(limits, records.size() + 1, bytes);
        const auto& row = records.emplace_back(std::move(*value));
        if(!row.diagnostic.empty())
          {
            diagnostics.push_back(row.xpath + ": " + row.diagnostic);
          }
        (row.virtual_item ? virtuals : physical).emplace(row.xpath, row.order);
        by_page[row.page].push_back(row.order);
        by_kind[row.kind].push_back(row.order);
        by_tag[row.tag].push_back(row.order);
        by_container[row.container_xpath].push_back(row.order);
        if(row.head.thread)
          {
            add_thread(row);
          }
        check_index_size(limits, records.size(), bytes);
      }
  }
  inline std::shared_ptr<const document_index>
  dclg_document::index(const index_limits& limits) const
  {
    if(!cached_index)
      {
        cached_index = std::make_shared<document_index>(*this, limits);
      }
    check_index_size(limits, cached_index->records.size(), cached_index->bytes);
    return cached_index;
  }
  inline const element_record& document_index::at(std::string_view path, bool virtual_item) const
  {
    const auto& entries = virtual_item ? virtuals : physical;
    auto it = entries.find(path);
    if(it == entries.end() && path.starts_with("/d:"))
      {
        it = entries.find(canonical_path(path));
      }
    if(it == entries.end())
      {
        throw std::out_of_range("document index path not found: " + std::string(path));
      }
    return records.at(it->second);
  }
  inline const std::string& document_index::item_text(std::string_view path) const
  {
    const auto& row = at(path, true);
    const auto it = item_readings.find(row.order);
    return it == item_readings.end() ? row.text : it->second;
  }
  inline const logical_thread& document_index::thread_at(std::string_view host,
                                                         std::size_t id) const
  {
    auto it = by_thread.find({ std::string(host), id });
    if(it == by_thread.end())
      {
        throw std::out_of_range("unknown thread and host type");
      }
    return threads.at(it->second);
  }
  inline const std::vector<std::size_t>*
  document_index::selection(const element_filter& filter) const
  {
    using ids = std::vector<std::size_t>;
    static const ids empty;
    const ids* result = nullptr;
    auto consider = [&](const auto& map, const auto& key) {
      auto it = map.find(key);
      const auto& candidate = it == map.end() ? empty : it->second;
      if(!result || candidate.size() < result->size())
        {
          result = &candidate;
        }
    };
    if(filter.page)
      {
        consider(by_page, filter.page);
      }
    if(!filter.kind.empty())
      {
        consider(by_kind, filter.kind);
      }
    if(!filter.tag.empty())
      {
        consider(by_tag, filter.tag);
      }
    if(!filter.container.empty())
      {
        consider(by_container, filter.container);
      }
    return result;
  }

  inline std::size_t utf8_byte_offset(std::string_view text, std::size_t index)
  {
    for(std::size_t i = 0; i < text.size(); ++i)
      {
        if((static_cast<unsigned char>(text[i]) & 0xc0) != 0x80)
          {
            if(!index)
              {
                return i;
              }
            --index;
          }
      }
    if(index)
      {
        throw std::out_of_range("text interval exceeds code-point length");
      }
    return text.size();
  }
  inline bool document_index::span_matches(std::string_view path, std::size_t begin,
                                           std::size_t end, std::string_view value,
                                           bool virtual_item) const
  {
    const auto& record = at(path, virtual_item);
    if(begin > end || end > record.length)
      {
        throw std::out_of_range("invalid code-point interval");
      }
    auto start = utf8_byte_offset(record.text, begin);
    return std::string_view(record.text).substr(start, utf8_byte_offset(record.text, end) - start)
           == value;
  }
  inline std::vector<heading_entry> document_index::headings(heading_options options) const
  {
    navigation::outline outline;
    for(const auto& row : records)
      {
        if(row.outline_scope == navigation::placement::hidden
           || (row.outline_scope == navigation::placement::nested && !options.with_nested)
           || (!options.with_furniture && row.decoration))
          {
            continue;
          }
        if(row.tag == "title"
           || (row.head.heading && (row.tag == "heading" || options.with_fields)))
          {
            std::optional<std::size_t> level;
            if(row.head.has_level)
              {
                level = row.head.level;
              }
            outline.add(row.tag, row.xpath, row.text, level, row.page, row.outline_scope,
                        row.decoration);
          }
        else if((options.with_tables && row.tag == "table")
                || (options.with_pictures && is_picture_like_name(row.tag)))
          {
            std::vector<std::string> labels;
            for(const auto& caption : row.captions)
              {
                labels.push_back(at(caption).text);
              }
            outline.add(row.tag, row.xpath, join_doclang_text(std::move(labels)), {}, row.page);
          }
      }
    return outline.finish();
  }

  class element_cursor
  {
  public:

    /* direct and snapshot iterators */
    element_cursor(std::shared_ptr<const dclg_document> source, element_filter filter);
    element_cursor(std::shared_ptr<const document_index> source, element_filter filter);
    std::optional<element_record> next();
    void resume(std::size_t limit);
    bool stale() const;
    const element_status& info() const;

  private:

    /* selection */
    void initialize();
    bool accepts(const element_record& row) const;
    std::optional<element_record> fetch();

  private:

    /* cursor state */
    std::shared_ptr<const dclg_document> doc;
    std::shared_ptr<const document_index> index;
    std::optional<index_detail::reader> stream;
    const std::vector<std::size_t>* candidates = nullptr;
    std::optional<element_record> pending;
    std::size_t offset = 0, delivered = 0;
    element_filter filter;
    element_status status;
  };
  inline element_cursor::element_cursor(std::shared_ptr<const dclg_document> source,
                                        element_filter opts)
      : doc(std::move(source)), filter(std::move(opts))
  {
    initialize();
    stream.emplace(*doc, index_limits{});
    status.identity = doc->identity();
    status.revision = doc->generation();
    status.diagnostic = stream->positions->diagnostic;
  }
  inline element_cursor::element_cursor(std::shared_ptr<const document_index> source,
                                        element_filter opts)
      : index(std::move(source)), filter(std::move(opts))
  {
    initialize();
    status.identity = index->identity;
    status.revision = index->revision;
    candidates = index->selection(filter);
    if(candidates)
      {
        offset = std::lower_bound(candidates->begin(), candidates->end(), filter.start)
                 - candidates->begin();
      }
    else
      {
        offset = filter.start;
      }
    if(!index->diagnostics.empty())
      {
        status.diagnostic = index->diagnostics.front();
      }
  }
  inline void element_cursor::initialize()
  {
    if(filter.within.starts_with("/d:"))
      {
        filter.within = canonical_path(filter.within);
      }
    if(filter.container.starts_with("/d:"))
      {
        filter.container = canonical_path(filter.container);
      }
    status.next_start = filter.start;
  }
  inline const element_status& element_cursor::info() const
  {
    return status;
  }
  inline bool element_cursor::stale() const
  {
    return doc && doc->generation() != status.revision;
  }
  inline bool element_cursor::accepts(const element_record& row) const
  {
    return row.order >= filter.start && (!filter.page || filter.page == row.page)
           && (filter.tag.empty() || filter.tag == row.tag)
           && (filter.kind.empty() || filter.kind == row.kind)
           && (filter.container.empty() || filter.container == row.container_xpath)
           && (filter.within.empty() || filter.within == row.xpath
               || (row.xpath.size() > filter.within.size() && row.xpath.starts_with(filter.within)
                   && row.xpath[filter.within.size()] == '/'));
  }
  inline std::optional<element_record> element_cursor::fetch()
  {
    if(pending)
      {
        return std::exchange(pending, std::nullopt);
      }
    if(stream)
      {
        while(auto item = stream->next())
          {
            if(accepts(*item))
              {
                return item;
              }
          }
      }
    else
      {
        while(offset < (candidates ? candidates->size() : index->records.size()))
          {
            auto order = candidates ? (*candidates)[offset] : offset;
            ++offset;
            const auto& item = index->records[order];
            if(accepts(item))
              {
                return item;
              }
          }
      }
    return {};
  }
  inline std::optional<element_record> element_cursor::next()
  {
    if(stale())
      {
        throw std::runtime_error("document changed during element iteration");
      }
    if(status.complete || status.traversal_truncated)
      {
        return {};
      }
    auto row = fetch();
    if(!row)
      {
        status.complete = true;
        return {};
      }
    if(filter.limit && delivered >= *filter.limit)
      {
        status.next_start = row->order;
        pending = std::move(row);
        status.traversal_truncated = true;
        return {};
      }
    ++delivered;
    ++status.emitted;
    status.next_start = row->order + 1;
    if(filter.max_text_chars && row->length > *filter.max_text_chars)
      {
        auto keep = *filter.max_text_chars;
        row->text.resize(utf8_byte_offset(row->text, keep));
        while(!row->runs.empty() && row->runs.back().start >= keep)
          {
            row->runs.pop_back();
          }
        if(!row->runs.empty())
          {
            row->runs.back().end = keep;
          }
        row->truncated = true;
        status.text_truncated = true;
      }
    if(status.diagnostic.empty() && !row->diagnostic.empty())
      {
        status.diagnostic = row->xpath + ": " + row->diagnostic;
      }
    return row;
  }
  inline void element_cursor::resume(std::size_t limit)
  {
    if(stale())
      {
        throw std::runtime_error("document changed during element iteration");
      }
    if(!status.traversal_truncated || !limit)
      {
        throw std::invalid_argument("resume requires a paused traversal and a positive limit");
      }
    delivered = 0;
    filter.limit = limit;
    status.traversal_truncated = false;
  }
}
#endif

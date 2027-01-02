//-*-C++-*-
#ifndef DOCLANG_NATIVE_INDEX_TABLE_H_
#define DOCLANG_NATIVE_INDEX_TABLE_H_
#include <doclang/index.h>
#include <unordered_map>

namespace doclang::native
{
  struct table_cell
  {
    std::size_t order = 0, fragment = 0, row = 0, column = 0, local_row = 0;
    std::size_t row_span = 1, column_span = 1, area = 1;
    std::optional<std::size_t> anchor;
    std::string role, text;
    std::vector<std::size_t> components;
    bool ambiguous = false;
  };

  // A view stores indices into the immutable snapshot. The only derived
  // coordinates are the anchor extents and an optional combined row offset.
  class table_view
  {
  public:

    /* physical and combined lookup */
    table_view(std::shared_ptr<const document_index> source, std::string_view path, bool combine);
    std::size_t rows() const;
    std::size_t find(std::size_t row, std::size_t column, bool resolve) const;
    std::vector<std::size_t> headers(std::size_t row, std::size_t column) const;
    const element_record& element(std::size_t cell) const;

  private:

    /* OTSL interpretation */
    void append(const element_record& host);
    void add_cell(const element_record& item, std::size_t first_row);
    void extend(std::size_t id, std::size_t first_row);
    void finish_row(const std::string& path);
    void issue(const std::string& path, std::string_view message);
    std::optional<std::size_t> position(std::size_t row, std::size_t column) const;

  public:

    /* snapshot and requested grid */
    std::shared_ptr<const document_index> index;
    std::vector<std::size_t> fragments;
    std::vector<table_cell> cells;
    std::size_t columns = 0;
    std::vector<std::string> diagnostics;
    bool combined = false;

  private:

    /* complete rows, with a sentinel for the next row */
    std::vector<std::size_t> starts{ 0 };
  };

  inline std::size_t table_view::rows() const
  {
    return starts.size() - 1;
  }
  inline const element_record& table_view::element(std::size_t cell) const
  {
    return index->records.at(cells.at(cell).order);
  }
  inline void table_view::issue(const std::string& path, std::string_view message)
  {
    diagnostics.push_back(path + ": " + std::string(message));
  }
  inline std::optional<std::size_t> table_view::position(std::size_t row, std::size_t column) const
  {
    if(row > rows())
      {
        return {};
      }
    auto end = row == rows() ? cells.size() : starts[row + 1];
    if(column >= end - starts[row])
      {
        return {};
      }
    return starts[row] + column;
  }
  inline std::size_t table_view::find(std::size_t row, std::size_t column, bool resolve) const
  {
    auto id = position(row, column);
    if(!id)
      {
        throw std::out_of_range("table position outside the physical grid");
      }
    if(!resolve)
      {
        return *id;
      }
    auto anchor = cells[*id].anchor;
    if(!anchor || cells[*anchor].ambiguous)
      {
        throw std::invalid_argument("ambiguous table cell merge at " + element(*id).xpath);
      }
    return *anchor;
  }
  inline void table_view::finish_row(const std::string& path)
  {
    auto width = cells.size() - starts.back();
    if(!width)
      {
        issue(path, "empty row");
      }
    if(rows() && width != columns)
      {
        issue(path, "inconsistent row width");
      }
    columns = std::max(columns, width);
    starts.push_back(cells.size());
  }
  inline void table_view::extend(std::size_t id, std::size_t first_row)
  {
    auto& cell = cells[id];
    const auto& row = element(id);
    auto linked = [&](std::optional<std::size_t> index) {
      return index ? cells[*index].anchor : std::optional<std::size_t>{};
    };
    auto left = cell.column ? linked(position(cell.row, cell.column - 1)) : std::nullopt;
    auto up = cell.row > first_row ? linked(position(cell.row - 1, cell.column)) : std::nullopt;
    if(row.marker == "lcel")
      {
        cell.anchor = left;
      }
    else if(row.marker == "ucel")
      {
        cell.anchor = up;
      }
    else if(left && left == up)
      {
        cell.anchor = left;
      }
    cell.row_span = cell.column_span = 0;
    if(!cell.anchor)
      {
        cell.ambiguous = true;
        issue(row.xpath, "merge has no unambiguous anchor");
        return;
      }
    auto& anchor = cells[*cell.anchor];
    if((cell.row != anchor.row && cell.column != anchor.column && row.marker != "xcel")
       || !cell.text.empty() || !cell.components.empty())
      {
        anchor.ambiguous = true;
        issue(row.xpath, "inconsistent extension direction or payload on a covered position");
      }
    anchor.row_span = std::max(anchor.row_span, cell.row - anchor.row + 1);
    anchor.column_span = std::max(anchor.column_span, cell.column - anchor.column + 1);
    ++anchor.area;
  }
  inline void table_view::add_cell(const element_record& item, std::size_t first_row)
  {
    auto id = cells.size();
    auto& cell = cells.emplace_back();
    cell.row = rows();
    cell.local_row = cell.row - first_row;
    cell.column = id - starts.back();
    cell.fragment = fragments.size() - 1;
    cell.order = item.order;
    cell.text = item.text;
    if(!item.diagnostic.empty())
      {
        issue(item.xpath, item.diagnostic);
      }
    // Preserve the direct component sequence. Wrapped text blocks contribute
    // readings, while embedded tables and images keep independent records.
    element_filter nested;
    nested.container = item.xpath;
    for(auto order : *index->selection(nested))
      {
        const auto& child = index->records[order];
        if(!child.container_virtual || child.kind != "component" || child.tag == "group")
          {
            continue;
          }
        cell.components.push_back(order);
        if(!child.text.empty())
          {
            if(!cell.text.empty())
              {
                cell.text += '\n';
              }
            cell.text += child.text;
          }
      }
    const auto& token = item.marker;
    if(token == "lcel" || token == "ucel" || token == "xcel")
      {
        extend(id, first_row);
        return;
      }
    cell.anchor = id;
    if(token == "ched")
      {
        cell.role = "column";
      }
    if(token == "rhed")
      {
        cell.role = "row";
      }
    if(token == "corn")
      {
        cell.role = "corner";
      }
    if(token == "srow")
      {
        cell.role = "section";
      }
    if(token == "ecel" && (!cell.text.empty() || !cell.components.empty()))
      {
        issue(item.xpath, "payload in an empty cell");
      }
  }
  inline void table_view::append(const element_record& host)
  {
    const auto first_cell = cells.size(), first_row = rows();
    fragments.push_back(host.order);
    if(!host.diagnostic.empty())
      {
        issue(host.xpath, host.diagnostic);
      }
    element_filter direct;
    direct.container = host.xpath;
    for(auto order : *index->selection(direct))
      {
        const auto& item = index->records[order];
        if(item.parent_xpath != host.xpath)
          {
            continue;
          }
        if(item.kind == "cell")
          {
            add_cell(item, first_row);
          }
        else if(item.tag == "nl")
          {
            finish_row(item.xpath);
          }
      }
    if(cells.size() != starts.back())
      {
        issue(host.xpath, "missing final nl delimiter");
        finish_row(host.xpath);
      }
    for(std::size_t i = first_cell; i < cells.size(); ++i)
      {
        auto& cell = cells[i];
        if(cell.anchor == i && cell.area != cell.row_span * cell.column_span)
          {
            cell.ambiguous = true;
            issue(element(i).xpath, "nonrectangular merged region");
          }
        if(cell.anchor && cells[*cell.anchor].ambiguous)
          {
            cell.ambiguous = true;
          }
      }
  }

  inline table_view::table_view(std::shared_ptr<const document_index> source, std::string_view path,
                                bool combine)
      : index(std::move(source)), combined(combine)
  {
    const auto& host = index->at(path);
    if(!is_grid(host.tag))
      {
        throw std::invalid_argument("expected table, index or chart tabular");
      }
    if(!combine)
      {
        append(host);
        return;
      }
    if(!host.head.thread)
      {
        throw std::invalid_argument("combined grid requires a host thread");
      }
    const auto& thread = index->thread_at(host.tag, *host.head.thread);
    if(!thread.consistent)
      {
        throw std::invalid_argument("inconsistent table thread");
      }
    std::size_t last_page = 0;
    std::unordered_map<std::size_t, std::size_t> cell_threads;
    for(auto id : thread.fragments)
      {
        const auto& fragment = index->records.at(id);
        if(fragment.page <= last_page)
          {
            throw std::invalid_argument("ambiguous table continuation on the same page");
          }
        auto first = cells.size();
        append(fragment);
        if(!diagnostics.empty())
          {
            throw std::invalid_argument("cannot combine grids: " + diagnostics.front());
          }
        if(first == cells.size())
          {
            throw std::invalid_argument("cannot combine an empty grid");
          }
        for(auto i = first; i < cells.size(); ++i)
          {
            if(auto link = element(i).head.thread)
              {
                auto [it, added] = cell_threads.try_emplace(*link, id);
                if(!added && it->second != id)
                  {
                    throw std::invalid_argument("ambiguous split cell in table continuation");
                  }
              }
          }
        last_page = fragment.page;
      }
  }
  inline std::vector<std::size_t> table_view::headers(std::size_t row, std::size_t column) const
  {
    auto target = find(row, column, true);
    const auto& cell = cells[target];
    std::vector<std::size_t> result;
    std::optional<std::size_t> section;
    for(std::size_t i = 0; i < starts.at(cell.row + cell.row_span); ++i)
      {
        const auto& h = cells[i];
        if(i == target || h.fragment != cell.fragment || h.role.empty() || h.ambiguous)
          {
            continue;
          }
        if(h.role == "section")
          {
            if(i < target)
              {
                section = i;
              }
            continue;
          }
        bool columns
            = h.column < cell.column + cell.column_span && cell.column < h.column + h.column_span;
        bool rows = h.row < cell.row + cell.row_span && cell.row < h.row + h.row_span;
        if((h.role == "column" && columns && h.row < cell.row)
           || (h.role == "row" && rows && h.column < cell.column)
           || (h.role == "corner" && h.row <= cell.row && h.column <= cell.column))
          {
            result.push_back(i);
          }
      }
    if(section)
      {
        result.insert(std::lower_bound(result.begin(), result.end(), *section), *section);
      }
    return result;
  }
}
#endif

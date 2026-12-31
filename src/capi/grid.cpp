#include "index.h"
#include <doclang/index_table.h>
using namespace doclang::capi;
namespace native = doclang::native;
struct dclg_grid
{
  native::table_view data;
};
extern "C"
{
  dclg_status dclg_index_table_at(const dclg_index* index, dclg_span xpath, uint8_t combined,
                                  dclg_grid** out)
  {
    return result(out, [&] {
      if(combined > 1)
        {
          throw std::invalid_argument("invalid combined selector");
        }
      return new dclg_grid{ { required(index).data, text(xpath), combined != 0 } };
    });
  }
  dclg_status dclg_grid_info(const dclg_grid* grid, dclg_grid_summary* out)
  {
    return call([&] {
      auto& v = output(out);
      auto& t = required(grid).data;
      v = { t.rows(),
            t.columns,
            t.cells.size(),
            t.fragments.size(),
            t.diagnostics.size(),
            t.combined,
            t.diagnostics.empty() };
    });
  }
  dclg_status dclg_grid_fragment(const dclg_grid* grid, size_t i, dclg_span* out)
  {
    return result(out, [&] {
      auto& t = required(grid).data;
      return view(t.index->records.at(t.fragments.at(i)).xpath);
    });
  }
  dclg_status dclg_grid_diagnostic(const dclg_grid* grid, size_t i, dclg_span* out)
  {
    return result(out, [&] { return view(required(grid).data.diagnostics.at(i)); });
  }
  dclg_status dclg_grid_cell(const dclg_grid* grid, size_t i, dclg_cell_view* out)
  {
    return call([&] {
      auto& v = output(out);
      auto& t = required(grid).data;
      auto& cell = t.cells.at(i);
      auto& element = t.element(i);
      v.xpath = view(element.xpath);
      v.fragment_xpath = view(t.index->records.at(t.fragments.at(cell.fragment)).xpath);
      v.token = view(element.marker);
      v.header_role = view(cell.role);
      v.text = view(cell.text);
      v.row = cell.row;
      v.column = cell.column;
      v.local_row = cell.local_row;
      v.local_column = cell.column;
      v.page = element.page;
      v.row_span = cell.row_span;
      v.column_span = cell.column_span;
      v.component_count = cell.components.size();
      v.covered = !cell.row_span;
      v.ambiguous = cell.ambiguous;
      if(cell.anchor && !cell.ambiguous)
        {
          auto& anchor = t.cells.at(*cell.anchor);
          v.has_anchor = 1;
          v.anchor_row = anchor.row;
          v.anchor_column = anchor.column;
          v.anchor_xpath = view(t.element(*cell.anchor).xpath);
        }
    });
  }
  dclg_status dclg_grid_element(const dclg_grid* grid, size_t i, dclg_element** out)
  {
    return result(out, [&] {
      auto& t = required(grid).data;
      return new dclg_element{ { t.index, &t.element(i) } };
    });
  }
  dclg_status dclg_grid_component(const dclg_grid* grid, size_t i, size_t j, dclg_span* out)
  {
    return result(out, [&] {
      auto& t = required(grid).data;
      return view(t.index->records.at(t.cells.at(i).components.at(j)).xpath);
    });
  }
  dclg_status dclg_grid_find(const dclg_grid* grid, size_t row, size_t column, uint8_t resolve,
                             size_t* out)
  {
    return result(out, [&] {
      if(resolve > 1)
        {
          throw std::invalid_argument("invalid anchor selector");
        }
      return required(grid).data.find(row, column, resolve != 0);
    });
  }
  dclg_status dclg_grid_headers(const dclg_grid* grid, size_t row, size_t column, size_t* positions,
                                size_t capacity, size_t* count)
  {
    return result(count, [&] {
      if(capacity && !positions)
        {
          throw std::invalid_argument("missing header index buffer");
        }
      auto ids = required(grid).data.headers(row, column);
      if(positions)
        {
          if(capacity < ids.size())
            {
              throw std::out_of_range("short header index buffer");
            }
          std::copy(ids.begin(), ids.end(), positions);
        }
      return ids.size();
    });
  }
  void dclg_grid_release(dclg_grid* grid)
  {
    delete grid;
  }
}

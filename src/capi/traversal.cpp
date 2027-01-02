#include "internal.h"
#include <doclang/traversal.h>

#include <algorithm>
#include <vector>

using namespace doclang::capi;
namespace native = doclang::native;

struct dclg_cursor
{
  native::document_cursor cursor;
};

struct dclg_item
{
  native::traversal_item value;
};

struct dclg_nodes
{
  std::vector<native::node_record> values;
};

namespace
{
  std::optional<native::quad_type> coordinates(const dclg_quad* input)
  {
    if(!input)
      {
        return std::nullopt;
      }
    native::quad_type values{};
    for(std::size_t i = 0; i < values.size(); ++i)
      {
        values[i] = input->points[i / 2][i % 2];
      }
    return values;
  }
  dclg_box box(const native::bounding_box_type& b)
  {
    return { b.first.first, b.first.second, b.second.first, b.second.second };
  }
}
extern "C"
{
  dclg_status dclg_document_empty_version(dclg_version version, dclg_document** out)
  {
    return result(out, [&] {
      auto doc = std::make_unique<dclg_document>();
      *doc->value = native::dclg_document::create_empty({ version.major, version.minor });
      return doc.release();
    });
  }
  dclg_status dclg_document_empty(dclg_document** out)
  {
    return result(out, [] {
      auto doc = std::make_unique<dclg_document>();
      *doc->value = native::dclg_document::create_empty();
      return doc.release();
    });
  }
  dclg_status dclg_document_valid(const dclg_document* doc, uint8_t* out)
  {
    return result(out, [&] { return required(doc).value->valid(); });
  }
  dclg_status dclg_document_version(const dclg_document* doc, dclg_version* out, uint8_t* present)
  {
    return call([&] {
      auto& dest = output(out);
      auto& found = output(present);
      if(auto v = required(doc).value->version())
        {
          dest = { v->major, v->minor };
          found = 1;
        }
    });
  }
  dclg_status dclg_document_last_error(const dclg_document* doc, dclg_buffer** out)
  {
    return buffer_result(out, [&] { return required(doc).value->get_last_error(); });
  }
  dclg_status dclg_document_at(dclg_document* doc, dclg_span xpath, dclg_span mode,
                               dclg_buffer** out)
  {
    return buffer_result(out, [&] { return required(doc).value->at(text(xpath), text(mode)); });
  }
  dclg_status dclg_document_bounding_box(dclg_document* doc, dclg_span xpath, dclg_box* out,
                                         uint8_t* present)
  {
    return call([&] {
      auto& dest = output(out);
      auto& found = output(present);
      if(auto b = native::bounding_box(*required(doc).value, std::string(text(xpath))))
        {
          dest = box(*b);
          found = 1;
        }
    });
  }
  dclg_status dclg_document_quad(const dclg_document* doc, dclg_span xpath, dclg_quad* out,
                                 uint8_t* present)
  {
    return call([&] {
      auto& dest = output(out);
      auto& found = output(present);
      if(auto points = required(doc).value->quad(text(xpath)))
        {
          for(std::size_t i = 0; i < points->size(); ++i)
            {
              dest.points[i / 2][i % 2] = (*points)[i];
            }
          found = 1;
        }
    });
  }
  dclg_status dclg_document_set_quad(dclg_document* doc, dclg_span xpath, const dclg_quad* points,
                                     const dclg_quad* resolutions)
  {
    return call([&] {
      required(doc).value->set_quad(text(xpath), coordinates(points), coordinates(resolutions));
    });
  }
  dclg_status dclg_document_page_number(dclg_document* doc, dclg_span xpath, size_t* out,
                                        uint8_t* present)
  {
    return call([&] {
      auto& dest = output(out);
      auto& found = output(present);
      if(auto p = native::page_number(*required(doc).value, std::string(text(xpath))))
        {
          dest = *p;
          found = 1;
        }
    });
  }
  dclg_status dclg_document_children(const dclg_document* doc, dclg_cursor** out)
  {
    return result(out,
                  [&] { return new dclg_cursor{ native::iterate_children(required(doc).value) }; });
  }
  dclg_status dclg_document_items(const dclg_document* doc, const dclg_span* xpath,
                                  dclg_cursor** out)
  {
    return result(out, [&] {
      return new dclg_cursor{ native::iterate_items(required(doc).value, path_filter(xpath)) };
    });
  }
  dclg_status dclg_document_items_on_page(const dclg_document* doc, int32_t page, dclg_cursor** out)
  {
    return result(out, [&] {
      return new dclg_cursor{ native::iterate_items_on_page(required(doc).value, page) };
    });
  }
  dclg_status dclg_cursor_next(dclg_cursor* cursor, dclg_item** out)
  {
    return guarded([&]() -> dclg_status {
      auto& dest = output(out);
      auto& current = required(cursor).cursor;
      try
        {
          auto next = current.next();
          if(next)
            {
              dest = new dclg_item{ std::move(*next) };
            }
          return DCLG_OK;
        }
      catch(const std::runtime_error& e)
        {
          return fail(DCLG_STALE_CURSOR, e.what());
        }
    });
  }
  void dclg_cursor_release(dclg_cursor* cursor)
  {
    delete cursor;
  }
  dclg_status dclg_item_get(const dclg_item* item, dclg_item_view* out)
  {
    return call([&] {
      auto& dest = output(out);
      const auto& value = required(item).value;
      dest.name = view(value.name);
      dest.xml = view(value.xml);
      dest.text = view(value.text);
      if(value.xpath)
        {
          dest.xpath = view(*value.xpath);
          dest.has_xpath = 1;
        }
      if(value.page)
        {
          dest.page = *value.page;
          dest.has_page = 1;
        }
      if(value.bbox)
        {
          std::copy(value.bbox->begin(), value.bbox->end(), dest.bbox);
          dest.has_bbox = 1;
        }
    });
  }
  void dclg_item_release(dclg_item* item)
  {
    delete item;
  }

  dclg_status dclg_document_nodes(dclg_document* doc, const dclg_span* xpath, size_t limit,
                                  size_t max_text_chars, dclg_nodes** out)
  {
    return result(out, [&] {
      return new dclg_nodes{ native::iter_nodes(*required(doc).value, path_filter(xpath), limit,
                                                max_text_chars) };
    });
  }
  size_t dclg_nodes_size(const dclg_nodes* nodes)
  {
    return nodes ? nodes->values.size() : 0;
  }
  dclg_status dclg_nodes_get(const dclg_nodes* nodes, size_t index, dclg_node_view* out)
  {
    return call([&] {
      auto& dest = output(out);
      const auto& value = required(nodes).values.at(index);
      dest.xpath = view(value.xpath);
      dest.parent_xpath = view(value.parent_xpath);
      dest.name = view(value.name);
      dest.text = view(value.text);
      dest.page = value.page;
      dest.truncated = value.truncated;
      if(value.bbox)
        {
          dest.has_bbox = 1;
          dest.bbox = box(*value.bbox);
        }
    });
  }
  void dclg_nodes_release(dclg_nodes* nodes)
  {
    delete nodes;
  }
}

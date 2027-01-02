#include "index.h"
using namespace doclang::capi;
namespace native = doclang::native;

struct dclg_elements
{
  native::element_cursor data;
};
struct dclg_headings
{
  std::vector<native::heading_entry> data;
};
namespace
{
  native::element_filter select_elements(const dclg_element_filter* f)
  {
    if(!f)
      {
        return {};
      }
    if(f->struct_size < sizeof(*f) || f->has_limit > 1 || f->has_max_text_chars > 1)
      {
        throw std::invalid_argument("invalid element filter");
      }
    native::element_filter result;
    result.within = text(f->within);
    result.container = text(f->container);
    result.kind = text(f->kind);
    result.tag = text(f->tag);
    result.page = f->page;
    result.start = f->start;
    if(f->has_limit)
      {
        result.limit = f->limit;
      }
    if(f->has_max_text_chars)
      {
        result.max_text_chars = f->max_text_chars;
      }
    return result;
  }
  native::heading_options select_headings(const dclg_heading_options* f)
  {
    if(!f)
      {
        return {};
      }
    const auto nested = f->struct_size >= sizeof(dclg_heading_options_v2)
                            ? reinterpret_cast<const dclg_heading_options_v2*>(f)->with_nested
                            : 0;
    if(f->struct_size < sizeof(*f) || f->with_fields > 1 || f->with_furniture > 1
       || f->with_tables > 1 || f->with_pictures > 1 || nested > 1)
      {
        throw std::invalid_argument("invalid heading options");
      }
    return { f->with_fields != 0, f->with_furniture != 0, f->with_tables != 0,
             f->with_pictures != 0, nested != 0 };
  }
}
extern "C"
{
  dclg_status dclg_index_limits_init(size_t size, dclg_index_limits* out)
  {
    return call([&] {
      if(size < sizeof(*out))
        {
          throw std::invalid_argument("short index limits");
        }
      native::index_limits limits;
      output(out) = { sizeof(*out), limits.max_elements, limits.max_bytes };
    });
  }
  dclg_status dclg_document_index(const dclg_document* doc, const dclg_index_limits* limits,
                                  dclg_index** out)
  {
    return result(out, [&] {
      native::index_limits opts;
      if(limits)
        {
          if(limits->struct_size < sizeof(*limits))
            {
              throw std::invalid_argument("short index limits");
            }
          opts = { limits->max_elements, limits->max_bytes };
        }
      return new dclg_index{ required(doc).value->index(opts) };
    });
  }
  dclg_status dclg_index_info(const dclg_index* index, dclg_index_summary* out)
  {
    return call([&] {
      auto& v = output(out);
      const auto& data = *required(index).data;
      v = { data.identity,
            data.revision,
            data.records.size(),
            data.bytes,
            data.threads.size(),
            data.diagnostics.size(),
            static_cast<uint8_t>(data.diagnostics.empty()) };
    });
  }
  dclg_status dclg_index_diagnostic(const dclg_index* index, size_t i, dclg_span* out)
  {
    return result(out, [&] { return view(required(index).data->diagnostics.at(i)); });
  }
  dclg_status dclg_index_at(const dclg_index* index, dclg_span xpath, uint8_t is_virtual,
                            dclg_element** out)
  {
    return result(out, [&] {
      if(is_virtual > 1)
        {
          throw std::invalid_argument("invalid virtual selector");
        }
      const auto& data = required(index).data;
      auto& row = data->at(text(xpath), is_virtual != 0);
      return new dclg_element{ { data, &row } };
    });
  }
  dclg_status dclg_index_item_text(const dclg_index* index, dclg_span xpath, dclg_span* out)
  {
    return result(out, [&] { return view(required(index).data->item_text(text(xpath))); });
  }
  dclg_status dclg_index_span_matches(const dclg_index* index, dclg_span xpath, uint8_t is_virtual,
                                      size_t begin, size_t end, dclg_span value, uint8_t* out)
  {
    return result(out, [&] {
      if(is_virtual > 1)
        {
          throw std::invalid_argument("invalid virtual selector");
        }
      return required(index).data->span_matches(text(xpath), begin, end, text(value),
                                                is_virtual != 0);
    });
  }
  void dclg_index_release(dclg_index* index)
  {
    delete index;
  }
  dclg_status dclg_element_get(const dclg_element* element, dclg_element_view* out)
  {
    return call([&] {
      auto& v = output(out);
      auto& row = *required(element).data;
      v.xpath = view(row.xpath);
      v.parent_xpath = view(row.parent_xpath);
      v.container_xpath = view(row.container_xpath);
      v.surface_xpath = view(row.surface_xpath);
      v.tag = view(row.tag);
      v.kind = view(row.kind);
      v.text = view(row.text);
      v.marker = view(row.marker);
      v.diagnostic = view(row.diagnostic);
      v.head = head_view(row.head);
      v.order = row.order;
      v.page = row.page;
      v.last_page = row.last_page;
      v.ordinal = row.ordinal;
      v.length = row.length;
      v.run_count = row.runs.size();
      v.caption_count = row.captions.size();
      v.location_count = row.locations.size();
      std::copy(row.locations.begin(), row.locations.end(), v.locations);
      std::copy(row.resolutions.begin(), row.resolutions.end(), v.resolutions);
      if(row.bounds)
        {
          std::copy(row.bounds->begin(), row.bounds->end(), v.bbox);
        }
      if(row.bytes)
        {
          v.has_bytes = 1;
          v.byte_start = row.bytes->begin;
          v.byte_end = row.bytes->end;
        }
      v.is_virtual = row.virtual_item;
      v.container_virtual = row.container_virtual;
      v.truncated = row.truncated;
      v.furniture = row.furniture;
    });
  }
  dclg_status dclg_element_run(const dclg_element* element, size_t i, dclg_text_run* out)
  {
    return call([&] {
      auto& value = output(out);
      auto& run = required(element).data->runs.at(i);
      value = { view(run.xpath), run.start, run.end };
    });
  }
  dclg_status dclg_element_caption(const dclg_element* element, size_t i, dclg_span* out)
  {
    return result(out, [&] { return view(required(element).data->captions.at(i)); });
  }
  void dclg_element_release(dclg_element* element)
  {
    delete element;
  }
  dclg_status dclg_document_elements(const dclg_document* doc, const dclg_element_filter* filter,
                                     dclg_elements** out)
  {
    return result(
        out, [&] { return new dclg_elements{ { required(doc).value, select_elements(filter) } }; });
  }
  dclg_status dclg_index_elements(const dclg_index* index, const dclg_element_filter* filter,
                                  dclg_elements** out)
  {
    return result(out, [&] {
      return new dclg_elements{ { required(index).data, select_elements(filter) } };
    });
  }
  dclg_status dclg_elements_next(dclg_elements* cursor, dclg_element** out)
  {
    return guarded([&]() -> dclg_status {
      auto& slot = output(out);
      auto& data = required(cursor).data;
      if(data.stale())
        {
          return fail(DCLG_STALE_CURSOR, "document changed during element iteration");
        }
      auto next = data.next();
      if(next)
        {
          slot = new dclg_element{ std::make_shared<native::element_record>(std::move(*next)) };
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_elements_info(const dclg_elements* cursor, dclg_element_status* out)
  {
    return call([&] {
      auto& v = output(out);
      auto& s = required(cursor).data.info();
      v = { s.identity,       s.revision,        s.emitted,
            s.next_start,     s.complete,        s.traversal_truncated,
            s.text_truncated, view(s.diagnostic) };
    });
  }
  dclg_status dclg_elements_resume(dclg_elements* cursor, size_t limit)
  {
    return guarded([&]() -> dclg_status {
      auto& data = required(cursor).data;
      if(data.stale())
        {
          return fail(DCLG_STALE_CURSOR, "document changed during element iteration");
        }
      data.resume(limit);
      return DCLG_OK;
    });
  }
  void dclg_elements_release(dclg_elements* cursor)
  {
    delete cursor;
  }
  dclg_status dclg_index_thread(const dclg_index* index, size_t i, dclg_thread_view* out)
  {
    return call([&] {
      auto& v = output(out);
      const auto& t = required(index).data->threads.at(i);
      v = { view(t.host), view(t.text),       t.id,        t.first_page,
            t.last_page,  t.fragments.size(), t.consistent };
    });
  }
  dclg_status dclg_index_thread_at(const dclg_index* index, dclg_span host, size_t id, size_t* out)
  {
    return result(out, [&] {
      const auto& data = *required(index).data;
      const auto& thread = data.thread_at(text(host), id);
      return static_cast<size_t>(&thread - data.threads.data());
    });
  }
  dclg_status dclg_index_fragment(const dclg_index* index, size_t i, size_t j,
                                  dclg_fragment_view* out)
  {
    return call([&] {
      auto& v = output(out);
      const auto& data = *required(index).data;
      const auto& row = data.records.at(data.threads.at(i).fragments.at(j));
      v = { view(row.xpath), row.order, row.page, row.virtual_item };
    });
  }
  dclg_status dclg_document_headings(const dclg_document* doc, const dclg_heading_options* options,
                                     dclg_headings** out)
  {
    return result(out, [&] {
      return new dclg_headings{ native::headings(*required(doc).value, select_headings(options)) };
    });
  }
  dclg_status dclg_index_headings(const dclg_index* index, const dclg_heading_options* options,
                                  dclg_headings** out)
  {
    return result(out, [&] {
      return new dclg_headings{ required(index).data->headings(select_headings(options)) };
    });
  }
  dclg_status dclg_headings_count(const dclg_headings* headings, size_t* out)
  {
    return result(out, [&] { return required(headings).data.size(); });
  }
  dclg_status dclg_headings_get(const dclg_headings* headings, size_t i, dclg_heading_view* out)
  {
    return call([&] {
      auto& v = output(out);
      const auto& h = required(headings).data.at(i);
      v = { view(h.xpath),   view(h.parent_xpath),
            view(h.label),   view(h.target),
            view(h.tag),     h.level,
            h.depth,         h.page,
            h.explicit_level };
    });
  }
  void dclg_headings_release(dclg_headings* headings)
  {
    delete headings;
  }
}

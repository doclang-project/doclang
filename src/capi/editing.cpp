#include "node.h"
#include <doclang/dclg_node/dclg_text.h>
#include <doclang/dclg_node/dclg_formula.h>
#include <doclang/dclg_node/dclg_heading.h>
#include <doclang/dclg_node/dclg_footnote.h>
#include <doclang/dclg_node/dclg_field_region.h>
#include <doclang/dclg_node/dclg_field_item.h>
#include <doclang/dclg_node/dclg_picture.h>
#include <doclang/dclg_node/dclg_list.h>
#include <doclang/dclg_node/dclg_table.h>

using namespace doclang::capi;
namespace native = doclang::native;
namespace
{
  template <typename T, typename Handle> T& as(Handle* handle)
  {
    auto* typed = dynamic_cast<T*>(&node(handle));
    if(!typed)
      {
        throw std::invalid_argument("node has the wrong constructor for this operation");
      }
    return *typed;
  }
  const native::dclg_node& child(const dclg_node* parent, const dclg_node* content)
  {
    if(parent == content)
      {
        throw std::invalid_argument("a node cannot contain itself");
      }
    return node(content);
  }
}
extern "C"
{
  dclg_status dclg_node_retain(dclg_node* value)
  {
    return retain(value);
  }
  void dclg_node_release(dclg_node* value)
  {
    release(value);
  }
  dclg_status dclg_node_element(dclg_span name, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_node>(
          native::dclg_node::element(text(name))) };
    });
  }
  dclg_status dclg_node_from_xml(dclg_span fragment, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_node>(
          native::dclg_node::from_xml(text(fragment))) };
    });
  }
  dclg_status dclg_text_create(dclg_span content_text, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_text>(text(content_text)) };
    });
  }
  dclg_status dclg_formula_create(dclg_span content_text, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_formula>(text(content_text)) };
    });
  }
  dclg_status dclg_heading_create(dclg_span content_text, size_t level, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_heading>(text(content_text), level) };
    });
  }
  dclg_status dclg_footnote_create(dclg_span content_text, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_footnote>(text(content_text)) };
    });
  }
  dclg_status dclg_field_region_create(dclg_node** out)
  {
    return result(out,
                  [&] { return new dclg_node{ std::make_unique<native::dclg_field_region>() }; });
  }
  dclg_status dclg_field_item_create(dclg_node** out)
  {
    return result(out,
                  [&] { return new dclg_node{ std::make_unique<native::dclg_field_item>() }; });
  }
  dclg_status dclg_picture_create(dclg_span src, dclg_node** out)
  {
    return result(
        out, [&] { return new dclg_node{ std::make_unique<native::dclg_picture>(text(src)) }; });
  }
  dclg_status dclg_list_create(dclg_span kind, dclg_node** out)
  {
    return result(out,
                  [&] { return new dclg_node{ std::make_unique<native::dclg_list>(text(kind)) }; });
  }
  dclg_status dclg_table_create(size_t rows, size_t columns, dclg_node** out)
  {
    return result(out, [&] {
      if(not rows or not columns or columns == SIZE_MAX or rows > SIZE_MAX / (columns + 1))
        {
          throw std::invalid_argument("invalid table dimensions");
        }
      return new dclg_node{ std::make_unique<native::dclg_table>(rows, columns) };
    });
  }
  dclg_status dclg_node_name(const dclg_node* self, dclg_buffer** out)
  {
    return buffer_result(out, [&] { return node(self).name(); });
  }
  dclg_status dclg_node_to_xml(const dclg_node* self, dclg_buffer** out)
  {
    return buffer_result(out, [&] { return node(self).to_xml(); });
  }
  dclg_status dclg_node_set_attribute(dclg_node* self, dclg_span name, dclg_span value)
  {
    return call([&] { node(self).set_attribute(text(name), text(value)); });
  }
  dclg_status dclg_node_remove_attribute(dclg_node* self, dclg_span name)
  {
    return call([&] { node(self).remove_attribute(text(name)); });
  }
  dclg_status dclg_node_set_text(dclg_node* self, dclg_span text_value)
  {
    return call([&] { node(self).set_text(text(text_value)); });
  }
  dclg_status dclg_node_append_text(dclg_node* self, dclg_span text_value)
  {
    return call([&] { node(self).append_text(text(text_value)); });
  }
  dclg_status dclg_node_append_child(dclg_node* self, const dclg_node* content)
  {
    return call([&] { node(self).append_child(child(self, content)); });
  }
  dclg_status dclg_document_append_child(dclg_document* self, dclg_span xpath,
                                         const dclg_node* content, dclg_buffer** out)
  {
    return buffer_result(
        out, [&] { return (*required(self).value).append_child(text(xpath), node(content)); });
  }
  dclg_status dclg_node_prepend_child(dclg_node* self, const dclg_node* content)
  {
    return call([&] { node(self).prepend_child(child(self, content)); });
  }
  dclg_status dclg_document_prepend_child(dclg_document* self, dclg_span xpath,
                                          const dclg_node* content, dclg_buffer** out)
  {
    return buffer_result(
        out, [&] { return (*required(self).value).prepend_child(text(xpath), node(content)); });
  }
  dclg_status dclg_node_insert_before(dclg_node* self, dclg_span xpath, const dclg_node* content)
  {
    return call([&] { node(self).insert_before(text(xpath), child(self, content)); });
  }
  dclg_status dclg_document_insert_before(dclg_document* self, dclg_span xpath,
                                          const dclg_node* content, dclg_buffer** out)
  {
    return buffer_result(
        out, [&] { return (*required(self).value).insert_before(text(xpath), node(content)); });
  }
  dclg_status dclg_node_insert_after(dclg_node* self, dclg_span xpath, const dclg_node* content)
  {
    return call([&] { node(self).insert_after(text(xpath), child(self, content)); });
  }
  dclg_status dclg_document_insert_after(dclg_document* self, dclg_span xpath,
                                         const dclg_node* content, dclg_buffer** out)
  {
    return buffer_result(
        out, [&] { return (*required(self).value).insert_after(text(xpath), node(content)); });
  }
  dclg_status dclg_document_node_at(const dclg_document* self, dclg_span xpath, dclg_node** out)
  {
    return result(out, [&] {
      return new dclg_node{ std::make_unique<native::dclg_node>(
          required(self).value->node_at(text(xpath))) };
    });
  }
  dclg_status dclg_document_replace(dclg_document* self, dclg_span xpath, const dclg_node* content,
                                    dclg_buffer** out)
  {
    return buffer_result(out,
                         [&] { return required(self).value->replace(text(xpath), node(content)); });
  }
  dclg_status dclg_document_set_heading_level(dclg_document* self, dclg_span xpath, size_t level)
  {
    return call([&] { required(self).value->set_heading_level(text(xpath), level); });
  }
  dclg_status dclg_document_set_description(dclg_document* self, dclg_span xpath,
                                            const dclg_span* description)
  {
    return call([&] {
      required(self).value->set_description(
          text(xpath), description ? std::optional(text(*description)) : std::nullopt);
    });
  }
  dclg_status dclg_document_set_picture_tabular(dclg_document* self, dclg_span xpath,
                                                const dclg_node* table)
  {
    return call([&] {
      required(self).value->set_picture_tabular(text(xpath), table ? &node(table) : nullptr);
    });
  }
  dclg_status dclg_document_set_picture_classification(dclg_document* self, dclg_span xpath,
                                                       dclg_span picture_class,
                                                       const dclg_span* label)
  {
    return call([&] {
      required(self).value->set_picture_classification(
          text(xpath), text(picture_class), label ? std::optional(text(*label)) : std::nullopt);
    });
  }
  dclg_status dclg_document_erase(dclg_document* self, dclg_span xpath)
  {
    return call([&] { (*required(self).value).erase(text(xpath)); });
  }
  dclg_status dclg_picture_set_src(dclg_node* self, dclg_span value)
  {
    return call([&] { as<native::dclg_picture>(self).set_src(text(value)); });
  }
  dclg_status dclg_picture_set_caption(dclg_node* self, dclg_span value)
  {
    return call([&] { as<native::dclg_picture>(self).set_caption(text(value)); });
  }
  dclg_status dclg_picture_set_tabular(dclg_node* self, const dclg_node* table)
  {
    return call([&] { as<native::dclg_picture>(self).set_tabular(child(self, table)); });
  }
  dclg_status dclg_list_item_count(const dclg_node* self, size_t* out)
  {
    return result(out, [&] { return as<const native::dclg_list>(self).item_count(); });
  }
  dclg_status dclg_list_append_item(dclg_node* self, const dclg_node* content)
  {
    return call([&] { as<native::dclg_list>(self).append_item(child(self, content)); });
  }
  dclg_status dclg_list_insert_item(dclg_node* self, size_t index, const dclg_node* content)
  {
    return call([&] { as<native::dclg_list>(self).insert_item(index, child(self, content)); });
  }
  dclg_status dclg_list_append_item_text(dclg_node* self, dclg_span value)
  {
    return call([&] { as<native::dclg_list>(self).append_item_text(text(value)); });
  }
  dclg_status dclg_list_insert_item_text(dclg_node* self, size_t index, dclg_span value)
  {
    return call([&] { as<native::dclg_list>(self).insert_item_text(index, text(value)); });
  }
  dclg_status dclg_list_append_to_item(dclg_node* self, size_t index, const dclg_node* content)
  {
    return call([&] { as<native::dclg_list>(self).append_to_item(index, child(self, content)); });
  }
  dclg_status dclg_list_delete_item(dclg_node* self, size_t index)
  {
    return call([&] { as<native::dclg_list>(self).delete_item(index); });
  }
  dclg_status dclg_table_set_caption(dclg_node* self, dclg_span value)
  {
    return call([&] { as<native::dclg_table>(self).set_caption(text(value)); });
  }
  dclg_status dclg_table_row_count(const dclg_node* self, size_t* out)
  {
    return result(out, [&] { return as<const native::dclg_table>(self).row_count(); });
  }
  dclg_status dclg_table_insert_row(dclg_node* self, size_t index)
  {
    return call([&] { as<native::dclg_table>(self).insert_row(index); });
  }
  dclg_status dclg_table_delete_row(dclg_node* self, size_t index)
  {
    return call([&] { as<native::dclg_table>(self).delete_row(index); });
  }
  dclg_status dclg_table_column_count(const dclg_node* self, size_t* out)
  {
    return result(out, [&] { return as<const native::dclg_table>(self).column_count(); });
  }
  dclg_status dclg_table_insert_column(dclg_node* self, size_t index)
  {
    return call([&] { as<native::dclg_table>(self).insert_column(index); });
  }
  dclg_status dclg_table_delete_column(dclg_node* self, size_t index)
  {
    return call([&] { as<native::dclg_table>(self).delete_column(index); });
  }
  dclg_status dclg_table_append_to_cell(dclg_node* self, size_t row, size_t column,
                                        const dclg_node* content)
  {
    return call(
        [&] { as<native::dclg_table>(self).append_to_cell(row, column, child(self, content)); });
  }
  dclg_status dclg_table_clear_cell(dclg_node* self, size_t row, size_t column)
  {
    return call([&] { as<native::dclg_table>(self).clear_cell(row, column); });
  }
  dclg_status dclg_table_set_cell(dclg_node* self, size_t row, size_t column,
                                  const dclg_node* content)
  {
    return call([&] { as<native::dclg_table>(self).set_cell(row, column, child(self, content)); });
  }
}

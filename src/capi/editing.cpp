#include <doclang/dclx_document.h>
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
struct dclg_head
{
  native::head_values data;
};
struct dclg_changes
{
  native::change_set data;
  bool annotations = false, sidecars = false;
};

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
  dclg_status dclg_document_element_head(const dclg_document* doc, dclg_span xpath, dclg_head** out)
  {
    return result(out,
                  [&] { return new dclg_head{ required(doc).value->element_head(text(xpath)) }; });
  }
  dclg_status dclg_head_get(const dclg_head* head, dclg_head_view* out)
  {
    return call([&] {
      auto& v = output(out);
      auto& data = required(head).data;
      v.label = view(data.label);
      v.has_label = data.has_label;
      v.heading_level = data.heading ? data.level : 0;
      v.has_level = data.has_level;
      v.content_layer = view(data.layer);
      v.has_layer = data.has_layer;
      v.thread_id = data.thread.value_or(0);
      if(data.description)
        {
          v.has_description = 1;
          v.description = view(*data.description);
        }
      if(data.src)
        {
          v.has_source_uri = 1;
          v.source_uri = view(*data.src);
        }
    });
  }
  void dclg_head_release(dclg_head* head)
  {
    delete head;
  }
  dclg_status dclg_document_set_label(dclg_document* doc, dclg_span xpath, const dclg_span* value)
  {
    return call([&] {
      required(doc).value->set_label(text(xpath),
                                     value ? std::optional(text(*value)) : std::nullopt);
    });
  }
  dclg_status dclg_canonical_path(dclg_span xpath, dclg_buffer** out)
  {
    return buffer_result(out, [&] { return native::canonical_path(text(xpath)); });
  }
  dclg_status dclg_document_revision(const dclg_document* doc, size_t* out)
  {
    return result(out, [&] { return required(doc).value->generation(); });
  }
  dclg_status dclg_document_apply_edits(dclg_document* doc, const dclg_edit* edits, size_t count,
                                        const dclg_edit_options* options, dclg_changes** out)
  {
    return result(out, [&] {
      auto& handle = required(doc);
      if((count && !edits) || count > 3000000)
        {
          throw std::invalid_argument("invalid edit array");
        }
      native::edit_options opts;
      if(options)
        {
          if(options->struct_size < sizeof(*options) || options->keep_inverse > 1
             || options->reserialize > 1 || options->check_revision > 1)
            {
              throw std::invalid_argument("invalid edit options");
            }
          if(options->check_revision)
            {
              opts.expected_revision = options->expected_revision;
            }
          opts.keep_inverse = options->keep_inverse;
          opts.reserialize = options->reserialize;
        }
      std::vector<native::property_edit> batch;
      batch.reserve(count);
      for(size_t i = 0; i < count; ++i)
        {
          auto& edit = edits[i];
          auto path = std::string(bytes(edit.xpath));
          batch.push_back(
              { std::move(path), static_cast<native::edit_property>(edit.property),
                edit.value ? std::optional<std::string>(bytes(*edit.value)) : std::nullopt });
        }
      auto owner = std::make_unique<dclg_changes>();
      owner->data = handle.value->apply_edits(batch, opts);
      if(handle.dclx)
        {
          owner->annotations = handle.dclx->annotations_stale();
          owner->sidecars = handle.dclx->sidecars_stale();
        }
      return owner.release();
    });
  }
  dclg_status dclg_changes_info(const dclg_changes* changes, dclg_edit_summary* out)
  {
    return call([&] {
      auto& summary = output(out);
      auto& owner = required(changes);
      auto& data = owner.data;
      summary.revision_before = data.revision_before;
      summary.revision_after = data.revision_after;
      summary.count = data.changes.size();
      summary.has_inverse = data.original.has_value();
      summary.annotations_stale = owner.annotations;
      summary.sidecars_stale = owner.sidecars;
    });
  }
  dclg_status dclg_changes_get(const dclg_changes* changes, size_t index, dclg_change_view* out)
  {
    return call([&] {
      auto& change = output(out);
      auto& data = required(changes).data.changes.at(index);
      change.xpath = view(data.xpath);
      change.property = static_cast<uint32_t>(data.key);
      if(data.before)
        {
          change.had_value = 1;
          change.before = view(*data.before);
        }
      if(data.after)
        {
          change.has_value = 1;
          change.after = view(*data.after);
        }
    });
  }
  dclg_status dclg_document_undo(dclg_document* doc, const dclg_changes* changes)
  {
    return call([&] { required(doc).value->undo(required(changes).data); });
  }
  void dclg_changes_release(dclg_changes* changes)
  {
    delete changes;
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

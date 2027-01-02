#include "check.h"

static int document_setters(void)
{
  const char xml[]
      = "<doclang><heading>Old</heading><picture><src uri=\"p.svg\"/></picture></doclang>";
  const dclg_span h = span("/doclang[1]/heading[1]");
  const dclg_span p = span("/doclang[1]/picture[1]");
  const dclg_span label = span("bar_chart");
  const dclg_span desc = span("Quarterly sales");
  const dclg_span empty = span("");
  dclg_document* doc = NULL;
  dclg_node* table = NULL;
  dclg_buffer* out = NULL;
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, sizeof xml - 1) == DCLG_OK);
  CHECK(dclg_document_set_heading_level(doc, h, 0) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_set_heading_level(doc, h, 3) == DCLG_OK);
  CHECK(dclg_document_set_heading_level(doc, p, 2) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_set_description(doc, p, &desc) == DCLG_OK);
  CHECK(dclg_document_at(doc, span("/doclang[1]/picture[1]/description[1]"), span("text"), &out)
        == DCLG_OK);
  CHECK(dclg_buffer_size(out) == desc.size && !memcmp(dclg_buffer_data(out), desc.data, desc.size));
  dclg_buffer_release(out);
  CHECK(dclg_table_create(1, 1, &table) == DCLG_OK);
  CHECK(dclg_document_set_picture_classification(doc, p, span("chart"), &label) == DCLG_OK);
  CHECK(dclg_document_set_picture_tabular(doc, p, table) == DCLG_OK);
  dclg_node_release(table);
  CHECK(dclg_document_set_picture_classification(doc, p, span("undefined"), NULL)
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_set_picture_tabular(doc, p, NULL) == DCLG_OK);
  CHECK(dclg_document_set_picture_classification(doc, p, span("undefined"), &empty) == DCLG_OK);
  CHECK(dclg_document_set_description(doc, p, NULL) == DCLG_OK);
  dclg_document_release(doc);
  return 0;
}

static int thread_inventory(void)
{
  const char* xml = "<doclang><list><ldiv/><thread thread_id='8'/>Item</list></doclang>";
  dclg_document* doc = NULL;
  dclg_thread_ids* ids = NULL;
  dclg_thread_info* info = NULL;
  dclg_thread_info_view entry;
  dclg_thread_target target;
  dclg_span id;
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, strlen(xml)) == DCLG_OK);
  CHECK(dclg_document_thread_ids(doc, &ids) == DCLG_OK && dclg_thread_ids_size(ids) == 1);
  CHECK(dclg_thread_ids_get(ids, 0, &id) == DCLG_OK);
  CHECK(dclg_document_thread_info(doc, id, &info) == DCLG_OK);
  dclg_thread_ids_release(ids);
  dclg_document_release(doc);
  CHECK(dclg_thread_info_get(info, &entry) == DCLG_OK && entry.member_count == 1);
  CHECK(dclg_thread_info_target(info, 0, 0, &target) == DCLG_OK && target.is_virtual);
  CHECK(dclg_thread_info_target(info, 1, 0, &target) == DCLG_OUT_OF_RANGE && !target.xpath.data);
  CHECK(dclg_thread_info_target(info, 2, 0, &target) == DCLG_INVALID_ARGUMENT);
  dclg_thread_info_release(info);
  return 0;
}
static int section_outline(void)
{
  const char xml[] = "<doclang><heading>A<heading level='4'>B</heading></heading></doclang>";
  dclg_document* doc = NULL;
  dclg_structure* snapshot = NULL;
  dclg_structure_view info;
  dclg_section_link child;
  uint8_t value = 1;
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, sizeof xml - 1) == DCLG_OK);
  CHECK(dclg_document_is_flat(doc, &value) == DCLG_OK && !value);
  CHECK(dclg_document_is_nested(doc, &value) == DCLG_OK && value);
  CHECK(dclg_document_structure(doc, &snapshot) == DCLG_OK);
  dclg_structure_edit *flat = NULL, *nested = NULL;
  CHECK(dclg_document_set_flat(doc, NULL, &flat) == DCLG_OK);
  CHECK(dclg_document_is_flat(doc, &value) == DCLG_OK && value);
  CHECK(dclg_document_set_nested(doc, NULL, &nested) == DCLG_OK);
  CHECK(dclg_document_is_nested(doc, &value) == DCLG_OK && value);
  dclg_structure_edit_release(flat);
  dclg_structure_edit_release(nested);
  dclg_document_release(doc);
  CHECK(dclg_structure_get(snapshot, &info) == DCLG_OK && info.section_count == 2);
  CHECK(info.max_depth == 2 && !info.is_flat && info.is_nested);
  CHECK(dclg_structure_section(snapshot, 1, &child) == DCLG_OK && child.level == 4);
  CHECK(child.has_level && child.depth == 2 && child.parent_xpath.size
        && child.parent_xpath.size == child.explicit_parent_xpath.size);
  CHECK(dclg_structure_section(snapshot, 2, &child) == DCLG_OUT_OF_RANGE && !child.xpath.data);
  dclg_structure_release(snapshot);
  CHECK(dclg_document_structure(NULL, &snapshot) == DCLG_INVALID_ARGUMENT && !snapshot);
  return 0;
}
static int structural_edits(void)
{
  const char* xml = "<doclang version='0.12'><text>A</text><text>B</text></doclang>";
  dclg_thread_target targets[]
      = { { span("/doclang[1]/text[1]"), 0 }, { span("/doclang[1]/text[2]"), 0 } };
  dclg_structure_options opts = { 0 };
  dclg_structure_edit* change = NULL;
  dclg_structure_edit_view info;
  dclg_document* doc = NULL;
  dclg_buffer* value = NULL;
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, strlen(xml)) == DCLG_OK);
  CHECK(dclg_document_connect(doc, targets, 2, NULL, &opts, &change) == DCLG_INVALID_ARGUMENT
        && !change);
  opts.struct_size = sizeof(opts);
  opts.keep_inverse = 1;
  CHECK(dclg_document_connect(doc, NULL, 2, NULL, &opts, &change) == DCLG_INVALID_ARGUMENT
        && !change);
  CHECK(dclg_document_connect(doc, targets, SIZE_MAX, NULL, &opts, &change) == DCLG_INVALID_ARGUMENT
        && !change);
  CHECK(dclg_document_connect(doc, targets, 2, NULL, &opts, &change) == DCLG_OK);
  CHECK(dclg_structure_edit_get(change, &info) == DCLG_OK && info.inserted_count == 2
        && info.has_inverse);
  CHECK(dclg_structure_edit_at(change, DCLG_EDIT_INSERTED, 2, NULL, &value) == DCLG_OUT_OF_RANGE
        && !value);
  CHECK(dclg_document_undo_structure(doc, change) == DCLG_OK);
  dclg_structure_edit *group = NULL, *plain = NULL;
  CHECK(dclg_document_group_range(doc, targets[0].xpath, targets[1].xpath, NULL, &group)
        == DCLG_OK);
  CHECK(dclg_structure_edit_at(group, DCLG_EDIT_GROUP_PATHS, 0, NULL, &value) == DCLG_OK);
  dclg_span path = { dclg_buffer_data(value), dclg_buffer_size(value) };
  CHECK(dclg_document_ungroup(doc, path, 0, NULL, &plain) == DCLG_OK);
  dclg_buffer_release(value);
  dclg_structure_edit_release(plain);
  dclg_structure_edit_release(group);
  dclg_document_release(doc);
  CHECK(dclg_structure_edit_translate(change, targets[0], &value) == DCLG_OK);
  CHECK(dclg_buffer_size(value) == targets[0].xpath.size);
  dclg_buffer_release(value);
  dclg_structure_edit_release(change);
  return 0;
}
int main(void)
{
  CHECK(section_outline() == 0);
  CHECK(structural_edits() == 0);
  CHECK(thread_inventory() == 0);
  CHECK(document_setters() == 0);
  dclg_document* doc = NULL;
  dclg_node* a = NULL;
  dclg_node* holder = NULL;
  dclg_buffer* path = NULL;
  dclg_buffer* xml = NULL;
  dclg_cursor* current = NULL;
  dclg_item* next = NULL;
  size_t count = 99;
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_node_element(span("doclang"), &a) == DCLG_INVALID_ARGUMENT && !a);
  CHECK(dclg_node_from_xml(span("<text>A</text>"), &a) == DCLG_OK);
  CHECK(dclg_node_retain(a) == DCLG_OK);
  dclg_node_release(a);
  CHECK(dclg_list_item_count(a, &count) == DCLG_INVALID_ARGUMENT && count == 0);
  CHECK(dclg_document_append_child(doc, span("/doclang[1]"), a, &path) == DCLG_OK);
  CHECK(dclg_buffer_size(path) == strlen("/doclang[1]/text[1]")
        && !memcmp(dclg_buffer_data(path), "/doclang[1]/text[1]", dclg_buffer_size(path)));
  dclg_buffer_release(path);
  CHECK(dclg_node_append_text(a, span("B")) == DCLG_OK);
  CHECK(dclg_document_at(doc, span("/doclang[1]/text[1]"), span("text"), &xml) == DCLG_OK);
  CHECK(dclg_buffer_size(xml) == 1 && dclg_buffer_data(xml)[0] == 'A');
  dclg_buffer_release(xml);
  const dclg_span first = span("/doclang[1]/text[1]");
  dclg_node* copy = NULL;
  CHECK(dclg_document_node_at(doc, span("/doclang[1]"), &copy) == DCLG_INVALID_ARGUMENT && !copy);
  CHECK(dclg_document_node_at(doc, first, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_node_at(doc, first, &copy) == DCLG_OK);
  CHECK(dclg_node_set_text(copy, span("new")) == DCLG_OK);
  CHECK(dclg_document_replace(doc, first, copy, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_replace(doc, first, NULL, &path) == DCLG_INVALID_ARGUMENT && !path);
  CHECK(dclg_document_replace(doc, span("/doclang[1]/text[2]"), copy, &path) == DCLG_OUT_OF_RANGE
        && !path);
  dclg_report* report = NULL;
  dclg_report_view view = { 0 };
  CHECK(dclg_node_validate_in(copy, doc, DCLG_REPLACE, first, &report) == DCLG_OK);
  CHECK(dclg_report_get(report, &view) == DCLG_OK && view.ok);
  dclg_report_release(report);
  CHECK(dclg_document_at(doc, first, span("text"), &xml) == DCLG_OK);
  CHECK(dclg_buffer_size(xml) == 1 && dclg_buffer_data(xml)[0] == 'A');
  dclg_buffer_release(xml);
  CHECK(dclg_document_replace(doc, first, copy, &path) == DCLG_OK);
  CHECK(dclg_buffer_size(path) == first.size
        && !memcmp(dclg_buffer_data(path), first.data, first.size));
  dclg_buffer_release(path);
  dclg_node_release(copy);
  CHECK(dclg_document_at(doc, first, span("text"), &xml) == DCLG_OK);
  CHECK(dclg_buffer_size(xml) == 3 && !memcmp(dclg_buffer_data(xml), "new", 3));
  dclg_buffer_release(xml);
  CHECK(dclg_document_children(doc, &current) == DCLG_OK);
  CHECK(dclg_document_erase(doc, span("/doclang[1]")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_cursor_next(current, &next) == DCLG_OK && next);
  dclg_item_release(next);
  CHECK(dclg_document_erase(doc, span("/doclang[1]/text[1]")) == DCLG_OK);
  CHECK(dclg_cursor_next(current, &next) == DCLG_STALE_CURSOR && !next);
  dclg_cursor_release(current);
  CHECK(dclg_node_append_child(a, a) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_table_create(1, 2, &holder) == DCLG_OK);
  CHECK(dclg_table_set_cell(holder, 0, 1, a) == DCLG_OK);
  CHECK(dclg_table_set_cell(holder, 1, 0, a) == DCLG_OUT_OF_RANGE);
  CHECK(dclg_table_clear_cell(holder, 0, 1) == DCLG_OK);
  CHECK(dclg_node_to_xml(NULL, &xml) == DCLG_INVALID_ARGUMENT && !xml);
  dclg_node_release(holder);
  dclg_node_release(a);
  dclg_document_release(doc);
  return 0;
}

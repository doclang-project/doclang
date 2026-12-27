#include "check.h"

int main(void)
{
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

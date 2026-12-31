#include "check.h"

int main(void)
{
  dclg_document* doc = NULL;
  dclg_cursor* cursor = NULL;
  dclg_item* first = NULL;
  dclg_item* next = NULL;
  dclg_item_view item;
  dclg_nodes* nodes = NULL;
  dclg_node_view row;
  uint32_t id = 0;
  const char* name = NULL;
  dclg_version v;
  uint8_t present = 0;
  dclg_buffer* formatted = NULL;
  CHECK(dclg_version_parse(span("0.10"), &v) == DCLG_OK && v.minor == 10);
  CHECK(dclg_version_format(v, &formatted) == DCLG_OK);
  CHECK(dclg_buffer_size(formatted) == 4 && !memcmp(dclg_buffer_data(formatted), "0.10", 4));
  dclg_buffer_release(formatted);
  CHECK(dclg_vocabulary_lookup(DCLG_ATTRIBUTE, span("class"), &id) == DCLG_OK
        && id == DCLG_ATTRIBUTE_CLASS);
  CHECK(dclg_vocabulary_name(DCLG_ATTRIBUTE, id, &name) == DCLG_OK && !strcmp(name, "class"));
  CHECK(dclg_vocabulary_name(DCLG_ATTRIBUTE, UINT32_MAX, &name) == DCLG_INVALID_ARGUMENT
        && name == NULL);
  CHECK(dclg_vocabulary_lookup(DCLG_ELEMENT, span("redaction"), &id) == DCLG_OK
        && id == DCLG_ELEMENT_REDACTION);
  CHECK(dclg_vocabulary_lookup(DCLG_ELEMENT, span("surface"), &id) == DCLG_OK
        && id == DCLG_ELEMENT_SURFACE);
  CHECK(dclg_vocabulary_lookup(DCLG_ELEMENT, span("unknown"), &id) == DCLG_OK && id == 0);
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_version(doc, &v, &present) == DCLG_OK && present && v.minor == 12);
  const char* xml = "<doclang><text>A</text><text>B</text></doclang>";
  CHECK(dclg_document_read_xml(doc, xml, strlen(xml)) == DCLG_OK);
  CHECK(dclg_document_nodes(doc, NULL, 0, 1, &nodes) == DCLG_INVALID_ARGUMENT && !nodes);
  CHECK(dclg_document_nodes(doc, NULL, 3, 1, &nodes) == DCLG_OK);
  CHECK(dclg_document_children(doc, &cursor) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_cursor_next(cursor, &first) == DCLG_OK && first);
  CHECK(dclg_cursor_next(cursor, &next) == DCLG_OK && next);
  dclg_item_release(next);
  CHECK(dclg_cursor_next(cursor, &next) == DCLG_OK && !next);
  dclg_cursor_release(cursor);
  CHECK(dclg_item_get(first, &item) == DCLG_OK && !item.has_xpath);
  CHECK(item.text.size == 1 && *item.text.data == 'A');
  dclg_item_release(first);
  CHECK(dclg_nodes_size(nodes) == 3);
  CHECK(dclg_nodes_get(nodes, 2, &row) == DCLG_OK && *row.text.data == 'B');
  CHECK(dclg_nodes_get(nodes, 3, &row) == DCLG_OUT_OF_RANGE && !row.text.data);
  dclg_nodes_release(nodes);
  return 0;
}

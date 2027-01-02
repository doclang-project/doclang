#include "check.h"

int main(void)
{
  const char* path = DOCLANG_SOURCE_DIR "/tests/conformance/annotations.dclx";
  dclx_document* doc = NULL;
  dclg_overview info;
  dclg_instances* rows = NULL;
  dclg_instance_filter filter = { 0 };
  dclg_instance_view row;
  dclg_table_position pos;
  uint64_t hash = 0;
  CHECK(dclg_hash(span("FeSe"), &hash) == DCLG_OK && hash == UINT64_C(389609625538333940));
  CHECK(dclg_hash(span(""), NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(path), NULL) == DCLG_OK);
  CHECK(dclx_document_overview(doc, &info) == DCLG_OK && info.valid && info.has_annotations);
  CHECK(info.properties == 2 && info.entities == 1 && info.instances == 1 && info.relations == 1);
  CHECK(dclx_document_table_coordinates(doc, span("/doclang[1]/table[1]/text()[2]"), &pos)
        == DCLG_OK);
  CHECK(pos.present && pos.row == 0 && pos.column == 1);
  CHECK(dclx_document_table_coordinates(doc, span("/doclang[1]/text[1]"), &pos) == DCLG_OK
        && !pos.present);
  CHECK(dclx_document_query_instances(doc, &filter, &rows) == DCLG_INVALID_ARGUMENT && !rows);
  CHECK(dclg_instance_filter_init(sizeof(filter) - 1, &filter) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_instance_filter_init(sizeof(filter), &filter) == DCLG_OK);
  CHECK(filter.struct_size == sizeof(filter));
  filter.name.size = 1;
  CHECK(dclx_document_query_instances(doc, &filter, &rows) == DCLG_INVALID_ARGUMENT && !rows);
  filter.name = span("missing");
  CHECK(dclx_document_query_instances(doc, &filter, &rows) == DCLG_OK
        && dclg_instances_size(rows) == 0);
  CHECK(dclg_instances_get(rows, 0, &row) == DCLG_OUT_OF_RANGE && !row.name.data);
  dclg_instances_release(rows);
  filter.name = span(NULL);
  /* A newer caller may supply additional fields after the known prefix. */
  struct extended_filter
  {
    dclg_instance_filter base;
    uint64_t reserved;
  } extended;
  CHECK(dclg_instance_filter_init(sizeof(extended), &extended.base) == DCLG_OK);
  extended.base.struct_size = sizeof(extended);
  extended.base.entity_hash = hash;
  CHECK(dclx_document_query_instances(doc, &extended.base, &rows) == DCLG_OK
        && dclg_instances_size(rows) == 1);
  /* A borrowed query row can be copied back safely, even into the same document. */
  CHECK(dclg_instances_get(rows, 0, &row) == DCLG_OK);
  CHECK(dclx_document_set_instances(doc, &row, 1) == DCLG_OK);
  CHECK(dclx_document_append_instance(doc, &row) == DCLG_OK);
  row.original = span("changed");
  CHECK(dclx_document_update_instance(doc, 1, &row) == DCLG_OK);
  CHECK(dclx_document_delete_instance(doc, 0) == DCLG_OK);
  CHECK(dclx_document_delete_instance(doc, 1) == DCLG_OUT_OF_RANGE);
  CHECK(dclx_document_update_instance(doc, SIZE_MAX, &row) == DCLG_OUT_OF_RANGE);
  CHECK(dclx_document_set_instances(doc, NULL, 1) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_append_instance(doc, NULL) == DCLG_INVALID_ARGUMENT);
  dclg_instance_view batch[2] = { row, row };
  batch[1].xpath = span("text[1]");
  CHECK(dclx_document_set_instances(doc, batch, 2) == DCLG_INVALID_ARGUMENT);
  batch[1].xpath = row.xpath;
  batch[1].name.data = NULL;
  CHECK(dclx_document_set_instances(doc, batch, 2) == DCLG_INVALID_ARGUMENT);
  batch[1].name = span("\xff");
  CHECK(dclx_document_set_instances(doc, batch, 2) == DCLG_INVALID_ARGUMENT);
  dclg_instances* current = NULL;
  CHECK(dclx_document_query_instances(doc, NULL, &current) == DCLG_OK);
  CHECK(dclg_instances_size(current) == 1);
  CHECK(dclg_instances_get(current, 0, &row) == DCLG_OK);
  CHECK(row.original.size == 7 && !memcmp(row.original.data, "changed", 7));
  dclg_instances_release(current);
  CHECK(dclx_document_set_instances(doc, NULL, 0) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_buffer_size(info.source_path) == strlen(path));
  dclg_buffer_release(info.source_path);
  CHECK(dclg_instances_get(rows, 0, &row) == DCLG_OK);
  CHECK(row.ihash == UINT64_MAX && row.ehash == hash && row.subtype.size == 0);
  CHECK(row.name.size == 4 && !memcmp(row.name.data, "FeSe", 4));
  dclg_instances_release(rows);
  return 0;
}

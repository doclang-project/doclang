#include "check.h"
static int edit_archive(void)
{
  dclx_document* archive = NULL;
  dclg_structure_edit* report = NULL;
  dclg_structure_options opts = { 0 };
  dclg_thread_target member = { span("/doclang[1]/heading[1]"), 0 };
  dclg_buffer* saved = NULL;
  uint8_t created = 0;
  const char* xml = "<doclang version='0.12'><heading>A</heading></doclang>";
  opts.struct_size = sizeof(opts);
  opts.keep_inverse = 1;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &archive)
        == DCLG_OK);
  CHECK(dclg_document_read_xml(archive, xml, strlen(xml)) == DCLG_OK);
  CHECK(dclx_document_create_toc(archive, 0, &created) == DCLG_OK && created);
  CHECK(dclg_document_set_thread_id(archive, member, span("8"), &opts, &report) == DCLG_OK);
  CHECK(dclx_document_write_bytes(archive, 0, &saved) == DCLG_OK);
  dclg_buffer_release(saved);
  CHECK(dclg_document_undo_structure(archive, report) == DCLG_OK);
  dclg_structure_edit_release(report);
  dclg_document_release(archive);
  return 0;
}
int main(void)
{
  CHECK(edit_archive() == 0);
  dclx_document* dclx = NULL;
  dclg_document* document = NULL;
  dclg_buffer *source = NULL, *mime = NULL, *archive = NULL, *part = NULL;
  dclg_strings* paths = NULL;
  dclg_span name;
  dclg_span data = { "A\0B", 3 };
  uint8_t flag = 0;
  dclg_archive_limits limits;
  dclx_document_report* report = NULL;
  dclx_document_issue issue;
  CHECK(dclg_archive_limits_init(sizeof(limits), &limits) == DCLG_OK && limits.max_entries > 0);
  CHECK(dclg_archive_limits_init(1, &limits) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_empty(&document) == DCLG_OK);
  CHECK(dclx_document_has_archive(document, &flag) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_create_toc(document, 0, &flag) == DCLG_INVALID_ARGUMENT && !flag);
  dclg_document_release(document);
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &dclx)
        == DCLG_OK);
  CHECK(dclx_document_get_source(dclx, &source, &mime) == DCLG_OK && !source && !mime);
  CHECK(dclx_document_set_source(dclx, data, span("application/pdf")) == DCLG_OK);
  CHECK(dclx_document_set_source(dclx, data, span("broken")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_get_source(dclx, &source, &source) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_get_source(dclx, &source, &mime) == DCLG_OK && source && mime);
  flag = 1;
  CHECK(dclx_document_create_toc(dclx, 0, &flag) == DCLG_INVALID_XML && !flag);
  CHECK(dclx_document_create_toc(dclx, 0, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_create_toc(dclx, UINT32_MAX, &flag) == DCLG_INVALID_ARGUMENT && !flag);
  dclg_span xml = span("<doclang><text>Body</text></doclang>");
  CHECK(dclg_document_read_xml(dclx, xml.data, xml.size) == DCLG_OK);
  CHECK(dclx_document_create_toc(dclx, 0, &flag) == DCLG_OK && flag);
  CHECK(dclx_document_create_toc(dclx, DCLG_TOC_WITH_TABLES, &flag) == DCLG_OK && !flag);
  CHECK(dclx_document_create_toc(dclx, DCLG_TOC_FORCE, &flag) == DCLG_OK && flag);
  CHECK(dclx_document_has_source(dclx, &flag) == DCLG_OK && flag);
  CHECK(dclx_document_set_part(dclx, span("assets/note.txt"), span("OK"), span("text/plain"))
        == DCLG_OK);
  CHECK(dclx_document_set_part(dclx, span("source.pdf"), data, span("application/pdf"))
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_set_part(dclx, span("document.xml"), data, span("application/xml"))
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_remove_part(dclx, span("../leak")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_write_bytes(dclx, UINT32_MAX, &archive) == DCLG_INVALID_ARGUMENT && !archive);
  CHECK(dclx_document_write_bytes(dclx, 0, &archive) == DCLG_OK);
  dclg_span zip = { dclg_buffer_data(archive), dclg_buffer_size(archive) };
  CHECK(dclx_document_read_bytes(dclx, zip, NULL) == DCLG_OK);
  dclg_buffer_release(archive);
  CHECK(dclx_document_get_role(dclx, DCLG_TABLE_OF_CONTENTS, &document) == DCLG_OK && document);
  dclg_document_release(document);
  CHECK(dclx_document_archive_paths(dclx, &paths) == DCLG_OK);
  CHECK(dclx_document_part(dclx, span("assets/note.txt"), &part) == DCLG_OK && part);
  CHECK(dclx_document_validate(dclx, &report) == DCLG_OK);
  dclg_document_release(dclx);
  CHECK(dclx_document_report_size(report) == 0);
  CHECK(dclx_document_report_get(report, 0, &issue) == DCLG_OUT_OF_RANGE);
  CHECK(dclg_buffer_size(source) == 3 && !memcmp(dclg_buffer_data(source), data.data, 3));
  CHECK(dclg_buffer_size(mime) == 15 && !memcmp(dclg_buffer_data(mime), "application/pdf", 15));
  CHECK(dclg_buffer_size(part) == 2 && !memcmp(dclg_buffer_data(part), "OK", 2));
  CHECK(dclg_strings_size(paths) > 0 && dclg_strings_get(paths, 0, &name) == DCLG_OK && name.size);
  CHECK(dclg_strings_get(paths, dclg_strings_size(paths), &name) == DCLG_OUT_OF_RANGE
        && !name.data);
  dclg_strings_release(paths);
  dclx_document_report_release(report);
  dclg_buffer_release(source);
  dclg_buffer_release(mime);
  dclg_buffer_release(part);
  return 0;
}

#include "check.h"
int main(void)
{
  dclx_document* pkg = NULL;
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
  dclg_document_release(document);
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &pkg)
        == DCLG_OK);
  CHECK(dclx_document_get_source(pkg, &source, &mime) == DCLG_OK && !source && !mime);
  CHECK(dclx_document_set_source(pkg, data, span("application/pdf")) == DCLG_OK);
  CHECK(dclx_document_set_source(pkg, data, span("broken")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_get_source(pkg, &source, &source) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_get_source(pkg, &source, &mime) == DCLG_OK && source && mime);
  dclg_span xml = span("<doclang><text>Body</text></doclang>");
  CHECK(dclg_document_read_xml(pkg, xml.data, xml.size) == DCLG_OK);
  CHECK(dclx_document_has_source(pkg, &flag) == DCLG_OK && flag);
  CHECK(dclx_document_set_part(pkg, span("assets/note.txt"), span("OK"), span("text/plain"))
        == DCLG_OK);
  CHECK(dclx_document_set_part(pkg, span("source/document"), data, span("application/pdf"))
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_set_part(pkg, span("document.xml"), data, span("application/xml"))
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_remove_part(pkg, span("../leak")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclx_document_write_bytes(pkg, UINT32_MAX, &archive) == DCLG_INVALID_ARGUMENT && !archive);
  CHECK(dclx_document_write_bytes(pkg, 0, &archive) == DCLG_OK);
  dclg_span zip = { dclg_buffer_data(archive), dclg_buffer_size(archive) };
  CHECK(dclx_document_read_bytes(pkg, zip, NULL) == DCLG_OK);
  dclg_buffer_release(archive);
  CHECK(dclx_document_archive_paths(pkg, &paths) == DCLG_OK);
  CHECK(dclx_document_part(pkg, span("assets/note.txt"), &part) == DCLG_OK && part);
  CHECK(dclx_document_validate(pkg, &report) == DCLG_OK);
  dclg_document_release(pkg);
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

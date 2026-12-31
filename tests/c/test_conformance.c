#include "check.h"
#include <stdlib.h>
#define HEADING "/doclang[1]/heading[1]"
#define FIXTURE DOCLANG_SOURCE_DIR "/tests/conformance/"

static char* decode(char* p)
{
  char* start = p;
  char* out = p;
  while(*p)
    {
      if(*p == '\\' && p[1])
        {
          ++p;
          *out++ = *p == 'n' ? '\n' : *p == 'r' ? '\r' : '\t';
          ++p;
        }
      else
        {
          *out++ = *p++;
        }
    }
  *out = 0;
  return start;
}
static int compare(dclg_document* doc, const char* expected)
{
  dclg_buffer* buf = NULL;
  CHECK(dclg_document_at(doc, span(HEADING), span("text"), &buf) == DCLG_OK);
  CHECK(strlen(expected) == dclg_buffer_size(buf)
        && !memcmp(expected, dclg_buffer_data(buf), strlen(expected)));
  dclg_buffer_release(buf);
  return 0;
}
static int editing(dclg_document* doc, const char* xml, const char* expected)
{
  dclg_span path = span("/d:doclang/d:heading[1]"), level = span("2"), label = span("test");
  dclg_edit batch[]
      = { { path, DCLG_EDIT_LEVEL, &level }, { span(HEADING), DCLG_EDIT_LABEL, &label } };
  dclg_edit_options options = { sizeof(options), 0, 1, 1, 0 };
  size_t revision;
  dclg_head* head = NULL;
  dclg_head_view view;
  dclg_changes* report = NULL;
  dclg_changes* other = NULL;
  dclg_edit_summary summary;
  dclg_change_view change;
  dclg_buffer* bytes = NULL;
  CHECK(dclg_canonical_path(path, &bytes) == DCLG_OK && dclg_buffer_size(bytes) == strlen(HEADING)
        && !memcmp(dclg_buffer_data(bytes), HEADING, strlen(HEADING)));
  dclg_buffer_release(bytes);
  CHECK(dclg_document_revision(doc, &options.expected_revision) == DCLG_OK);
  CHECK(dclg_document_element_head(doc, path, &head) == DCLG_OK);
  CHECK(dclg_document_apply_edits(doc, batch, 2, &options, &report) == DCLG_OK);
  CHECK(dclg_changes_info(report, &summary) == DCLG_OK && summary.has_inverse && summary.count == 2
        && summary.revision_before == options.expected_revision
        && summary.revision_after == summary.revision_before + 1);
  CHECK(dclg_document_apply_edits(doc, batch, 2, &options, &other) == DCLG_INVALID_ARGUMENT
        && !other);
  CHECK(dclg_document_apply_edits(doc, batch, 2, NULL, &other) == DCLG_OK);
  CHECK(dclg_changes_info(other, &summary) == DCLG_OK && !summary.count && !summary.has_inverse);
  dclg_changes_release(other);
  CHECK(dclg_head_get(head, &view) == DCLG_OK && !view.has_label && view.heading_level == 1
        && !view.has_level);
  dclg_head_release(head);
  CHECK(dclg_document_element_head(doc, path, &head) == DCLG_OK);
  CHECK(dclg_head_get(head, &view) == DCLG_OK && view.has_label && view.heading_level == 2
        && view.has_level);
  dclg_head_release(head);
  CHECK(!compare(doc, expected));
  CHECK(dclg_document_undo(doc, report) == DCLG_OK);
  CHECK(dclg_document_undo(doc, report) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_xml(doc, &bytes) == DCLG_OK && dclg_buffer_size(bytes) == strlen(xml)
        && !memcmp(dclg_buffer_data(bytes), xml, strlen(xml)));
  dclg_buffer_release(bytes);
  CHECK(dclg_changes_get(report, 1, &change) == DCLG_OK && change.property == DCLG_EDIT_LABEL
        && !change.had_value && change.has_value && change.after.size == 4);
  CHECK(dclg_changes_get(report, 2, &change) == DCLG_OUT_OF_RANGE);
  dclg_changes_release(report);
  batch[1].property = DCLG_EDIT_LEVEL;
  CHECK(dclg_document_apply_edits(doc, batch, 2, NULL, &report) == DCLG_INVALID_ARGUMENT
        && !report);
  CHECK(dclg_document_apply_edits(doc, NULL, 1, NULL, &report) == DCLG_INVALID_ARGUMENT && !report);
  CHECK(dclg_document_revision(doc, &revision) == DCLG_OK
        && revision == options.expected_revision + 2);
  CHECK(dclg_document_set_label(doc, path, &label) == DCLG_OK && !compare(doc, expected));
  CHECK(dclg_document_set_label(doc, path, NULL) == DCLG_OK && !compare(doc, expected));
  return 0;
}
static int reading(const char* xml, const char* expected)
{
  dclx_document* doc = NULL;
  dclg_document* toc = NULL;
  uint8_t made = 0;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, strlen(xml)) == DCLG_OK);
  CHECK(!compare(doc, expected));
  CHECK(!editing(doc, xml, expected));
  CHECK(dclg_document_set_heading_level(doc, span(HEADING), 3) == DCLG_OK);
  CHECK(dclx_document_create_toc(doc, 0, &made) == DCLG_OK && made);
  for(int i = 0; i < 2; ++i)
    {
      dclg_buffer* zip = NULL;
      CHECK(dclx_document_write_bytes(doc, 0, &zip) == DCLG_OK);
      dclg_span data = { dclg_buffer_data(zip), dclg_buffer_size(zip) };
      CHECK(dclx_document_read_bytes(doc, data, NULL) == DCLG_OK);
      dclg_buffer_release(zip);
      CHECK(!compare(doc, expected));
    }
  CHECK(dclx_document_get_role(doc, DCLG_TABLE_OF_CONTENTS, &toc) == DCLG_OK && toc);
  dclg_document_release(doc);
  CHECK(!compare(toc, expected));
  dclg_document_release(toc);
  return 0;
}
static int matrix(int language)
{
  FILE* f = fopen(language ? FIXTURE "language.tsv" : FIXTURE "readings.tsv", "rb");
  char row[4096], xml[8192];
  int count = 0;
  CHECK(f && fgets(row, sizeof(row), f));
  while(fgets(row, sizeof(row), f))
    {
      CHECK(strchr(row, '\n'));
      char* key = strtok(row, "\t");
      char* a = strtok(NULL, "\t");
      char* b = strtok(NULL, "\t\r\n");
      CHECK(key && a && b);
      if(language)
        {
          for(int i = 0; i < 2; i++)
            {
              dclg_report* report = NULL;
              dclg_report_view info;
              dclg_validation_info context;
              snprintf(xml, sizeof(xml), "<doclang version=\"0.12\">%s</doclang>", i ? b : a);
              CHECK(dclg_validate_xml(span(xml), 0, &report) == DCLG_OK);
              CHECK(dclg_report_info(report, &context) == DCLG_OK && context.complete);
              CHECK(dclg_report_get(report, &info) == DCLG_OK && info.ok == !i);
              dclg_report_release(report);
            }
        }
      else
        {
          snprintf(xml, sizeof(xml), "<doclang><heading>%s</heading></doclang>", decode(a));
          CHECK(!reading(xml, decode(b)));
        }
      ++count;
    }
  CHECK(!ferror(f) && !fclose(f) && count == (language ? 69 : 14));
  return 0;
}
static int original(void)
{
  dclx_document* doc = NULL;
  dclx_part_info* info = NULL;
  dclx_part_view v;
  dclg_span name = span("test.mp3");
  dclg_buffer* src = NULL;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(FIXTURE "original.dclx"), NULL) == DCLG_OK);
  dclx_update_options opts = { sizeof(opts), 0, 1 };
  CHECK(dclx_document_write_updated_bytes(doc, &opts, &src) == DCLG_OK && src);
  CHECK(dclx_document_read_bytes(doc, (dclg_span){ dclg_buffer_data(src), dclg_buffer_size(src) },
                                 NULL)
        == DCLG_OK);
  dclg_buffer_release(src);
  opts.struct_size = 0;
  CHECK(dclx_document_write_updated_bytes(doc, &opts, &src) == DCLG_INVALID_ARGUMENT && !src);
  CHECK(dclx_document_write_updated_bytes(NULL, NULL, &src) == DCLG_INVALID_ARGUMENT && !src);
  CHECK(dclx_document_source_info(doc, &info) == DCLG_OK && info);
  CHECK(dclx_document_resolve_src(doc, span("assets/paper%201.pdf#p1"), &src) == DCLG_OK && src);
  CHECK(dclg_buffer_size(src) == 18 && !memcmp(dclg_buffer_data(src), "assets/paper 1.pdf", 18));
  dclg_buffer_release(src);
  CHECK(dclx_document_clear_source(doc) == DCLG_OK);
  dclx_document_report* findings = NULL;
  dclx_document_issue warning;
  CHECK(dclx_document_validate(doc, &findings) == DCLG_OK);
  CHECK(dclx_document_report_size(findings) == 0
        && dclx_document_report_warning_count(findings) == 2);
  CHECK(dclx_document_report_warning(findings, 0, &warning) == DCLG_OK && warning.path.size);
  dclx_document_report_release(findings);
  CHECK(dclx_document_bind_source(doc, span("assets/paper 1.pdf"), &name) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclx_part_info_get(info, &v) == DCLG_OK && v.has_name && v.has_metadata && v.stored);
  CHECK(v.size == 15 && v.compression_method == 8 && v.part_path.size == 18
        && !memcmp(v.part_path.data, "assets/paper 1.pdf", 18));
  CHECK(v.name.size == 12 && !memcmp(v.name.data, "\xc3\x89tude 1.pdf", 12));
  CHECK(v.mimetype.size == 15 && !memcmp(v.mimetype.data, "application/pdf", 15));
  dclx_part_info_release(info);
  return 0;
}
int main(void)
{
  dclg_version version = { 0, 9 };
  dclg_document* doc = NULL;
  dclg_report* report = NULL;
  dclg_validation_info info;
  dclg_issue issue;
  uint8_t present = 1;
  CHECK(dclg_document_empty_version(version, &doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, "<doclang/>", 10) == DCLG_OK);
  CHECK(dclg_document_version(doc, &version, &present) == DCLG_OK && !present);
  dclg_validation_options options = { sizeof(options), 0, { "0.11", 4 }, 0 };
  CHECK(dclg_document_validate_with(doc, &options, &report) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_report_info(report, &info) == DCLG_OK && info.loaded && info.complete
        && !info.has_declaration && info.issue_count == 1);
  CHECK(dclg_report_issue(report, 0, &issue) == DCLG_OK && issue.code.size == 15);
  dclg_report_release(report);
  options.struct_size = 0;
  CHECK(dclg_validate_xml_with(span("<doclang/>"), &options, &report) == DCLG_INVALID_ARGUMENT
        && !report);
  CHECK(!original());
  CHECK(!matrix(0));
  CHECK(!matrix(1));
  return 0;
}

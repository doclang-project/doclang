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
static int same(dclg_span data, const char* text)
{
  return data.size == strlen(text) && (!data.size || !memcmp(data.data, text, data.size));
}
static int semantic(dclg_document* doc, const char* expected, const char* owners)
{
  dclg_index* index = NULL;
  dclg_index_summary summary;
  dclg_element* element = NULL;
  dclg_element_view row;
  dclg_headings* headings = NULL;
  dclg_heading_view heading;
  uint8_t match = 0;
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  CHECK(dclg_index_info(index, &summary) == DCLG_OK && summary.complete && summary.count >= 2);
  CHECK(dclg_index_at(index, span(HEADING), 0, &element) == DCLG_OK);
  CHECK(dclg_element_get(element, &row) == DCLG_OK && same(row.text, expected) && row.has_bytes);
  CHECK(dclg_index_span_matches(index, row.xpath, 0, 0, row.length, span(expected), &match)
            == DCLG_OK
        && match);
  CHECK(dclg_index_headings(index, NULL, &headings) == DCLG_OK);
  CHECK(dclg_headings_get(headings, 0, &heading) == DCLG_OK && same(heading.label, expected));
  dclg_headings_release(headings);
  char actual[1024] = { 0 };
  size_t offset = 0;
  for(size_t i = 0; i < row.run_count; ++i)
    {
      dclg_text_run run;
      dclg_element* owner = NULL;
      dclg_element_view source;
      CHECK(dclg_element_run(element, i, &run) == DCLG_OK);
      CHECK(dclg_index_at(index, run.xpath, 0, &owner) == DCLG_OK);
      CHECK(dclg_element_get(owner, &source) == DCLG_OK);
      dclg_span name = same(run.xpath, HEADING) ? span("self") : source.tag;
      int n = snprintf(actual + offset, sizeof(actual) - offset, "%s%.*s:%zu-%zu", i ? "," : "",
                       (int)name.size, (const char*)name.data, run.start, run.end);
      CHECK(n > 0 && (size_t)n < sizeof(actual) - offset);
      offset += (size_t)n;
      dclg_element_release(owner);
    }
  CHECK(!strcmp(actual, owners));
  dclg_index_release(index);
  CHECK(same(row.text, expected));
  dclg_element_release(element);
  return 0;
}
static int compare(dclg_document* doc, const char* expected, const char* owners)
{
  dclg_buffer* buf = NULL;
  CHECK(dclg_document_at(doc, span(HEADING), span("text"), &buf) == DCLG_OK);
  if(owners)
    {
      CHECK(!semantic(doc, expected, owners));
    }
  CHECK(strlen(expected) == dclg_buffer_size(buf)
        && !memcmp(expected, dclg_buffer_data(buf), strlen(expected)));
  dclg_buffer_release(buf);
  return 0;
}
static int editing(dclg_document* doc, const char* xml, const char* expected, const char* owners)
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
  CHECK(!compare(doc, expected, owners));
  CHECK(dclg_document_undo(doc, report) == DCLG_OK);
  CHECK(!compare(doc, expected, owners));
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
  CHECK(dclg_document_set_label(doc, path, &label) == DCLG_OK && !compare(doc, expected, owners));
  CHECK(dclg_document_set_label(doc, path, NULL) == DCLG_OK && !compare(doc, expected, owners));
  return 0;
}
static int reading(const char* xml, const char* expected, const char* owners)
{
  dclx_document* doc = NULL;
  dclg_document* toc = NULL;
  uint8_t made = 0;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, strlen(xml)) == DCLG_OK);
  CHECK(!compare(doc, expected, owners));
  dclg_elements *live = NULL, *snapshot = NULL;
  dclg_element* value = NULL;
  dclg_index* index = NULL;
  dclg_element_status state;
  dclg_element_filter filter = { 0 };
  filter.struct_size = sizeof(filter);
  filter.limit = 1;
  filter.has_limit = 1;
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  CHECK(dclg_index_elements(index, &filter, &snapshot) == DCLG_OK);
  dclg_index_release(index);
  CHECK(dclg_document_elements(doc, NULL, &live) == DCLG_OK);
  CHECK(!editing(doc, xml, expected, owners));
  CHECK(dclg_elements_next(live, &value) == DCLG_STALE_CURSOR && !value);
  dclg_elements_release(live);
  CHECK(dclg_document_set_heading_level(doc, span(HEADING), 3) == DCLG_OK);
  CHECK(dclx_document_create_toc(doc, 0, &made) == DCLG_OK && made);
  for(int i = 0; i < 2; ++i)
    {
      dclg_buffer* zip = NULL;
      CHECK(dclx_document_write_bytes(doc, 0, &zip) == DCLG_OK);
      dclg_span data = { dclg_buffer_data(zip), dclg_buffer_size(zip) };
      CHECK(dclx_document_read_bytes(doc, data, NULL) == DCLG_OK);
      dclg_buffer_release(zip);
      CHECK(!compare(doc, expected, owners));
    }
  CHECK(dclx_document_get_role(doc, DCLG_TABLE_OF_CONTENTS, &toc) == DCLG_OK && toc);
  dclg_document_release(doc);
  CHECK(dclg_elements_next(snapshot, &value) == DCLG_OK && value);
  dclg_element_release(value);
  CHECK(dclg_elements_next(snapshot, &value) == DCLG_OK && !value);
  CHECK(dclg_elements_info(snapshot, &state) == DCLG_OK && state.traversal_truncated
        && state.next_start == 1);
  CHECK(dclg_elements_resume(snapshot, 1) == DCLG_OK);
  CHECK(dclg_elements_next(snapshot, &value) == DCLG_OK && value);
  dclg_elements_release(snapshot);
  dclg_element_view heading;
  CHECK(dclg_element_get(value, &heading) == DCLG_OK && same(heading.text, expected));
  dclg_element_release(value);
  CHECK(!compare(toc, expected, NULL));
  dclg_document_release(toc);
  return 0;
}
static int virtual_reading(const char* host, const char* body, const char* first,
                           const char* second)
{
  dclg_document* doc = NULL;
  dclg_buffer* result = NULL;
  char xml[8192], path[256], expected[4096];
  const int chart = !strcmp(host, "tabular");
  int n = snprintf(xml, sizeof(xml), "<doclang>%s<%s>%s</%s>%s</doclang>",
                   chart ? "<picture class=\"chart\">" : "", host, body, host,
                   chart ? "</picture>" : "");
  CHECK(n > 0 && (size_t)n < sizeof(xml));
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_read_xml(doc, xml, (size_t)n) == DCLG_OK);
  n = snprintf(path, sizeof(path), "/doclang[1]%s/%s[1]", chart ? "/picture[1]" : "", host);
  CHECK(n > 0 && (size_t)n < sizeof(path));
  CHECK(dclg_document_at(doc, span(path), span("text"), &result) == DCLG_OK);
  dclg_document_release(doc);
  n = snprintf(expected, sizeof(expected), "%s\n%s", first, second);
  CHECK(n > 0 && (size_t)n < sizeof(expected));
  const dclg_span text = { dclg_buffer_data(result), dclg_buffer_size(result) };
  CHECK(same(text, expected));
  dclg_buffer_release(result);
  return 0;
}

enum matrix_kind
{
  language_pair,
  assertion_pair,
  reading_case,
  virtual_case
};
static int matrix(const char* path, enum matrix_kind kind, int expected_rows)
{
  FILE* f = fopen(path, "rb");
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
      if(kind == language_pair || kind == assertion_pair)
        {
          for(int i = 0; i < 2; i++)
            {
              dclg_report* report = NULL;
              dclg_report_view info;
              dclg_validation_info context;
              snprintf(xml, sizeof(xml), "<doclang version=\"0.12\">%s</doclang>", i ? b : a);
              CHECK(dclg_validate_xml(span(xml), kind == assertion_pair ? DCLG_SCHEMATRON_ONLY : 0,
                                      &report)
                    == DCLG_OK);
              CHECK(dclg_report_get(report, &info) == DCLG_OK);
              if(kind == assertion_pair)
                {
                  int matched = 0;
                  for(size_t j = 0; j < info.schematron_count; ++j)
                    {
                      dclg_schematron_issue issue;
                      CHECK(dclg_report_schematron(report, j, &issue) == DCLG_OK);
                      matched |= same(issue.assertion, key);
                    }
                  CHECK(matched == i);
                }
              else
                {
                  CHECK(dclg_report_info(report, &context) == DCLG_OK && context.complete);
                  CHECK(info.ok == !i);
                }
              dclg_report_release(report);
            }
        }
      else if(kind == virtual_case)
        {
          char* last = strtok(NULL, "\r\n");
          CHECK(last && !virtual_reading(key, a, b, last));
        }
      else
        {
          snprintf(xml, sizeof(xml), "<doclang><heading>%s</heading></doclang>", decode(a));
          char* owners = strtok(NULL, "\r\n");
          CHECK(owners && !reading(xml, decode(b), owners));
        }
      ++count;
    }
  CHECK(!ferror(f) && !fclose(f) && count == expected_rows);
  return 0;
}
static int encoded_xml(dclg_document* doc)
{
  FILE* file = fopen(FIXTURE "utf16.dclg", "rb");
  char xml[1024];
  dclg_buffer* snapshot = NULL;
  CHECK(file);
  size_t n = fread(xml, 1, sizeof(xml), file);
  CHECK(n > 0 && n < sizeof(xml) && !ferror(file) && !fclose(file));
  CHECK(dclg_document_read_xml(doc, xml, n) == DCLG_OK);
  CHECK(!compare(doc, "Caf\xc3\xa9\r", NULL));
  CHECK(dclg_document_xml(doc, &snapshot) == DCLG_OK && dclg_buffer_size(snapshot) == n);
  CHECK(!memcmp(dclg_buffer_data(snapshot), xml, n));
  dclg_buffer_release(snapshot);
  return 0;
}

static int table_views(void)
{
  FILE* f = fopen(FIXTURE "tables.dclg", "rb");
  char xml[4096];
  CHECK(f);
  size_t n = fread(xml, 1, sizeof(xml), f);
  CHECK(n > 0 && n < sizeof(xml) && !ferror(f) && !fclose(f));
  dclg_document* doc = NULL;
  dclg_index* index = NULL;
  dclg_grid* grid = NULL;
  dclg_grid_summary summary;
  dclg_cell_view cell;
  dclg_span part;
  dclg_element* element = NULL;
  dclg_element_view row;
  size_t id, count, headers[5] = { 9, 9, 9, 9, 9 };
  CHECK(dclg_document_empty(&doc) == DCLG_OK && dclg_document_read_xml(doc, xml, n) == DCLG_OK);
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_index_table_at(index, span("/doclang[1]/table[2]"), 1, &grid) == DCLG_OK);
  dclg_index_release(index);
  CHECK(dclg_grid_info(grid, &summary) == DCLG_OK && summary.rows == 6 && summary.columns == 3
        && summary.complete && summary.combined);
  CHECK(dclg_grid_fragment(grid, 1, &part) == DCLG_OK && same(part, "/doclang[1]/table[2]"));
  CHECK(dclg_grid_find(grid, 2, 2, 0, &id) == DCLG_OK && id == 8);
  CHECK(dclg_grid_cell(grid, id, &cell) == DCLG_OK && same(cell.token, "xcel") && cell.covered
        && cell.has_anchor && cell.anchor_row == 1 && cell.anchor_column == 1);
  CHECK(dclg_grid_find(grid, 2, 2, 1, &id) == DCLG_OK && id == 4);
  CHECK(dclg_grid_cell(grid, id, &cell) == DCLG_OK && same(cell.text, "12") && cell.row_span == 2
        && cell.column_span == 2);
  CHECK(dclg_grid_element(grid, id, &element) == DCLG_OK);
  CHECK(dclg_grid_headers(grid, 2, 2, NULL, 0, &count) == DCLG_OK && count == 5);
  CHECK(dclg_grid_headers(grid, 2, 2, headers, 4, &count) == DCLG_OUT_OF_RANGE && !count
        && headers[0] == 9);
  CHECK(dclg_grid_headers(grid, 2, 2, headers, 5, &count) == DCLG_OK && headers[0] == 0
        && headers[4] == 6);
  CHECK(dclg_grid_component(grid, 17, 0, &part) == DCLG_OK
        && same(part, "/doclang[1]/table[2]/table[1]"));
  CHECK(dclg_grid_cell(grid, 16, &cell) == DCLG_OK && cell.row == 5 && cell.local_row == 0
        && cell.page == 2);
  CHECK(dclg_grid_cell(grid, 18, &cell) == DCLG_OUT_OF_RANGE && cell.xpath.size == 0);
  dclg_grid_release(grid);
  CHECK(dclg_element_get(element, &row) == DCLG_OK && same(row.head.description, "Both quarters"));
  dclg_element_release(element);
  return 0;
}
static int shared_index(void)
{
  char xml[4096];
  FILE* f = fopen(FIXTURE "index.dclg", "rb");
  CHECK(f);
  size_t n = fread(xml, 1, sizeof(xml), f);
  CHECK(n > 0 && n < sizeof(xml) && !ferror(f) && !fclose(f));
  dclg_document* doc = NULL;
  dclg_index* index = NULL;
  dclg_index_limits limits;
  dclg_element* element = NULL;
  dclg_thread_view thread;
  dclg_fragment_view fragment;
  dclg_element_view row;
  dclg_headings* headings = NULL;
  dclg_heading_view heading;
  dclg_heading_options opts = { sizeof(opts), 0, 0, 1, 0 };
  size_t i = 0;
  CHECK(dclg_document_empty(&doc) == DCLG_OK && dclg_document_read_xml(doc, xml, n) == DCLG_OK);
  CHECK(dclg_index_limits_init(sizeof(limits), &limits) == DCLG_OK);
  limits.max_elements = 1;
  CHECK(dclg_document_index(doc, &limits, &index) == DCLG_INVALID_ARGUMENT && !index);
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  CHECK(dclg_document_headings(doc, &opts, &headings) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_headings_get(headings, 1, &heading) == DCLG_OK && same(heading.label, "Results")
        && heading.page == 2);
  dclg_headings_release(headings);
  CHECK(dclg_index_thread_at(index, span("text"), 8, &i) == DCLG_OK);
  CHECK(dclg_index_thread(index, i, &thread) == DCLG_OK && thread.consistent && thread.count == 2
        && same(thread.text, "alpha\nbeta"));
  CHECK(dclg_index_fragment(index, i, 1, &fragment) == DCLG_OK && fragment.page == 2
        && same(fragment.xpath, "/doclang[1]/text[2]"));
  CHECK(dclg_index_at(index, span("/doclang[1]/surface[1]/table[1]/fcel[1]"), 1, &element)
        == DCLG_OK);
  CHECK(dclg_element_get(element, &row) == DCLG_OK && row.location_count == 4
        && row.locations[0] == -2 && row.resolutions[0] == 512);
  CHECK(same(row.text, "42") && same(row.head.description, "Sample"));
  dclg_element_release(element);
  CHECK(dclg_index_at(index, span("/doclang[1]/surface[1]/track[1]/voice[1]"), 1, &element)
        == DCLG_OK);
  CHECK(dclg_element_get(element, &row) == DCLG_OK && same(row.marker, "Narrator")
        && same(row.text, "Hello"));
  dclg_element_release(element);
  dclg_index_release(index);
  return 0;
}
static int quad_geometry(void)
{
  dclx_document* doc = NULL;
  const dclg_span text = span("/doclang[1]/text[1]");
  const dclg_span box = span("/doclang[1]/text[2]");
  const dclg_quad rotated = { { { 42, 10 }, { 50, 18 }, { 32, 36 }, { 24, 28 } } };
  const dclg_quad mixed = { { { 100, 10 }, { 80, 10 }, { 80, 80 }, { 10, 80 } } };
  const dclg_quad scales = { { { 1000, 100 }, { 100, 100 }, { 100, 100 }, { 100, 100 } } };
  dclg_quad value;
  dclg_box bounds;
  uint8_t present = 0;
  size_t before = 0, after = 0;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(FIXTURE "quad.dclg"), NULL) == DCLG_OK);
  CHECK(dclg_document_quad(doc, text, &value, &present) == DCLG_OK && present);
  CHECK(!memcmp(value.points, rotated.points, sizeof(value.points)));
  CHECK(dclg_document_quad(doc, box, &value, &present) == DCLG_OK && !present
        && !value.points[0][0]);
  CHECK(dclg_document_revision(doc, &before) == DCLG_OK);
  CHECK(dclg_document_set_quad(doc, box, NULL, NULL) == DCLG_OK);
  CHECK(dclg_document_set_quad(doc, box, NULL, &scales) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_set_quad(doc, box, &mixed, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_revision(doc, &after) == DCLG_OK && before == after);
  CHECK(dclg_document_set_quad(doc, box, &mixed, &scales) == DCLG_OK);
  CHECK(dclg_document_quad(doc, box, &value, &present) == DCLG_OK && present);
  CHECK(!memcmp(value.points, mixed.points, sizeof(value.points)));
  CHECK(dclg_document_bounding_box(doc, box, &bounds, &present) == DCLG_OK && present
        && bounds.x0 == 10 && bounds.x1 == 80);
  CHECK(dclg_document_set_quad(doc, box, NULL, NULL) == DCLG_OK);
  CHECK(dclg_document_bounding_box(doc, box, &bounds, &present) == DCLG_OK && !present);
  CHECK(dclg_document_quad(NULL, text, &value, &present) == DCLG_INVALID_ARGUMENT && !present);
  CHECK(dclg_document_quad(doc, text, NULL, &present) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_quad(doc, text, &value, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_set_quad(NULL, text, &rotated, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_quad(doc, span("/doclang[1]/text[4]"), &value, &present)
        == DCLG_OUT_OF_RANGE);
  dclg_document_release(doc);
  return 0;
}
static int nested_headings(void)
{
  dclx_document* doc = NULL;
  dclg_document* toc = NULL;
  dclg_index* index = NULL;
  dclg_headings* entries = NULL;
  dclg_heading_view entry;
  size_t count = 0;
  uint8_t created = 0;
  dclg_heading_options legacy;
  dclg_heading_options_v2 options = { { sizeof(options), 0, 0, 0, 0 }, 1 };
  /* An old caller can leave arbitrary bytes in trailing structure padding. */
  memset(&legacy, 0xff, sizeof(legacy));
  legacy.struct_size = sizeof(legacy);
  legacy.with_fields = legacy.with_furniture = legacy.with_tables = legacy.with_pictures = 0;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(FIXTURE "outline.dclg"), NULL) == DCLG_OK);
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  CHECK(dclg_document_headings(doc, &legacy, &entries) == DCLG_OK);
  CHECK(dclg_headings_count(entries, &count) == DCLG_OK && count == 4);
  CHECK(dclg_headings_get(entries, 1, &entry) == DCLG_OK && same(entry.label, "B")
        && same(entry.parent_xpath, "/doclang[1]/heading[1]"));
  dclg_headings_release(entries);
  CHECK(dclg_index_headings(index, &options.base, &entries) == DCLG_OK);
  CHECK(dclg_headings_count(entries, &count) == DCLG_OK && count == 8);
  CHECK(dclg_headings_get(entries, 1, &entry) == DCLG_OK && entry.depth == 2 && entry.level == 1);
  CHECK(dclg_headings_get(entries, 5, &entry) == DCLG_OK && same(entry.label, "B")
        && same(entry.parent_xpath, "/doclang[1]/heading[1]"));
  dclg_headings_release(entries);
  options.with_nested = 2;
  CHECK(dclg_document_headings(doc, &options.base, &entries) == DCLG_INVALID_ARGUMENT && !entries);
  CHECK(dclx_document_create_toc(doc, DCLG_TOC_WITH_NESTED, &created) == DCLG_OK && created);
  CHECK(dclx_document_get_role(doc, DCLG_TABLE_OF_CONTENTS, &toc) == DCLG_OK && toc);
  CHECK(dclg_document_headings(toc, NULL, &entries) == DCLG_OK);
  CHECK(dclg_headings_count(entries, &count) == DCLG_OK && count == 8);
  CHECK(dclg_headings_get(entries, 5, &entry) == DCLG_OK
        && same(entry.parent_xpath, "/doclang[1]/heading[1]"));
  dclg_headings_release(entries);
  dclg_index_release(index);
  dclg_document_release(toc);
  dclg_document_release(doc);
  return 0;
}

static int complete_item(void)
{
  dclx_document* doc = NULL;
  dclg_index* index = NULL;
  dclg_element* row = NULL;
  dclg_element_view info;
  dclg_span full;
  const dclg_span item = span("/doclang[1]/list[1]/ldiv[1]");
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(FIXTURE "structured.dclg"), NULL) == DCLG_OK);
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  CHECK(dclg_index_item_text(index, span("/doclang[1]/table[1]/fcel[1]"), &full) == DCLG_OK
        && same(full, "[Map]"));
  CHECK(dclg_index_item_text(index, span("/doclang[1]/table[1]/fcel[2]"), &full) == DCLG_OK
        && same(full, "[Map]"));
  CHECK(dclg_index_at(index, span("/doclang[1]/table[1]/fcel[2]"), 1, &row) == DCLG_OK);
  CHECK(dclg_element_get(row, &info) == DCLG_OK && !info.text.size);
  dclg_element_release(row);
  CHECK(dclg_index_at(index, span("/doclang[1]/table[1]/text[5]"), 0, &row) == DCLG_OK);
  CHECK(dclg_element_get(row, &info) == DCLG_OK && same(info.text, "Map"));
  dclg_element_release(row);
  CHECK(dclg_index_item_text(index, span("/doclang[1]/table[1]/fcel[4]"), &full) == DCLG_OK
        && same(full, "A B"));
  CHECK(dclg_index_item_text(index, item, &full) == DCLG_OK && same(full, "FirstSecond"));
  CHECK(dclg_index_item_text(index, span("/doclang[1]/track[1]/voice[1]"), &full) == DCLG_OK
        && same(full, "ThreeFour"));
  dclg_index_release(index);
  CHECK(dclx_document_read(doc, span(FIXTURE "items.dclg"), NULL) == DCLG_OK);
  CHECK(dclg_document_index(doc, NULL, &index) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_index_item_text(index, item, &full) == DCLG_OK);
  CHECK(dclg_index_at(index, item, 1, &row) == DCLG_OK);
  CHECK(dclg_element_get(row, &info) == DCLG_OK && same(info.marker, "1.")
        && same(info.text, "See now"));
  dclg_element_release(row);
  CHECK(dclg_index_at(index, span("/doclang[1]/list[1]/formula[1]"), 0, &row) == DCLG_OK);
  CHECK(dclg_element_get(row, &info) == DCLG_OK && same(info.text, "x2"));
  dclg_element_release(row);
  CHECK(same(full, "See x2 now"));
  CHECK(dclg_index_item_text(index, span("/doclang[1]/list[1]"), &full) == DCLG_OUT_OF_RANGE);
  CHECK(!full.data && !full.size);
  CHECK(dclg_index_item_text(index, item, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_index_item_text(index, span("/doclang[1]/list[1]/ldiv[4]"), &full) == DCLG_OK
        && !full.size);
  dclg_index_release(index);
  return 0;
}
static int archive_diagnostics(void)
{
  dclx_document* doc = NULL;
  dclg_report* report = NULL;
  dclg_validation_info info;
  dclg_issue issue;
  size_t i;
  int levels = 0;
  int missing = 0;
  int escaping = 0;
  CHECK(dclx_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(dclx_document_read(doc, span(FIXTURE "diagnostics.dclg"), NULL) == DCLG_OK);
  dclg_validation_options partial = { sizeof(partial), DCLG_XSD_ONLY, { NULL, 0 }, 0 };
  CHECK(dclx_document_validate_with(doc, &partial, &report) == DCLG_INVALID_ARGUMENT && !report);
  CHECK(dclx_document_validate_with(doc, NULL, &report) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_report_info(report, &info) == DCLG_OK && info.loaded && info.complete
        && info.xsd_checked && info.rules_checked && info.issue_count == 4);
  for(i = 0; i < info.issue_count; ++i)
    {
      CHECK(dclg_report_issue(report, i, &issue) == DCLG_OK);
      CHECK(same(issue.part, "document.xml") && same(issue.spec_version, "0.12")
            && same(issue.severity, "error"));
      if(same(issue.phase, "xsd"))
        {
          CHECK(same(issue.xpath, HEADING) || same(issue.xpath, "/doclang[1]/heading[2]"));
          ++levels;
        }
      else
        {
          CHECK(same(issue.phase, "archive"));
          missing += same(issue.code, "missing_source_part")
                     && same(issue.xpath, "/doclang[1]/picture[1]/src[1]");
          escaping += same(issue.code, "invalid_source_uri")
                      && same(issue.xpath, "/doclang[1]/picture[2]/src[1]");
        }
    }
  CHECK(levels == 2 && missing == 1 && escaping == 1);
  CHECK(dclg_report_issue(report, i, &issue) == DCLG_OUT_OF_RANGE);
  dclg_report_release(report);
  return 0;
}
static int producer_spellings(void)
{
  dclg_node* picture = NULL;
  dclg_buffer* xml = NULL;
  CHECK(dclg_picture_create(span("assets/my chart%20X.png"), &picture) == DCLG_OK);
  CHECK(dclg_picture_set_caption(picture, span(" A  B\r")) == DCLG_OK);
  CHECK(dclg_picture_set_src(picture, span("https://[broken/path")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_picture_set_caption(picture, span("bad\1")) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_node_to_xml(picture, &xml) == DCLG_OK);
  dclg_node_release(picture);
  const dclg_span value = { dclg_buffer_data(xml), dclg_buffer_size(xml) };
  CHECK(same(value, "<picture><caption><content> A  B&#13;</content></caption>"
                    "<src uri=\"assets/my%20chart%20X.png\"/></picture>"));
  dclg_buffer_release(xml);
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
  CHECK(!encoded_xml(doc));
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
  CHECK(!table_views());
  CHECK(!shared_index());
  CHECK(!quad_geometry());
  CHECK(!complete_item());
  CHECK(!nested_headings());
  CHECK(!archive_diagnostics());
  CHECK(!producer_spellings());
  CHECK(!original());
  CHECK(!matrix(FIXTURE "readings.tsv", reading_case, 14));
  CHECK(!matrix(FIXTURE "virtual.tsv", virtual_case, 5));
  CHECK(!matrix(FIXTURE "validation.tsv", assertion_pair, 30));
  CHECK(!matrix(FIXTURE "language.tsv", language_pair, 69));
  CHECK(!matrix(FIXTURE "contexts.tsv", language_pair, 24));
  return 0;
}

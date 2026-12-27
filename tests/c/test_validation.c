#include "check.h"
int main(void)
{
  dclg_document* doc = NULL;
  dclg_node* node = NULL;
  dclg_report* report = NULL;
  dclg_report_view info;
  dclg_schematron_issue rule;
  dclg_xsd_issue xsd;
  CHECK(dclg_validate_xml(span("<doclang>"), 0, &report) == DCLG_OK);
  CHECK(dclg_report_get(report, &info) == DCLG_OK && !info.ok && info.xsd_count == 1
        && info.first_error.size);
  CHECK(dclg_report_xsd(report, 0, &xsd) == DCLG_OK && xsd.message.size);
  CHECK(dclg_report_xsd(report, 1, &xsd) == DCLG_OUT_OF_RANGE && !xsd.message.data);
  dclg_report_release(report);
  CHECK(dclg_validate_xml(span("<doclang/>"), DCLG_XSD_ONLY | DCLG_SCHEMATRON_ONLY, &report)
            == DCLG_INVALID_ARGUMENT
        && report == NULL);
  CHECK(dclg_validate_xml(span("<doclang/>"), UINT32_MAX, &report) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_empty(&doc) == DCLG_OK);
  CHECK(dclg_document_validate(doc, 0, &report) == DCLG_OK);
  CHECK(dclg_report_get(report, &info) == DCLG_OK && info.ok && !info.first_error.size);
  dclg_report_release(report);
  CHECK(dclg_text_create(span("abc"), &node) == DCLG_OK);
  CHECK(dclg_node_validate_local(node, &report) == DCLG_OK);
  CHECK(dclg_report_get(report, &info) == DCLG_OK && info.ok && info.scope.size == 5);
  dclg_report_release(report);
  CHECK(dclg_node_validate_in(node, doc, DCLG_APPEND_CHILD, span("/doclang[1]"), &report)
        == DCLG_OK);
  dclg_node_release(node);
  dclg_document_release(doc);
  CHECK(dclg_report_get(report, &info) == DCLG_OK && info.ok && info.scope.size == 10);
  dclg_report_release(report);
  CHECK(dclg_validate_xml(span("<doclang><text>Late<label/></text></doclang>"),
                          DCLG_ALLOW_EMPTY_NAMESPACE | DCLG_SCHEMATRON_ONLY, &report)
        == DCLG_OK);
  CHECK(dclg_report_get(report, &info) == DCLG_OK && !info.ok && info.schematron_count == 1);
  CHECK(dclg_report_schematron(report, 0, &rule) == DCLG_OK && rule.assertion.size
        && rule.message.size && rule.location.size);
  dclg_report_release(report);
  dclg_report_release(NULL);
  return 0;
}

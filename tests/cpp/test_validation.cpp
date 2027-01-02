#include <doclang/dclg_document.h>
#include <doclang/dclg_node/dclg_field_item.h>
#include <doclang/dclg_node/dclg_text.h>
#include <doclang/validation/rules.h>

#include "validation_cases.h"

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace doclang::native;

namespace
{
  std::string xml(std::string_view body)
  {
    return "<doclang xmlns=\"https://www.doclang.ai/ns/v0\">" + std::string(body) + "</doclang>";
  }

  bool has_assertion(const std::vector<validation_issue>& issues, std::string_view id)
  {
    for(const auto& issue : issues)
      {
        if(issue.assertion == id)
          {
            CHECK(!issue.location.empty());
            CHECK(!issue.message.empty());
            return true;
          }
      }
    return false;
  }

  void every_schematron_assertion()
  {
    const auto cases = test_support::validation_cases();
    CHECK(std::size(cases) == 30);
    for(const auto& item : cases)
      {
        CHECK(!has_assertion(validate_schematron_xml(xml(item.valid)), item.id));
        CHECK(has_assertion(validate_schematron_xml(xml(item.invalid)), item.id));
      }
  }

  void full_and_scoped_validation()
  {
    dclg_document document;
    CHECK(document.read(xml("<text>Body</text>")));
    CHECK(document.is_valid() == std::make_tuple(true, std::string{}));
    CHECK(document.read(xml("<heading level=\"0\">Bad</heading>"
                            "<text><xref thread_id=\"1\"/>Body</text>")));
    CHECK(document.valid());
    auto report = document.validate();
    CHECK(!report.ok());
    CHECK(!report.xsd_errors.empty());
    CHECK(has_assertion(report.schematron_errors, "xref-thread-defined"));
    CHECK(document.validate({ .xsd_only = true }).schematron_errors.empty());
    CHECK(document.validate({ .schematron_only = true }).xsd_errors.empty());

    dclg_text node("Body");
    CHECK(node.validate_local().scope == "local");
    CHECK(std::get<0>(node.is_valid()));
    node.set_attribute("unsupported", "yes");
    CHECK(!node.validate_local().xsd_errors.empty());
    dclg_field_item item;
    auto candidate = dclg_document::create_empty();
    const auto before = candidate.raw();
    CHECK(std::get<0>(item.is_valid()));
    auto contextual = item.validate_in(candidate, insertion_site::append_child("/doclang[1]"));
    CHECK(contextual.scope == "contextual");
    CHECK(!contextual.ok());
    CHECK(candidate.raw() == before);
  }

  void namespace_and_fixture()
  {
    const std::string prefixed = "<dl:doclang xmlns:dl=\"https://www.doclang.ai/ns/v0\">"
                                 "<dl:text>Body<dl:label/></dl:text></dl:doclang>";
    CHECK(has_assertion(validate_schematron_xml(prefixed), "element-head-placement"));
    const std::string no_namespace = "<doclang><text>Body<label/></text></doclang>";
    CHECK(validate_schematron_xml(no_namespace).empty());
    CHECK(has_assertion(validate_schematron_xml(no_namespace, true), "element-head-placement"));

    const auto path = test_support::fixture("valid/ok_comprehensive.dclg");
    std::ifstream stream(path);
    CHECK(stream.good());
    const std::string content(std::istreambuf_iterator<char>{ stream },
                              std::istreambuf_iterator<char>{});
    CHECK(validate_schematron_xml(content).empty());
  }

  void dtd_and_entities_are_rejected()
  {
    for(const std::string_view declaration :
        { "<!DOCTYPE doclang>", "<!DOCTYPE doclang [<!ENTITY probe \"expanded\">]>" })
      {
        dclg_document document;
        const auto input = std::string(declaration) + xml("<text>Body</text>");
        CHECK(document.read(input));
        const auto report = document.validate();
        CHECK(!report.ok());
        CHECK(report.first_error().find("DTD declarations and entity references")
              != std::string::npos);
        CHECK(!document.validate({ .schematron_only = true }).ok());
      }
  }
}

int main()
{
  return test_support::run({ { "every Schematron assertion", every_schematron_assertion },
                             { "full and scoped validation", full_and_scoped_validation },
                             { "namespace and fixture", namespace_and_fixture },
                             { "DTD and entities are rejected", dtd_and_entities_are_rejected } });
}

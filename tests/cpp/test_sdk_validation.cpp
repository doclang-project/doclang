#include <doclang.hpp>
#include "validation_cases.h"

#include <algorithm>
#include <fstream>
#include <iterator>

using namespace doclang;
namespace
{
  std::string xml(std::string_view body)
  {
    return R"(<doclang xmlns="https://www.doclang.ai/ns/v0">)" + std::string(body) + "</doclang>";
  }
  void assertions()
  {
    auto rows = test_support::validation_cases();
    CHECK(rows.size() == 27);
    for(const auto& row : rows)
      {
        auto matches = [&](const SchematronIssue& issue) { return issue.assertion == row.id; };
        auto valid = validate_xml(xml(row.valid), { .schematron_only = true });
        auto invalid = validate_xml(xml(row.invalid), { .schematron_only = true });
        CHECK(std::ranges::none_of(valid.schematron_errors, matches));
        CHECK(std::ranges::any_of(invalid.schematron_errors, matches));
        CHECK(!invalid.first_error().empty());
      }
  }
  void document()
  {
    auto d = DoclangDocument(
        xml("<heading level='0'>Bad</heading><text><xref thread_id='1'/>Body</text>"));
    auto report = d.validate();
    CHECK(!report.ok() and report.scope == "document");
    CHECK(!report.xsd_errors.empty() and !report.schematron_errors.empty());
    CHECK(report.schematron_errors[0].assertion == "xref-thread-defined");
    CHECK(report.first_error().starts_with("XSD"));
    CHECK(d.is_valid() == report.is_valid());
    CHECK(d.validate({ .xsd_only = true }).schematron_errors.empty());
    CHECK(d.validate({ .schematron_only = true }).xsd_errors.empty());
    CHECK(d.schematron_errors().size() == report.schematron_errors.size());
    CHECK_THROWS_AS(d.validate({ false, true, true }), InvalidArgument);
    CHECK(validate_xml("<doclang><text>Body</text></doclang>", { .allow_empty_namespace = true })
              .ok());
    for(auto input : { "<doclang>", "<!DOCTYPE doclang><doclang/>",
                       "<!DOCTYPE doclang [<!ENTITY x 'z'>]><doclang><text>&x;</text></doclang>" })
      {
        CHECK(!validate_xml(input, { .schematron_only = true }).xsd_errors.empty());
      }
  }
  void detached()
  {
    auto doc = DoclangDocument::empty();
    const auto before = doc.xml();
    FieldItem item;
    CHECK(item.validate_local().scope == "local");
    CHECK(item.is_valid().first);
    auto report = item.validate_in(doc, InsertionSite::append_child("/doclang[1]"));
    CHECK(!report.ok() and report.scope == "contextual");
    Text value("Body");
    CHECK(value.is_valid_in(doc, InsertionSite::prepend_child("/doclang[1]")).first);
    CHECK(!value.validate_in(doc, InsertionSite::before("/doclang[1]")).ok());
    CHECK(!value.validate_in(doc, InsertionSite::after("/missing")).ok());
    CHECK(doc.xml() == before);
    value.set_attribute("unsupported", "yes");
    auto fragment = value.to_xml();
    CHECK(!value.validate_local().xsd_errors.empty());
    CHECK(!value.is_valid_in(doc, InsertionSite::append_child("/doclang[1]")).first);
    CHECK(doc.xml() == before and value.to_xml() == fragment);
  }
  void fixtures()
  {
    bool valid_checked = false, invalid_checked = false;
    for(auto folder : { "valid", "invalid" })
      {
        for(auto& f : std::filesystem::directory_iterator(test_support::fixture(folder)))
          {
            if(f.path().extension() != ".dclg")
              {
                continue;
              }
            std::ifstream input(f.path(), std::ios::binary);
            CHECK(input.good());
            const std::string data(std::istreambuf_iterator<char>{ input },
                                   std::istreambuf_iterator<char>{});
            const auto raw = validate_xml(data, { .allow_empty_namespace = true });
            if(f.path().filename() == "ok_caption_multiple.dclg")
              {
                CHECK(raw.ok());
                valid_checked = true;
              }
            if(f.path().filename() == "nok_br_element.dclg")
              {
                CHECK(!raw.ok() and !raw.xsd_errors.empty() and raw.xsd_errors.front().line == 4);
                invalid_checked = true;
              }
            DoclangDocument parsed;
            try
              {
                parsed.read_xml(data);
              }
            catch(const InvalidXml&)
              {
                CHECK(!raw.ok());
                continue;
              }
            auto report = parsed.validate({ .allow_empty_namespace = true });
            CHECK(report.first_error() == raw.first_error());
            CHECK(report.xsd_errors.size() == raw.xsd_errors.size());
            CHECK(report.schematron_errors.size() == raw.schematron_errors.size());
          }
      }
    CHECK(valid_checked and invalid_checked);
  }
}
int main()
{
  return test_support::run({ { "schematron matrix", assertions },
                             { "reports", document },
                             { "insertion sites", detached },
                             { "XSD fixtures", fixtures } });
}

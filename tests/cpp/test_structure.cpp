#include <doclang/dclg_document.h>
#include "spec_cases.h"

using namespace doclang::native;
namespace
{
  std::string document(const std::string& body)
  {
    return "<doclang version='0.12' xmlns='https://www.doclang.ai/ns/v0'>" + body + "</doclang>";
  }
  void fixtures()
  {
    for(const auto& row : test_support::cases("structure"))
      {
        dclg_document doc;
        CHECK(doc.read(document(row[1])));
        const auto report = doc.validate();
        CHECK(report.ok() == (row[2] == "valid"));
        if(row[2] != "valid")
          {
            CHECK(!report.schematron_errors.empty());
            CHECK(report.schematron_errors.front().assertion == row[2]);
          }
      }
  }
  void scaling()
  {
    for(size_t n : { 256, 512, 1024 })
      {
        std::string body;
        std::vector<property_edit> edits;
        for(auto i = n; i; --i)
          {
            body += "<heading>A</heading>";
            edits.push_back(
                { "/doclang[1]/heading[" + std::to_string(i) + "]", edit_property::level, "2" });
          }
        dclg_document doc;
        CHECK(doc.read(document(body)));
        edit_stats stats;
        auto report = doc.apply_edits(edits, { .stats = &stats });
        CHECK(report.changes.size() == n);
        CHECK(stats.traversals == 1 && stats.visited == n + 1);
        CHECK(doc.validate().ok());
      }
  }
}
int main()
{
  return test_support::run({ { "structure fixtures", fixtures }, { "bulk resolution", scaling } });
}

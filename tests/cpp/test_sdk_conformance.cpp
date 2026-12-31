#include <doclang.hpp>
#include "spec_cases.h"
using namespace doclang;

int main()
{
  for(auto& row : test_support::cases("language"))
    {
      for(std::size_t i = 1; i <= 2; ++i)
        {
          auto report = validate_xml("<doclang version='0.12'>" + row[i] + "</doclang>");
          CHECK(report.loaded && report.complete && report.ok() == (i == 1));
        }
    }
  const auto h = "/doclang[1]/heading[1]";
  for(auto& row : test_support::cases("readings"))
    {
      DoclangXDocument doc("<doclang><heading>" + row[1] + "</heading></doclang>");
      CHECK(doc.at(h, "text") == row[2]);
      auto copy = DoclangDocument::empty(Version{ 0, 12 });
      copy.append_child("/doclang[1]", doc.node_at(h));
      CHECK(copy.at(h, "text") == row[2]);
      doc.set_heading_level(h, 2);
      CHECK(doc.create_toc());
      for(int i = 0; i < 2; ++i)
        {
          doc.read_bytes(doc.write_bytes());
          CHECK(doc.at(h, "text") == row[2]);
          CHECK(doc.get(Role::table_of_contents)->at(h, "text") == row[2]);
        }
    }
  auto report = validate_xml("<doclang/>", { .spec_version = "0.10" });
  CHECK(report.complete && !report.declared_version && report.effective_version == "0.10");
  CHECK(report.issues.size() == 1 && report.issues[0].code == "version.missing");
}

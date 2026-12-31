#include <doclang.hpp>
#include "spec_cases.h"
using namespace doclang;

int main()
{
  {
    DoclangXDocument doc;
    doc.read(test_support::fixture("../conformance/original.dclx").string());
    auto bytes = doc.write_updated_bytes({ .verify = true });
    doc.read_bytes(bytes);
    CHECK(doc.write_updated_bytes() == bytes);
    auto info = doc.source_info().value();
    CHECK(info.name == "\xc3\x89tude 1.pdf" && info.size == 15 && info.compression_method == 8);
    CHECK(info.part_path == "assets/paper 1.pdf" && info.mimetype == "application/pdf");
    CHECK(doc.resolve_src("assets/paper%201.pdf") == info.part_path);
    CHECK(doc.part_info("other.abc")->mimetype == "application/vnd.my-extension");
    doc.clear_source();
    CHECK(!doc.source_info());
    auto report = doc.validate_dclx();
    CHECK(report.ok() && report.warnings.size() == 2);
    doc.bind_source(info.part_path);
    CHECK(!doc.source_info()->name);
    doc.read_bytes(doc.write_bytes());
    CHECK(doc.get_source()->first
          == std::string("%PDF-1.7\nA\0\xff"
                         "B\r\n",
                         15));
  }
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
      const auto input = doc.xml();
      auto revision = doc.revision();
      CHECK(doc.heading_level(h) == 1 && !doc.element_head(h).has_level && !doc.has_label(h));
      CHECK(canonical_path("/d:doclang/d:heading[1]") == h);
      auto edits = std::vector{ Edit::heading_level(h, 3), Edit::label(h, "custom") };
      auto changed = doc.apply_edits(edits, { revision, true });
      CHECK(changed.has_inverse && changed.revision_after == revision + 1
            && changed.changes.size() == 2);
      CHECK(!changed.changes[0].before && changed.changes[0].after == "3");
      CHECK(doc.at(h, "text") == row[2] && doc.label(h) == "custom" && doc.heading_level(h) == 3);
      CHECK(doc.apply_edits(edits).changes.empty());
      doc.undo(changed);
      CHECK(doc.xml() == input && doc.revision() == revision + 2);
      try
        {
          doc.apply_edits({ Edit::label(h, "a"), Edit::label(h, "b") });
          CHECK(false);
        }
      catch(const InvalidArgument& e)
        {
          CHECK(std::string(e.what()).find("edit 1") != std::string::npos);
        }
      CHECK(doc.xml() == input);
      doc.set_label(h, "test");
      CHECK(doc.at(h, "text") == row[2]);
      doc.set_label(h, std::nullopt);
      CHECK(doc.at(h, "text") == row[2]);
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

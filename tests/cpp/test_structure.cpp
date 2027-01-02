#include <doclang/structure/inventory.h>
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
  void inventory_cases()
  {
    for(const auto& row : test_support::cases("structure"))
      {
        dclg_document doc;
        CHECK(doc.read(document(row[1])));
        auto& inventory = doc.threads();
        CHECK(&inventory == &doc.threads());
        CHECK(inventory.diagnostic.empty() == (row[2] == "valid"));
        if(row[0] == "virtual")
          {
            CHECK(inventory.groups.at("2").host == "list-item");
            CHECK(inventory.groups.at("3").host == "table-cell");
            CHECK(inventory.groups.at("4").host == "turn");
          }
        if(row[0] == "continued")
          {
            auto& group = inventory.groups.at("1");
            CHECK(group.members.size() == 2 && group.first_page == 1 && group.last_page == 3);
          }
      }
  }
  void many_threads()
  {
    for(size_t count : { 128, 256, 512 })
      {
        std::string body;
        for(size_t i = 0; i < count; ++i)
          {
            std::string id = std::to_string(i + 1);
            body += "<text><thread thread_id='" + id + "'/>Member</text><text><xref thread_id='"
                    + id + "'/>Link</text>";
          }
        dclg_document doc;
        CHECK(doc.read(document(body)));
        structure::work counts;
        structure::inventory inventory(doc, &counts);
        CHECK(counts.heads == 2 * count && counts.memberships == count
              && counts.references == count);
        CHECK(inventory.ids.size() == count && inventory.available() == std::to_string(count + 1));
        for(const auto& id : inventory.ids)
          {
            auto& component = inventory.groups.at(id);
            CHECK(component.members.size() == 1 && component.incoming.size() == 1);
          }
        CHECK(counts.nodes == 4 * count + 1 && counts.path_bytes == 0);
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
        structure::work counts;
        structure::inventory inventory(doc, &counts);
        CHECK(counts.nodes == n + 1 && counts.heads == n);
        for(const auto& edit : edits)
          {
            const auto id = inventory.paths->resolve(edit.xpath, &counts);
            CHECK(inventory.paths->path(id) == edit.xpath);
          }
        CHECK(counts.steps == 2 * n && counts.path_bytes == 0);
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
  return test_support::run({ { "structure fixtures", fixtures },
                             { "inventory", inventory_cases },
                             { "many threads", many_threads },
                             { "bulk resolution", scaling } });
}

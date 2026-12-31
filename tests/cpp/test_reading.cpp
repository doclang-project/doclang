#include <doclang/dclg_document.h>
#include "spec_cases.h"
using namespace doclang::native;
int main()
{
  dclg_document flat;
  std::string input = "<doclang>";
  std::vector<property_edit> batch;
  for(std::size_t i = 1; i <= 1000; ++i)
    {
      input += "<heading><bold>A</bold>B</heading>";
      batch.push_back(
          { "/doclang[1]/heading[" + std::to_string(i) + "]", edit_property::level, "2" });
    }
  input += "</doclang>";
  for(std::size_t size : { 1, 100, 1000 })
    {
      CHECK(flat.read(input));
      edit_stats stats;
      const auto before = flat.generation();
      auto report = flat.apply_edits(std::span(batch).first(size), { .stats = &stats });
      CHECK(report.changes.size() == size && flat.generation() == before + 1);
      CHECK(stats.traversals == 1 && stats.visited == 2001);
    }

  for(auto& row : test_support::cases("readings"))
    {
      dclg_document doc;
      CHECK(doc.read("<doclang><text>" + row[1] + "</text></doclang>"));
      auto host = doc.root().child("text");
      auto value = read_block(host);
      CHECK(value.text == row[2]);
      std::string owners;
      for(auto run : value.runs)
        {
          if(!owners.empty())
            {
              owners += ",";
            }
          owners += run.owner == host ? "self" : run.owner.name();
          owners += ":" + std::to_string(run.start) + "-" + std::to_string(run.end);
        }
      CHECK(owners == row[3]);
    }
}

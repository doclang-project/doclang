#include <doclang/dclg_document.h>
#include <doclang/index.h>
#include "spec_cases.h"
using namespace doclang::native;
int main()
{
  // Search for the document defaults once per operation, even without a head.
  using validation_detail::resolution_lookups;
  for(std::size_t size : { 10, 1000 })
    {
      const std::string locations = "<location value=\"1\"/><location value=\"2\"/>"
                                    "<location value=\"3\"/><location value=\"4\"/>";
      std::string xml = "<doclang version=\"0.12\">";
      for(std::size_t i = 0; i < size; ++i)
        {
          xml += "<text>" + locations + "A</text><list><ldiv/>" + locations + "B</list>";
        }
      auto doc = std::make_shared<dclg_document>();
      CHECK(doc->read(xml + "</doclang>"));
      resolution_lookups = 0;
      auto index = doc->index({});
      CHECK(resolution_lookups == 1);
      CHECK(index->at("/doclang[1]/text[1]").resolutions == std::vector<double>(4, 512.0));
      resolution_lookups = 0;
      CHECK(doc->validate().ok());
      CHECK(resolution_lookups == 1);
      resolution_lookups = 0;
      auto items = iterate_items(doc, std::nullopt);
      std::size_t count = 0;
      while(auto item = items.next())
        {
          CHECK(item->bbox && (*item->bbox)[2] == 3);
          ++count;
        }
      CHECK(count == size * 2 && resolution_lookups == 1);
      resolution_lookups = 0;
      element_cursor cursor(doc, {});
      while(cursor.next())
        {
        }
      CHECK(cursor.info().complete && resolution_lookups == 1);
      resolution_lookups = 0;
      CHECK(bounding_box(*doc, "/doclang[1]/text[1]"));
      CHECK(resolution_lookups == 1);
      resolution_lookups = 0;
      CHECK(!iter_nodes(*doc, std::nullopt, 30, 100).empty());
      CHECK(resolution_lookups == 1);
      geometry_detail::location_block quad;
      quad.points = quad_type{ 1, 1, 5, 1, 5, 5, 1, 5 };
      resolution_lookups = 0;
      geometry_detail::validate_quad(doc->root(), quad);
      CHECK(resolution_lookups == 1);
    }

  // Empty namespaces require explicit permission in strict validation. Only
  // missing attributes fall back. Invalid values still reach the range checks.
  {
    pugi::xml_document dom;
    CHECK(dom.load_string("<doclang><head><default_resolution width='200'/></head>"
                          "<location resolution='50'/></doclang>"));
    auto root = dom.document_element();
    using validation_detail::default_resolution;
    CHECK(default_resolution::read(root, false).axis(true) == 512);
    auto values = default_resolution::read(root);
    CHECK(values.axis(true) == 200 && values.axis(false) == 512);
    CHECK(values.of(root.child("location"), true) == 50);
    root.append_attribute("xmlns") = "https://www.doclang.ai/ns/v0";
    CHECK(default_resolution::read(root, false).axis(true) == 200);
    root.child("head").child("default_resolution").attribute("width") = "invalid";
    root.child("location").attribute("resolution") = "0";
    values = default_resolution::read(root, false);
    CHECK(std::isnan(values.axis(true)) && values.of(root.child("location"), true) == 0);
  }

  {
    std::ifstream input(test_support::fixture("../conformance/structured.dclg"), std::ios::binary);
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    dclg_document doc;
    CHECK(doc.read(xml));
    CHECK(semantic_text(doc.root().child("table")) == "[Map]\n[Map]\nNorthSea\nA B");
    CHECK(semantic_text(doc.root().child("list")) == "FirstSecond");
    CHECK(semantic_text(doc.root().child("track")) == "OneTwo\nThreeFour");
    const auto first = doc.root().child("table").child("fcel").next_sibling("fcel");
    auto value = read_virtual(first, first.next_sibling("nl"));
    CHECK(value.text == "[Map]" && value.length == 5 && value.runs.size() == 3);
    CHECK(value.runs[1].start == 1 && value.runs[1].end == 4);
  }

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

  for(std::string padding : { "", " ", "<!--gap-->", "\n<?note gap?>\t" })
    {
      dclg_document doc;
      CHECK(doc.read("<doclang><list><ldiv>" + padding + "<marker>1.</marker>" + padding
                     + "</ldiv>Here<ldiv>" + padding + "<marker>2.</marker>Legacy</ldiv>"
                     + "<ldiv/>Last</list></doclang>"));
      const auto list = doc.root().child("list");
      CHECK(semantic_text(list) == "Here\nLegacy\nLast");
      CHECK(read_block(list.child("ldiv").child("marker")).text == "1.");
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

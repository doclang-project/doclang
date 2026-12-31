#include <doclang/index_table.h>
#include <doclang/index.h>
#include "spec_cases.h"
using namespace doclang::native;
namespace
{
  const std::string root = "/doclang[1]";
  void source()
  {
    auto doc = std::make_shared<dclg_document>();
    std::string xml
        = "<doclang "
          "version='0.12'><heading>Part</heading><surface><list><ldiv><marker>a</marker></ldiv>"
          "<description>First</description>A<ldiv/>B</list></surface><page_break/"
          "><table><caption>C</caption>"
          "<fcel/><label value='sample'/><caption>D</caption>A <bold>B</bold><fcel/><picture><src "
          "uri='image'/></picture><nl/></table>"
          "<track><bdiv/><seconds "
          "value='3'/><voice>S</voice><description>Turn</description>X<voice>T</voice>Y</track></"
          "doclang>";
    CHECK(doc->read(xml));
    auto index = doc->index({});
    CHECK(doc->index({}) == index);
    CHECK(index->diagnostics.empty());
    CHECK(index->at(root).last_page == 2);
    auto l = root + "/surface[1]/list[1]/ldiv[1]";
    auto& list = index->at(l, true);
    CHECK(list.text == "A" && list.marker == "a" && list.head.description == "First");
    CHECK(list.surface_xpath == root + "/surface[1]");
    CHECK(index->at(l).tag == "ldiv" && !index->at(l).virtual_item);
    auto t = root + "/table[1]";
    auto& cell = index->at(t + "/fcel[1]", true);
    CHECK(cell.captions.size() == 1 && cell.captions[0] == t + "/caption[2]");
    CHECK(index->at(t).captions[0] == t + "/caption[1]");
    CHECK(index->at(t + "/picture[1]").container_xpath == t + "/fcel[2]");
    CHECK(index->at(t + "/picture[1]").container_virtual);
    CHECK(cell.text == "A B" && cell.head.label == "sample" && cell.ordinal == 1 && cell.page == 2);
    CHECK(xml.substr(cell.bytes->begin, cell.bytes->end - cell.bytes->begin)
          == "<fcel/><label value='sample'/><caption>D</caption>A <bold>B</bold>");
    auto voice = root + "/track[1]/voice[1]";
    CHECK(index->at(voice).text == "S");
    CHECK(index->at(voice, true).text == "X" && index->at(voice, true).head.description == "Turn");
    CHECK(index->at(voice, true).ordinal == 1);
    CHECK(index->headings({ .with_tables = true }).at(1).label == "C");
    element_cursor one(doc, {}), two(index, {});
    std::size_t count = 0;
    while(auto item = one.next())
      {
        auto cached = two.next();
        CHECK(cached && cached->xpath == item->xpath && cached->text == item->text
              && cached->order == count++);
      }
    CHECK(!two.next() && count == index->records.size());
    element_cursor subset(index, { .kind = "cell", .page = 2, .limit = 1, .max_text_chars = 2 });
    CHECK(subset.next()->text == "A ");
    CHECK(!subset.next() && subset.info().traversal_truncated && subset.info().text_truncated);
    subset.resume(1);
    CHECK(subset.next()->ordinal == 2);
    CHECK(!subset.next() && subset.info().complete);
    element_cursor live(doc, {});
    CHECK_THROWS_AS(doc->index({ .max_elements = 1 }), std::invalid_argument);
    CHECK_THROWS_AS(doc->index({ .max_bytes = 100 }), std::invalid_argument);
    CHECK_THROWS_AS(doc->set_heading_level(root + "/heading[1]", 0), std::invalid_argument);
    CHECK(doc->index({}) == index && live.next().has_value());
    doc->set_heading_level(root + "/heading[1]", 2);
    CHECK(live.stale());
    CHECK_THROWS_AS(live.next(), std::runtime_error);
    auto fresh = doc->index({});
    CHECK(fresh != index && index->at(root + "/heading[1]").head.level == 1);
    CHECK(fresh->at(root + "/heading[1]").head.level == 2);
    CHECK(doc->read(xml));
    CHECK(doc->index({})->revision != fresh->revision);
    CHECK(doc->index({})->identity == index->identity);
  }
  void tables()
  {
    std::ifstream input(test_support::fixture("../conformance/tables.dclg"), std::ios::binary);
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    dclg_document doc;
    CHECK(doc.read(xml));
    auto index = doc.index({});
    auto path = root + "/table[1]";
    table_view physical(index, path, false);
    CHECK(physical.diagnostics.empty());
    CHECK(physical.rows() == 5 && physical.columns == 3);
    CHECK(physical.find(2, 2, true) == 4 && physical.find(2, 2, false) == 8);
    CHECK(physical.cells[4].text == "12" && physical.cells[4].column_span == 2
          && physical.cells[4].row_span == 2);
    CHECK(physical.element(4).head.description == "Both quarters");
    CHECK(physical.headers(2, 2) == std::vector<std::size_t>({ 0, 1, 2, 3, 6 }));
    CHECK(physical.cells[13].text == "12" && physical.cells[13].components.size() == 1);
    CHECK(physical.cells[14].text.empty() && physical.cells[14].components.size() == 1);
    table_view all(index, path, true);
    CHECK(all.rows() == 6 && all.fragments.size() == 2);
    CHECK(all.cells[16].local_row == 0 && all.cells[16].row == 5 && all.cells[16].text == "12");
    CHECK(all.element(16).page == 2);
    for(std::size_t i = 0; i < all.cells.size(); ++i)
      {
        auto pos = table_coordinates(doc.root(), all.element(i).xpath);
        CHECK(pos && pos->first == all.cells[i].local_row && pos->second == all.cells[i].column);
      }
    CHECK_THROWS_AS(physical.find(5, 1, true), std::out_of_range);
    CHECK(doc.read("<doclang><table><ucel/><nl/></table></doclang>"));
    table_view malformed(doc.index({}), path, false);
    CHECK(!malformed.diagnostics.empty() && malformed.cells[0].ambiguous);
    CHECK_THROWS_AS(malformed.find(0, 0, true), std::invalid_argument);
  }
  void readings()
  {
    dclg_document doc;
    for(auto& fields : test_support::cases("readings"))
      {
        CHECK(doc.read("<doclang><heading>" + fields[1] + "</heading></doclang>"));
        auto index = doc.index({});
        auto& row = index->at(root + "/heading[1]");
        CHECK(row.text == fields[2] && index->span_matches(row.xpath, 0, row.length, row.text));
        std::string actual;
        for(auto& r : row.runs)
          {
            if(!actual.empty())
              {
                actual += ",";
              }
            actual += (r.xpath == row.xpath ? "self" : index->at(r.xpath).tag) + ":"
                      + std::to_string(r.start) + "-" + std::to_string(r.end);
          }
        CHECK(actual == fields[3]);
      }
  }
}
int main()
{
  return test_support::run(
      { { "source", source }, { "readings", readings }, { "tables", tables } });
}

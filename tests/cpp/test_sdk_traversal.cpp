#include <doclang.hpp>
#include "test_support.h"
using namespace doclang;
namespace
{
  void vocabulary()
  {
    CHECK(Version::parse("0.10") > Version::parse("0.9"));
    CHECK(Version::parse("1.02").to_string() == "1.2");
    CHECK_THROWS_AS(Version::parse("4294967296.0"), InvalidArgument);
    CHECK_THROWS_AS(Version::parse("1.2.3"), InvalidArgument);
    CHECK(not element_tag_from_string("unknown"));
    CHECK(xml_name(AttributeName::class_) == "class");
    CHECK(otsl_token_from_string("fc") == otsl_token_from_string("fcel"));
    for(uint32_t id = 1; id <= DCLG_ELEMENT_SURFACE; ++id)
      {
        const auto value = static_cast<ElementTag>(id);
        CHECK(element_tag_from_string(xml_name(value)) == value);
      }
    for(uint32_t id = 1; id <= 10; ++id)
      {
        const auto value = static_cast<AttributeName>(id);
        CHECK(attribute_name_from_string(xml_name(value)) == value);
      }
    for(uint32_t id = 1; id <= 10; ++id)
      {
        const auto value = static_cast<OtslToken>(id);
        CHECK(otsl_token_from_string(xml_name(value)) == value);
      }
  }
  void lookup()
  {
    auto doc = DoclangDocument::empty();
    CHECK(doc.valid());
    CHECK(doc.version() == Version::parse("0.12"));
    CHECK(not DoclangDocument{}.version());
    doc.read_xml(
        "<doclang><text><location value='1'/><location value='2.5'/><location value='3'/><location "
        "value='4'/>A</text><page_break/><text>β🙂B</text></doclang>");
    CHECK(doc.at("/doclang[1]/text[1]") == "A");
    CHECK(doc.at("/doclang[1]/text[1]", "doclang").starts_with("<text"));
    CHECK(doc.bounding_box("/doclang[1]/text[1]")->at(1) == 2.5f);
    CHECK(doc.page_number("/doclang[1]/text[2]") == 2);
    CHECK(doc.at("/doclang[1]/missing[1]").empty());
    CHECK(not doc.last_error().empty());
    auto rows = doc.iter_nodes("/doclang[1]/text[2]", 1, 2);
    CHECK(rows.size() == 1 and rows[0].text == "β🙂" and rows[0].truncated);
    CHECK(rows[0].parent_xpath == "/doclang[1]" and rows[0].page == 2);
    CHECK_THROWS_AS(doc.iter_nodes(std::nullopt, 100001), InvalidArgument);
    CHECK_THROWS_AS(doc.iter_nodes(std::nullopt, 1, 0), InvalidArgument);
    CHECK_THROWS_AS(doc.iterate_items_on_page(0), InvalidArgument);
    CHECK_THROWS_AS(doc.iterate_items("/missing"), InvalidArgument);
    auto page = doc.iterate_items_on_page(2);
    CHECK(page.next()->text == "β🙂B");
    CHECK(not page.next());
  }
  void lifetime()
  {
    auto cursor
        = DoclangDocument("<doclang><list><ldiv/>One<ldiv/>Two</list></doclang>").iterate_items();
    auto one = cursor.next();
    auto two = cursor.next();
    CHECK(not cursor.next() and not cursor.next());
    CHECK(one and one->text == "One" and one->xpath == "/doclang[1]/list[1]/ldiv[1]");
    CHECK(two and two->text == "Two");
    DoclangDocument owner("<doclang><text>A</text></doclang>");
    auto stale = owner.children();
    auto record = stale.next();
    owner.read_xml("<doclang/>");
    CHECK_THROWS_AS(stale.next(), StaleCursor);
    CHECK(record and record->text == "A" and not record->xpath);
  }
}
int main()
{
  return test_support::run(
      { { "vocabulary", vocabulary }, { "lookup", lookup }, { "lifetime", lifetime } });
}

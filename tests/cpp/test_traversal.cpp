#include <doclang/traversal.h>

#include "test_support.h"

#include <memory>
#include <stdexcept>

using namespace doclang::native;

namespace
{
  constexpr auto list_xml = "<doclang><text>A</text><page_break/>"
                            "<list><ldiv><marker>*</marker></ldiv>One<ldiv/>Two</list></doclang>";

  void pending_list_mutation()
  {
    auto doc = std::make_shared<dclg_document>();
    CHECK(doc->read(list_xml));
    auto plain = iterate_children(doc);
    const auto text = plain.next();
    const auto page_break = plain.next();
    const auto list = plain.next();
    CHECK(text and not text->xpath and text->text == "A");
    CHECK(page_break and not page_break->page);
    CHECK(list and list->name == "list");
    auto pending = iterate_items(doc, std::nullopt);
    CHECK(pending.next().has_value());
    CHECK(pending.next().has_value());
    CHECK(pending.next().has_value());
    CHECK(doc->read("<doclang/>"));
    CHECK_THROWS_AS(pending.next(), std::runtime_error);
  }

  void retained_list_scope()
  {
    auto doc = std::make_shared<dclg_document>();
    CHECK(doc->read(list_xml));
    auto page = iterate_items_on_page(doc, 2);
    auto scoped = iterate_items(doc, "/doclang[1]/list[1]");
    doc.reset();
    const auto first = page.next();
    CHECK(first.has_value());
    CHECK(first->xpath == "/doclang[1]/list[1]/ldiv[1]");
    CHECK(first->text == "One");
    CHECK(first->page == 2);
    CHECK(not first->bbox);
    const auto second = page.next();
    CHECK(second and second->text == "Two");
    CHECK(not page.next());
    CHECK(not page.next());
    const auto scoped_first = scoped.next();
    const auto scoped_second = scoped.next();
    CHECK(scoped_first and scoped_first->xpath == first->xpath);
    CHECK(scoped_second and scoped_second->text == "Two");
  }

  void mutation_and_bounds()
  {
    auto doc = std::make_shared<dclg_document>();
    CHECK(doc->read(
        "<doclang><text><location value='1'/><location value='2.5'/>"
        "<location value='3'/><location value='4'/>Alpha</text><text>Beta</text></doclang>"));
    auto cursor = iterate_items(doc, std::nullopt);
    const auto first = cursor.next();
    CHECK(first and first->bbox and first->bbox->at(1) == 3);
    const auto nodes = iter_nodes(*doc, std::nullopt, 2, 3);
    CHECK(nodes.size() == 2);
    CHECK(nodes[0].parent_xpath.empty());
    CHECK(nodes[1].parent_xpath == nodes[0].xpath);
    CHECK(nodes[1].text == "Alp" and nodes[1].truncated);
    CHECK(nodes[1].bbox and nodes[1].bbox->first.second == 2.5f);
    CHECK_THROWS_AS(iterate_items_on_page(doc, 0), std::invalid_argument);
    CHECK_THROWS_AS(iterate_items(doc, "/missing"), std::invalid_argument);
    CHECK_THROWS_AS(iter_nodes(*doc, std::nullopt, 0, 3), std::invalid_argument);
    CHECK_THROWS_AS(iter_nodes(*doc, std::nullopt, 1, 1048577), std::invalid_argument);
    CHECK(doc->read("<doclang/>"));
    CHECK_THROWS_AS(cursor.next(), std::runtime_error);
    CHECK(first->text == "Alpha");
  }
}

int main()
{
  return test_support::run({ { "pending list mutation", pending_list_mutation },
                             { "retained list scope", retained_list_scope },
                             { "mutation and bounds", mutation_and_bounds } });
}

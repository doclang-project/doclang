#include <doclang.hpp>
#include "test_support.h"

using namespace doclang;
namespace
{
  DoclangXDocument sample()
  {
    DoclangXDocument dclx;
    dclx.read(test_support::fixture("../conformance/annotations.dclx").string());
    return dclx;
  }
  void annotations()
  {
    auto p = sample();
    auto summary = p.overview();
    CHECK(summary.valid && summary.has_archive && summary.has_annotations);
    CHECK(summary.source_path == p.source_path() && !summary.has_summary);
    CHECK(p.properties().size() == 2 && p.entities().size() == 1);
    const auto hash = DoclangXDocument::hash("FeSe");
    CHECK(hash == UINT64_C(389609625538333940));
    CHECK(DoclangXDocument::hash(std::string_view("A\0B", 3)) != DoclangXDocument::hash("A"));
    CHECK(p.query_properties({ .type = "topic", .label = "材料", .min_conf = 0.6f }).size() == 1);
    CHECK(p.query_properties({ .label = "材料", .min_conf = 0.7f }).empty());
    CHECK(p.query_entities({ .name_contains = "Fe", .min_count = 1 }).at(0).ehash == hash);
    CHECK(p.query_entities({ .min_count = 2 }).empty());
    CHECK(p.query_instances({ .name = "absent" }).empty());
    auto rows = p.query_instances(
        { .type = "term", .xpath = "/doclang[1]/text[1]", .entity_hash = hash });
    CHECK(rows.at(0).ihash == UINT64_MAX && rows.at(0).subtype.empty());
    CHECK(rows.at(0).char_i == 0 && rows.at(0).char_j == 4);
    CHECK(p.query_relations({ .min_conf = 0.9f }).empty());
    CHECK(p.query_relations({ .name_contains = "contain", .hash_i = hash, .hash_j = UINT64_MAX })
              .size()
          == 1);
    CHECK_THROWS_AS(p.query_entities({ .name = std::string("a\0b", 3) }), InvalidArgument);
    p.read_xml("<doclang/>");
    CHECK(p.instances().empty() && rows.at(0).original == "FeSe");
  }
  void edit_tables()
  {
    DoclangXDocument p("<doclang><text>FeSe</text></doclang>");
    const auto path = "/doclang[1]/text[1]";
    PropertyRecord property{ "topic", path, "材料", 0.5f };
    InstanceRecord instance{ "term", "", path, 1.0f, 23, UINT64_MAX, 0, 4, "FeSe", "FeSe" };
    EntityRecord entity{ "term", "", "FeSe", 23, 1 };
    RelationRecord relation{ "contains", 0.8f, 23, UINT64_MAX };
    p.set_properties({ property });
    p.append_instance(instance);
    p.append_entity(entity);
    p.append_relation(relation);
    auto alias = p;
    auto old = p.properties();
    auto invalid = property;
    invalid.xpath = "/doclang[1]/text[0]";
    CHECK_THROWS_AS(p.set_properties({ property, invalid }), InvalidArgument);
    CHECK(p.properties() == old);
    property.label = "metal, \"alloy\"\n鉄";
    alias.update_property(0, property);
    CHECK(old[0].label == "材料" && p.properties()[0] == property);
    CHECK_THROWS_AS(p.update_property(1, property), OutOfRange);
    instance.char_j = 0;
    instance.char_i = 1;
    CHECK_THROWS_AS(p.update_instance(0, instance), InvalidArgument);
    CHECK(p.instances()[0].char_j == 4);
    p.delete_entity(0);
    DoclangXDocument copy;
    copy.read_bytes(p.write_bytes());
    CHECK(copy.properties() == p.properties());
    CHECK(copy.instances() == p.instances());
    CHECK(copy.relations() == p.relations());
    CHECK(copy.entities().empty());
    copy.read_bytes(copy.write_bytes());
    CHECK(copy.entities().empty());
  }

  void review_tables()
  {
    auto p = sample();
    p.append_child("/doclang[1]", Text("edit"));
    p.update_property(0, p.properties()[0]);
    p.set_instances(p.instances());
    p.set_entities(p.entities());
    p.set_relations({});
    CHECK(p.annotations_stale());
    CHECK_THROWS_AS(p.write_bytes(), StaleDclxDocument);
    p.set_properties(p.properties());
    CHECK(!p.annotations_stale());
    p.append_relation({ "new", 1.0f, 1, 2 });
    CHECK(!p.annotations_stale());
    CHECK(!p.write_bytes().empty());
  }

  void cells()
  {
    auto p = sample();
    auto cell = p.table_coordinates("/doclang[1]/table[1]/text()[3]");
    CHECK(cell && cell->first == 1 && cell->second == 0);
    CHECK(!p.table_coordinates("/doclang[1]/missing[1]"));
    CHECK(!p.last_error().empty());
    CHECK(!p.table_coordinates("/doclang[1]/text[1]"));
    CHECK(p.last_error().empty());
  }
  void stale()
  {
    auto p = sample();
    p.set(Role::summary, DoclangDocument("<doclang><text>Summary</text></doclang>"));
    p.append_child("/doclang[1]", Text("edit"));
    CHECK(p.annotations_stale() && p.sidecars_stale());
    CHECK_THROWS_AS(p.write_bytes({ .allow_stale_sidecars = true }), StaleDclxDocument);
    CHECK_THROWS_AS(p.write_bytes({ .allow_stale_annotations = true }), StaleDclxDocument);
    DoclangXDocument restored;
    restored.read_bytes(
        p.write_bytes({ .allow_stale_annotations = true, .allow_stale_sidecars = true }));
    CHECK(restored.overview().has_summary);
    CHECK(restored.instances().at(0).ihash == UINT64_MAX);
    CHECK(restored.relations().at(0).hash_j == UINT64_MAX);
  }
}
int main()
{
  return test_support::run({ { "filters and snapshots", annotations },
                             { "edit tables", edit_tables },
                             { "review tables", review_tables },
                             { "table cells", cells },
                             { "stale writes", stale } });
}

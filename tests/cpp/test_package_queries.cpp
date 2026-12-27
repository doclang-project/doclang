#include <doclang/package_queries.h>

#include "test_support.h"

using namespace doclang::native;

namespace
{
  void package_diagnostics()
  {
    dclx_document doc;
    const auto invalid = validate_package(doc, false, false);
    CHECK(not invalid.ok());
    CHECK(invalid.errors.size() == 1);
    CHECK(invalid.errors[0].code == "invalid_document");
    CHECK(invalid.errors[0].path == "document.xml");
    CHECK(not invalid.errors[0].message.empty());
    CHECK(doc.read("<doclang><text>Body</text></doclang>"));
    CHECK(validate_package(doc, false, false).ok());
    const auto stale = validate_package(doc, true, true);
    CHECK(stale.errors.size() == 2);
    CHECK(stale.errors[0].code == "stale_annotations");
    CHECK(stale.errors[1].code == "stale_sidecars");
    CHECK(stale.errors[1].path == "annotations/");
  }

  void annotation_filters()
  {
    dclx_document doc;
    CHECK(doc.read("<doclang><text>Body</text></doclang>"));
    CHECK(query_entities(doc, "", "", "", "", 0).empty());
    constexpr std::uint64_t hash = 0xfedcba9876543210ULL;
    doc.mutable_properties().emplace_back("language", "/text", "en", 0.75f);
    doc.mutable_properties().emplace_back("language", "/text", "de", 0.5f);
    doc.mutable_entities().emplace_back("term", "compound", "FeSe", hash, 2);
    doc.mutable_instances().emplace_back("term", "compound", "/text", 1.0f, hash, 7, 0, 4, "FeSe",
                                         "FeSe");
    doc.mutable_relations().emplace_back("contains", 0.8f, hash, 9);

    const auto summary = overview(doc);
    CHECK(summary.valid and summary.has_annotations);
    CHECK(summary.properties == 2 and summary.entities == 1);
    CHECK(summary.instances == 1 and summary.relations == 1);
    const auto properties = query_properties(doc, "language", "", "/text", 0.75f);
    CHECK(properties.size() == 1 and properties[0].get_label() == "en");
    CHECK(query_entities(doc, "term", "compound", "", "Se", 2).size() == 1);
    CHECK(query_entities(doc, "", "", "", "", 3).empty());
    CHECK(query_instances(doc, "", "", "", "", "/text", 1.0f, hash).size() == 1);
    CHECK(query_instances(doc, "", "", "", "", "", 0, hash - 1).empty());
    CHECK(query_relations(doc, "", "tain", 0.8f, hash, 9).size() == 1);
    CHECK(query_relations(doc, "", "", 0.0f, 9, hash).empty());
    CHECK(doc.get_properties().size() == 2);
  }
}

int main()
{
  return test_support::run({ { "package diagnostics", package_diagnostics },
                             { "annotation filters", annotation_filters } });
}

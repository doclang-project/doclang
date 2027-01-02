#include <doclang.hpp>
#include "test_support.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>

using namespace doclang;
namespace
{
  const auto contents = "<doclang version='0.7'><text>Body</text></doclang>";
  std::string zip_file(std::string_view name)
  {
    std::ifstream file(test_support::fixture("../conformance") / name, std::ios::binary);
    CHECK(file.good());
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
  }
  void parts()
  {
    DoclangDocument original(contents);
    DoclangXDocument p(original);
    original.append_child("/doclang[1]", Text("outside"));
    CHECK(p.xml() == contents);
    const std::string binary("A\0B", 3);
    p.set_source(binary, "application/pdf");
    p.set_part_bytes("assets/file.bin", binary, "application/octet-stream");
    p.set_part_bytes("assets/empty.bin", "", "application/octet-stream");
    p.set_part_text("assets/note.txt", "café", "text/plain");
    p.set_part_bytes("assets/bad.bin", std::string("a\0\xff", 3), "application/octet-stream");
    CHECK_THROWS_AS(p.get_part_text("assets/bad.bin"), InvalidArgument);
    CHECK_THROWS_AS(p.set_part_bytes("../bad", "x", "text/plain"), InvalidArgument);
    CHECK_THROWS_AS(p.set_part_text("annotations/bad", "Bad", "text/plain"), InvalidArgument);
    CHECK_THROWS_AS(p.remove_part("_rels/.rels"), InvalidArgument);
    CHECK_THROWS_AS(p.set_source("B", "invalid"), InvalidArgument);
    DoclangXDocument restored;
    restored.read_bytes(p.write_bytes());
    CHECK(restored.source_path().empty());
    CHECK(restored.get_source()->first == binary);
    CHECK(restored.get_source()->second == "application/pdf");
    CHECK(restored.get_part_bytes("assets/file.bin") == binary);
    CHECK(restored.get_part_text("assets/note.txt") == "café");
    CHECK(restored.get_part_bytes("assets/empty.bin").value().empty());
    CHECK(not restored.get_part_bytes("assets/missing"));
    CHECK(restored.has_archive());
    CHECK(std::ranges::count(restored.archive_paths(), "assets/note.txt") == 1);
    CHECK(!DoclangXDocument::annotation_paths().empty());
    restored.remove_part("assets/note.txt");
    CHECK(!restored.get_part_bytes("assets/note.txt"));
    restored.read_xml(contents);
    CHECK(!restored.get_part_bytes("assets/file.bin"));
    CHECK(restored.get_source() == p.get_source());
    restored.clear_source();
    CHECK(!restored.get_source());
    restored.set_source("", "text/plain");
    CHECK(restored.has_source() and restored.get_source()->first.empty());
    restored.clear_source();
    restored.read_xml(contents);
    CHECK(!restored.has_archive() and !restored.has_annotations());
  }
  void limits()
  {
    DoclangXDocument d;
    for(auto path : { "unsafe.dclx", "duplicate.dclx", "embedded-zero.dclx" })
      {
        CHECK_THROWS_AS(d.read_bytes(zip_file(path)), InvalidDclxDocument);
        CHECK(!d.last_error().empty());
      }
    CHECK_THROWS_AS(d.read_bytes("bad zip"), InvalidDclxDocument);
    const auto payload = zip_file("compressed.dclx");
    for(auto field : { &ArchiveLimits::max_archive_bytes, &ArchiveLimits::max_entries,
                       &ArchiveLimits::max_entry_bytes, &ArchiveLimits::max_total_bytes,
                       &ArchiveLimits::max_compression_ratio })
      {
        ArchiveLimits bounds;
        bounds.*field = 1;
        CHECK_THROWS_AS(d.read_bytes(payload, bounds), InvalidDclxDocument);
      }
    CHECK_THROWS_AS(d.read_bytes(payload), InvalidDclxDocument);
    ArchiveLimits reviewed;
    // The 10000-byte fixture occupies 28 compressed bytes.
    reviewed.max_compression_ratio = 357;
    CHECK_THROWS_AS(d.read_bytes(payload, reviewed), InvalidDclxDocument);
    ++reviewed.max_compression_ratio;
    d.read_bytes(payload, reviewed);
    CHECK(d.get_part_text("assets/large.txt")->size() == 10000);
    CHECK_THROWS_AS(d.read("missing-file.dclx"), IoError);
    d.read_bytes(zip_file("metadata.dclx"));
    auto report = d.validate_dclx();
    CHECK(!report.ok());
    CHECK(std::ranges::any_of(report.errors, [](const auto& e) {
      return e.code == "missing_source_part" and e.path == "assets/missing.png";
    }));
    d.set_part_bytes("assets/missing.png", "image", "image/png");
    d.read_bytes(d.write_bytes());
    CHECK(d.validate_dclx().ok());
  }
  void roles()
  {
    DoclangXDocument p(contents);
    DoclangDocument summary("<doclang><text>Summary</text></doclang>");
    p.set(Role::summary, summary);
    const auto toc = DoclangDocument(
        "<doclang><heading><href uri='#%2Fdoclang%5B1%5D%2Ftext%5B1%5D'/>Body</heading></doclang>");
    p.set(Role::table_of_contents, toc);
    p.set(Role::concepts, DoclangDocument("<doclang><heading>Terms</heading></doclang>"));
    p.set(Role::references, summary);
    summary.read_xml("<doclang><text>Not a heading</text></doclang>");
    auto detached = p.get(Role::summary);
    detached->read_xml("<doclang/>");
    CHECK(p.get(Role::summary)->at("/doclang[1]/text[1]") == "Summary");
    CHECK_THROWS_AS(p.set(Role::table_of_contents, summary), InvalidXml);
    CHECK(p.get(Role::table_of_contents).has_value());
    DoclangDocument alias = p;
    alias.append_child("/doclang[1]", Text("edit"));
    CHECK(p.sidecars_stale() and !p.annotations_stale());
    CHECK_THROWS_AS(p.write_bytes(), StaleDclxDocument);
    CHECK(p.last_error().find("sidecars") != std::string::npos);
    CHECK_THROWS_AS(p.write_bytes({ .allow_stale_annotations = true }), StaleDclxDocument);
    CHECK(p.sidecars_stale());
    auto archive = p.write_bytes({ .allow_stale_sidecars = true });
    CHECK(!p.sidecars_stale());
    DoclangXDocument other;
    other.read_bytes(archive);
    for(auto role : { Role::summary, Role::references, Role::concepts, Role::table_of_contents })
      {
        CHECK(other.get(role).has_value());
        other.clear(role);
        CHECK(!other.get(role));
      }
    CHECK(!other.has_annotations());
    auto saved = p.get(Role::summary);
    p.clear(Role::summary);
    CHECK(saved->at("/doclang[1]/text[1]") == "Summary");
  }
  void generated_toc()
  {
    DoclangXDocument doc("<doclang><heading>One</heading><group><heading level='2'>Two</heading>"
                         "<picture><caption>Chart</caption></picture></group></doclang>");
    CHECK(doc.create_toc());
    auto original = doc.get(Role::table_of_contents);
    CHECK(original.has_value());
    CHECK(original->at("/doclang[1]/heading[2]", "text") == "Two");
    CHECK(!doc.create_toc(false, true));
    doc.erase("/doclang[1]/heading[1]");
    CHECK(doc.sidecars_stale());
    CHECK(!doc.create_toc());
    CHECK(doc.sidecars_stale());
    CHECK(doc.create_toc(false, true, true));
    CHECK(!doc.sidecars_stale());
    CHECK(original->at("/doclang[1]/heading[1]", "text") == "One");
    DoclangXDocument copy;
    copy.read_bytes(doc.write_bytes());
    auto toc = copy.get(Role::table_of_contents);
    CHECK(toc.has_value());
    CHECK(toc->at("/doclang[1]/heading[1]", "text") == "Two");
    CHECK(toc->at("/doclang[1]/heading[2]", "text") == "Chart");
    CHECK(copy.validate_dclx().ok());
  }

  void files()
  {
    const auto path
        = std::filesystem::temp_directory_path()
          / ("doclang-sdk-"
             + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
             + ".dclx");
    DoclangXDocument original(contents);
    original.write(path.string());
    {
      // The lazy archive reader keeps its file open for the handle's lifetime.
      DoclangXDocument restored;
      restored.read(path.string());
      CHECK(restored.source_path() == path.string());
      CHECK(restored.at("/doclang[1]/text[1]") == "Body");
    }
    CHECK(std::filesystem::remove(path));
  }
}
int main()
{
  return test_support::run({ { "binary data", parts },
                             { "paths and limits", limits },
                             { "roles", roles },
                             { "generate TOC", generated_toc },
                             { "files", files } });
}

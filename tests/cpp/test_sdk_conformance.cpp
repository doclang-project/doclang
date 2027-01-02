#include <doclang.hpp>
#include "spec_cases.h"
using namespace doclang;

int main()
{
  {
    std::ifstream input(test_support::fixture("../conformance/utf16.dclg"), std::ios::binary);
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    DoclangXDocument doc(xml);
    CHECK(doc.validate().ok());
    CHECK(doc.xml() == xml && doc.at("/doclang[1]/heading[1]", "text") == "Caf\xc3\xa9\r");
    doc.read_bytes(doc.write_updated_bytes());
    CHECK(doc.xml() == xml);
  }
  {
    auto report = [] {
      DoclangXDocument doc;
      doc.read(test_support::fixture("../conformance/diagnostics.dclg").string());
      return doc.validate_archive();
    }();
    CHECK(report.loaded && report.complete && !report.ok() && report.scope == "archive");
    CHECK(report.issues.size() == 4 && report.xsd_errors.size() == 2);
    std::size_t archive_errors = 0;
    for(const auto& issue : report.issues)
      {
        CHECK(issue.part == "document.xml" && issue.spec_version == "0.12"
              && issue.severity == "error");
        if(issue.phase == "archive")
          {
            CHECK((issue.code == "missing_source_part"
                   && issue.xpath == "/doclang[1]/picture[1]/src[1]")
                  || (issue.code == "invalid_source_uri"
                      && issue.xpath == "/doclang[1]/picture[2]/src[1]"));
            ++archive_errors;
          }
      }
    CHECK(archive_errors == 2);
  }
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
    auto full = doc.validate_archive();
    CHECK(full.ok() && full.complete && full.issues.size() == 2);
    CHECK(full.issues[0].code == "unreferenced_part" && full.issues[0].severity == "warning");
    doc.bind_source(info.part_path);
    CHECK(!doc.source_info()->name);
    doc.read_bytes(doc.write_bytes());
    CHECK(doc.get_source()->first
          == std::string("%PDF-1.7\nA\0\xff"
                         "B\r\n",
                         15));
  }
  {
    std::ifstream input(test_support::fixture("../conformance/index.dclg"), std::ios::binary);
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    auto index = DoclangDocument(xml).document_index();
    auto thread = index.thread_at("text", 8);
    CHECK(thread.text == "alpha\nbeta" && thread.fragments.at(1).page == 2);
    CHECK(index.headings({ .with_tables = true }).at(1).label == "Results");
    auto cell = index.at("/doclang[1]/surface[1]/table[1]/fcel[1]", true);
    CHECK(cell.text == "42" && cell.head.description == "Sample" && cell.resolutions.at(0) == 512
          && cell.locations.at(0) == -2);
    auto turns = index.iter_elements({ .kind = "turn", .page = 2 });
    auto turn = turns.next().value();
    CHECK(turn.text == "Hello" && turn.marker == "Narrator" && !turns.next());
  }
  {
    std::ifstream input(test_support::fixture("../conformance/tables.dclg"), std::ios::binary);
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    DoclangXDocument doc(xml);
    auto index = doc.document_index();
    auto grid = index.table_at("/doclang[1]/table[2]", true);
    CHECK(grid.info().complete && grid.info().rows == 6 && grid.info().columns == 3);
    CHECK(grid.fragments().size() == 2 && grid.diagnostics().empty());
    CHECK(grid.position_at(2, 2).token == "xcel");
    CHECK(grid.cell_at(2, 2) == grid.cell_at(1, 1));
    CHECK(grid.cell_at(2, 2).element.head.description == "Both quarters");
    CHECK(grid.headers_at(2, 2).size() == 5 && grid.headers_at(2, 2).at(4).text == "West");
    for(auto& cell : grid.cells())
      {
        auto coords = doc.table_coordinates(cell.xpath);
        CHECK(coords && coords->first == cell.local_row && coords->second == cell.local_column);
      }
    auto nested = grid.cell_at(5, 2).components.at(0);
    CHECK(index.table_at(nested).position_at(0, 0).text == "inner");
    CHECK(index.table_at("/doclang[1]/index[1]").cell_at(0, 0).text == "A");
    CHECK(index.table_at("/doclang[1]/picture[1]/tabular[1]").cell_at(0, 0).text == "A");
  }
  for(auto group : { "language", "contexts" })
    {
      for(auto& row : test_support::cases(group))
        {
          for(std::size_t i = 1; i <= 2; ++i)
            {
              auto report = validate_xml("<doclang version='0.12'>" + row[i] + "</doclang>");
              CHECK(report.loaded && report.complete && report.ok() == (i == 1));
            }
        }
    }
  {
    DoclangXDocument doc;
    doc.read(test_support::fixture("../conformance/outline.dclg").string());
    auto index = doc.document_index();
    const auto body = doc.headings();
    CHECK(body.size() == 4 && body == index.headings());
    CHECK(body[1].label == "B" && body[1].parent_xpath == body[0].xpath);
    CHECK(body[2].parent_xpath == body[1].xpath && body[3].parent_xpath == body[0].xpath);
    const HeadingOptions options{ .with_nested = true };
    auto all = index.headings(options);
    CHECK(all.size() == 8 && all == doc.headings(options));
    CHECK(all[1].level == 1 && all[1].depth == 2 && all[1].parent_xpath == body[0].xpath);
    CHECK(all[5] == body[1]);
    CHECK(doc.create_toc());
    CHECK(doc.get(Role::table_of_contents)->headings().size() == body.size());
    CHECK(doc.create_toc(false, false, true, true));
    auto toc = doc.get(Role::table_of_contents)->headings();
    CHECK(toc.size() == all.size() && toc[5].parent_xpath == toc[0].xpath);
  }
  {
    DoclangXDocument doc;
    doc.read(test_support::fixture("../conformance/structured.dclg").string());
    auto index = doc.document_index();
    CHECK(index.item_text("/doclang[1]/table[1]/fcel[1]") == "[Map]");
    CHECK(index.item_text("/doclang[1]/table[1]/fcel[2]") == "[Map]");
    CHECK(index.at("/doclang[1]/table[1]/fcel[2]", true).text.empty());
    CHECK(index.at("/doclang[1]/table[1]/text[5]").text == "Map");
    CHECK(index.item_text("/doclang[1]/table[1]/fcel[4]") == "A B");
    CHECK(index.item_text("/doclang[1]/list[1]/ldiv[1]") == "FirstSecond");
    CHECK(index.item_text("/doclang[1]/track[1]/bdiv[1]") == "OneTwo");
    CHECK(index.item_text("/doclang[1]/track[1]/voice[1]") == "ThreeFour");
  }
  {
    DoclangXDocument doc;
    doc.read(test_support::fixture("../conformance/items.dclg").string());
    auto index = doc.document_index();
    doc.read_xml("<doclang/>");
    const auto item = "/doclang[1]/list[1]/ldiv[1]";
    CHECK(index.item_text(item) == "See x2 now");
    CHECK(index.at(item, true).text == "See now");
    CHECK(index.at("/doclang[1]/list[1]/formula[1]").text == "x2");
    CHECK(index.item_text("/doclang[1]/list[1]/ldiv[2]") == "A+B");
    CHECK(index.item_text("/doclang[1]/table[1]/fcel[1]") == "ABC");
    CHECK(index.item_text("/doclang[1]/track[1]/voice[1]") == "Try y next");
    CHECK_THROWS_AS(index.item_text("/doclang[1]/list[1]"), OutOfRange);
  }
  {
    DoclangXDocument doc;
    doc.read(test_support::fixture("../conformance/quad.dclg").string());
    const auto path = "/doclang[1]/text[1]";
    const auto box = "/doclang[1]/text[2]";
    const Quad corners{ { { 42, 10 }, { 50, 18 }, { 32, 36 }, { 24, 28 } } };
    CHECK(doc.quad(path) == corners && !doc.quad(box));
    const auto before = doc.revision();
    doc.set_quad(path, corners);
    doc.set_quad(box, std::nullopt);
    CHECK_THROWS_AS(doc.set_quad(box, Quad{}), InvalidArgument);
    CHECK(doc.revision() == before);
    const Quad mixed{ { { 100, 10 }, { 80, 10 }, { 80, 80 }, { 10, 80 } } };
    const Quad scales{ { { 1000, 100 }, { 100, 100 }, { 100, 100 }, { 100, 100 } } };
    doc.set_quad(box, mixed, scales);
    CHECK(doc.quad(box) == mixed && doc.validate().ok());
    const BoundingBox bounds{ 10, 10, 80, 80 };
    CHECK(doc.bounding_box(box) == bounds);
    DoclangDocument copy(doc.xml());
    copy.set_quad(box, mixed);
    CHECK(copy.quad(box) == mixed && copy.xml() == doc.xml());
    copy.set_quad(box, std::nullopt);
    CHECK(!copy.quad(box) && !copy.bounding_box(box) && copy.at(box) == "Box");
  }
  const auto virtuals = test_support::cases("virtual");
  CHECK(virtuals.size() == 5);
  for(const auto& row : virtuals)
    {
      const auto& host = row[0];
      auto body = "<" + host + ">" + row[1] + "</" + host + ">";
      std::string parent = "/doclang[1]";
      if(host == "tabular")
        {
          body = "<picture class=\"chart\">" + body + "</picture>";
          parent += "/picture[1]";
        }
      DoclangDocument doc("<doclang>" + body + "</doclang>");
      CHECK(doc.at(parent + "/" + host + "[1]", "text") == row[2] + "\n" + row[3]);
    }
  const auto h = "/doclang[1]/heading[1]";
  for(auto& row : test_support::cases("readings"))
    {
      DoclangXDocument doc("<doclang><heading>" + row[1] + "</heading></doclang>");
      CHECK(doc.at(h, "text") == row[2]);
      auto verify = [&]() {
        auto index = doc.document_index();
        auto current = index.at(h);
        CHECK(index.info().complete && index.diagnostics().empty());
        CHECK(current.text == row[2] && index.span_matches(h, 0, current.length, row[2]));
        CHECK(doc.headings() == index.headings());
        std::string runs;
        for(const auto& run : current.runs)
          {
            if(!runs.empty())
              {
                runs += ",";
              }
            runs += (run.xpath == h ? "self" : index.at(run.xpath).tag) + ":"
                    + std::to_string(run.start) + "-" + std::to_string(run.end);
          }
        CHECK(runs == row[3]);
      };
      verify();
      auto old = doc.document_index();
      auto live = doc.iter_elements();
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
      verify();
      doc.undo(changed);
      verify();
      CHECK_THROWS_AS(live.next(), StaleCursor);
      CHECK(old.at(h).head.heading_level == 1);
      auto stream = old.iter_elements({ .limit = 1 });
      CHECK(stream.next()->tag == "doclang" && !stream.next()
            && stream.status().traversal_truncated);
      stream.resume(1);
      CHECK(stream.next()->text == row[2]);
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
      verify();
      doc.set_label(h, std::nullopt);
      CHECK(doc.at(h, "text") == row[2]);
      verify();
      doc.set_heading_level(h, 2);
      CHECK(doc.create_toc());
      for(int i = 0; i < 2; ++i)
        {
          doc.read_bytes(doc.write_bytes());
          verify();
          CHECK(doc.at(h, "text") == row[2]);
          CHECK(doc.get(Role::table_of_contents)->at(h, "text") == row[2]);
        }
    }
  auto report = validate_xml("<doclang/>", { .spec_version = "0.10" });
  CHECK(report.complete && !report.declared_version && report.effective_version == "0.10");
  CHECK(report.issues.size() == 1 && report.issues[0].code == "version.missing");
}

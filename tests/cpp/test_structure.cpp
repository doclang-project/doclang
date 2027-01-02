#include <doclang/structure/groups.h>
#include <doclang/structure/normalize.h>
#include <doclang/structure/archive.h>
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
  void diagnostics()
  {
    for(size_t count : { 128, 256, 512 })
      {
        std::string body;
        for(size_t i = 0; i < count; ++i)
          {
            body += "<text><xref thread_id='1'/>A</text>";
          }
        dclg_document doc;
        CHECK(doc.read(document(body)));
        validation_detail::rule_counts work;
        auto issues = validate_schematron(doc.xml(), true, default_doclang_version, &work);
        CHECK(issues.size() == count);
        CHECK(issues.back().location == "/doclang[1]/text[" + std::to_string(count) + "]/xref[1]");
        CHECK(work.elements == count * 2 + 1 && work.siblings == count * 2
              && work.diagnostic_steps == count * 3);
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
  void merge_scaling()
  {
    for(std::size_t n : { 64, 128, 256 })
      {
        std::string body;
        for(std::size_t i = 1; i <= n; ++i)
          {
            auto id = std::to_string(i);
            body += "<text><thread thread_id='" + id + "'/>A</text><text><xref thread_id='" + id
                    + "'/>X</text>";
          }
        dclg_document doc;
        const auto original = document(body);
        CHECK(doc.read(original));
        structure::work counts;
        structure::transaction tx(doc, { .keep_inverse = true, .stats = &counts });
        std::vector<structure::target> selected;
        for(std::size_t i = n; i; --i)
          {
            auto id = tx.tree.paths->resolve("/doclang[1]/text[" + std::to_string(2 * i - 1) + "]",
                                             &counts);
            selected.push_back({ id });
            selected.push_back({ id });
          }
        structure::work rejected;
        structure::transaction conflict(doc, { .stats = &rejected });
        structure::connect(conflict, selected, {});
        auto blocked = conflict.finish();
        CHECK(!blocked.conflict.empty() && !blocked.changed && doc.raw() == original);
        CHECK(rejected.builds == 0 && rejected.components == n);
        CHECK(rejected.conflict_members == n && rejected.conflict_references == n);
        CHECK(blocked.members.size() == n && blocked.incoming.size() == n);
        structure::connect(tx, selected, "1");
        auto report = tx.finish();
        CHECK(counts.steps == 2 * n && counts.components == n - 1);
        CHECK(counts.changed_members == n - 1 && counts.changed_references == n - 1);
        CHECK(counts.builds == 1 && counts.copied == doc.raw().size());
        CHECK(doc.threads().ids.size() == 1 && doc.threads().groups.at("1").members.size() == n);
        structure::transaction::undo(doc, report);
        CHECK(doc.raw() == original);
      }
  }
  void section_scaling()
  {
    for(std::size_t n : { 50, 100, 200 })
      {
        std::string body;
        for(std::size_t i = 1; i <= n; ++i)
          {
            body += "<heading level='" + std::to_string(i) + "'>X";
          }
        for(std::size_t i = 0; i < n; ++i)
          {
            body += "</heading>";
          }
        for(std::size_t i = 0; i < n; ++i)
          {
            body += "<page_break/>";
          }
        dclg_document doc;
        CHECK(doc.read(document(body + "<heading>Y</heading>")));
        const auto& tree = doc.threads();
        structure::work stats;
        const structure::analysis outline(tree, &stats);
        CHECK(outline.max_depth == n && !outline.flat && outline.nested);
        CHECK(stats.section_nodes == n * 2 + 2 && stats.pushes == n + 1 && stats.pops == n);
        CHECK(stats.path_bytes == 0);
        for(const auto& s : outline.sections)
          {
            CHECK(read_block(tree.elements[s.id].node).text.size() == 1);
          }
        const auto path = tree.paths->path(n + 1, &stats);
        CHECK(stats.path_bytes == path.size() && path.size() == 11 + 11 * n);
        const auto entries = headings(doc);
        CHECK(entries.size() == n + 1 && entries.back().parent_xpath.empty());
        CHECK(entries.back().page == n + 1);
      }
  }
  void normalize_scaling()
  {
    for(std::size_t n : { 50, 100, 200 })
      {
        std::string body;
        for(std::size_t i = 1; i <= n; ++i)
          {
            body += "<heading level='" + std::to_string(i) + "'>X</heading><text>P</text>";
          }
        const auto original = document(body);
        dclg_document doc;
        CHECK(doc.read(original));
        for(bool nested : { true, false })
          {
            structure::work work;
            structure::transaction tx(doc, { .stats = &work });
            structure::normalize(tx, nested);
            CHECK(tx.finish().changed);
            CHECK(work.builds == 1 && work.copied == doc.raw().size());
            CHECK(work.title_bytes == 2 * n && work.section_nodes == 2 * (2 * n + 1));
            CHECK(work.pushes == 2 * n && work.path_bytes == 0);
            CHECK(structure::analysis(doc.threads()).nested == nested);
            structure::work second;
            structure::transaction no_op(doc, { .stats = &second });
            structure::normalize(no_op, nested);
            CHECK(!no_op.finish().changed && second.builds == 0 && second.copied == 0);
          }
        CHECK(doc.raw() == original);
      }
  }
  void many_pages()
  {
    for(std::size_t n : { 64, 128, 256 })
      {
        std::string body = "<text>A</text>";
        for(std::size_t i = 1; i < n; ++i)
          {
            body += "<page_break/><text>A</text>";
          }
        const auto original = document(body);
        dclg_document doc;
        CHECK(doc.read(original));
        structure::work stats;
        structure::transaction wrap(doc, { .stats = &stats });
        structure::group_range(wrap, 2, 2 * n);
        auto report = wrap.finish();
        CHECK(report.thread_id == "1" && doc.threads().groups.at("1").members.size() == n);
        CHECK(stats.builds == 1 && stats.copied == doc.raw().size());
        const auto grouped = stats.copied;
        structure::transaction release(doc, { .stats = &stats });
        structure::ungroup(release, 2, true);
        release.finish();
        CHECK(doc.raw() == original);
        CHECK(stats.builds == 2 && stats.copied == original.size() + grouped);
      }
  }
  void archive_scaling()
  {
    const std::string root = "/doclang[1]/heading[1]";
    for(std::size_t n : { 32, 64, 128 })
      {
        std::string body = "<heading>" + std::string(n, 'A') + "</heading>", links;
        std::vector<base_property> properties;
        std::vector<base_instance> instances;
        std::size_t path_bytes = 0;
        for(std::size_t i = n; i; --i)
          {
            body += "<heading level='2'>B</heading>";
            auto path = "/doclang[1]/heading[" + std::to_string(i + 1) + "]";
            properties.emplace_back("topic", path, "tag", .5f);
            instances.emplace_back("word", "tag", path, .5f, i, i, 0, 1, "B", "B");
            // The same long title is referenced by n instances. It must be
            // read once per tree, independently of the number of rows.
            instances.emplace_back("word", "tag", root, .5f, i, i, 0, 1, "A", "A");
            links += "<heading><href uri='" + navigation::target_uri(path) + "'/>Named</heading>";
            path_bytes += 3 * (root + "/heading[" + std::to_string(i) + "]").size() + root.size();
          }
        dclx_document doc;
        dclg_document toc;
        CHECK(doc.read_xml(document(body)));
        CHECK(toc.read(document(links)));
        CHECK(doc.set(dclx_role::TABLE_OF_CONTENTS, toc));
        doc.edit_properties().set(std::move(properties), doc.generation());
        doc.edit_instances().set(std::move(instances), doc.generation());
        structure::work counts;
        structure::transaction tx(doc, { .keep_inverse = true, .stats = &counts });
        structure::normalize(tx, true);
        auto report = structure::finish(tx, &doc);
        CHECK(report.changed && !doc.annotations_stale() && !doc.sidecars_stale());
        CHECK(counts.steps == 8 * n && counts.title_bytes == 4 * n
              && counts.path_bytes == path_bytes);
        CHECK(counts.builds == 1 && counts.copied == doc.raw().size());
        CHECK(doc.get_instances().front().get_xpath()
              == root + "/heading[" + std::to_string(n) + "]");
        CHECK(doc.get_properties().back().get_xpath() == root + "/heading[1]");
        CHECK(doc.get_toc().value()->raw().find(navigation::target_uri(root + "/heading[1]"))
              != std::string::npos);
        report.archive_inverse->undo(doc, report);
        CHECK(doc.raw() == document(body) && doc.get_toc().value()->raw() == document(links));
      }
  }
  void identity_translation()
  {
    for(std::size_t n : { 64, 128, 256 })
      {
        dclx_document doc;
        CHECK(doc.read_xml(document(
            "<heading>A</heading><text>same</text><heading>B</heading><text>same</text>")));
        auto path = std::string("/doclang[1]/heading[1]");
        std::vector<base_property> properties;
        for(size_t i = 0; i < n; ++i)
          {
            properties.emplace_back("topic", path, std::to_string(i), .5f);
          }
        doc.edit_properties().set(std::move(properties), doc.generation());
        dclg_document toc;
        CHECK(toc.read(document("<heading level='4'><href uri='" + navigation::target_uri(path)
                                + "'/>Curated</heading>")));
        CHECK(doc.set(dclx_role::TABLE_OF_CONTENTS, toc));
        structure::work stats;
        structure::transaction tx(doc, { .keep_inverse = true, .stats = &stats });
        structure::group_range(tx, 2, 3);
        auto report = structure::finish(tx, &doc);
        auto moved = std::string("/doclang[1]/group[1]/heading[1]");
        CHECK(report.translate(path) == moved);
        CHECK(stats.steps == 2 * (n + 1));
        CHECK(doc.at(path, "text") == "B" && doc.at(moved, "text") == "A");
        CHECK(doc.get_properties().at(n - 1).get_xpath() == moved);
        CHECK(doc.get_toc().value()->raw().find(navigation::target_uri(moved))
              != std::string::npos);
        report.archive_inverse->undo(doc, report);
        CHECK(doc.get_properties().front().get_xpath() == path);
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
                             { "diagnostics", diagnostics },
                             { "whole component merge", merge_scaling },
                             { "sections", section_scaling },
                             { "normalize", normalize_scaling },
                             { "page continuations", many_pages },
                             { "archive identity", identity_translation },
                             { "archive scaling", archive_scaling },
                             { "bulk resolution", scaling } });
}

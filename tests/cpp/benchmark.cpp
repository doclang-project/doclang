// One process per sample. The Python driver constructs and independently
// verifies the fixtures. All timings come from the production core.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif
#include <doclang/dclx_queries.h>
#include <doclang/index_table.h>
#include <doclang/structure/archive.h>
#include <doclang/structure/groups.h>
#include <doclang/structure/normalize.h>

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
  using namespace doclang::native;
  using clock_type = std::chrono::steady_clock;
  namespace fs = std::filesystem;

  void require(bool ok, std::string_view error)
  {
    if(!ok)
      {
        throw std::runtime_error(std::string(error));
      }
  }

  std::size_t peak_bytes()
  {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    require(GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)),
            "peak working set");
    return counters.PeakWorkingSetSize;
#else
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0, "getrusage");
#ifdef __APPLE__
    return usage.ru_maxrss;
#else
    return static_cast<std::size_t>(usage.ru_maxrss) * 1024;
#endif
#endif
  }

  double ms(clock_type::duration elapsed)
  {
    return std::chrono::duration<double, std::milli>(elapsed).count();
  }

  template <typename Action> double time_ms(Action action)
  {
    auto start = clock_type::now();
    action();
    return ms(clock_type::now() - start);
  }

  void measure_structure(const fs::path& input, const fs::path& output, std::size_t count,
                         std::size_t requests, bool verify)
  {
    namespace st = doclang::native::structure;
    dclx_document doc;
    const auto parse = time_ms([&] { require(doc.read_file(input, {}), "structure fixture"); });
    const bool zipped = input.extension() == ".dclx";
    auto reads = [&] { return zipped ? doc.artifacts().parts_read() : 0; };
    const auto opened = reads();
    st::work work;
    st::options opts{ .stats = &work };
    auto path = [](std::size_t i) { return "/doclang[1]/text[" + std::to_string(i) + "]"; };
    auto connect = [&](bool change) {
      st::transaction tx(doc, opts);
      std::vector<st::target> members;
      // Repeated paths and reverse order must not multiply walks or assignments.
      for(auto i = requests; i; --i)
        {
          auto target = path(2 * (i * count / requests) - 1);
          members.push_back({ tx.tree.paths->resolve(target, &work) });
          members.push_back({ tx.tree.paths->resolve(target, &work) });
        }
      if(requests == 1)
        {
          st::assign(tx, members.front(), false, "1");
        }
      else
        {
          st::connect(tx, members, {});
        }
      auto report = st::finish(tx, &doc);
      require(report.changed == change && report.thread_id == "1", "thread assignment");
    };
    const auto link = time_ms([&] { connect(true); });
    const auto repeat = time_ms([&] { connect(false); });
    auto group = time_ms([&] {
      st::transaction tx(doc, opts);
      st::group_range(tx, tx.tree.paths->resolve("/doclang[1]/heading[1]", &work),
                      tx.tree.paths->resolve(path(2 * count), &work));
      auto report = st::finish(tx, &doc);
      require(report.groups.size() == count && report.thread_id == "2", "page groups");
      st::transaction undo(doc, opts);
      st::ungroup(undo, undo.tree.paths->resolve(report.groups.front(), &work), true);
      require(st::finish(undo, &doc).changed, "page continuations");
    });
    auto nest = time_ms([&] {
      st::transaction tx(doc, opts);
      st::normalize(tx, true);
      require(st::finish(tx, &doc).changed, "section nesting");
    });
    auto flat = time_ms([&] {
      st::transaction tx(doc, { .keep_inverse = true, .stats = &work });
      st::normalize(tx, false);
      auto edit = st::finish(tx, &doc);
      require(edit.changed && edit.archive_inverse, "section flattening");
      edit.archive_inverse->undo(doc, edit);
    });
    require(doc.threads().groups.at("1").members.size() == requests, "lost members");
    require(st::analysis(doc.threads()).nested, "lost section hierarchy");
    auto before = reads();
    archive::write_stats saved;
    auto save = time_ms([&] {
      if(zipped)
        {
          require(doc.write_file(output, false, false, verify, false, &saved), "preserving save");
        }
      else
        {
          std::ofstream stream(output, std::ios::binary);
          stream.exceptions(std::ios::failbit | std::ios::badbit);
          stream << doc.raw();
          stream.close();
        }
    });
    std::cout << "{\"parse\":" << parse << ",\"connect\":" << link << ",\"repeat\":" << repeat
              << ",\"group_ungroup\":" << group << ",\"nest\":" << nest
              << ",\"flatten_undo\":" << flat << ",\"save\":" << save
              << ",\"peak_bytes\":" << peak_bytes() << ",\"steps\":" << work.steps
              << ",\"builds\":" << work.builds << ",\"emitted\":" << work.copied
              << ",\"section_nodes\":" << work.section_nodes << ",\"pushes\":" << work.pushes
              << ",\"pops\":" << work.pops << ",\"title_bytes\":" << work.title_bytes
              << ",\"path_bytes\":" << work.path_bytes << ",\"size\":" << fs::file_size(output)
              << ",\"open_reads\":" << opened << ",\"other_reads\":" << before - opened
              << ",\"save_reads\":" << reads() - before << ",\"copied\":" << saved.copied
              << ",\"encoded\":" << saved.encoded << ",\"verified\":" << saved.verified << "}\n";
  }

  void measure(const fs::path& input, const fs::path& output, std::string_view shape,
               std::size_t count, std::size_t requests, bool verify)
  {
    require(requests > 0 && requests <= count, "edit count out of range");
    if(shape == "structure")
      {
        measure_structure(input, output, count, requests, verify);
        return;
      }
    const bool table = shape == "table";
    const bool located = shape == "located";
    const bool zipped = input.extension() == ".dclx";
    std::vector<property_edit> changes;
    std::vector<std::string> paths;
    for(std::size_t i = 1; i <= count; ++i)
      {
        paths.push_back((table ? "/doclang[1]/table[1]/text[" : "/doclang[1]/text[")
                        + std::to_string(i) + "]");
      }
    for(std::size_t i = 1; i <= requests; ++i)
      {
        changes.push_back({ paths.at(i * count / requests - 1), edit_property::label, "reviewed" });
      }

    auto owner = std::make_shared<dclx_document>();
    auto& doc = *owner;
    auto parse = time_ms([&] {
      if(!doc.read_file(input, {}))
        {
          throw std::runtime_error(doc.get_last_error());
        }
    });
    auto reads = [&] { return zipped ? doc.artifacts().parts_read() : 0; };
    auto opened = reads();
    double selected = 0;
    if(zipped)
      {
        selected = time_ms([&] {
          const auto info = doc.source_metadata();
          require(info && info->part == "source.bin" && info->size > 0, "missing original");
          auto data = doc.get_part_bytes("preview.bin");
          require(data && data->size() == 262144 && data->front() == std::byte{ 'P' },
                  "selected part");
        });
      }
    auto after_read = reads();

    edit_stats stats;
    auto batch = time_ms([&] {
      auto result = doc.apply_edits(changes, { .stats = &stats });
      require(result.changes.size() == requests
                  && result.revision_after == result.revision_before + 1,
              "incomplete batch");
    });
    auto validation = time_ms([&] {
      if(zipped)
        {
          auto report = validate_dclx(doc, false, false);
          if(!report.ok())
            {
              throw std::runtime_error(report.errors.front().message);
            }
        }
      else
        {
          auto report = doc.validate();
          if(!report.ok())
            {
              throw std::runtime_error(report.first_error());
            }
        }
    });

    std::shared_ptr<const document_index> index;
    auto build = time_ms([&] { index = doc.index({}); });
    require(index->diagnostics.empty(), "index diagnostics");
    std::optional<table_view> grid;
    double grid_ms = 0;
    if(table)
      {
        grid_ms = time_ms([&] { grid.emplace(index, "/doclang[1]/table[1]", false); });
        require(grid->diagnostics.empty() && grid->columns == 20 && grid->cells.size() == count,
                "incorrect grid");
      }
    for(std::size_t i = 0; i < count; ++i)
      {
        auto expected = "AB" + std::to_string(i + 1);
        const auto& item = index->at(paths[i]);
        require(item.text == expected && item.runs.size() == 3, "reading changed");
        if(located)
          {
            require(item.bounds && *item.bounds == std::array<float, 4>{ 1, 2, 3, 4 }
                        && item.resolutions == std::vector<double>(4, 512),
                    "unexpected geometry");
          }
        require(!grid || grid->cells[i].text == expected, "cell reading changed");
      }
    double elements = 0, items = 0;
    if(located)
      {
        elements = time_ms([&] {
          element_cursor cursor(owner, {});
          std::size_t seen = 0;
          while(auto row = cursor.next())
            {
              seen += row->bounds.has_value();
            }
          require(seen == count && cursor.info().complete, "element geometry");
        });
        items = time_ms([&] {
          auto cursor = iterate_items(owner, std::nullopt);
          std::size_t seen = 0;
          while(auto item = cursor.next())
            {
              seen += item->bbox.has_value();
            }
          require(seen == count, "item geometry");
        });
      }
    constexpr std::size_t lookups = 10000;
    std::size_t found = 0;
    auto query = time_ms([&] {
      for(std::size_t i = 0; i < lookups; ++i)
        {
          const auto& path = changes[i % changes.size()].xpath;
          found += index->at(path).head.label == "reviewed";
        }
    });
    require(found == lookups, "indexed label mismatch");

    auto before_save = reads();
    archive::write_stats saved;
    auto save = time_ms([&] {
      if(zipped)
        {
          if(!doc.write_file(output, false, false, verify, false, &saved))
            {
              throw std::runtime_error(doc.get_last_error());
            }
        }
      else
        {
          // A clean byte view after the exact edit. Include materialization,
          // writing and close in total save, as for the archive path.
          auto xml = doc.raw();
          std::ofstream out(output, std::ios::binary);
          out.exceptions(std::ios::failbit | std::ios::badbit);
          out.write(xml.data(), static_cast<std::streamsize>(xml.size()));
          out.close();
        }
    });
    std::cout << "{\"parse\":" << parse << ",\"read\":" << selected
              << ",\"resolve\":" << ms(stats.resolve)
              << ",\"edit\":" << batch - ms(stats.resolve + stats.assemble)
              << ",\"serialize\":" << ms(stats.assemble) << ",\"batch\":" << batch
              << ",\"validate\":" << validation << ",\"index\":" << build << ",\"grid\":" << grid_ms
              << ",\"iter_elements\":" << elements << ",\"iterate_items\":" << items
              << ",\"lookup\":" << query << ",\"save\":" << save
              << ",\"peak_bytes\":" << peak_bytes() << ",\"size\":" << fs::file_size(output)
              << ",\"walks\":" << stats.traversals << ",\"visited\":" << stats.visited
              << ",\"open_reads\":" << opened << ",\"selected_reads\":" << after_read - opened
              << ",\"other_reads\":" << before_save - after_read
              << ",\"save_reads\":" << reads() - before_save << ",\"copied\":" << saved.copied
              << ",\"encoded\":" << saved.encoded << ",\"verified\":" << saved.verified << "}\n";
  }
}

int main(int argc, char** argv)
{
  try
    {
      require(argc == 8,
              "usage: doclang_benchmark input first-output repeat-output shape count edits verify");
      auto input = std::filesystem::path(argv[1]);
      for(int pass = 2; pass <= 3; ++pass)
        {
          auto output = std::filesystem::path(argv[pass]);
          require(!std::filesystem::exists(output), "output already exists");
          measure(input, output, argv[4], std::stoull(argv[5]), std::stoull(argv[6]),
                  std::string_view(argv[7]) == "1");
        }
      return 0;
    }
  catch(const std::exception& e)
    {
      std::cerr << e.what() << '\n';
      return 1;
    }
}

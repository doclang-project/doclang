#include <doclang/archive.h>

#include "test_support.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace doclang::native;

namespace
{
  void lazy_copy()
  {
    archive zip;
    CHECK(zip.load_from_file(test_support::fixture("../conformance/original.dclx"), {}));
    CHECK(zip.parts_read() == 0);
    archive::bytes_type bytes;
    archive::write_stats stats;
    CHECK(zip.write_to_memory(bytes, false, &stats));
    CHECK(stats.copied == 6 && !stats.encoded && zip.parts_read() == 0);
    zip.set_text("document.xml", "<doclang/>");
    CHECK(zip.write_to_memory(bytes, false, &stats));
    CHECK(stats.copied == 5 && stats.encoded == 1 && zip.parts_read() == 0);
    CHECK(zip.write_to_memory(bytes, true, &stats));
    CHECK(zip.parts_read() == 5 && stats.verified == 5);
    std::ostringstream closed;
    closed.setstate(std::ios::badbit);
    zip_detail::output out;
    out.file = &closed;
    CHECK_THROWS_AS(zip.write(out), std::runtime_error);
    CHECK(zip.write_to_memory(bytes));
  }

  void round_trip_and_preservation()
  {
    archive original;
    original.set_text("document.xml", "<doclang/>");
    original.set_text("assets/note.txt", "keep me");
    const std::vector<std::byte> opaque{ std::byte{ 0 }, std::byte{ 255 } };
    original.set_bytes("assets/data.bin", opaque);
    archive::bytes_type buffer;
    CHECK(original.write_to_memory(buffer));
    CHECK(!buffer.empty());

    archive restored;
    CHECK(restored.load_from_memory(buffer));
    CHECK(restored.text("document.xml") == "<doclang/>");
    CHECK(restored.text("assets/note.txt") == "keep me");
    CHECK(restored.bytes("assets/data.bin").has_value());
    CHECK(restored.bytes("assets/data.bin")->size() == opaque.size());
    CHECK((*restored.bytes("assets/data.bin"))[1] == std::byte{ 255 });
    restored.erase("assets/note.txt");
    CHECK(!restored.has("assets/note.txt"));
    CHECK(restored.has("document.xml"));
  }

  void bad_archive()
  {
    archive restored;
    const std::vector<std::byte> invalid{ std::byte{ 1 }, std::byte{ 2 } };
    CHECK(!restored.load_from_memory(invalid));
    CHECK(!restored.get_last_error().empty());

    archive missing_document;
    missing_document.set_text("assets/note.txt", "no document");
    archive::bytes_type buffer;
    CHECK(missing_document.write_to_memory(buffer));
    CHECK(!restored.load_from_memory(buffer));
    CHECK(restored.get_last_error().find("document.xml") != std::string::npos);
  }

  void paths_and_limits()
  {
    CHECK(archive::valid_path("context/source.json"));
    CHECK(!archive::valid_path("../outside"));
    CHECK(!archive::valid_path("a/../b"));
    CHECK(!archive::valid_path("a\\b"));

    archive original;
    original.set_text("document.xml", "<doclang/>");
    original.set_text("assets/large.txt", "01234567890");
    archive::bytes_type buffer;
    CHECK(original.write_to_memory(buffer));
    archive::limits bounds;
    bounds.max_entry_bytes = 10;
    archive restored;
    CHECK(!restored.load_from_memory(buffer, bounds));
    CHECK(restored.get_last_error().find("limit") != std::string::npos);
  }
}

int main()
{
  return test_support::run({ { "lazy copy and failed stream", lazy_copy },
                             { "round trip and preservation", round_trip_and_preservation },
                             { "bad archive", bad_archive },
                             { "paths and limits", paths_and_limits } });
}

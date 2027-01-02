//-*-C++-*-
#ifndef DOCLANG_NATIVE_OUTPUT_H_
#define DOCLANG_NATIVE_OUTPUT_H_
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
namespace doclang::native
{
  // Publish only closed, complete files. Creating the staging directory is
  // exclusive. A hard link gives atomic no-replace even in a race.
  template <class Write>
  void publish_file(const std::filesystem::path& path, Write write, bool replace = false)
  {
    namespace fs = std::filesystem;
    if(path.filename().empty() || (!replace && fs::exists(path)))
      {
        throw std::invalid_argument("destination already exists or is invalid");
      }
    static std::atomic<unsigned long long> sequence{};
    const auto name = ".doclang-"
                      + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
                      + "-" + std::to_string(++sequence);
    auto dir = path.parent_path() / name;
    if(!fs::create_directory(dir))
      {
        throw std::runtime_error("cannot create output staging directory");
      }
    const auto temp = dir / "part";
    std::error_code ignored;
    try
      {
        std::ofstream stream(temp, std::ios::binary);
        if(!stream || !write(stream))
          {
            throw std::runtime_error("cannot write output or verify input CRC");
          }
        stream.close();
        if(!stream)
          {
            throw std::runtime_error("output close failed");
          }
        if(replace)
          {
            fs::rename(temp, path);
          }
        else
          {
            fs::create_hard_link(temp, path);
          }
      }
    catch(...)
      {
        fs::remove(temp, ignored);
        fs::remove(dir, ignored);
        throw;
      }
    fs::remove(temp, ignored);
    fs::remove(dir, ignored);
  }
}
#endif

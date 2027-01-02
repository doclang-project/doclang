//-*-C++-*-

#ifndef DOCLANG_NATIVE_ARCHIVE_H_
#define DOCLANG_NATIVE_ARCHIVE_H_

#include <memory>
#include <set>
#include <array>
#include <limits>
#include <functional>
#include <doclang/io/zip.h>
#include <libxml/xmlstring.h>
#include <doclang/io/output.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <miniz.h>

namespace doclang::native
{

  class archive
  {
  public:

    typedef std::vector<std::byte> bytes_type;
    struct limits
    {
      std::size_t max_archive_bytes = 256ULL * 1024 * 1024;
      std::size_t max_entries = 10000;
      std::size_t max_entry_bytes = 256ULL * 1024 * 1024;
      std::size_t max_total_bytes = 1024ULL * 1024 * 1024;
      std::size_t max_compression_ratio = 200;
    };

    struct member
    {
      std::size_t size = 0, compressed_size = 0;
      std::uint32_t crc = 0;
      std::uint16_t method = 0;
      mz_uint index = 0;
    };
    struct write_stats
    {
      std::size_t copied = 0, encoded = 0, verified = 0;
    };
    std::size_t parts_read() const;
    archive();

    /* reading */
    void clear();
    bool load_from_file(const std::filesystem::path& path, const limits& bounds);
    bool stored(const std::string& path) const;
    std::optional<member> info(std::string_view path) const;
    bool copy_part(std::string_view path, std::ostream& stream) const;

    bool load_from_memory(std::span<const std::byte> data);
    bool load_from_memory(std::span<const std::byte> data, const limits& bounds);
    bool has(std::string_view path) const;
    std::optional<std::string_view> text(std::string_view path) const;
    std::optional<std::span<const std::byte>> bytes(std::string_view path) const;
    std::vector<std::string> paths() const;
    const std::string& get_last_error() const;

    /* writing */
    void set_text(std::string_view path, std::string_view text);
    void set_bytes(std::string_view path, std::span<const std::byte> data);
    void erase(std::string_view path);
    bool write_to_memory(bytes_type& data, bool verify = false, write_stats* stats = nullptr) const;
    void write(zip_detail::output& out, bool verify = false, write_stats* stats = nullptr) const;
    bool write_to_file(const std::filesystem::path& path) const;

    /* validation */
    static bool valid_path(std::string_view path);

  private:

    /* helpers */
    struct backing
    {
      /* lifetime */
      ~backing();
      static size_t read_at(void* opaque, mz_uint64 offset, void* out, size_t length);
      /* storage */
      mz_zip_archive zip{};
      std::ifstream stream;
      bytes_type bytes;
      std::vector<zip_detail::record> records;
      std::string comment;
      std::size_t reads = 0;
    };
    bool inspect(const limits& bounds);
    bool index_records(const limits& bounds);
    bool stream_part(std::string_view path,
                     const std::function<bool(std::span<const std::byte>)>& consume) const;
    void set_error(std::string msg);
    std::optional<bytes_type> extract(std::string_view path) const;

  private:

    /* state */
    mutable std::map<std::string, std::shared_ptr<const bytes_type>> entries;
    std::map<std::string, member> source_entries;
    std::shared_ptr<backing> original;
    limits active_limits;
    std::string last_error;
  };

  inline archive::archive() = default;

  inline const std::string& archive::get_last_error() const
  {
    return last_error;
  }

  inline void archive::clear()
  {
    entries.clear();
    source_entries.clear();
    original.reset();
    last_error.clear();
  }

  inline void archive::set_error(std::string msg)
  {
    last_error = std::move(msg);
  }

  inline bool archive::valid_path(std::string_view path)
  {
    if(path.empty() or path.front() == '/' or path.back() == '/' or path.find('\\') != path.npos
       or path.find(':') != path.npos
       or std::any_of(path.begin(), path.end(), [](unsigned char c) { return c < 32 || c == 127; }))
      {
        return false;
      }
    while(not path.empty())
      {
        const auto slash = path.find('/');
        const auto part = path.substr(0, slash);
        if(part.empty() or part == "." or part == "..")
          {
            return false;
          }
        if(slash == path.npos)
          {
            break;
          }
        path.remove_prefix(slash + 1);
      }
    return true;
  }

  inline bool archive::load_from_memory(std::span<const std::byte> data)
  {
    return load_from_memory(data, limits{});
  }

  inline bool archive::load_from_memory(std::span<const std::byte> data, const limits& bounds)
  {
    clear();
    active_limits = bounds;
    if(data.size() > bounds.max_archive_bytes)
      {
        set_error("dclx archive exceeds size limit");
        return false;
      }
    original = std::make_shared<backing>();
    original->bytes.assign(data.begin(), data.end());
    if(!mz_zip_reader_init_mem(&original->zip, original->bytes.data(), original->bytes.size(), 0))
      {
        clear();
        set_error("could not initialise zip reader from memory");
        return false;
      }
    return inspect(bounds);
  }

  inline archive::backing::~backing()
  {
    if(zip.m_pState)
      {
        mz_zip_reader_end(&zip);
      }
  }
  inline size_t archive::backing::read_at(void* opaque, mz_uint64 offset, void* out, size_t length)
  {
    auto& file = static_cast<backing*>(opaque)->stream;
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(static_cast<char*>(out), static_cast<std::streamsize>(length));
    return static_cast<size_t>(file.gcount());
  }
  inline bool archive::load_from_file(const std::filesystem::path& path, const limits& bounds)
  {
    clear();
    active_limits = bounds;
    original = std::make_shared<backing>();
    auto& file = original->stream;
    file.open(path, std::ios::binary | std::ios::ate);
    if(!file || file.tellg() < 0)
      {
        clear();
        set_error("could not open dclx archive");
        return false;
      }
    auto size = static_cast<mz_uint64>(file.tellg());
    if(size > bounds.max_archive_bytes)
      {
        clear();
        set_error("dclx archive exceeds size limit");
        return false;
      }
    original->zip.m_pRead = backing::read_at;
    original->zip.m_pIO_opaque = original.get();
    if(!mz_zip_reader_init(&original->zip, size, 0))
      {
        clear();
        set_error("could not initialise zip reader from file");
        return false;
      }
    return inspect(bounds);
  }

  inline std::size_t archive::parts_read() const
  {
    return original ? original->reads : 0;
  }
  inline bool archive::inspect(const limits& bounds)
  {
    try
      {
        if(!index_records(bounds))
          {
            return false;
          }
        original->comment = zip_detail::comment(original->zip);
        std::vector<std::pair<std::uint64_t, std::uint64_t>> spans;
        for(const auto& entry : original->records)
          {
            spans.emplace_back(entry.offset, entry.offset + entry.length);
          }
        std::sort(spans.begin(), spans.end());
        for(std::size_t i = 1; i < spans.size(); ++i)
          {
            if(spans[i - 1].second > spans[i].first)
              {
                throw std::invalid_argument("overlapping ZIP members");
              }
          }
        return true;
      }
    catch(const std::exception& error)
      {
        clear();
        set_error(error.what());
        return false;
      }
  }
  inline bool archive::index_records(const limits& bounds)
  {
    auto& zip = original->zip;
    std::set<std::string> seen;
    bool success = true;
    const mz_uint num_files = mz_zip_reader_get_num_files(&zip);
    std::size_t total_bytes = 0;
    if(num_files > bounds.max_entries)
      {
        clear();
        set_error("dclx archive exceeds entry count limit");
        return false;
      }

    for(mz_uint i = 0; i < num_files; i++)
      {
        mz_zip_archive_file_stat stat;
        std::memset(&stat, 0, sizeof(stat));

        if(!mz_zip_reader_file_stat(&zip, i, &stat))
          {
            set_error("could not read zip file metadata");
            success = false;
            break;
          }

        // miniz appends a NUL, but ZIP filenames themselves are length-delimited.
        const auto filename_length = mz_zip_reader_get_filename(&zip, i, nullptr, 0);
        if(filename_length != std::strlen(stat.m_filename) + 1)
          {
            set_error("truncated or embedded NUL in package path");
            success = false;
            break;
          }
        if(std::strlen(stat.m_filename) >= sizeof(stat.m_filename) - 1)
          {
            set_error("dclx part path exceeds supported length");
            success = false;
            break;
          }

        auto key = std::string(stat.m_filename);
        for(auto& c : key)
          {
            if(c >= 'A' && c <= 'Z')
              {
                c += 32;
              }
          }
        if(!seen.insert(key).second)
          {
            set_error("invalid or duplicate dclx part path: " + key);
            success = false;
            break;
          }
        if(stat.m_is_encrypted || !stat.m_is_supported
           || (stat.m_method != 0 && stat.m_method != 8))
          {
            set_error("encrypted or unsupported compression: " + key);
            success = false;
            break;
          }
        if(stat.m_uncomp_size > bounds.max_entry_bytes || stat.m_comp_size > zip.m_archive_size)
          {
            set_error("dclx part exceeds size or compression limit: " + key);
            success = false;
            break;
          }
        if(!xmlCheckUTF8(reinterpret_cast<const xmlChar*>(stat.m_filename)))
          {
            throw std::invalid_argument("invalid UTF-8 in ZIP member name");
          }
        original->records.push_back(zip_detail::inspect(zip, stat));
        if(mz_zip_reader_is_file_a_directory(&zip, i))
          {
            const std::string directory(stat.m_filename);
            if(!directory.ends_with('/') || stat.m_uncomp_size
               || !valid_path(directory.substr(0, directory.size() - 1)))
              {
                set_error("invalid dclx directory path: " + directory);
                success = false;
                break;
              }
            continue;
          }

        const std::string path(stat.m_filename);
        if(not valid_path(path) or source_entries.count(path) != 0)
          {
            set_error("invalid or duplicate dclx part path: " + path);
            success = false;
            break;
          }
        const std::size_t expanded = static_cast<std::size_t>(stat.m_uncomp_size);
        const std::size_t compressed = static_cast<std::size_t>(stat.m_comp_size);
        // Compare expanded > compressed * ratio without multiplication overflow or rounding down.
        if(expanded > bounds.max_entry_bytes or expanded > bounds.max_total_bytes - total_bytes
           or (expanded > 0
               and (compressed == 0
                    or (expanded - 1) / compressed >= bounds.max_compression_ratio)))
          {
            set_error("dclx part exceeds size or compression limit: " + path);
            success = false;
            break;
          }
        total_bytes += expanded;
        source_entries.emplace(path,
                               member{ expanded, compressed, stat.m_crc32, stat.m_method, i });
      }

    if(success and not has("document.xml"))
      {
        set_error("dclx archive does not contain document.xml");
        return false;
      }

    if(not success)
      {
        const auto error = last_error;
        clear();
        set_error(error);
      }
    return success;
  }

  inline bool archive::stored(const std::string& path) const
  {
    return source_entries.contains(path);
  }
  inline std::optional<archive::member> archive::info(std::string_view path) const
  {
    const auto name = std::string(path);
    if(auto i = source_entries.find(name); i != source_entries.end())
      {
        return i->second;
      }
    auto i = entries.find(name);
    if(i == entries.end())
      {
        return {};
      }
    const auto size = i->second->size();
    return member{ size, size };
  }
  inline bool
  archive::stream_part(std::string_view path,
                       const std::function<bool(std::span<const std::byte>)>& consume) const
  {
    const auto name = std::string(path);
    if(auto i = entries.find(name); i != entries.end())
      {
        return consume(*i->second);
      }
    auto i = source_entries.find(name);
    if(i == source_entries.end() || !original)
      {
        return false;
      }
    struct state
    {
      const std::function<bool(std::span<const std::byte>)>& sink;
      size_t total = 0, limit = 0;
      mz_ulong crc = MZ_CRC32_INIT;
    } data{ consume, 0, i->second.size };
    auto accept = [](void* opaque, mz_uint64 offset, const void* buffer, size_t count) -> size_t {
      auto& d = *static_cast<state*>(opaque);
      if(offset != d.total || count > d.limit - d.total)
        {
          return 0;
        }
      try
        {
          if(!d.sink({ static_cast<const std::byte*>(buffer), count }))
            {
              return 0;
            }
        }
      catch(...)
        {
          return 0;
        }
      d.total += count;
      d.crc = mz_crc32(d.crc, static_cast<const unsigned char*>(buffer), count);
      return count;
    };
    ++original->reads;
    return mz_zip_reader_extract_to_callback(&original->zip, i->second.index, accept, &data, 0)
           && data.total == data.limit && data.crc == i->second.crc;
  }
  inline bool archive::copy_part(std::string_view path, std::ostream& output) const
  {
    return stream_part(path, [&](auto data) {
      output.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
      return output.good();
    });
  }
  inline std::optional<archive::bytes_type> archive::extract(std::string_view path) const
  {
    auto item = info(path);
    if(!item || item->size > active_limits.max_entry_bytes)
      {
        return {};
      }
    bytes_type value;
    value.reserve(item->size);
    if(!stream_part(path, [&](auto data) {
         value.insert(value.end(), data.begin(), data.end());
         return true;
       }))
      {
        return {};
      }
    return value;
  }

  inline void archive::write(zip_detail::output& out, bool verify, write_stats* stats) const
  {
    write_stats counts;
    std::set<std::string> emitted;
    auto encode = [&](const std::string& name, const zip_detail::record* old) {
      const auto& data = *entries.at(name);
      std::string_view text;
      if(!data.empty())
        {
          text = { reinterpret_cast<const char*>(data.data()), data.size() };
        }
      out.encode(name, text, old ? &original->zip : nullptr, old);
      ++counts.encoded;
    };
    if(original)
      {
        for(const auto& item : original->records)
          {
            if(item.directory || source_entries.contains(item.name))
              {
                if(verify && !item.directory)
                  {
                    // A previously cached entry already passed the CRC check.
                    if(!stream_part(item.name, [](auto) { return true; }))
                      {
                        throw std::runtime_error("could not verify CRC: " + item.name);
                      }
                    ++counts.verified;
                  }
                out.copy(original->zip, item);
                ++counts.copied;
              }
            else if(entries.contains(item.name))
              {
                encode(item.name, &item);
              }
            emitted.insert(item.name);
          }
      }
    for(const auto& [name, data] : entries)
      {
        if(!emitted.contains(name))
          {
            encode(name, nullptr);
          }
      }
    out.finish(original ? std::string_view(original->comment) : std::string_view{});
    if(stats)
      {
        *stats = counts;
      }
  }

  inline bool archive::write_to_memory(bytes_type& data, bool verify, write_stats* stats) const
  {
    bytes_type result;
    zip_detail::output out;
    out.bytes = &result;
    try
      {
        write(out, verify, stats);
      }
    catch(const std::exception&)
      {
        return false;
      }
    data.swap(result);
    return true;
  }

  inline bool archive::write_to_file(const std::filesystem::path& path) const
  {
    try
      {
        publish_file(
            path,
            [&](std::ostream& file) {
              zip_detail::output out;
              out.file = &file;
              write(out);
              return true;
            },
            true);
        return true;
      }
    catch(const std::exception&)
      {
        return false;
      }
  }

  inline bool archive::has(std::string_view path) const
  {
    return entries.count(std::string(path)) == 1 or source_entries.count(std::string(path)) == 1;
  }

  inline std::optional<std::string_view> archive::text(std::string_view path) const
  {
    const auto value = bytes(path);
    if(not value)
      {
        return std::nullopt;
      }
    return std::string_view(reinterpret_cast<const char*>(value->data()), value->size());
  }

  inline std::optional<std::span<const std::byte>> archive::bytes(std::string_view path) const
  {
    auto itr = entries.find(std::string(path));
    if(itr == entries.end())
      {
        auto value = extract(path);
        if(not value)
          {
            return std::nullopt;
          }
        itr = entries
                  .emplace(std::string(path), std::make_shared<const bytes_type>(std::move(*value)))
                  .first;
      }

    return std::span<const std::byte>(*itr->second);
  }

  inline void archive::set_text(std::string_view path, std::string_view text)
  {
    if(not valid_path(path))
      {
        throw std::invalid_argument("invalid dclx part path");
      }
    const auto* ptr = reinterpret_cast<const std::byte*>(text.data());
    entries[std::string(path)] = std::make_shared<const bytes_type>(ptr, ptr + text.size());
    source_entries.erase(std::string(path));
  }

  inline void archive::set_bytes(std::string_view path, std::span<const std::byte> data)
  {
    if(not valid_path(path))
      {
        throw std::invalid_argument("invalid dclx part path");
      }
    entries[std::string(path)] = std::make_shared<const bytes_type>(data.begin(), data.end());
    source_entries.erase(std::string(path));
  }

  inline void archive::erase(std::string_view path)
  {
    entries.erase(std::string(path));
    source_entries.erase(std::string(path));
  }

  inline std::vector<std::string> archive::paths() const
  {
    std::vector<std::string> result;
    result.reserve(entries.size() + source_entries.size());

    for(const auto& item : entries)
      {
        result.push_back(item.first);
      }
    for(const auto& item : source_entries)
      {
        if(entries.count(item.first) == 0)
          {
            result.push_back(item.first);
          }
      }
    std::sort(result.begin(), result.end());

    return result;
  }

}

#endif

//-*-C++-*-
#ifndef DOCLANG_NATIVE_IO_ZIP_H_
#define DOCLANG_NATIVE_IO_ZIP_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <miniz.h>

// miniz owns the directory index, inflation and raw DEFLATE. Keep the
// original local records and central metadata for editing. Recreating a
// member through the high-level ZIP writer would drop its attributes,
// extra fields or archive comment. Offsets below follow PKWARE APPNOTE 4.3.
namespace doclang::native::zip_detail
{
  constexpr std::uint32_t limit32 = 0xffffffffu;
  constexpr std::uint16_t limit16 = 0xffffu;
  constexpr std::size_t local_size = 30, central_size = 46;
  using size_type = std::uint64_t;

  template <unsigned N> inline size_type get(std::string_view s, std::size_t pos)
  {
    if(pos > s.size() || N > s.size() - pos)
      {
        throw std::invalid_argument("truncated ZIP field");
      }
    size_type v = 0;
    for(unsigned i = 0; i < N; ++i)
      {
        v |= size_type(static_cast<unsigned char>(s[pos + i])) << (8 * i);
      }
    return v;
  }
  template <unsigned N> inline void put(std::string& s, std::size_t pos, size_type value)
  {
    if(pos > s.size() || N > s.size() - pos)
      {
        throw std::invalid_argument("invalid ZIP field");
      }
    for(unsigned i = 0; i < N; ++i)
      {
        s[pos + i] = static_cast<char>(value & 255);
        value >>= 8;
      }
    if(value)
      {
        throw std::length_error("ZIP field exceeds representable size");
      }
  }
  template <unsigned N> inline void append(std::string& s, size_type value)
  {
    const auto start = s.size();
    s.resize(start + N);
    put<N>(s, start, value);
  }
  inline void read_into(mz_zip_archive& zip, size_type offset, char* data, std::size_t count)
  {
    if(offset > zip.m_archive_size || count > zip.m_archive_size - offset
       || (count && zip.m_pRead(zip.m_pIO_opaque, offset, data, count) != count))
      {
        throw std::runtime_error("truncated or unreadable ZIP record");
      }
  }
  inline std::string read(mz_zip_archive& zip, size_type offset, std::size_t count)
  {
    std::string buffer(count, '\0');
    read_into(zip, offset, buffer.data(), count);
    return buffer;
  }
  inline std::string comment(mz_zip_archive& zip)
  {
    auto count = static_cast<std::size_t>(std::min<size_type>(zip.m_archive_size, limit16 + 22));
    auto tail = read(zip, zip.m_archive_size - count, count);
    for(auto end = count; end >= 22; --end)
      {
        auto p = end - 22;
        if(get<4>(tail, p) == 0x06054b50 && get<2>(tail, p + 20) == count - end)
          {
            return tail.substr(end);
          }
      }
    throw std::invalid_argument("invalid ZIP end record");
  }

  struct record
  {
    std::string name, central;
    size_type offset = 0, length = 0, expanded = 0, compressed = 0;
    bool directory = false;
  };

  inline record inspect(mz_zip_archive& zip, const mz_zip_archive_file_stat& stat)
  {
    const std::string name = stat.m_filename;
    auto where = zip.m_central_directory_file_ofs + stat.m_central_dir_ofs;
    auto central = read(zip, where, central_size);
    auto following
        = static_cast<std::size_t>(get<2>(central, 28) + get<2>(central, 30) + get<2>(central, 32));
    central += read(zip, where + central_size, following);
    const size_type offset = stat.m_local_header_ofs;
    auto local = read(zip, offset, local_size);
    auto length = local_size + name.size() + get<2>(local, 28);
    if(get<4>(central, 0) != 0x02014b50 || get<4>(local, 0) != 0x04034b50
       || get<2>(local, 6) != get<2>(central, 8) || get<2>(local, 8) != stat.m_method
       || get<2>(local, 26) != name.size() || read(zip, offset + local_size, name.size()) != name
       || offset > zip.m_central_directory_file_ofs
       || length > zip.m_central_directory_file_ofs - offset
       || stat.m_comp_size > zip.m_central_directory_file_ofs - offset - length)
      {
        throw std::invalid_argument("inconsistent local ZIP header: " + name);
      }
    length += stat.m_comp_size;
    if(get<2>(local, 6) & 8u)
      {
        // The optional data descriptor can have a signature and 32- or
        // 64-bit sizes. Check both encodings against the central directory.
        auto count = static_cast<std::size_t>(
            std::min<size_type>(24, zip.m_central_directory_file_ofs - offset - length));
        auto desc = read(zip, offset + length, count);
        bool found = false;
        for(unsigned base : { 0u, 4u })
          {
            if(base && get<4>(desc, 0) != 0x08074b50)
              {
                continue;
              }
            if(get<4>(desc, base) != stat.m_crc32)
              {
                continue;
              }
            const bool wide = get<4>(local, 18) == limit32 || get<4>(local, 22) == limit32;
            if(wide && count >= base + 20 && get<8>(desc, base + 4) == stat.m_comp_size
               && get<8>(desc, base + 12) == stat.m_uncomp_size)
              {
                length += base + 20;
              }
            else if(count >= base + 12 && get<4>(desc, base + 4) == stat.m_comp_size
                    && get<4>(desc, base + 8) == stat.m_uncomp_size)
              {
                length += base + 12;
              }
            else if(count >= base + 20 && get<8>(desc, base + 4) == stat.m_comp_size
                    && get<8>(desc, base + 12) == stat.m_uncomp_size)
              {
                length += base + 20;
              }
            else
              {
                continue;
              }
            found = true;
            break;
          }
        if(!found)
          {
            throw std::invalid_argument("inconsistent ZIP data descriptor: " + name);
          }
      }
    else if(get<4>(local, 14) != stat.m_crc32
            || (get<4>(local, 18) != limit32 && get<4>(local, 18) != stat.m_comp_size)
            || (get<4>(local, 22) != limit32 && get<4>(local, 22) != stat.m_uncomp_size))
      {
        throw std::invalid_argument("inconsistent ZIP size or CRC: " + name);
      }
    return { name,
             std::move(central),
             offset,
             length,
             stat.m_uncomp_size,
             stat.m_comp_size,
             stat.m_is_directory != 0 };
  }

  // Replace only size-dependent ZIP64 fields. Retain timestamps, unknown
  // extras and entry comments byte for byte. Offsets are only in the CDH.
  inline void sizes(std::string& header, bool central, size_type expanded, size_type compressed,
                    size_type offset)
  {
    const std::size_t shift = central ? 2 : 0;
    const auto start = static_cast<std::size_t>((central ? central_size : local_size)
                                                + get<2>(header, 26 + shift));
    const auto n = static_cast<std::size_t>(get<2>(header, 28 + shift));
    if(start > header.size() || n > header.size() - start)
      {
        throw std::invalid_argument("invalid ZIP extra field length");
      }
    std::string data;
    auto field = [&](std::size_t at, size_type value) {
      put<4>(header, at, std::min<size_type>(value, limit32));
      if(value >= limit32)
        {
          append<8>(data, value);
        }
    };
    field(22 + shift, expanded);
    field(18 + shift, compressed);
    if(central)
      {
        field(42, offset);
      }
    std::string extra;
    if(!data.empty())
      {
        put<2>(header, 4 + shift, std::max<size_type>(45, get<2>(header, 4 + shift)));
        append<2>(extra, 1);
        append<2>(extra, data.size());
        extra += data;
      }
    for(auto p = start; p < start + n;)
      {
        auto length = static_cast<std::size_t>(4 + get<2>(header, p + 2));
        if(length > start + n - p)
          {
            throw std::invalid_argument("invalid ZIP extra field");
          }
        if(get<2>(header, p) != 1)
          {
            extra.append(header, p, length);
          }
        p += length;
      }
    put<2>(header, 28 + shift, extra.size());
    header.replace(start, n, extra);
  }

  struct output
  {
    /* emission */
    void write(std::string_view data);
    void copy(mz_zip_archive& zip, const record& entry);
    void encode(std::string_view name, std::string_view payload, mz_zip_archive* zip = nullptr,
                const record* entry = nullptr);
    void finish(std::string_view note);
    /* destination and directory */
    std::ostream* file = nullptr;
    std::vector<std::byte>* bytes = nullptr;
    size_type position = 0;
    std::vector<std::string> directory;
  };
  inline void output::write(std::string_view data)
  {
    if(data.empty())
      {
        return;
      }
    if(file)
      {
        file->write(data.data(), static_cast<std::streamsize>(data.size()));
        if(!*file)
          {
            throw std::runtime_error("ZIP output write failed");
          }
      }
    else
      {
        auto p = reinterpret_cast<const std::byte*>(data.data());
        bytes->insert(bytes->end(), p, p + data.size());
      }
    position += data.size();
  }
  inline void output::copy(mz_zip_archive& zip, const record& entry)
  {
    auto central = entry.central;
    if(position < limit32 && get<4>(central, 42) != limit32)
      {
        put<4>(central, 42, position);
      }
    else
      {
        sizes(central, true, entry.expanded, entry.compressed, position);
      }
    directory.push_back(std::move(central));
    std::array<char, 65536> buf;
    for(size_type i = 0; i < entry.length;)
      {
        const auto n = static_cast<std::size_t>(std::min<size_type>(buf.size(), entry.length - i));
        read_into(zip, entry.offset + i, buf.data(), n);
        write({ buf.data(), n });
        i += n;
      }
  }
  inline void output::encode(std::string_view name, std::string_view payload, mz_zip_archive* zip,
                             const record* entry)
  {
    std::string central, local;
    if(entry)
      {
        central = entry->central;
        local = read(*zip, entry->offset, local_size);
        local += read(*zip, entry->offset + local_size, name.size() + get<2>(local, 28));
      }
    else
      {
        local.resize(local_size);
        put<4>(local, 0, 0x04034b50);
        put<2>(local, 4, 20);
        put<2>(local, 6, 0x800); // UTF-8
        put<2>(local, 8, payload.size() >= 128 ? 8 : 0);
        put<2>(local, 12, 33); // 1980-01-01
        put<2>(local, 26, name.size());
        local += name;
        central.resize(central_size);
        put<4>(central, 0, 0x02014b50);
        put<2>(central, 4, 20);
        central += name;
      }
    // The new header contains the final sizes and does not need a descriptor.
    put<2>(local, 6, get<2>(local, 6) & ~size_type{ 8 });
    put<4>(local, 14,
           mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(payload.data()),
                    payload.size()));
    std::string compressed;
    if(get<2>(local, 8) == 8)
      {
        auto emit = [](const void* ptr, int size, void* opaque) -> mz_bool {
          try
            {
              static_cast<std::string*>(opaque)->append(static_cast<const char*>(ptr),
                                                        static_cast<std::size_t>(size));
              return MZ_TRUE;
            }
          catch(...)
            {
              return MZ_FALSE;
            }
        };
        const auto flags = tdefl_create_comp_flags_from_zip_params(6, -15, MZ_DEFAULT_STRATEGY);
        if(!tdefl_compress_mem_to_output(payload.data(), payload.size(), emit, &compressed,
                                         static_cast<int>(flags)))
          {
            throw std::runtime_error("could not deflate ZIP member");
          }
        // New, incompressible or exceptionally compressible data must also
        // be readable with the default expansion-ratio limit.
        if(!entry
           && (compressed.size() >= payload.size()
               || (payload.size() - 1) / compressed.size() >= 200))
          {
            put<2>(local, 8, 0);
          }
      }
    auto data = get<2>(local, 8) == 8 ? std::string_view(compressed) : payload;
    central.replace(6, 24, local, 4, 24);
    sizes(local, false, payload.size(), data.size(), 0);
    sizes(central, true, payload.size(), data.size(), position);
    directory.push_back(std::move(central));
    write(local);
    write(data);
  }
  inline void output::finish(std::string_view note)
  {
    const auto start = position;
    for(auto& header : directory)
      {
        write(header);
      }
    const auto length = position - start;
    const auto count = directory.size();
    std::string tail;
    if(count >= limit16 || start >= limit32 || length >= limit32)
      {
        append<4>(tail, 0x06064b50);
        append<8>(tail, 44);
        append<2>(tail, 45);
        append<2>(tail, 45);
        append<8>(tail, 0);
        append<8>(tail, count);
        append<8>(tail, count);
        append<8>(tail, length);
        append<8>(tail, start);
        append<4>(tail, 0x07064b50);
        append<4>(tail, 0);
        append<8>(tail, position);
        append<4>(tail, 1);
      }
    append<4>(tail, 0x06054b50);
    append<4>(tail, 0);
    for(int i = 0; i < 2; ++i)
      {
        append<2>(tail, std::min<size_type>(count, limit16));
      }
    append<4>(tail, std::min<size_type>(length, limit32));
    append<4>(tail, std::min<size_type>(start, limit32));
    append<2>(tail, note.size());
    write(tail);
    write(note);
  }
}
#endif

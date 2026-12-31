//-*-C++-*-

#ifndef DOCLANG_NATIVE_READER_H_
#define DOCLANG_NATIVE_READER_H_

#include <cstdint>
#include <cstddef>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <doclang/dclx_model.h>
#include <doclang/annotations.h>

namespace doclang::native
{

  enum class format
  {
    dclg,
    dclx,
    unknown
  };

  class reader
  {
  public:

    /* format detection */
    static format detect_format(const std::filesystem::path& path);

    /* reading */
    static bool read(const std::filesystem::path& path, dclx_document& out,
                     const archive::limits& bounds = archive::limits());

    static bool read_dclg_buffer(std::string_view xml, dclg_document& out);
    static bool read_dclx_buffer(std::span<const std::byte> bytes, dclx_document& out,
                                 const archive::limits& bounds = archive::limits());

  private:

    static bool open_archive(archive zip, dclx_document& out);
    /* file input */
    static bool read_file(const std::filesystem::path& path, std::vector<std::byte>& data,
                          std::string& error, const archive::limits& bounds);
  };

  inline format reader::detect_format(const std::filesystem::path& path)
  {
    std::string ext = path.extension().string();

    for(char& c : ext)
      {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      }

    if(ext == ".dclg")
      {
        return format::dclg;
      }

    if(ext == ".dclx")
      {
        return format::dclx;
      }

    return format::unknown;
  }

  inline bool reader::read(const std::filesystem::path& path, dclx_document& out,
                           const archive::limits& bounds)
  {
    out.clear();

    bool success = false;

    std::vector<std::byte> data;
    std::string error;
    if(detect_format(path) == format::dclx)
      {
        archive zip;
        if(zip.load_from_file(path, bounds))
          {
            success = open_archive(std::move(zip), out);
          }
        else
          {
            out.set_last_error(zip.get_last_error());
          }
      }
    else if(detect_format(path) != format::dclg)
      {
        out.set_last_error("unsupported DocLang file extension: " + path.extension().string());
      }
    else if(!read_file(path, data, error, bounds))
      {
        out.set_last_error(error);
      }
    else
      {
        success = read_dclg_buffer(
            std::string_view(reinterpret_cast<const char*>(data.data()), data.size()), out);
      }

    // set last: read_dclx_buffer clears the whole document, source path included
    out.set_source_path(path);
    return success;
  }

  inline bool reader::read_dclg_buffer(std::string_view xml, dclg_document& out)
  {
    return out.read(xml);
  }

  inline bool reader::read_dclx_buffer(std::span<const std::byte> bytes, dclx_document& out,
                                       const archive::limits& bounds)
  {
    out.clear();

    archive zip;
    if(not zip.load_from_memory(bytes, bounds))
      {
        out.set_last_error(zip.get_last_error());
        return false;
      }

    return open_archive(std::move(zip), out);
  }
  inline bool reader::open_archive(archive zip, dclx_document& out)
  {
    auto xml = zip.text("document.xml");
    if(not xml.has_value())
      {
        out.set_last_error("cannot read document.xml or verify its CRC");
        return false;
      }

    if(not out.read(xml.value()))
      {
        return false;
      }

    // Keep malformed metadata inspectable through validate_dclx. A declared
    // but broken source must never look like a missing optional source.
    try
      {
        opc_model model(zip);
        if(model.roles.contains(SOURCE_REL_TYPE) || model.roles.contains(METADATA_REL_TYPE))
          {
            (void)original_source(zip, model);
          }
      }
    catch(const std::invalid_argument& e)
      {
        out.clear();
        out.set_last_error(e.what());
        return false;
      }
    out.set_archive(std::move(zip));
    if(!load_annotations(out))
      {
        // A partial archive must never validate or be saved after a failed read.
        const auto error = out.get_last_error();
        out.clear();
        out.set_last_error(error);
        return false;
      }
    return true;
  }

  inline bool reader::read_file(const std::filesystem::path& path, std::vector<std::byte>& data,
                                std::string& error, const archive::limits& bounds)
  {
    std::ifstream ifs(path, std::ios::binary);
    if(not ifs)
      {
        error = "could not open file: " + path.string();
        return false;
      }

    ifs.seekg(0, std::ios::end);
    std::streamoff size = ifs.tellg();
    if(size < 0)
      {
        error = "could not determine file size: " + path.string();
        return false;
      }

    const auto bytes = static_cast<std::uintmax_t>(size);
    if(bytes > bounds.max_archive_bytes || bytes > bounds.max_entry_bytes
       || bytes > bounds.max_total_bytes)
      {
        error = "DCLG document exceeds input limit";
        return false;
      }
    ifs.seekg(0, std::ios::beg);
    data.resize(static_cast<std::size_t>(size));

    if(size > 0)
      {
        ifs.read(reinterpret_cast<char*>(data.data()), size);
        if(not ifs)
          {
            error = "could not read file: " + path.string();
            return false;
          }
      }

    return true;
  }

}

#endif

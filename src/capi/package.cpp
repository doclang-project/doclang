#include "internal.h"

#include <doclang/package_document.h>
#include <libxml/xmlstring.h>

#include <filesystem>
#include <span>

using namespace doclang::capi;
namespace native = doclang::native;

struct dclg_strings
{
  std::vector<std::string> names;
};

struct dclg_package_report
{
  native::package_report result;
};

namespace doclang::capi
{
  native::package_document& package_of(const dclg_package* handle)
  {
    auto& ptr = required(handle).package;
    if(!ptr)
      {
        throw std::invalid_argument("expected a package handle");
      }
    return *ptr;
  }
  bool read_xml(dclg_document& owner, std::string_view xml)
  {
    if(owner.package)
      {
        return owner.package->read_xml(xml);
      }
    return owner.value->read(xml);
  }
}

namespace
{
  native::archive::limits limits(const dclg_archive_limits* input)
  {
    if(!input)
      {
        return {};
      }
    if(input->struct_size < sizeof(dclg_archive_limits))
      {
        throw std::invalid_argument("incomplete archive limits");
      }
    return {
      .max_archive_bytes = input->max_archive_bytes,
      .max_entries = input->max_entries,
      .max_entry_bytes = input->max_entry_bytes,
      .max_total_bytes = input->max_total_bytes,
      .max_compression_ratio = input->max_compression_ratio,
    };
  }
  std::filesystem::path file_path(dclg_span path)
  {
    const auto v = text(path);
    if(v.empty())
      {
        throw std::invalid_argument("file path is required");
      }
    return std::filesystem::path(std::u8string(v.begin(), v.end()));
  }
  std::span<const std::byte> binary(dclg_span data)
  {
    return std::as_bytes(std::span(bytes(data)));
  }
  std::string binary_copy(std::span<const std::byte> data)
  {
    if(data.empty())
      {
        return {};
      }
    return std::string(reinterpret_cast<const char*>(data.data()), data.size());
  }
  native::package_role role_of(uint32_t code)
  {
    switch(code)
      {
      case DCLG_SUMMARY:
        return native::package_role::SUMMARY;
      case DCLG_TABLE_OF_CONTENTS:
        return native::package_role::TABLE_OF_CONTENTS;
      case DCLG_CONCEPTS:
        return native::package_role::CONCEPTS;
      case DCLG_REFERENCES:
        return native::package_role::REFERENCES;

      default:
        throw std::invalid_argument("invalid package role");
      }
  }
  uint32_t stale(const native::package_document& doc)
  {
    return (doc.annotations_stale() ? DCLG_ALLOW_STALE_ANNOTATIONS : 0)
           | (doc.sidecars_stale() ? DCLG_ALLOW_STALE_SIDECARS : 0);
  }
  dclg_status prepare_write(const native::package_document& doc, uint32_t flags)
  {
    if(flags & ~(DCLG_ALLOW_STALE_ANNOTATIONS | DCLG_ALLOW_STALE_SIDECARS))
      {
        return fail(DCLG_INVALID_ARGUMENT, "unknown write option");
      }
    if(stale(doc) & ~flags)
      {
        return fail(DCLG_STALE_PACKAGE, "review stale annotations and sidecars before writing");
      }
    return DCLG_OK;
  }
  dclg_status get_part(const dclg_package* pkg, dclg_span path, dclg_buffer** out, bool utf8)
  {
    return result(out, [&]() -> dclg_buffer* {
      auto part = package_of(pkg).get_part_bytes(std::string(text(path)));
      if(!part)
        {
          return nullptr;
        }
      auto value = binary_copy(*part);
      if(utf8)
        {
          // XML's UTF-8 checker accepts C strings. Check each segment, including after embedded
          // zeros.
          size_t start = 0;
          while(start < value.size())
            {
              if(!xmlCheckUTF8(reinterpret_cast<const xmlChar*>(value.c_str() + start)))
                {
                  throw std::invalid_argument("package part contains invalid UTF-8");
                }
              auto end = value.find('\0', start);
              if(end == value.npos)
                {
                  break;
                }
              start = end + 1;
            }
        }
      return new dclg_buffer{ std::move(value) };
    });
  }
}

extern "C"
{
  dclg_status dclg_package_create(uint32_t abi, uint32_t major, uint32_t minor, dclg_package** out)
  {
    return guarded([&]() -> dclg_status {
      auto& slot = output(out);
      if(abi != DCLG_ABI_VERSION or major != DCLG_VERSION_MAJOR or minor != DCLG_VERSION_MINOR)
        {
          return fail(DCLG_VERSION_MISMATCH, "incompatible DocLang ABI or release");
        }
      auto pkg = std::make_shared<native::package_document>();
      slot = new dclg_document{ pkg, 1, pkg };
      return DCLG_OK;
    });
  }
  dclg_status dclg_archive_limits_init(size_t size, dclg_archive_limits* out)
  {
    return call([&] {
      if(size < sizeof(dclg_archive_limits))
        {
          throw std::invalid_argument("incomplete archive limits");
        }
      const native::archive::limits defaults;
      required(out) = { sizeof(dclg_archive_limits), defaults.max_archive_bytes,
                        defaults.max_entries,        defaults.max_entry_bytes,
                        defaults.max_total_bytes,    defaults.max_compression_ratio };
    });
  }
  dclg_status dclg_package_read(dclg_package* pkg, dclg_span path,
                                const dclg_archive_limits* bounds)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = package_of(pkg);
      if(!doc.read_file(file_path(path), limits(bounds)))
        {
          return fail(DCLG_IO_ERROR, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_read_bytes(dclg_package* pkg, dclg_span archive,
                                      const dclg_archive_limits* bounds)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = package_of(pkg);
      if(!doc.read_bytes(binary(archive), limits(bounds)))
        {
          return fail(DCLG_INVALID_PACKAGE, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_write(dclg_package* pkg, dclg_span path, uint32_t flags)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = package_of(pkg);
      auto status = prepare_write(doc, flags);
      if(status != DCLG_OK)
        {
          return status;
        }
      if(!doc.write_file(file_path(path), flags & DCLG_ALLOW_STALE_ANNOTATIONS,
                         flags & DCLG_ALLOW_STALE_SIDECARS))
        {
          return fail(DCLG_IO_ERROR, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_write_bytes(dclg_package* pkg, uint32_t flags, dclg_buffer** out)
  {
    return guarded([&]() -> dclg_status {
      auto& slot = output(out);
      auto& doc = package_of(pkg);
      auto status = prepare_write(doc, flags);
      if(status != DCLG_OK)
        {
          return status;
        }
      auto buffer = std::make_unique<dclg_buffer>();
      const auto data = doc.write_bytes(flags & DCLG_ALLOW_STALE_ANNOTATIONS,
                                        flags & DCLG_ALLOW_STALE_SIDECARS);
      buffer->bytes = binary_copy(data);
      slot = buffer.release();
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_stale(const dclg_package* pkg, uint32_t* out)
  {
    return result(out, [&] { return stale(package_of(pkg)); });
  }
  dclg_status dclg_package_source_path(const dclg_package* pkg, dclg_buffer** out)
  {
    return buffer_result(out, [&] {
      const auto path = package_of(pkg).get_source_path().u8string();
      return binary_copy(std::as_bytes(std::span(path)));
    });
  }
  dclg_status dclg_package_has_archive(const dclg_package* pkg, uint8_t* out)
  {
    return result(out, [&] { return package_of(pkg).has_archive(); });
  }
  dclg_status dclg_package_has_annotations(const dclg_package* pkg, uint8_t* out)
  {
    return result(out, [&] { return package_of(pkg).has_annotations(); });
  }
  dclg_status dclg_package_has_source(const dclg_package* pkg, uint8_t* out)
  {
    return result(out, [&] { return package_of(pkg).has_source(); });
  }

  dclg_status dclg_package_get_source(const dclg_package* pkg, dclg_buffer** data,
                                      dclg_buffer** mimetype)
  {
    return call([&] {
      if(data)
        {
          *data = nullptr;
        }
      if(mimetype)
        {
          *mimetype = nullptr;
        }
      if(!data or !mimetype or data == mimetype)
        {
          throw std::invalid_argument("two distinct source outputs are required");
        }
      if(const auto src = package_of(pkg).get_source())
        {
          auto owned = std::make_unique<dclg_buffer>(dclg_buffer{ binary_copy(src->first) });
          *mimetype = new dclg_buffer{ src->second };
          *data = owned.release();
        }
    });
  }
  dclg_status dclg_package_set_source(dclg_package* pkg, dclg_span data, dclg_span mimetype)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = package_of(pkg);
      if(!doc.set_source(binary(data), text(mimetype)))
        {
          return fail(DCLG_INVALID_ARGUMENT, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_clear_source(dclg_package* pkg)
  {
    return call([&] { package_of(pkg).clear_source(); });
  }
  dclg_status dclg_package_part(const dclg_package* pkg, dclg_span path, dclg_buffer** out)
  {
    return get_part(pkg, path, out, false);
  }
  dclg_status dclg_package_part_text(const dclg_package* pkg, dclg_span path, dclg_buffer** out)
  {
    return get_part(pkg, path, out, true);
  }
  dclg_status dclg_package_set_part(dclg_package* pkg, dclg_span path, dclg_span data,
                                    dclg_span content_type)
  {
    return call([&] {
      package_of(pkg).set_part_bytes(std::string(text(path)), binary(data),
                                     std::string(text(content_type)));
    });
  }
  dclg_status dclg_package_remove_part(dclg_package* pkg, dclg_span path)
  {
    return call([&] { package_of(pkg).remove_part(std::string(text(path))); });
  }
  dclg_status dclg_package_set_role(dclg_package* pkg, uint32_t role, const dclg_document* value)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = package_of(pkg);
      if(!doc.set(role_of(role), *required(value).value))
        {
          return fail(DCLG_INVALID_XML, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_package_get_role(const dclg_package* pkg, uint32_t role, dclg_document** out)
  {
    return result(out, [&]() -> dclg_document* {
      auto copy = package_of(pkg).snapshot(role_of(role));
      if(!copy)
        {
          return nullptr;
        }
      return new dclg_document{ std::move(copy) };
    });
  }
  dclg_status dclg_package_clear_role(dclg_package* pkg, uint32_t role)
  {
    return call([&] { package_of(pkg).clear_role(role_of(role)); });
  }

  dclg_status dclg_package_archive_paths(const dclg_package* pkg, dclg_strings** out)
  {
    return result(out, [&] { return new dclg_strings{ package_of(pkg).archive_paths() }; });
  }
  dclg_status dclg_package_annotation_paths(dclg_strings** out)
  {
    return result(out,
                  [] { return new dclg_strings{ native::package_document::annotation_paths() }; });
  }
  size_t dclg_strings_size(const dclg_strings* strings)
  {
    return strings ? strings->names.size() : 0;
  }
  dclg_status dclg_strings_get(const dclg_strings* strings, size_t index, dclg_span* out)
  {
    return result(out, [&] { return view(required(strings).names.at(index)); });
  }
  void dclg_strings_release(dclg_strings* strings)
  {
    delete strings;
  }

  dclg_status dclg_package_validate(const dclg_package* pkg, dclg_package_report** out)
  {
    return result(out, [&] {
      const auto& doc = package_of(pkg);
      return new dclg_package_report{ native::validate_package(doc, doc.annotations_stale(),
                                                               doc.sidecars_stale()) };
    });
  }
  size_t dclg_package_report_size(const dclg_package_report* report)
  {
    return report ? report->result.errors.size() : 0;
  }
  dclg_status dclg_package_report_get(const dclg_package_report* report, size_t index,
                                      dclg_package_issue* out)
  {
    return call([&] {
      auto& issue = output(out);
      const auto& error = required(report).result.errors.at(index);
      issue = { view(error.code), view(error.path), view(error.message) };
    });
  }
  void dclg_package_report_release(dclg_package_report* report)
  {
    delete report;
  }
}

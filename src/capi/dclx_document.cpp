#include "internal.h"

#include <doclang/dclx_document.h>
#include <doclang/dclx_queries.h>
#include <libxml/xmlstring.h>

#include <filesystem>
#include <span>

using namespace doclang::capi;
namespace native = doclang::native;

struct dclg_strings
{
  std::vector<std::string> names;
};

struct dclx_part_info
{
  native::source_info item;
  native::archive::member entry;
  bool stored;
};

struct dclx_document_report
{
  native::dclx_report result;
};

namespace doclang::capi
{
  native::dclx_document& dclx_of(const dclx_document* handle)
  {
    auto& ptr = required(handle).dclx;
    if(!ptr)
      {
        throw std::invalid_argument("expected a DCLX document handle");
      }
    return *ptr;
  }
  bool read_xml(dclg_document& owner, std::string_view xml)
  {
    if(owner.dclx)
      {
        return owner.dclx->read_xml(xml);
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
  native::dclx_role role_of(uint32_t code)
  {
    switch(code)
      {
      case DCLG_SUMMARY:
        return native::dclx_role::SUMMARY;
      case DCLG_TABLE_OF_CONTENTS:
        return native::dclx_role::TABLE_OF_CONTENTS;
      case DCLG_CONCEPTS:
        return native::dclx_role::CONCEPTS;
      case DCLG_REFERENCES:
        return native::dclx_role::REFERENCES;

      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
  }
  uint32_t stale(const native::dclx_document& doc)
  {
    return (doc.annotations_stale() ? DCLG_ALLOW_STALE_ANNOTATIONS : 0)
           | (doc.sidecars_stale() ? DCLG_ALLOW_STALE_SIDECARS : 0);
  }
  dclx_update_options update_options(const dclx_update_options* opts)
  {
    if(!opts)
      {
        return { sizeof(dclx_update_options), 0, 0 };
      }
    if(opts->struct_size < sizeof(*opts) || opts->verify > 1)
      {
        throw std::invalid_argument("invalid DCLX update options");
      }
    return *opts;
  }
  dclg_status prepare_write(native::dclx_document& doc, uint32_t flags)
  {
    if(flags & ~(DCLG_ALLOW_STALE_ANNOTATIONS | DCLG_ALLOW_STALE_SIDECARS))
      {
        return fail(DCLG_INVALID_ARGUMENT, "unknown write option");
      }
    if(not doc.check_staleness(flags & DCLG_ALLOW_STALE_ANNOTATIONS,
                               flags & DCLG_ALLOW_STALE_SIDECARS))
      {
        return fail(DCLG_STALE_DCLX_DOCUMENT, doc.get_last_error());
      }
    return DCLG_OK;
  }
  dclg_status get_part(const dclx_document* dclx, dclg_span path, dclg_buffer** out, bool utf8)
  {
    return result(out, [&]() -> dclg_buffer* {
      auto part = dclx_of(dclx).get_part_bytes(std::string(text(path)));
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
  dclg_status dclx_document_create(uint32_t abi, uint32_t major, uint32_t minor,
                                   dclx_document** out)
  {
    return guarded([&]() -> dclg_status {
      auto& slot = output(out);
      if(abi != DCLG_ABI_VERSION or major != DCLG_VERSION_MAJOR or minor != DCLG_VERSION_MINOR)
        {
          return fail(DCLG_VERSION_MISMATCH, "incompatible DocLang ABI or release");
        }
      auto dclx = std::make_shared<native::dclx_document>();
      slot = new dclg_document{ dclx, 1, dclx };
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
  dclg_status dclx_document_read(dclx_document* dclx, dclg_span path,
                                 const dclg_archive_limits* bounds)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
      if(!doc.read_file(file_path(path), limits(bounds)))
        {
          return fail(DCLG_IO_ERROR, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_read_bytes(dclx_document* dclx, dclg_span archive,
                                       const dclg_archive_limits* bounds)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
      if(!doc.read_bytes(binary(archive), limits(bounds)))
        {
          return fail(DCLG_INVALID_DCLX_DOCUMENT, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_write(dclx_document* dclx, dclg_span path, uint32_t flags)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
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
  dclg_status dclx_document_write_bytes(dclx_document* dclx, uint32_t flags, dclg_buffer** out)
  {
    dclx_update_options opts{ sizeof(opts), flags, 0 };
    return dclx_document_write_updated_bytes(dclx, &opts, out);
  }
  dclg_status dclx_document_write_updated(dclx_document* dclx, dclg_span destination,
                                          const dclx_update_options* options)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
      auto opts = update_options(options);
      auto status = prepare_write(doc, opts.flags);
      if(status != DCLG_OK)
        {
          return status;
        }
      if(!doc.write_file(file_path(destination), opts.flags & DCLG_ALLOW_STALE_ANNOTATIONS,
                         opts.flags & DCLG_ALLOW_STALE_SIDECARS, opts.verify, false))
        {
          return fail(DCLG_IO_ERROR, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_write_updated_bytes(dclx_document* dclx,
                                                const dclx_update_options* options,
                                                dclg_buffer** out)
  {
    return guarded([&]() -> dclg_status {
      auto& slot = output(out);
      auto& doc = dclx_of(dclx);
      auto opts = update_options(options);
      auto status = prepare_write(doc, opts.flags);
      if(status != DCLG_OK)
        {
          return status;
        }
      auto owner = std::make_unique<dclg_buffer>();
      const auto data = doc.write_bytes(opts.flags & DCLG_ALLOW_STALE_ANNOTATIONS,
                                        opts.flags & DCLG_ALLOW_STALE_SIDECARS, opts.verify);
      owner->bytes = binary_copy(data);
      slot = owner.release();
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_stale(const dclx_document* dclx, uint32_t* out)
  {
    return result(out, [&] { return stale(dclx_of(dclx)); });
  }
  dclg_status dclx_document_source_path(const dclx_document* dclx, dclg_buffer** out)
  {
    return buffer_result(out, [&] { return native::dclx_source_path(dclx_of(dclx)); });
  }
  dclg_status dclx_document_has_archive(const dclx_document* dclx, uint8_t* out)
  {
    return result(out, [&] { return dclx_of(dclx).has_archive(); });
  }
  dclg_status dclx_document_has_annotations(const dclx_document* dclx, uint8_t* out)
  {
    return result(out, [&] { return dclx_of(dclx).has_annotations(); });
  }
  dclg_status dclx_document_source_info(const dclx_document* dclx, dclx_part_info** out)
  {
    return result(out, [&]() -> dclx_part_info* {
      const auto& doc = dclx_of(dclx);
      auto item = doc.source_metadata();
      if(!item)
        {
          return nullptr;
        }
      const auto& zip = doc.artifacts();
      return new dclx_part_info{ *item, zip.info(item->part).value(), zip.stored(item->part) };
    });
  }
  dclg_status dclx_document_part_info(const dclx_document* dclx, dclg_span name,
                                      dclx_part_info** out)
  {
    return result(out, [&]() -> dclx_part_info* {
      const auto& doc = dclx_of(dclx);
      const std::string path(text(name));
      if(!native::archive::valid_path(path))
        {
          throw std::invalid_argument("invalid part path");
        }
      if(!doc.has_archive())
        {
          return nullptr;
        }
      const auto& zip = doc.artifacts();
      auto member = zip.info(path);
      if(!member)
        {
          return nullptr;
        }
      return new dclx_part_info{ { path, native::opc_model(zip).type(path), {}, {}, member->size },
                                 *member,
                                 zip.stored(path) };
    });
  }
  dclg_status dclx_part_info_get(const dclx_part_info* info, dclx_part_view* out)
  {
    return call([&] {
      auto& v = output(out);
      const auto& data = required(info);
      const auto& i = data.item;
      v = { view(i.part),
            view(i.mimetype),
            i.name ? view(*i.name) : dclg_span{},
            i.descriptor ? view(*i.descriptor) : dclg_span{},
            i.size,
            data.entry.compressed_size,
            data.entry.crc,
            data.entry.method,
            i.name.has_value(),
            i.descriptor.has_value(),
            data.stored };
    });
  }
  void dclx_part_info_release(dclx_part_info* info)
  {
    delete info;
  }
  dclg_status dclx_document_set_named_source(dclx_document* dclx, dclg_span data, dclg_span mime,
                                             const dclg_span* name)
  {
    return call([&] {
      auto& doc = dclx_of(dclx);
      if(!doc.set_source(binary(data), bytes(mime),
                         name ? std::optional<std::string>(text(*name)) : std::nullopt))
        {
          throw std::invalid_argument(doc.get_last_error());
        }
    });
  }
  dclg_status dclx_document_bind_source(dclx_document* dclx, dclg_span part, const dclg_span* name)
  {
    return call([&] {
      dclx_of(dclx).bind_source(std::string(text(part)),
                                name ? std::optional<std::string>(text(*name)) : std::nullopt);
    });
  }
  dclg_status dclx_document_extract_source(const dclx_document* dclx, dclg_span path)
  {
    return call([&] { dclx_of(dclx).extract_source(file_path(path)); });
  }
  dclg_status dclx_document_migrate_legacy_source(dclx_document* dclx)
  {
    return call([&] { dclx_of(dclx).migrate_legacy_source(); });
  }
  dclg_status dclx_document_page_images(const dclx_document* dclx, dclg_strings** out)
  {
    return result(out, [&] { return new dclg_strings{ dclx_of(dclx).page_images() }; });
  }
  dclg_status dclx_document_resolve_src(const dclx_document* dclx, dclg_span uri, dclg_buffer** out)
  {
    return result(out, [&]() -> dclg_buffer* {
      auto path = dclx_of(dclx).resolve_src(text(uri));
      return path ? new dclg_buffer{ *path } : nullptr;
    });
  }
  dclg_status dclx_document_has_source(const dclx_document* dclx, uint8_t* out)
  {
    return result(out, [&] { return dclx_of(dclx).has_source(); });
  }

  dclg_status dclx_document_get_source(const dclx_document* dclx, dclg_buffer** data,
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
      if(const auto src = dclx_of(dclx).get_source())
        {
          auto owned = std::make_unique<dclg_buffer>(dclg_buffer{ binary_copy(src->first) });
          *mimetype = new dclg_buffer{ src->second };
          *data = owned.release();
        }
    });
  }
  dclg_status dclx_document_set_source(dclx_document* dclx, dclg_span data, dclg_span mimetype)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
      if(!doc.set_source(binary(data), bytes(mimetype)))
        {
          return fail(DCLG_INVALID_ARGUMENT, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_clear_source(dclx_document* dclx)
  {
    return call([&] { dclx_of(dclx).clear_source(); });
  }
  dclg_status dclx_document_part(const dclx_document* dclx, dclg_span path, dclg_buffer** out)
  {
    return get_part(dclx, path, out, false);
  }
  dclg_status dclx_document_part_text(const dclx_document* dclx, dclg_span path, dclg_buffer** out)
  {
    return get_part(dclx, path, out, true);
  }
  dclg_status dclx_document_set_part(dclx_document* dclx, dclg_span path, dclg_span data,
                                     dclg_span content_type)
  {
    return call([&] {
      dclx_of(dclx).set_part_bytes(std::string(text(path)), binary(data),
                                   std::string(text(content_type)));
    });
  }
  dclg_status dclx_document_remove_part(dclx_document* dclx, dclg_span path)
  {
    return call([&] { dclx_of(dclx).remove_part(std::string(text(path))); });
  }
  dclg_status dclx_document_create_toc(dclx_document* dclx, uint32_t flags, uint8_t* created)
  {
    return guarded([&]() -> dclg_status {
      auto& out = output(created);
      constexpr uint32_t supported
          = DCLG_TOC_WITH_TABLES | DCLG_TOC_WITH_PICTURES | DCLG_TOC_FORCE | DCLG_TOC_WITH_NESTED;
      if(flags & ~supported)
        {
          return fail(DCLG_INVALID_ARGUMENT, "unknown table of contents flags");
        }
      auto& doc = dclx_of(dclx);
      bool changed = false;
      const native::heading_options options{ .with_tables = (flags & DCLG_TOC_WITH_TABLES) != 0,
                                             .with_pictures = (flags & DCLG_TOC_WITH_PICTURES) != 0,
                                             .with_nested = (flags & DCLG_TOC_WITH_NESTED) != 0 };
      if(not doc.create_toc(options, flags & DCLG_TOC_FORCE, changed))
        {
          return fail(DCLG_INVALID_XML, doc.get_last_error());
        }
      out = changed;
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_set_role(dclx_document* dclx, uint32_t role, const dclg_document* value)
  {
    return guarded([&]() -> dclg_status {
      auto& doc = dclx_of(dclx);
      if(!doc.set(role_of(role), *required(value).value))
        {
          return fail(DCLG_INVALID_XML, doc.get_last_error());
        }
      return DCLG_OK;
    });
  }
  dclg_status dclx_document_get_role(const dclx_document* dclx, uint32_t role, dclg_document** out)
  {
    return result(out, [&]() -> dclg_document* {
      auto copy = dclx_of(dclx).snapshot(role_of(role));
      if(!copy)
        {
          return nullptr;
        }
      return new dclg_document{ std::move(copy) };
    });
  }
  dclg_status dclx_document_clear_role(dclx_document* dclx, uint32_t role)
  {
    return call([&] { dclx_of(dclx).clear_role(role_of(role)); });
  }

  dclg_status dclx_document_archive_paths(const dclx_document* dclx, dclg_strings** out)
  {
    return result(out, [&] { return new dclg_strings{ dclx_of(dclx).archive_paths() }; });
  }
  dclg_status dclx_document_annotation_paths(dclg_strings** out)
  {
    return result(out,
                  [] { return new dclg_strings{ native::dclx_document::annotation_paths() }; });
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

  dclg_status dclx_document_validate(const dclx_document* dclx, dclx_document_report** out)
  {
    return result(out, [&] {
      const auto& doc = dclx_of(dclx);
      return new dclx_document_report{ native::validate_dclx(doc, doc.annotations_stale(),
                                                             doc.sidecars_stale()) };
    });
  }
  size_t dclx_document_report_size(const dclx_document_report* report)
  {
    return report ? report->result.errors.size() : 0;
  }
  dclg_status dclx_document_report_get(const dclx_document_report* report, size_t index,
                                       dclx_document_issue* out)
  {
    return call([&] {
      auto& issue = output(out);
      const auto& error = required(report).result.errors.at(index);
      issue = { view(error.code), view(error.path), view(error.message) };
    });
  }
  size_t dclx_document_report_warning_count(const dclx_document_report* report)
  {
    return report ? report->result.warnings.size() : 0;
  }
  dclg_status dclx_document_report_warning(const dclx_document_report* report, size_t index,
                                           dclx_document_issue* out)
  {
    return call([&] {
      auto& issue = output(out);
      const auto& w = required(report).result.warnings.at(index);
      issue = { view(w.code), view(w.path), view(w.message) };
    });
  }
  void dclx_document_report_release(dclx_document_report* report)
  {
    delete report;
  }
}

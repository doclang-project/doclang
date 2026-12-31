//-*-C++-*-
#ifndef DOCLANG_NATIVE_DCLX_DOCUMENT_H_
#define DOCLANG_NATIVE_DCLX_DOCUMENT_H_

#include <doclang/dclx_model.h>
#include <doclang/annotations.h>
#include <doclang/io/reader.h>
#include <doclang/io/writer.h>
#include <doclang/toc.h>

namespace doclang::native
{
  // The readers, writers and annotation helpers depend on the document model.
  inline bool dclx_document::read_file(const std::filesystem::path& path,
                                       const archive::limits& bounds)
  {
    const bool result = reader::read(path, *this, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool dclx_document::read_bytes(std::span<const std::byte> data,
                                        const archive::limits& bounds)
  {
    const bool result = reader::read_dclx_buffer(data, *this, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool dclx_document::read_xml(std::string_view xml)
  {
    // A source view points into the archive that clear() is about to destroy.
    const auto info = source_metadata();
    const auto source = get_source();
    archive::bytes_type preserved;
    if(source and not source->first.empty())
      {
        preserved.assign(source->first.begin(), source->first.end());
      }
    clear();
    const bool result = read(xml);
    if(source)
      {
        const auto error = get_last_error();
        if(!set_source(preserved, source->second, info->name))
          {
            throw std::invalid_argument(get_last_error());
          }
        set_last_error(error);
      }
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool dclx_document::write_file(const std::filesystem::path& path,
                                        bool allow_stale_annotations, bool allow_stale_sidecars,
                                        bool verify, bool replace, archive::write_stats* stats)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        return false;
      }
    const bool result
        = writer::write_dclx(path, *this, { .verify = verify, .replace = replace, .stats = stats });
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline std::vector<std::byte> dclx_document::write_bytes(bool allow_stale_annotations,
                                                           bool allow_stale_sidecars, bool verify)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        throw std::invalid_argument(get_last_error());
      }
    std::vector<std::byte> buffer;
    if(not writer::write_dclx_buffer(*this, buffer, { .verify = verify }))
      {
        throw std::invalid_argument(get_last_error());
      }
    reset_generations();
    return buffer;
  }

  inline bool dclx_document::sidecars_stale() const
  {
    return (has_summary() and summary_generation != generation())
           or (has_toc() and toc_generation != generation())
           or (has_concepts() and concepts_generation != generation())
           or (has_references() and references_generation != generation());
  }

  inline std::vector<std::string> dclx_document::archive_paths() const
  {
    return has_archive() ? artifacts().paths() : std::vector<std::string>{};
  }

  inline std::optional<std::span<const std::byte>>
  dclx_document::get_part_bytes(const std::string& path) const
  {
    if(not archive::valid_path(path))
      {
        throw std::invalid_argument("invalid dclx part path");
      }
    if(not has_archive())
      {
        return std::nullopt;
      }
    auto value = artifacts().bytes(path);
    if(!value && artifacts().has(path))
      {
        throw std::runtime_error("cannot read part or verify CRC: " + path);
      }
    return value;
  }

  inline void dclx_document::set_part_bytes(const std::string& path,
                                            std::span<const std::byte> data,
                                            const std::string& content_type)
  {
    if(not archive::valid_path(path) or protected_part(path)
       || (path.starts_with("annotations/") && (!has_archive() || !artifacts().has(path))))
      {
        throw std::invalid_argument("reserved or invalid dclx part path");
      }

    auto updated = has_archive() ? artifacts() : archive{};
    opc_model model(updated);
    model.prepare_changes(updated);
    model.ensure_document();
    model.declare(path, content_type);
    updated.set_bytes(path, data);
    model.save(updated);
    set_archive(std::move(updated));
  }

  inline void dclx_document::remove_part(const std::string& path)
  {
    const bool table = path == PROPERTIES_CSV || path == INSTANCES_CSV || path == ENTITIES_CSV
                       || path == RELATIONS_CSV;
    if(!archive::valid_path(path) || (protected_part(path) && !table))
      {
        throw std::invalid_argument("reserved or invalid dclx part path");
      }
    if(has_archive())
      {
        auto updated = artifacts();
        opc_model model(updated);
        model.prepare_changes(updated);
        if(model.target(SOURCE_REL_TYPE) == path || model.target(METADATA_REL_TYPE) == path)
          {
            throw std::invalid_argument("reserved source part");
          }
        model.undeclare(path);
        updated.erase(path);
        model.save(updated);
        set_archive(std::move(updated));
      }
    if(path == PROPERTIES_CSV)
      {
        properties.reset();
      }
    else if(path == INSTANCES_CSV)
      {
        instances.reset();
        invalidate_derived_entities();
      }
    else if(path == ENTITIES_CSV)
      {
        entities.reset();
        explicit_entities = false;
        enable_derived_entities();
      }
    else if(path == RELATIONS_CSV)
      {
        relations.reset();
      }
  }

  inline std::vector<std::string> dclx_document::annotation_paths()
  {
    return { PROPERTIES_CSV,  INSTANCES_CSV, ENTITIES_CSV, RELATIONS_CSV,
             REFERENCES_DCLG, SUMMARY_DCLG,  TOC_DCLG,     CONCEPTS_DCLG };
  }

  inline bool dclx_document::create_toc(bool with_tables, bool with_pictures, bool force,
                                        bool& created)
  {
    created = false;
    if(has_toc() and not force)
      {
        return true;
      }
    if(not valid())
      {
        set_last_error("Cannot create a table of contents without a loaded document");
        return false;
      }
    // Validate the candidate and its targets before replacing the existing TOC.
    created
        = set(dclx_role::TABLE_OF_CONTENTS, toc_detail::build(*this, with_tables, with_pictures));
    return created;
  }

  inline bool dclx_document::set(dclx_role role, const dclg_document& value)
  {
    bool result = false;
    switch(role)
      {
      case dclx_role::SUMMARY:
        result = set_summary_dclg(*this, value.raw());
        if(result)
          {
            summary_generation = generation();
          }
        break;
      case dclx_role::TABLE_OF_CONTENTS:
        result = set_toc_dclg(*this, value.raw());
        if(result)
          {
            toc_generation = generation();
          }
        break;
      case dclx_role::CONCEPTS:
        result = set_concepts_dclg(*this, value.raw());
        if(result)
          {
            concepts_generation = generation();
          }
        break;
      case dclx_role::REFERENCES:
        result = set_references_dclg(*this, value.raw());
        if(result)
          {
            references_generation = generation();
          }
        break;
      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
    return result;
  }

  inline const dclx_document::sidecar_type& dclx_document::get(dclx_role role) const
  {
    switch(role)
      {
      case dclx_role::SUMMARY:
        return get_summary();
      case dclx_role::TABLE_OF_CONTENTS:
        return get_toc();
      case dclx_role::CONCEPTS:
        return get_concepts();
      case dclx_role::REFERENCES:
        return get_references();
      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
  }

  inline std::shared_ptr<dclg_document> dclx_document::snapshot(dclx_role role) const
  {
    const auto& companion = get(role);
    if(!companion)
      {
        return nullptr;
      }
    auto copy = std::make_shared<dclg_document>();
    if(!copy->read(companion.value()->raw()))
      {
        throw std::invalid_argument(copy->get_last_error());
      }
    return copy;
  }
  inline void dclx_document::clear_role(dclx_role role)
  {
    switch(role)
      {
      case dclx_role::SUMMARY:
        clear_summary();
        break;
      case dclx_role::TABLE_OF_CONTENTS:
        clear_toc();
        break;
      case dclx_role::CONCEPTS:
        clear_concepts();
        break;
      case dclx_role::REFERENCES:
        clear_references();
        break;
      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
  }

  inline void dclx_document::reset_generations()
  {
    review_annotations();
    summary_generation = generation();
    toc_generation = generation();
    concepts_generation = generation();
    references_generation = generation();
  }

  inline bool dclx_document::check_staleness(bool allow_stale_annotations,
                                             bool allow_stale_sidecars)
  {
    if(annotations_stale() and not allow_stale_annotations)
      {
        set_last_error("DocLang edits may have invalidated annotation XPaths or character offsets; "
                       "pass allow_stale_annotations=True after reviewing them");
        return false;
      }
    if(sidecars_stale() and not allow_stale_sidecars)
      {
        set_last_error("DocLang edits may have invalidated sidecars; "
                       "repair them or pass allow_stale_sidecars=True after review");
        return false;
      }
    return true;
  }

  inline bool dclx_document::can_write(bool allow_stale_annotations, bool allow_stale_sidecars)
  {
    if(not check_staleness(allow_stale_annotations, allow_stale_sidecars))
      {
        return false;
      }
    if(has_toc())
      {
        std::string error;
        if(not validate_toc_targets(*this, *get_toc().value(), error))
          {
            set_last_error(error);
            return false;
          }
      }
    return true;
  }

  inline bool dclx_document::protected_part(const std::string& path) const
  {
    if(path == "document.xml" || path == TYPES_PATH || path == RELS_PATH || path == PROPERTIES_CSV
       || path == INSTANCES_CSV || path == ENTITIES_CSV || path == RELATIONS_CSV
       || path == REFERENCES_DCLG || path == SUMMARY_DCLG || path == TOC_DCLG
       || path == CONCEPTS_DCLG)
      {
        return true;
      }
    if(!has_archive())
      {
        return part_alias(archive{}, path);
      }
    if(part_alias(artifacts(), path))
      {
        return true;
      }
    opc_model model(artifacts());
    return model.target(SOURCE_REL_TYPE) == path || model.target(METADATA_REL_TYPE) == path;
  }

}
#endif

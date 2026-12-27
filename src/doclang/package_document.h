//-*-C++-*-
#ifndef DOCLANG_NATIVE_PACKAGE_DOCUMENT_H_
#define DOCLANG_NATIVE_PACKAGE_DOCUMENT_H_

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doclang/io/reader.h>
#include <doclang/io/writer.h>
#include <doclang/opc.h>
#include <doclang/source.h>
#include <doclang/package_queries.h>

namespace doclang::native
{
  enum class package_role
  {
    SUMMARY,
    TABLE_OF_CONTENTS,
    CONCEPTS,
    REFERENCES
  };

  // Editing the main document advances its generation. Track the last review of each independent
  // role.
  class package_document : public dclx_document
  {
  public:

    /* reading */
    bool read_file(const std::filesystem::path& path, const archive::limits& bounds);
    bool read_bytes(std::span<const std::byte> data, const archive::limits& bounds);
    bool read_xml(std::string_view xml);
    /* writing */
    bool check_staleness(bool allow_stale_annotations, bool allow_stale_sidecars);
    bool write_file(const std::filesystem::path& path, bool allow_stale_annotations,
                    bool allow_stale_sidecars);
    std::vector<std::byte> write_bytes(bool allow_stale_annotations, bool allow_stale_sidecars);
    bool annotations_stale() const;
    bool sidecars_stale() const;
    /* parts */
    std::vector<std::string> archive_paths() const;
    std::optional<std::span<const std::byte>> get_part_bytes(const std::string& path) const;
    void set_part_bytes(const std::string& path, std::span<const std::byte> data,
                        const std::string& content_type);
    void remove_part(const std::string& path);
    static std::vector<std::string> annotation_paths();
    /* companion documents */
    bool set(package_role role, const dclg_document& value);
    const sidecar_type& get(package_role role) const;
    std::shared_ptr<dclg_document> snapshot(package_role role) const;
    void clear_role(package_role role);

  private:

    /* write checks and state */
    void reset_generations();
    bool can_write(bool allow_stale_annotations, bool allow_stale_sidecars);
    static bool protected_part(const std::string& path);

  private:

    /* generations */
    std::size_t annotation_generation = 0;
    std::size_t summary_generation = 0;
    std::size_t toc_generation = 0;
    std::size_t concepts_generation = 0;
    std::size_t references_generation = 0;
  };
  inline bool package_document::read_file(const std::filesystem::path& path,
                                          const archive::limits& bounds)
  {
    const bool result = reader::read(path, *this, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool package_document::read_bytes(std::span<const std::byte> data,
                                           const archive::limits& bounds)
  {
    const bool result = reader::read_dclx_buffer(data, *this, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool package_document::read_xml(std::string_view xml)
  {
    // A source view points into the archive that clear() is about to destroy.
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
        if(!set_source(preserved, source->second))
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

  inline bool package_document::write_file(const std::filesystem::path& path,
                                           bool allow_stale_annotations, bool allow_stale_sidecars)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        return false;
      }
    const bool result = writer::write_dclx(path, *this);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline std::vector<std::byte> package_document::write_bytes(bool allow_stale_annotations,
                                                              bool allow_stale_sidecars)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        throw std::invalid_argument(get_last_error());
      }
    std::vector<std::byte> buffer;
    if(not writer::write_dclx_buffer(*this, buffer))
      {
        throw std::invalid_argument(get_last_error());
      }
    reset_generations();
    return buffer;
  }

  inline bool package_document::annotations_stale() const
  {
    return (not get_properties().empty() or not get_instances().empty()
            or not get_entities().empty() or not get_relations().empty())
           and generation() != annotation_generation;
  }

  inline bool package_document::sidecars_stale() const
  {
    return (has_summary() and summary_generation != generation())
           or (has_toc() and toc_generation != generation())
           or (has_concepts() and concepts_generation != generation())
           or (has_references() and references_generation != generation());
  }

  inline std::vector<std::string> package_document::archive_paths() const
  {
    return has_archive() ? artifacts().paths() : std::vector<std::string>{};
  }

  inline std::optional<std::span<const std::byte>>
  package_document::get_part_bytes(const std::string& path) const
  {
    if(not archive::valid_path(path))
      {
        throw std::invalid_argument("invalid dclx part path");
      }
    if(not has_archive())
      {
        return std::nullopt;
      }
    return artifacts().bytes(path);
  }

  inline void package_document::set_part_bytes(const std::string& path,
                                               std::span<const std::byte> data,
                                               const std::string& content_type)
  {
    if(not archive::valid_path(path) or protected_part(path))
      {
        throw std::invalid_argument("reserved or invalid dclx part path");
      }

    archive created;
    auto& updated = has_archive() ? artifacts() : created;
    std::string error;
    if(!set_part_content_type(updated, path, content_type, error))
      {
        throw std::invalid_argument(error);
      }
    updated.set_bytes(path, data);
    if(!has_archive())
      {
        set_archive(std::move(created));
      }
  }

  inline void package_document::remove_part(const std::string& path)
  {
    if(not archive::valid_path(path) or protected_part(path))
      {
        throw std::invalid_argument("reserved or invalid dclx part path");
      }
    if(has_archive())
      {
        artifacts().erase(path);
        remove_part_content_type(artifacts(), path);
      }
  }

  inline std::vector<std::string> package_document::annotation_paths()
  {
    return { PROPERTIES_CSV,  INSTANCES_CSV, ENTITIES_CSV, RELATIONS_CSV,
             REFERENCES_DCLG, SUMMARY_DCLG,  TOC_DCLG,     CONCEPTS_DCLG };
  }

  inline bool package_document::set(package_role role, const dclg_document& value)
  {
    bool result = false;
    switch(role)
      {
      case package_role::SUMMARY:
        result = set_summary_dclg(*this, value.raw());
        if(result)
          {
            summary_generation = generation();
          }
        break;
      case package_role::TABLE_OF_CONTENTS:
        result = set_toc_dclg(*this, value.raw());
        if(result)
          {
            toc_generation = generation();
          }
        break;
      case package_role::CONCEPTS:
        result = set_concepts_dclg(*this, value.raw());
        if(result)
          {
            concepts_generation = generation();
          }
        break;
      case package_role::REFERENCES:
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

  inline const package_document::sidecar_type& package_document::get(package_role role) const
  {
    switch(role)
      {
      case package_role::SUMMARY:
        return get_summary();
      case package_role::TABLE_OF_CONTENTS:
        return get_toc();
      case package_role::CONCEPTS:
        return get_concepts();
      case package_role::REFERENCES:
        return get_references();
      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
  }

  inline std::shared_ptr<dclg_document> package_document::snapshot(package_role role) const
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
  inline void package_document::clear_role(package_role role)
  {
    switch(role)
      {
      case package_role::SUMMARY:
        clear_summary();
        break;
      case package_role::TABLE_OF_CONTENTS:
        clear_toc();
        break;
      case package_role::CONCEPTS:
        clear_concepts();
        break;
      case package_role::REFERENCES:
        clear_references();
        break;
      default:
        throw std::invalid_argument("invalid DCLX document role");
      }
  }

  inline void package_document::reset_generations()
  {
    annotation_generation = generation();
    summary_generation = generation();
    toc_generation = generation();
    concepts_generation = generation();
    references_generation = generation();
  }

  inline bool package_document::check_staleness(bool allow_stale_annotations,
                                                bool allow_stale_sidecars)
  {
    if(annotations_stale() and not allow_stale_annotations)
      {
        set_last_error("DocLang edits may have shifted annotation XPath references; "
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

  inline bool package_document::can_write(bool allow_stale_annotations, bool allow_stale_sidecars)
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

  inline bool package_document::protected_part(const std::string& path)
  {
    return path == "document.xml" or path == "[Content_Types].xml" or path == "_rels/.rels"
           or path.rfind("annotations/", 0) == 0 or path == SOURCE_MIMETYPE
           or path == SOURCE_DOCUMENT;
  }

}
#endif

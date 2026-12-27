#ifndef DOCLANG_PYBIND_X_DOCUMENT_H_
#define DOCLANG_PYBIND_X_DOCUMENT_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <doclang/package_queries.h>
#include <doclang/dclx_document.h>
#include <doclang/io/reader.h>
#include <doclang/io/writer.h>
#include <doclang/opc.h>
#include <pybind/doclang_document.h>

namespace doclang::binding
{
  namespace py = pybind11;

  enum class DocLangXDocumentRole
  {
    SUMMARY,
    TABLE_OF_CONTENTS,
    CONCEPTS,
    REFERENCES
  };

  class DocLangXDocument : public DoclangDocument
  {
  public:

    DocLangXDocument();
    DocLangXDocument(std::optional<py::bytes> source, std::optional<std::string> source_mimetype);
    DocLangXDocument(const std::string& xml, std::optional<py::bytes> source = std::nullopt,
                     std::optional<std::string> source_mimetype = std::nullopt);
    DocLangXDocument(const DoclangDocument& dclg, std::optional<py::bytes> source = std::nullopt,
                     std::optional<std::string> source_mimetype = std::nullopt);

    /* original source */
    bool has_source() const;
    std::optional<std::pair<py::bytes, std::string>> get_source() const;
    void set_source(py::bytes data, const std::string& mimetype);
    void clear_source();

    /* reading */
    static std::uint64_t hash(const std::string& text);
    bool read(const std::string& path, const native::archive::limits& bounds = {});
    bool read_bytes(py::bytes data, const native::archive::limits& bounds = {});
    bool read_xml(const std::string& xml) override;

    /* writing */
    bool write(const std::string& path, bool allow_stale_annotations = false,
               bool allow_stale_sidecars = false);
    py::bytes write_bytes(bool allow_stale_annotations = false, bool allow_stale_sidecars = false);

    /* state and validation */
    bool annotations_stale() const;
    bool sidecars_stale() const;
    bool has_archive() const;
    bool has_annotations() const;
    std::string source_path() const;
    py::dict validate_package() const;

    /* archive parts */
    std::vector<std::string> archive_paths() const;
    std::optional<py::bytes> get_part_bytes(const std::string& path) const;
    std::optional<std::string> get_part_text(const std::string& path) const;
    void set_part_bytes(const std::string& path, py::bytes data, const std::string& content_type);
    void set_part_text(const std::string& path, const std::string& data,
                       const std::string& content_type);
    void remove_part(const std::string& path);

    /* annotations and companion documents */
    std::vector<std::string> annotation_paths() const;
    bool set(DocLangXDocumentRole role, const DoclangDocument& value);
    std::optional<DoclangDocument> get(DocLangXDocumentRole role) const;
    void clear(DocLangXDocumentRole role);

    /* annotation queries */
    py::dict overview() const;
    py::list properties() const;
    py::list entities() const;
    py::list instances() const;
    py::list relations() const;
    py::list query_properties(const std::string& type = "", const std::string& label = "",
                              const std::string& xpath = "", float min_conf = 0.0f) const;
    py::list query_entities(const std::string& type = "", const std::string& subtype = "",
                            const std::string& name = "", const std::string& name_contains = "",
                            std::size_t min_count = 0) const;
    py::list query_instances(const std::string& type = "", const std::string& subtype = "",
                             const std::string& name = "", const std::string& name_contains = "",
                             const std::string& xpath = "", float min_conf = 0.0f,
                             std::uint64_t entity_hash = 0) const;
    py::list query_relations(const std::string& name = "", const std::string& name_contains = "",
                             float min_conf = 0.0f, std::uint64_t hash_i = 0,
                             std::uint64_t hash_j = 0) const;
    std::optional<std::pair<std::size_t, std::size_t>>
    table_coordinates(const std::string& xpath) const;

  private:

    /* construction and companion documents */
    explicit DocLangXDocument(std::shared_ptr<native::dclx_document> value);
    static std::optional<DoclangDocument>
    sidecar_wrapper(const native::dclx_document::sidecar_type& sidecar);

    /* write checks and state */
    bool can_write(bool allow_stale_annotations, bool allow_stale_sidecars);
    void reset_generations();
    static bool protected_part(const std::string& path);

  private:

    /* state */
    std::shared_ptr<native::dclx_document> doc;
    std::size_t annotation_generation = 0;
    std::size_t summary_generation = 0;
    std::size_t toc_generation = 0;
    std::size_t concepts_generation = 0;
    std::size_t references_generation = 0;
  };

  namespace detail
  {
    template <typename record_type>
    py::list rows_from_records(const std::vector<record_type>& records)
    {
      py::list rows;
      for(const auto& record : records)
        {
          py::tuple values = py::cast(record.values());
          py::dict row;
          for(std::size_t i = 0; i < record_type::HEADERS.size(); ++i)
            {
              row[py::str(record_type::HEADERS[i])] = values[i];
            }
          rows.append(row);
        }
      return rows;
    }
  }

  inline DocLangXDocument::DocLangXDocument()
      : DocLangXDocument(std::make_shared<native::dclx_document>())
  {
  }

  inline DocLangXDocument::DocLangXDocument(std::optional<py::bytes> source,
                                            std::optional<std::string> source_mimetype)
      : DocLangXDocument()
  {
    if(source.has_value() != source_mimetype.has_value())
      {
        throw py::value_error("source and source_mimetype must be supplied together");
      }
    if(source)
      {
        set_source(*source, *source_mimetype);
      }
  }

  inline DocLangXDocument::DocLangXDocument(const std::string& xml, std::optional<py::bytes> source,
                                            std::optional<std::string> source_mimetype)
      : DocLangXDocument(std::move(source), std::move(source_mimetype))
  {
    read_xml(xml);
  }

  inline DocLangXDocument::DocLangXDocument(const DoclangDocument& dclg,
                                            std::optional<py::bytes> source,
                                            std::optional<std::string> source_mimetype)
      : DocLangXDocument(dclg.xml(), std::move(source), std::move(source_mimetype))
  {
  }

  inline bool DocLangXDocument::has_source() const
  {
    return doc->has_source();
  }

  inline std::optional<std::pair<py::bytes, std::string>> DocLangXDocument::get_source() const
  {
    const auto source = doc->get_source();
    if(not source)
      {
        return std::nullopt;
      }
    return std::make_pair(
        py::bytes(reinterpret_cast<const char*>(source->first.data()), source->first.size()),
        source->second);
  }

  inline void DocLangXDocument::set_source(py::bytes data, const std::string& mimetype)
  {
    const std::string buffer = data;
    if(not doc->set_source(std::span<const std::byte>(
                               reinterpret_cast<const std::byte*>(buffer.data()), buffer.size()),
                           mimetype))
      {
        throw py::value_error(doc->get_last_error());
      }
  }

  inline void DocLangXDocument::clear_source()
  {
    doc->clear_source();
  }

  inline std::uint64_t DocLangXDocument::hash(const std::string& text)
  {
    return native::dclx_document::hash(text);
  }

  inline void DocLangXDocument::reset_generations()
  {
    annotation_generation = doc->generation();
    summary_generation = doc->generation();
    toc_generation = doc->generation();
    concepts_generation = doc->generation();
    references_generation = doc->generation();
  }

  inline bool DocLangXDocument::read(const std::string& path, const native::archive::limits& bounds)
  {
    const bool result = native::reader::read(path, *doc, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool DocLangXDocument::read_bytes(py::bytes data, const native::archive::limits& bounds)
  {
    const std::string buffer = data;
    const auto* ptr = reinterpret_cast<const std::byte*>(buffer.data());
    const bool result = native::reader::read_dclx_buffer(
        std::span<const std::byte>(ptr, buffer.size()), *doc, bounds);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool DocLangXDocument::read_xml(const std::string& xml)
  {
    // Replace XML and annotations while retaining the original source.
    const auto source = get_source();
    doc->clear();
    const bool result = doc->read(xml);
    if(source)
      {
        const auto error = doc->get_last_error();
        set_source(source->first, source->second);
        doc->set_last_error(error);
      }
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline bool DocLangXDocument::annotations_stale() const
  {
    return (not doc->get_properties().empty() or not doc->get_instances().empty()
            or not doc->get_entities().empty() or not doc->get_relations().empty())
           and doc->generation() != annotation_generation;
  }

  inline bool DocLangXDocument::sidecars_stale() const
  {
    return (doc->has_summary() and summary_generation != doc->generation())
           or (doc->has_toc() and toc_generation != doc->generation())
           or (doc->has_concepts() and concepts_generation != doc->generation())
           or (doc->has_references() and references_generation != doc->generation());
  }

  inline bool DocLangXDocument::can_write(bool allow_stale_annotations, bool allow_stale_sidecars)
  {
    if(annotations_stale() and not allow_stale_annotations)
      {
        doc->set_last_error("DocLang edits may have shifted annotation XPath references; "
                            "pass allow_stale_annotations=True after reviewing them");
        return false;
      }
    if(sidecars_stale() and not allow_stale_sidecars)
      {
        doc->set_last_error("DocLang edits may have invalidated sidecars; "
                            "repair them or pass allow_stale_sidecars=True after review");
        return false;
      }
    if(doc->has_toc())
      {
        std::string error;
        if(not native::validate_toc_targets(*doc, *doc->get_toc().value(), error))
          {
            doc->set_last_error(error);
            return false;
          }
      }
    return true;
  }

  inline bool DocLangXDocument::write(const std::string& path, bool allow_stale_annotations,
                                      bool allow_stale_sidecars)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        return false;
      }
    const bool result = native::writer::write_dclx(path, *doc);
    if(result)
      {
        reset_generations();
      }
    return result;
  }

  inline py::bytes DocLangXDocument::write_bytes(bool allow_stale_annotations,
                                                 bool allow_stale_sidecars)
  {
    if(not can_write(allow_stale_annotations, allow_stale_sidecars))
      {
        throw py::value_error(doc->get_last_error());
      }
    std::vector<std::byte> buffer;
    if(not native::writer::write_dclx_buffer(*doc, buffer))
      {
        throw py::value_error(doc->get_last_error());
      }
    reset_generations();
    return py::bytes(reinterpret_cast<const char*>(buffer.data()), buffer.size());
  }

  inline bool DocLangXDocument::has_archive() const
  {
    return doc->has_archive();
  }

  inline bool DocLangXDocument::has_annotations() const
  {
    return doc->has_annotations();
  }

  inline std::string DocLangXDocument::source_path() const
  {
    return doc->get_source_path().string();
  }

  inline std::vector<std::string> DocLangXDocument::archive_paths() const
  {
    return doc->has_archive() ? doc->artifacts().paths() : std::vector<std::string>{};
  }

  inline bool DocLangXDocument::protected_part(const std::string& path)
  {
    return path == "document.xml" or path == "[Content_Types].xml" or path == "_rels/.rels"
           or path.rfind("annotations/", 0) == 0 or path == native::SOURCE_MIMETYPE
           or path == native::SOURCE_DOCUMENT;
  }

  inline std::optional<py::bytes> DocLangXDocument::get_part_bytes(const std::string& path) const
  {
    if(not native::archive::valid_path(path))
      {
        throw py::value_error("invalid dclx part path");
      }
    if(not doc->has_archive())
      {
        return std::nullopt;
      }
    const auto part = doc->artifacts().bytes(path);
    if(not part)
      {
        return std::nullopt;
      }
    return py::bytes(reinterpret_cast<const char*>(part->data()), part->size());
  }

  inline std::optional<std::string> DocLangXDocument::get_part_text(const std::string& path) const
  {
    const auto part = get_part_bytes(path);
    if(not part)
      {
        return std::nullopt;
      }
    return part->attr("decode")("utf-8").cast<std::string>();
  }

  inline void DocLangXDocument::set_part_bytes(const std::string& path, py::bytes data,
                                               const std::string& content_type)
  {
    if(not native::archive::valid_path(path) or protected_part(path))
      {
        throw py::value_error("reserved or invalid dclx part path");
      }
    if(not doc->has_archive())
      {
        doc->set_archive(native::archive{});
      }
    const std::string value = data;
    std::string error;
    if(not native::set_part_content_type(doc->artifacts(), path, content_type, error))
      {
        throw py::value_error(error);
      }
    const auto* ptr = reinterpret_cast<const std::byte*>(value.data());
    doc->artifacts().set_bytes(path, std::span<const std::byte>(ptr, value.size()));
  }

  inline void DocLangXDocument::set_part_text(const std::string& path, const std::string& data,
                                              const std::string& content_type)
  {
    set_part_bytes(path, py::bytes(data), content_type);
  }

  inline void DocLangXDocument::remove_part(const std::string& path)
  {
    if(not native::archive::valid_path(path) or protected_part(path))
      {
        throw py::value_error("reserved or invalid dclx part path");
      }
    if(doc->has_archive())
      {
        doc->artifacts().erase(path);
        native::remove_part_content_type(doc->artifacts(), path);
      }
  }

  inline py::dict DocLangXDocument::validate_package() const
  {
    const auto report = native::validate_package(*doc, annotations_stale(), sidecars_stale());
    py::list errors;
    for(const auto& error : report.errors)
      {
        py::dict issue;
        issue["code"] = error.code;
        issue["path"] = error.path;
        issue["message"] = error.message;
        errors.append(issue);
      }
    py::dict result;
    result["ok"] = report.ok();
    result["errors"] = errors;
    return result;
  }

  inline std::vector<std::string> DocLangXDocument::annotation_paths() const
  {
    return { native::PROPERTIES_CSV, native::INSTANCES_CSV,   native::ENTITIES_CSV,
             native::RELATIONS_CSV,  native::REFERENCES_DCLG, native::SUMMARY_DCLG,
             native::TOC_DCLG,       native::CONCEPTS_DCLG };
  }

  inline bool DocLangXDocument::set(DocLangXDocumentRole role, const DoclangDocument& value)
  {
    bool result = false;
    switch(role)
      {
      case DocLangXDocumentRole::SUMMARY:
        result = native::set_summary_dclg(*doc, value.xml());
        if(result)
          {
            summary_generation = doc->generation();
          }
        break;
      case DocLangXDocumentRole::TABLE_OF_CONTENTS:
        result = native::set_toc_dclg(*doc, value.xml());
        if(result)
          {
            toc_generation = doc->generation();
          }
        break;
      case DocLangXDocumentRole::CONCEPTS:
        result = native::set_concepts_dclg(*doc, value.xml());
        if(result)
          {
            concepts_generation = doc->generation();
          }
        break;
      case DocLangXDocumentRole::REFERENCES:
        result = native::set_references_dclg(*doc, value.xml());
        if(result)
          {
            references_generation = doc->generation();
          }
        break;
      default:
        throw py::value_error("invalid DCLX document role");
      }
    return result;
  }

  inline std::optional<DoclangDocument> DocLangXDocument::get(DocLangXDocumentRole role) const
  {
    switch(role)
      {
      case DocLangXDocumentRole::SUMMARY:
        return sidecar_wrapper(doc->get_summary());
      case DocLangXDocumentRole::TABLE_OF_CONTENTS:
        return sidecar_wrapper(doc->get_toc());
      case DocLangXDocumentRole::CONCEPTS:
        return sidecar_wrapper(doc->get_concepts());
      case DocLangXDocumentRole::REFERENCES:
        return sidecar_wrapper(doc->get_references());
      default:
        throw py::value_error("invalid DCLX document role");
      }
  }

  inline void DocLangXDocument::clear(DocLangXDocumentRole role)
  {
    switch(role)
      {
      case DocLangXDocumentRole::SUMMARY:
        doc->clear_summary();
        break;
      case DocLangXDocumentRole::TABLE_OF_CONTENTS:
        doc->clear_toc();
        break;
      case DocLangXDocumentRole::CONCEPTS:
        doc->clear_concepts();
        break;
      case DocLangXDocumentRole::REFERENCES:
        doc->clear_references();
        break;
      default:
        throw py::value_error("invalid DCLX document role");
      }
  }

  inline py::dict DocLangXDocument::overview() const
  {
    const auto summary = native::overview(*doc);
    py::dict result;
    result["valid"] = summary.valid;
    result["source_path"] = summary.source_path;
    result["has_archive"] = summary.has_archive;
    result["has_annotations"] = summary.has_annotations;
    result["properties"] = summary.properties;
    result["instances"] = summary.instances;
    result["entities"] = summary.entities;
    result["relations"] = summary.relations;
    result["has_references"] = summary.has_references;
    result["has_summary"] = summary.has_summary;
    result["has_toc"] = summary.has_toc;
    result["has_concepts"] = summary.has_concepts;
    return result;
  }

  inline py::list DocLangXDocument::properties() const
  {
    return detail::rows_from_records(doc->get_properties());
  }

  inline py::list DocLangXDocument::entities() const
  {
    return detail::rows_from_records(doc->get_entities());
  }

  inline py::list DocLangXDocument::instances() const
  {
    return detail::rows_from_records(doc->get_instances());
  }

  inline py::list DocLangXDocument::relations() const
  {
    return detail::rows_from_records(doc->get_relations());
  }

  inline py::list DocLangXDocument::query_properties(const std::string& type,
                                                     const std::string& label,
                                                     const std::string& xpath, float min_conf) const
  {
    return detail::rows_from_records(native::query_properties(*doc, type, label, xpath, min_conf));
  }

  inline py::list DocLangXDocument::query_entities(const std::string& type,
                                                   const std::string& subtype,
                                                   const std::string& name,
                                                   const std::string& name_contains,
                                                   std::size_t min_count) const
  {
    return detail::rows_from_records(
        native::query_entities(*doc, type, subtype, name, name_contains, min_count));
  }

  inline py::list DocLangXDocument::query_instances(const std::string& type,
                                                    const std::string& subtype,
                                                    const std::string& name,
                                                    const std::string& name_contains,
                                                    const std::string& xpath, float min_conf,
                                                    std::uint64_t entity_hash) const
  {
    return detail::rows_from_records(native::query_instances(
        *doc, type, subtype, name, name_contains, xpath, min_conf, entity_hash));
  }

  inline py::list DocLangXDocument::query_relations(const std::string& name,
                                                    const std::string& name_contains,
                                                    float min_conf, std::uint64_t hash_i,
                                                    std::uint64_t hash_j) const
  {
    return detail::rows_from_records(
        native::query_relations(*doc, name, name_contains, min_conf, hash_i, hash_j));
  }

  inline std::optional<std::pair<std::size_t, std::size_t>>
  DocLangXDocument::table_coordinates(const std::string& xpath) const
  {
    const auto lookup = native::resolve_doclang_path(doc->root(), xpath);
    if(not lookup.found)
      {
        doc->set_last_error(lookup.error);
        return std::nullopt;
      }
    doc->set_last_error("");
    return native::table_coordinates(doc->root(), xpath);
  }

  inline DocLangXDocument::DocLangXDocument(std::shared_ptr<native::dclx_document> value)
      : DoclangDocument(value), doc(std::move(value))
  {
  }

  inline std::optional<DoclangDocument>
  DocLangXDocument::sidecar_wrapper(const native::dclx_document::sidecar_type& sidecar)
  {
    if(not sidecar)
      {
        return std::nullopt;
      }
    auto copy = std::make_shared<native::dclg_document>();
    if(not copy->read(sidecar.value()->raw()))
      {
        throw py::value_error(copy->get_last_error());
      }
    return DoclangDocument(std::move(copy));
  }
}

#endif

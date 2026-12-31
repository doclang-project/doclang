//-*-C++-*-

#ifndef DOCLANG_NATIVE_DCLX_MODEL_H_
#define DOCLANG_NATIVE_DCLX_MODEL_H_

#include <cstddef>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pugixml.hpp>

#include <doclang/records.h>
#include <doclang/archive.h>
#include <doclang/content.h>
#include <doclang/dclg_document.h>
#include <doclang/navigation.h>
#include <doclang/opc.h>
#include <doclang/source.h>

namespace doclang::native
{

  // Keep the review generation with its own table. Replacing one table cannot
  // acknowledge stale rows in any of the other three.
  template <typename Row> class annotation_table
  {
  public:

    /* storage and review */
    std::shared_ptr<std::vector<Row>> shared_rows() const;
    std::vector<Row>& rows();
    const std::vector<Row>& rows() const;
    bool changed() const;
    void loaded();
    void reset();
    bool stale(std::size_t generation) const;
    void review(std::size_t generation);

    /* editing */
    void set(std::vector<Row> values, std::size_t generation);
    void append(Row value, std::size_t generation);
    void update(std::size_t index, Row value, std::size_t generation);
    void erase(std::size_t index);

  private:

    std::shared_ptr<std::vector<Row>> values = std::make_shared<std::vector<Row>>();
    std::size_t reviewed = 0;
    bool modified = false;
  };

  template <typename Row>
  std::shared_ptr<std::vector<Row>> annotation_table<Row>::shared_rows() const
  {
    return values;
  }
  template <typename Row> std::vector<Row>& annotation_table<Row>::rows()
  {
    modified = true;
    return *values;
  }
  template <typename Row> const std::vector<Row>& annotation_table<Row>::rows() const
  {
    return *values;
  }
  template <typename Row> bool annotation_table<Row>::changed() const
  {
    return modified;
  }
  template <typename Row> void annotation_table<Row>::loaded()
  {
    modified = false;
  }
  template <typename Row> void annotation_table<Row>::reset()
  {
    values->clear();
    modified = false;
  }
  template <typename Row> bool annotation_table<Row>::stale(std::size_t generation) const
  {
    return not values->empty() and reviewed != generation;
  }
  template <typename Row> void annotation_table<Row>::review(std::size_t generation)
  {
    reviewed = generation;
  }
  template <typename Row>
  void annotation_table<Row>::set(std::vector<Row> rows, std::size_t generation)
  {
    *values = std::move(rows);
    modified = true;
    review(generation);
  }
  template <typename Row> void annotation_table<Row>::append(Row value, std::size_t generation)
  {
    values->push_back(std::move(value));
    modified = true;
    if(values->size() == 1)
      {
        review(generation);
      }
  }
  template <typename Row>
  void annotation_table<Row>::update(std::size_t index, Row value, std::size_t generation)
  {
    values->at(index) = std::move(value);
    modified = true;
    if(values->size() == 1)
      {
        review(generation);
      }
  }
  template <typename Row> void annotation_table<Row>::erase(std::size_t index)
  {
    if(index >= values->size())
      {
        throw std::out_of_range("annotation row index out of range");
      }
    values->erase(values->begin() + index);
    modified = true;
  }

  enum class dclx_role
  {
    SUMMARY,
    TABLE_OF_CONTENTS,
    CONCEPTS,
    REFERENCES
  };

  class dclx_document : public dclg_document
  {
  public:

    // Named companion documents are parsed DCLG, never raw strings.
    typedef std::optional<std::shared_ptr<dclg_document>> sidecar_type;

    dclx_document();

    /* reading */
    bool read_file(const std::filesystem::path& path, const archive::limits& bounds);
    bool read_bytes(std::span<const std::byte> data, const archive::limits& bounds);
    bool read_xml(std::string_view xml);
    /* writing */
    bool check_staleness(bool allow_stale_annotations, bool allow_stale_sidecars);
    bool write_file(const std::filesystem::path& path, bool allow_stale_annotations,
                    bool allow_stale_sidecars, bool verify = false, bool replace = true,
                    archive::write_stats* stats = nullptr);
    std::vector<std::byte> write_bytes(bool allow_stale_annotations, bool allow_stale_sidecars,
                                       bool verify = false);
    bool sidecars_stale() const;
    /* parts */
    std::vector<std::string> archive_paths() const;
    std::optional<std::span<const std::byte>> get_part_bytes(const std::string& path) const;
    void set_part_bytes(const std::string& path, std::span<const std::byte> data,
                        const std::string& content_type);
    void remove_part(const std::string& path);
    static std::vector<std::string> annotation_paths();
    /* companion documents */
    bool create_toc(heading_options options, bool force, bool& created);
    bool set(dclx_role role, const dclg_document& value);
    const sidecar_type& get(dclx_role role) const;
    std::shared_ptr<dclg_document> snapshot(dclx_role role) const;
    void clear_role(dclx_role role);

    /* state */
    void clear();

    void set_source_path(std::filesystem::path path);
    const std::filesystem::path& get_source_path() const;

    /* archive parts */
    bool has_archive() const;

    archive& artifacts();
    const archive& artifacts() const;

    void set_archive(archive value);
    void clear_archive();

    /* original source */
    bool has_source() const;
    std::optional<std::pair<std::span<const std::byte>, std::string>> get_source() const;
    std::optional<source_info> source_metadata() const;
    bool set_source(std::span<const std::byte> data, std::string_view mimetype,
                    const std::optional<std::string>& name = {});
    void bind_source(const std::string& part, const std::optional<std::string>& name = {});
    void extract_source(const std::filesystem::path& destination) const;
    std::vector<std::string> page_images() const;
    std::optional<std::string> resolve_src(std::string_view uri) const;
    void migrate_legacy_source();
    void clear_source();

    /* graph annotations */
    std::shared_ptr<std::vector<base_property>> shared_properties();
    std::shared_ptr<std::vector<base_instance>> shared_instances();
    std::shared_ptr<std::vector<base_entity>> shared_entities();
    std::shared_ptr<std::vector<base_relation>> shared_relations();

    /* graph annotations: writing */
    std::vector<base_property>& mutable_properties();
    std::vector<base_instance>& mutable_instances();
    std::vector<base_entity>& mutable_entities();
    std::vector<base_relation>& mutable_relations();

    annotation_table<base_property>& edit_properties();
    annotation_table<base_instance>& edit_instances();
    annotation_table<base_entity>& edit_entities();
    annotation_table<base_relation>& edit_relations();

    /* graph annotations: reading */
    const std::vector<base_property>& get_properties() const;
    const std::vector<base_instance>& get_instances() const;
    const std::vector<base_entity>& get_entities() const;
    const std::vector<base_relation>& get_relations() const;

    /* graph annotations: maintenance */
    bool has_annotations() const;
    void clear_annotations();
    void enable_derived_entities();
    void invalidate_derived_entities();
    bool has_entity_table() const;
    void mark_entity_table();
    bool annotations_stale() const;
    void review_annotations();

    /* companion documents: reading */
    bool has_references() const;
    bool has_summary() const;
    bool has_toc() const;
    bool has_concepts() const;

    const sidecar_type& get_references() const;
    const sidecar_type& get_summary() const;
    const sidecar_type& get_toc() const;
    const sidecar_type& get_concepts() const;

    /* companion documents: writing */
    void set_references(std::shared_ptr<dclg_document> value);
    void set_summary(std::shared_ptr<dclg_document> value);
    void set_toc(std::shared_ptr<dclg_document> value);
    void set_concepts(std::shared_ptr<dclg_document> value);

    void clear_references();
    void clear_summary();
    void clear_toc();
    void clear_concepts();

  private:

    /* write checks and state */
    void reset_generations();
    bool can_write(bool allow_stale_annotations, bool allow_stale_sidecars);
    bool protected_part(const std::string& path) const;

  private:

    /* state */
    annotation_table<base_property> properties;
    annotation_table<base_instance> instances;
    mutable annotation_table<base_entity> entities;
    annotation_table<base_relation> relations;

    bool explicit_entities = false, derive_entities = false;
    mutable bool derived_ready = false;

    sidecar_type references;
    sidecar_type summary;
    sidecar_type toc;
    sidecar_type concepts;

    std::optional<archive> artifact_archive;
    std::filesystem::path source_path;

    /* last reviewed generation of each sidecar */
    std::size_t summary_generation = 0;
    std::size_t toc_generation = 0;
    std::size_t concepts_generation = 0;
    std::size_t references_generation = 0;
  };

  inline dclx_document::dclx_document() = default;

  inline std::optional<source_info> dclx_document::source_metadata() const
  {
    if(!has_archive())
      {
        return {};
      }
    return original_source(artifacts(), opc_model(artifacts()));
  }
  inline bool dclx_document::has_source() const
  {
    return source_metadata().has_value();
  }
  inline std::optional<std::pair<std::span<const std::byte>, std::string>>
  dclx_document::get_source() const
  {
    auto source = source_metadata();
    if(!source)
      {
        return {};
      }
    auto data = artifacts().bytes(source->part);
    if(!data)
      {
        throw std::runtime_error("cannot read source or verify CRC: " + source->part);
      }
    return std::make_pair(*data, source->mimetype);
  }
  inline void dclx_document::extract_source(const std::filesystem::path& destination) const
  {
    auto source = source_metadata();
    if(!source)
      {
        throw std::invalid_argument("archive has no original source");
      }
    publish_file(destination,
                 [&](std::ostream& out) { return artifacts().copy_part(source->part, out); });
  }
  inline bool dclx_document::set_source(std::span<const std::byte> data, std::string_view mimetype,
                                        const std::optional<std::string>& name)
  {
    try
      {
        if(!valid_source_mimetype(mimetype))
          {
            throw std::invalid_argument("invalid source MIME type, expected type/subtype");
          }
        archive updated = has_archive() ? artifacts() : archive{};
        opc_model model(updated);
        detach_original(updated, model, root());
        auto part = suggested_part(mimetype, name);
        const auto suffix = part.substr(6);
        for(std::size_t i = 1; updated.has(part) || part_alias(updated, part); ++i)
          {
            part = "source." + std::to_string(i) + suffix;
          }
        updated.set_bytes(part, data);
        model.declare(part, mimetype);
        attach_original(updated, model, part, name);
        set_archive(std::move(updated));
        set_last_error("");
        return true;
      }
    catch(const std::invalid_argument& e)
      {
        set_last_error(e.what());
        return false;
      }
  }
  inline void dclx_document::bind_source(const std::string& part,
                                         const std::optional<std::string>& name)
  {
    if(!has_archive() || !archive::valid_path(part))
      {
        throw std::invalid_argument("missing or invalid source part");
      }
    auto updated = artifacts();
    opc_model model(updated);
    detach_original(updated, model, root(), part);
    attach_original(updated, model, part, name);
    set_archive(std::move(updated));
  }
  inline void dclx_document::clear_source()
  {
    if(!source_metadata())
      {
        return;
      }
    auto updated = artifacts();
    opc_model model(updated);
    detach_original(updated, model, root());
    model.save(updated);
    set_archive(std::move(updated));
  }
  inline std::optional<std::string> dclx_document::resolve_src(std::string_view uri) const
  {
    if(!valid() || external_iri(uri))
      {
        return {};
      }
    const auto target = uri.substr(0, uri.find_first_of("?#"));
    if(target.empty())
      {
        return "document.xml";
      }
    // A newly constructed DCLX already has a logical main document, even
    // before its first file has been materialized.
    auto path = has_archive() ? resolve_part(artifacts(), target) : resolve_part(archive{}, target);
    if(path == "document.xml" || (has_archive() && artifacts().has(path)))
      {
        return path;
      }
    return {};
  }
  inline std::vector<std::string> dclx_document::page_images() const
  {
    std::map<std::size_t, std::string> pages;
    if(has_archive())
      {
        for(const auto& part : artifacts().paths())
          {
            auto media = media_part(part);
            if(media && media->kind == "pages" && media->valid)
              {
                if(!pages.emplace(media->number, part).second)
                  {
                    throw std::invalid_argument("ambiguous page image " + part);
                  }
              }
          }
      }
    std::vector<std::string> result;
    for(auto& entry : pages)
      {
        result.push_back(entry.second);
      }
    return result;
  }
  inline void dclx_document::migrate_legacy_source()
  {
    if(!has_archive() || has_source())
      {
        throw std::invalid_argument("expected a legacy archive without a source relationship");
      }
    auto data = artifacts().bytes("source/document");
    auto mime = artifacts().text("source/mimetype");
    if(!data || !mime)
      {
        throw std::invalid_argument("expected both legacy source parts");
      }
    if(mime->ends_with("\r\n"))
      {
        mime->remove_suffix(2);
      }
    else if(mime->ends_with('\n') || mime->ends_with('\r'))
      {
        mime->remove_suffix(1);
      }
    if(!set_source(*data, *mime))
      {
        throw std::invalid_argument(get_last_error());
      }
    remove_part("source/document");
    remove_part("source/mimetype");
  }

  inline void dclx_document::set_source_path(std::filesystem::path path)
  {
    source_path = std::move(path);
  }
  inline const std::filesystem::path& dclx_document::get_source_path() const
  {
    return source_path;
  }
  inline bool dclx_document::has_archive() const
  {
    return artifact_archive.has_value();
  }
  inline archive& dclx_document::artifacts()
  {
    return artifact_archive.value();
  }
  inline const archive& dclx_document::artifacts() const
  {
    return artifact_archive.value();
  }
  inline void dclx_document::set_archive(archive value)
  {
    artifact_archive = std::move(value);
  }
  inline void dclx_document::clear_archive()
  {
    artifact_archive.reset();
  }
  inline std::shared_ptr<std::vector<base_property>> dclx_document::shared_properties()
  {
    return properties.shared_rows();
  }
  inline std::shared_ptr<std::vector<base_instance>> dclx_document::shared_instances()
  {
    return instances.shared_rows();
  }
  inline std::shared_ptr<std::vector<base_entity>> dclx_document::shared_entities()
  {
    (void)get_entities();
    return entities.shared_rows();
  }
  inline std::shared_ptr<std::vector<base_relation>> dclx_document::shared_relations()
  {
    return relations.shared_rows();
  }
  inline std::vector<base_property>& dclx_document::mutable_properties()
  {
    return properties.rows();
  }
  inline std::vector<base_instance>& dclx_document::mutable_instances()
  {
    return instances.rows();
  }
  inline std::vector<base_entity>& dclx_document::mutable_entities()
  {
    return entities.rows();
  }
  inline std::vector<base_relation>& dclx_document::mutable_relations()
  {
    return relations.rows();
  }
  inline annotation_table<base_property>& dclx_document::edit_properties()
  {
    return properties;
  }
  inline annotation_table<base_instance>& dclx_document::edit_instances()
  {
    return instances;
  }
  inline annotation_table<base_entity>& dclx_document::edit_entities()
  {
    (void)get_entities();
    return entities;
  }
  inline annotation_table<base_relation>& dclx_document::edit_relations()
  {
    return relations;
  }
  inline const std::vector<base_property>& dclx_document::get_properties() const
  {
    return properties.rows();
  }
  inline const std::vector<base_instance>& dclx_document::get_instances() const
  {
    return instances.rows();
  }
  inline const std::vector<base_entity>& dclx_document::get_entities() const
  {
    if(!explicit_entities && derive_entities && !derived_ready)
      {
        entities.rows() = compute_entities_from_instances(get_instances());
        entities.loaded();
        derived_ready = true;
      }
    return std::as_const(entities).rows();
  }
  inline const std::vector<base_relation>& dclx_document::get_relations() const
  {
    return relations.rows();
  }
  inline bool dclx_document::has_references() const
  {
    return references.has_value();
  }
  inline bool dclx_document::has_summary() const
  {
    return summary.has_value();
  }
  inline bool dclx_document::has_toc() const
  {
    return toc.has_value();
  }
  inline bool dclx_document::has_concepts() const
  {
    return concepts.has_value();
  }
  inline const dclx_document::sidecar_type& dclx_document::get_references() const
  {
    return references;
  }
  inline const dclx_document::sidecar_type& dclx_document::get_summary() const
  {
    return summary;
  }
  inline const dclx_document::sidecar_type& dclx_document::get_toc() const
  {
    return toc;
  }
  inline const dclx_document::sidecar_type& dclx_document::get_concepts() const
  {
    return concepts;
  }
  inline void dclx_document::set_references(std::shared_ptr<dclg_document> value)
  {
    references = std::move(value);
  }
  inline void dclx_document::set_summary(std::shared_ptr<dclg_document> value)
  {
    summary = std::move(value);
  }
  inline void dclx_document::set_toc(std::shared_ptr<dclg_document> value)
  {
    toc = std::move(value);
  }
  inline void dclx_document::set_concepts(std::shared_ptr<dclg_document> value)
  {
    concepts = std::move(value);
  }
  inline void dclx_document::clear_references()
  {
    references.reset();
  }
  inline void dclx_document::clear_summary()
  {
    summary.reset();
  }
  inline void dclx_document::clear_toc()
  {
    toc.reset();
  }
  inline void dclx_document::clear_concepts()
  {
    concepts.reset();
  }

  inline void dclx_document::clear()
  {
    dclg_document::clear();

    clear_annotations();
    clear_references();
    clear_summary();
    clear_toc();
    clear_concepts();
    artifact_archive.reset();
    source_path.clear();
  }

  inline bool dclx_document::has_annotations() const
  {
    return (not properties.rows().empty()) or (not instances.rows().empty())
           or (explicit_entities && !std::as_const(entities).rows().empty())
           or (not relations.rows().empty()) or has_references() or has_summary() or has_toc()
           or has_concepts();
  }

  inline void dclx_document::clear_annotations()
  {
    properties.reset();
    instances.reset();
    entities.reset();
    relations.reset();
    explicit_entities = false;
    derive_entities = false;
    derived_ready = false;
  }

  inline void dclx_document::enable_derived_entities()
  {
    derive_entities = true;
    derived_ready = false;
  }
  inline void dclx_document::invalidate_derived_entities()
  {
    derived_ready = false;
  }
  inline bool dclx_document::has_entity_table() const
  {
    return explicit_entities || entities.changed();
  }
  inline void dclx_document::mark_entity_table()
  {
    explicit_entities = true;
  }
  inline bool dclx_document::annotations_stale() const
  {
    return properties.stale(generation()) or instances.stale(generation())
           or (explicit_entities && entities.stale(generation())) or relations.stale(generation());
  }
  inline void dclx_document::review_annotations()
  {
    properties.review(generation());
    instances.review(generation());
    entities.review(generation());
    relations.review(generation());
  }

}

#endif

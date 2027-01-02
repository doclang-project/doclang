//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_ARCHIVE_H_
#define DOCLANG_NATIVE_STRUCTURE_ARCHIVE_H_

#include <doclang/dclx_document.h>
#include <doclang/structure/transaction.h>

namespace doclang::native::structure
{
  // Prepare only the parts whose targets we can prove. No archive data is copied.
  // On commit changed vectors swap places with their inverses without allocation.
  class archive_update
  {
  public:

    /* transaction */
    archive_update(dclx_document& doc, transaction& tx);
    void publish(dclx_document& doc, std::size_t revision) noexcept;
    void undo(dclx_document& doc, const edit_result& result);

  private:

    /* translation */
    static std::shared_ptr<dclg_document> translate_toc(const dclg_document& toc,
                                                        const transaction& tx);
    static std::string translate(const transaction& tx, const std::string& xpath,
                                 const std::string& part, std::size_t row);

  private:

    std::optional<std::vector<base_property>> properties;
    std::optional<std::vector<base_instance>> instances;
    std::shared_ptr<dclg_document> toc;
    std::size_t properties_revision = 0, instances_revision = 0, entities_revision = 0,
                relations_revision = 0;
    std::uint64_t toc_id = 0;
    bool restore_entities = false, restore_relations = false;
    std::array<std::uint64_t, 3> sidecars{};
  };
  inline std::string archive_update::translate(const transaction& tx, const std::string& xpath,
                                               const std::string& part, std::size_t row)
  {
    const auto& report = tx.result;
    const auto reject = [&](std::string reason) {
      return std::invalid_argument(part + " row " + std::to_string(row) + ": " + reason + " at "
                                   + xpath);
    };
    node_id old;
    try
      {
        old = report.original_paths->resolve(xpath, tx.settings.stats);
      }
    catch(const std::out_of_range&)
      {
        throw reject("unknown target");
      }
    catch(const std::invalid_argument&)
      {
        throw reject("unsupported target");
      }
    auto id = report.translated.at(old);
    if(!id)
      {
        throw reject("target removed");
      }
    return report.final_paths->path(id, tx.settings.stats);
  }
  inline std::shared_ptr<dclg_document> archive_update::translate_toc(const dclg_document& old,
                                                                      const transaction& tx)
  {
    auto bytes = tx.settings.exact ? old.raw() : serialize_xml(old.xml());
    xml_ranges scanner(bytes);
    std::string updated;
    std::size_t cursor = 0, number = 0;
    scanner.walk(
        old.root(),
        [&](auto node, const auto&, const element_range& token) {
          if(std::string_view(node.name()) != "href" || node.parent().parent() != old.root()
             || std::string_view(node.parent().name()) != "heading")
            {
              return;
            }
          ++number;
          std::string xpath, error;
          if(!decode_toc_uri(node.attribute("uri").value(), xpath, error))
            {
              throw std::invalid_argument(error + " at heading " + std::to_string(number));
            }
          auto path = translate(tx, xpath, TOC_DCLG, number);
          if(path == xpath)
            {
              return;
            }
          auto range = token.attribute(bytes, "uri");
          if(!range)
            {
              throw std::invalid_argument(TOC_DCLG + " missing href URI");
            }
          auto uri = navigation::target_uri(path);
          if(updated.size() + range->begin - cursor + uri.size() > max_xml_bytes)
            {
              throw std::invalid_argument(TOC_DCLG + " would exceed the XML byte limit");
            }
          updated.append(bytes, cursor, range->begin - cursor);
          updated += uri;
          cursor = range->end;
        },
        [](auto, const auto&, const auto&) {});
    if(!cursor)
      {
        return {};
      }
    if(updated.size() + bytes.size() - cursor > max_xml_bytes)
      {
        throw std::invalid_argument(TOC_DCLG + " would exceed the XML byte limit");
      }
    updated.append(bytes, cursor);
    auto copy = std::make_shared<dclg_document>();
    std::string error;
    if(!copy->read(updated) || !copy->validate().ok() || !validate_toc_dclg(*copy, error))
      {
        throw std::invalid_argument(TOC_DCLG + " invalid translated TOC: " + error);
      }
    return copy;
  }
  inline archive_update::archive_update(dclx_document& doc, transaction& tx)
  {
    const auto revision = doc.generation();
    auto& parts = tx.result.parts;
    parts.push_back("document.xml");
    for(const auto& [stale, name] :
        { std::pair{ doc.properties.stale(revision), PROPERTIES_CSV },
          std::pair{ doc.instances.stale(revision), INSTANCES_CSV },
          std::pair{ doc.has_toc() && doc.toc_generation != revision, TOC_DCLG } })
      {
        if(stale)
          {
            throw std::invalid_argument(
                "stale " + name + ": review, replace or clear it before structural editing");
          }
      }
    auto translate_rows = [&](const auto& rows, auto& replacement, const auto& part, auto move) {
      std::size_t i = 0;
      for(const auto& row : rows)
        {
          auto xpath = translate(tx, row.get_xpath(), part, i + 1);
          if(xpath != row.get_xpath())
            {
              if(!replacement)
                {
                  replacement = rows;
                  parts.push_back(part);
                }
              (*replacement)[i] = move(row, std::move(xpath));
            }
          ++i;
        }
    };
    translate_rows(doc.get_properties(), properties, PROPERTIES_CSV,
                   [](const base_property& p, std::string path) {
                     return base_property(p.get_type(), std::move(path), p.get_label(),
                                          p.get_conf());
                   });
    // Structural operations preserve readings by construction or reject the candidate
    // before publication. Offsets and producer-defined hashes are opaque here.
    translate_rows(doc.get_instances(), instances, INSTANCES_CSV,
                   [](const base_instance& i, std::string path) {
                     return base_instance(i.get_type(), i.get_subtype(), std::move(path),
                                          i.get_conf(), i.get_ehash(), i.get_ihash(),
                                          i.get_char_i(), i.get_char_j(), i.get_name(),
                                          i.get_original());
                   });
    if(doc.has_toc())
      {
        toc = translate_toc(**doc.toc, tx);
        if(toc)
          {
            parts.push_back(TOC_DCLG);
          }
      }
    restore_entities = doc.explicit_entities && !doc.entities.stale(revision);
    restore_relations = !doc.relations.stale(revision);
    entities_revision = doc.entities.revision();
    relations_revision = doc.relations.revision();
    if(doc.summary && doc.summary_generation == revision)
      {
        sidecars[0] = (*doc.summary)->identity();
      }
    if(doc.concepts && doc.concepts_generation == revision)
      {
        sidecars[1] = (*doc.concepts)->identity();
      }
    if(doc.references && doc.references_generation == revision)
      {
        sidecars[2] = (*doc.references)->identity();
      }
  }
  inline void archive_update::publish(dclx_document& doc, std::size_t revision) noexcept
  {
    if(properties)
      {
        properties->swap(doc.properties.rows());
      }
    if(instances)
      {
        instances->swap(doc.instances.rows());
      }
    doc.properties.review(revision);
    doc.instances.review(revision);
    properties_revision = doc.properties.revision();
    instances_revision = doc.instances.revision();
    if(toc)
      {
        toc.swap(*doc.toc);
      }
    if(doc.toc)
      {
        doc.toc_generation = revision;
        toc_id = (*doc.toc)->identity();
      }
  }
  inline void archive_update::undo(dclx_document& doc, const edit_result& result)
  {
    if(doc.properties.revision() != properties_revision
       || doc.instances.revision() != instances_revision
       || (doc.toc ? (*doc.toc)->identity() : 0) != toc_id)
      {
        throw std::invalid_argument("cannot undo after an independent annotation or TOC edit");
      }
    transaction::undo(doc, result);
    const auto revision = doc.generation();
    publish(doc, revision);
    if(restore_entities && entities_revision == doc.entities.revision())
      {
        doc.entities.review(revision);
      }
    if(restore_relations && relations_revision == doc.relations.revision())
      {
        doc.relations.review(revision);
      }
    if(doc.summary && (*doc.summary)->identity() == sidecars[0])
      {
        doc.summary_generation = revision;
      }
    if(doc.concepts && (*doc.concepts)->identity() == sidecars[1])
      {
        doc.concepts_generation = revision;
      }
    if(doc.references && (*doc.references)->identity() == sidecars[2])
      {
        doc.references_generation = revision;
      }
  }
  inline edit_result finish(transaction& tx, dclx_document* owner)
  {
    return tx.finish([&](const dclg_document&, edit_result& result) {
      if(!owner)
        {
          return;
        }
      auto update = std::make_shared<archive_update>(*owner, tx);
      if(!result.preview)
        {
          if(result.inverse)
            {
              result.archive_inverse = update;
            }
          update->publish(*owner, result.after);
        }
    });
  }
}
#endif

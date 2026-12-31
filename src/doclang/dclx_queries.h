//-*-C++-*-
#ifndef DOCLANG_NATIVE_DCLX_QUERIES_H_
#define DOCLANG_NATIVE_DCLX_QUERIES_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <doclang/content.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doclang/annotations.h>
#include <doclang/dclx_document.h>
#include <doclang/opc.h>
#include <doclang/source.h>

namespace doclang::native
{
  struct dclx_issue
  {
    std::string code;
    std::string path;
    std::string message;
  };

  struct dclx_report
  {
    std::vector<dclx_issue> errors;
    std::vector<dclx_issue> warnings;
    bool ok() const;
  };

  inline bool dclx_report::ok() const
  {
    return errors.empty();
  }

  inline dclx_report validate_dclx(const dclx_document& doc, bool annotations_stale,
                                   bool sidecars_stale)
  {
    dclx_report result;
    const auto add_error
        = [&](const std::string& code, const std::string& path, const std::string& message) {
            result.errors.push_back({ code, path, message });
          };
    if(not doc.valid())
      {
        add_error("invalid_document", "document.xml", "invalid DocLang XML");
      }
    else
      {
        validation_options options;
        options.allow_empty_namespace = true;
        const auto report = doc.validate(options);
        if(not report.ok())
          {
            add_error("invalid_document", "document.xml", report.first_error());
          }
      }
    if(doc.has_toc())
      {
        std::string error;
        if(not validate_toc_targets(doc, *doc.get_toc().value(), error))
          {
            add_error("invalid_toc_target", TOC_DCLG, error);
          }
      }
    if(annotations_stale)
      {
        add_error("stale_annotations", "annotations/",
                  "annotation XPaths or character offsets may be stale");
      }
    if(sidecars_stale)
      {
        add_error("stale_sidecars", "annotations/", "sidecars may be stale");
      }
    if(doc.valid())
      {
        std::function<void(pugi::xml_node)> check_sources = [&](pugi::xml_node node) {
          if(std::string_view(node.name()) == "custom")
            {
              return;
            }
          if(std::string_view(node.name()) == "src")
            {
              const std::string uri = node.attribute("uri").value();
              if(!external_iri(uri))
                {
                  try
                    {
                      if(!doc.resolve_src(uri))
                        {
                          add_error("missing_source_part", uri,
                                    "relative src URI has no archive part");
                        }
                    }
                  catch(const std::invalid_argument& e)
                    {
                      add_error("invalid_source_uri", uri, e.what());
                    }
                }
            }
          for(auto child : node.children())
            {
              if(child.type() == pugi::node_element)
                {
                  check_sources(child);
                }
            }
        };
        check_sources(doc.root());
      }
    if(doc.has_archive())
      {
        const auto& zip = doc.artifacts();
        opc_model model(zip);
        model.check(zip);
        for(const auto& i : model.problems)
          {
            add_error(i.code, i.path, i.message);
          }
        if(model.roles.contains(SOURCE_REL_TYPE))
          {
            try
              {
                (void)original_source(zip, model);
              }
            catch(const std::invalid_argument& e)
              {
                add_error("invalid_source", RELS_PATH, e.what());
              }
          }
        if(doc.valid())
          {
            std::size_t page_count = 1;
            std::size_t track_count = 0;
            std::function<void(pugi::xml_node)> count_structure = [&](pugi::xml_node node) {
              if(std::string_view(node.name()) == "head"
                 || std::string_view(node.name()) == "custom")
                {
                  return;
                }
              if(std::string_view(node.name()) == "page_break")
                {
                  page_count += 1;
                }
              if(std::string_view(node.name()) == "track")
                {
                  track_count += 1;
                }
              for(auto child : node.children())
                {
                  if(child.type() == pugi::node_element)
                    {
                      count_structure(child);
                    }
                }
            };
            count_structure(doc.root());
            std::set<std::pair<std::string, std::size_t>> media;
            for(const auto& path : zip.paths())
              {
                auto item = media_part(path);
                if(!item)
                  {
                    continue;
                  }
                if(!item->valid
                   || item->number > (item->kind == "pages" ? page_count : track_count))
                  {
                    add_error("invalid_media_index", path,
                              "invalid media name or index exceeds document structure");
                  }
                else if(!media.emplace(item->kind, item->number).second)
                  {
                    add_error("duplicate_media", path,
                              "more than one " + item->kind + " file for index "
                                  + std::to_string(item->number));
                  }
              }
            auto references = referenced_parts(zip, doc.root(), model, true);
            auto managed = dclx_document::annotation_paths();
            for(const auto& path : zip.paths())
              {
                if(path == "document.xml" || path == TYPES_PATH || path == RELS_PATH
                   || (path.ends_with(".rels") && path.find("_rels/") != path.npos)
                   || media_part(path) || path.starts_with("governance/")
                   || std::find(managed.begin(), managed.end(), path) != managed.end()
                   || references.targets.contains(path))
                  {
                    continue;
                  }
                result.warnings.push_back(
                    { "unreferenced_part", path, "part has no markup or relationship reference" });
              }
          }
      }
    return result;
  }

  struct dclx_overview
  {
    bool valid;
    std::string source_path;
    bool has_archive;
    bool has_annotations;
    std::size_t properties;
    std::size_t instances;
    std::size_t entities;
    std::size_t relations;
    bool has_references;
    bool has_summary;
    bool has_toc;
    bool has_concepts;
  };

  inline std::optional<std::pair<std::size_t, std::size_t>>
  table_coordinates(dclg_document& doc, std::string_view xpath)
  {
    const auto lookup = resolve_doclang_path(doc.root(), xpath);
    if(not lookup.found)
      {
        doc.set_last_error(lookup.error);
        return std::nullopt;
      }
    doc.set_last_error("");
    return table_coordinates(lookup.node);
  }
  inline std::string dclx_source_path(const dclx_document& doc)
  {
    const auto path = doc.get_source_path().u8string();
    return std::string(path.begin(), path.end());
  }

  inline dclx_overview overview(const dclx_document& doc)
  {
    return {
      .valid = doc.valid(),
      .source_path = dclx_source_path(doc),
      .has_archive = doc.has_archive(),
      .has_annotations = doc.has_annotations(),
      .properties = doc.get_properties().size(),
      .instances = doc.get_instances().size(),
      .entities = doc.get_entities().size(),
      .relations = doc.get_relations().size(),
      .has_references = doc.has_references(),
      .has_summary = doc.has_summary(),
      .has_toc = doc.has_toc(),
      .has_concepts = doc.has_concepts(),
    };
  }

  inline std::vector<base_property> query_properties(const dclx_document& doc,
                                                     const std::string& type,
                                                     const std::string& label,
                                                     const std::string& xpath, float min_conf)
  {
    std::vector<base_property> matches;
    for(const auto& record : doc.get_properties())
      {
        if((not type.empty() and record.get_type() != type)
           or (not label.empty() and record.get_label() != label)
           or (not xpath.empty() and record.get_xpath() != xpath) or record.get_conf() < min_conf)
          {
            continue;
          }
        matches.push_back(record);
      }
    return matches;
  }

  inline std::vector<base_entity>
  query_entities(const dclx_document& doc, const std::string& type, const std::string& subtype,
                 const std::string& name, const std::string& name_contains, std::size_t min_count)
  {
    std::vector<base_entity> matches;
    for(const auto& record : doc.get_entities())
      {
        if((not type.empty() and record.get_type() != type)
           or (not subtype.empty() and record.get_subtype() != subtype)
           or (not name.empty() and record.get_name() != name)
           or (not name_contains.empty()
               and record.get_name().find(name_contains) == std::string::npos)
           or record.get_count() < min_count)
          {
            continue;
          }
        matches.push_back(record);
      }
    return matches;
  }

  inline std::vector<base_instance>
  query_instances(const dclx_document& doc, const std::string& type, const std::string& subtype,
                  const std::string& name, const std::string& name_contains,
                  const std::string& xpath, float min_conf, std::uint64_t entity_hash)
  {
    std::vector<base_instance> matches;
    for(const auto& record : doc.get_instances())
      {
        if((not type.empty() and record.get_type() != type)
           or (not subtype.empty() and record.get_subtype() != subtype)
           or (not name.empty() and record.get_name() != name)
           or (not name_contains.empty()
               and record.get_name().find(name_contains) == std::string::npos)
           or (not xpath.empty() and record.get_xpath() != xpath) or record.get_conf() < min_conf
           or (entity_hash != 0 and record.get_ehash() != entity_hash))
          {
            continue;
          }
        matches.push_back(record);
      }
    return matches;
  }

  inline std::vector<base_relation> query_relations(const dclx_document& doc,
                                                    const std::string& name,
                                                    const std::string& name_contains,
                                                    float min_conf, std::uint64_t hash_i,
                                                    std::uint64_t hash_j)
  {
    std::vector<base_relation> matches;
    for(const auto& record : doc.get_relations())
      {
        if((not name.empty() and record.get_name() != name)
           or (not name_contains.empty()
               and record.get_name().find(name_contains) == std::string::npos)
           or record.get_conf() < min_conf or (hash_i != 0 and record.get_hash_i() != hash_i)
           or (hash_j != 0 and record.get_hash_j() != hash_j))
          {
            continue;
          }
        matches.push_back(record);
      }
    return matches;
  }

}
#endif

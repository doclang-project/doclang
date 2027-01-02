//-*-C++-*-
#ifndef DOCLANG_NATIVE_DCLX_QUERIES_H_
#define DOCLANG_NATIVE_DCLX_QUERIES_H_

#include <cstddef>
#include <cstdint>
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
    std::string xpath;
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

  inline dclx_report check_archive_parts(const dclx_document& doc, bool annotations_stale,
                                         bool sidecars_stale)
  {
    dclx_report result;
    const auto add_error
        = [&](const std::string& code, const std::string& path, const std::string& message) {
            result.errors.push_back({ code, path, message, {} });
          };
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
    std::size_t page_count = 1;
    std::size_t track_count = 0;
    if(doc.valid())
      {
        navigation::walk(doc.root(), [&](pugi::xml_node node, const std::string& xpath) {
          const std::string_view name = node.name();
          if(name == "custom" || name == "head")
            {
              return false;
            }
          page_count += name == "page_break";
          track_count += name == "track";
          if(name == "src")
            {
              const std::string uri = node.attribute("uri").value();
              if(!external_iri(uri))
                {
                  try
                    {
                      if(!doc.resolve_src(uri))
                        {
                          result.errors.push_back({ "missing_source_part", uri,
                                                    "relative src URI has no archive part",
                                                    xpath });
                        }
                    }
                  catch(const std::invalid_argument& e)
                    {
                      result.errors.push_back({ "invalid_source_uri", uri, e.what(), xpath });
                    }
                }
            }
          return true;
        });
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
                result.warnings.push_back({ "unreferenced_part",
                                            path,
                                            "part has no markup or relationship reference",
                                            {} });
              }
          }
      }
    return result;
  }

  // Preserve the summary API. The detailed report below also includes the
  // individual XML diagnostics and the effective version of each sidecar.
  inline dclx_report validate_dclx(const dclx_document& doc, bool annotations_stale,
                                   bool sidecars_stale)
  {
    auto result = check_archive_parts(doc, annotations_stale, sidecars_stale);
    auto message = doc.valid() ? doc.validate({ .allow_empty_namespace = true }).first_error()
                               : std::string("invalid DocLang XML");
    if(!message.empty())
      {
        result.errors.insert(
            result.errors.begin(),
            dclx_issue{ "invalid_document", "document.xml", std::move(message), {} });
      }
    return result;
  }

  inline validation_report validate_archive(const dclx_document& doc,
                                            validation_options options = {})
  {
    if(options.schematron_only || options.xsd_only)
      {
        throw std::invalid_argument("archive validation requires both XML validation phases");
      }
    options.part = "document.xml";
    if(!doc.valid())
      {
        validation_report failed;
        failed.scope = "archive";
        failed.requested = options.spec_version;
        const auto& error = doc.get_last_error();
        failed.notices.push_back({ "archive.load",
                                   "error",
                                   "load",
                                   {},
                                   {},
                                   {},
                                   error.empty() ? "No DCLX document loaded" : error });
        return failed;
      }

    auto report = doc.validate(options);
    report.scope = "archive";
    // Only document.xml uses the caller's version override. An attached
    // sidecar can independently declare its own version or omit it.
    options.spec_version.clear();
    const auto sidecar = [&](const auto& document, const std::string& path) {
      if(document)
        {
          options.part = path;
          auto checked = (*document)->validate(options);
          report.complete = report.complete && checked.complete;
          for(auto& issue : checked.issues())
            {
              report.notices.push_back(std::move(issue));
            }
        }
    };
    sidecar(doc.get_summary(), SUMMARY_DCLG);
    sidecar(doc.get_toc(), TOC_DCLG);
    sidecar(doc.get_concepts(), CONCEPTS_DCLG);
    sidecar(doc.get_references(), REFERENCES_DCLG);

    auto parts = check_archive_parts(doc, doc.annotations_stale(), doc.sidecars_stale());
    const auto add = [&](const dclx_issue& issue, const char* severity) {
      const bool markup = !issue.xpath.empty();
      report.notices.push_back({ issue.code, severity, "archive", report.effective,
                                 markup ? "document.xml" : issue.path, issue.xpath,
                                 markup ? issue.message + ": " + issue.path : issue.message });
    };
    for(const auto& error : parts.errors)
      {
        add(error, "error");
      }
    for(const auto& warning : parts.warnings)
      {
        add(warning, "warning");
      }
    return report;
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

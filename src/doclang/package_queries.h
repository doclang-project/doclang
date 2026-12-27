//-*-C++-*-
#ifndef DOCLANG_NATIVE_PACKAGE_QUERIES_H_
#define DOCLANG_NATIVE_PACKAGE_QUERIES_H_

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
  struct package_issue
  {
    std::string code;
    std::string path;
    std::string message;
  };

  struct package_report
  {
    std::vector<package_issue> errors;
    bool ok() const;
  };

  inline bool package_report::ok() const
  {
    return errors.empty();
  }

  inline package_report validate_package(const dclx_document& doc, bool annotations_stale,
                                         bool sidecars_stale)
  {
    package_report result;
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
        add_error("stale_annotations", "annotations/", "annotation XPaths may be stale");
      }
    if(sidecars_stale)
      {
        add_error("stale_sidecars", "annotations/", "sidecars may be stale");
      }
    if(doc.has_archive())
      {
        const auto& zip = doc.artifacts();
        std::string source_error;
        if(not validate_source_parts(zip, source_error))
          {
            add_error("invalid_source", "source/", source_error);
          }
        pugi::xml_document types;
        const auto type_text = zip.text("[Content_Types].xml");
        if(not type_text or not types.load_string(std::string(*type_text).c_str())
           or not types.child("Types"))
          {
            add_error("invalid_content_types", "[Content_Types].xml",
                      "missing or invalid content types");
          }
        else
          {
            if(std::string_view(types.child("Types").attribute("xmlns").value()) != OPC_TYPES_NS)
              {
                add_error("invalid_content_types_namespace", "[Content_Types].xml",
                          "unexpected content types namespace");
              }
            bool main_type = false;
            bool rels_type = false;
            for(auto entry : types.child("Types").children("Override"))
              {
                if(std::string_view(entry.attribute("PartName").value()) == "/document.xml"
                   and std::string_view(entry.attribute("ContentType").value())
                           == "application/vnd.doclang.document+xml")
                  {
                    main_type = true;
                  }
              }
            for(auto entry : types.child("Types").children("Default"))
              {
                if(std::string_view(entry.attribute("Extension").value()) == "rels"
                   and std::string_view(entry.attribute("ContentType").value())
                           == "application/vnd.openxmlformats-package.relationships+xml")
                  {
                    rels_type = true;
                  }
              }
            if(not main_type)
              {
                add_error("invalid_document_type", "[Content_Types].xml",
                          "main document type missing");
              }
            if(not rels_type)
              {
                add_error("invalid_relationship_type", "[Content_Types].xml",
                          "relationship type missing");
              }
          }
        if(doc.has_source() and source_error.empty())
          {
            const auto mimetype = source_mimetype(zip);
            for(const auto& part : { std::make_pair(SOURCE_MIMETYPE, std::string("text/plain")),
                                     std::make_pair(SOURCE_DOCUMENT, mimetype) })
              {
                bool matches = false;
                for(auto entry : types.child("Types").children("Override"))
                  {
                    if(std::string(entry.attribute("PartName").value())
                           == "/" + std::string(part.first)
                       and entry.attribute("ContentType").value() == part.second)
                      {
                        matches = true;
                      }
                  }
                if(not matches)
                  {
                    add_error("invalid_source_type", std::string(part.first),
                              "source part requires a matching content type override");
                  }
              }
          }
        pugi::xml_document rels;
        const auto rel_text = zip.text("_rels/.rels");
        if(not rel_text or not rels.load_string(std::string(*rel_text).c_str())
           or not rels.child("Relationships"))
          {
            add_error("invalid_relationships", "_rels/.rels", "missing or invalid relationships");
          }
        else
          {
            if(std::string_view(rels.child("Relationships").attribute("xmlns").value())
               != OPC_RELS_NS)
              {
                add_error("invalid_relationships_namespace", "_rels/.rels",
                          "unexpected relationships namespace");
              }
            std::size_t document_relations = 0;
            for(auto relation : rels.child("Relationships").children("Relationship"))
              {
                if(std::string_view(relation.attribute("Type").value()) == DOCLANG_REL_TYPE)
                  {
                    document_relations += 1;
                    if(std::string_view(relation.attribute("Target").value()) != "document.xml")
                      {
                        add_error("bad_document_target", "_rels/.rels",
                                  "document target is not document.xml");
                      }
                  }
              }
            if(document_relations != 1)
              {
                add_error("document_relation_count", "_rels/.rels",
                          "exactly one main document relationship is required");
              }
          }
        for(const auto& path : zip.paths())
          {
            if(not archive::valid_path(path))
              {
                add_error("invalid_part_path", path, "invalid package part path");
              }
            if(path == "[Content_Types].xml" or path == "_rels/.rels")
              {
                continue;
              }
            bool declared = false;
            for(auto entry : types.child("Types").children("Override"))
              {
                if(std::string_view(entry.attribute("PartName").value()) == "/" + path
                   and not std::string_view(entry.attribute("ContentType").value()).empty())
                  {
                    declared = true;
                  }
              }
            const auto dot = path.find_last_of('.');
            if(dot != std::string::npos)
              {
                for(auto entry : types.child("Types").children("Default"))
                  {
                    if(std::string_view(entry.attribute("Extension").value())
                           == path.substr(dot + 1)
                       and not std::string_view(entry.attribute("ContentType").value()).empty())
                      {
                        declared = true;
                      }
                  }
              }
            if(not declared)
              {
                add_error("undeclared_part", path, "part has no content type override");
              }
          }
        if(doc.valid())
          {
            std::size_t page_count = 1;
            std::size_t track_count = 0;
            std::function<void(pugi::xml_node)> count_structure = [&](pugi::xml_node node) {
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
            for(const auto& path : zip.paths())
              {
                std::size_t maximum = 0;
                std::string category;
                if(path.rfind("pages/", 0) == 0)
                  {
                    maximum = page_count;
                    category = "page";
                  }
                else if(path.rfind("audio/", 0) == 0 or path.rfind("video/", 0) == 0)
                  {
                    maximum = track_count;
                    category = "track";
                  }
                else
                  {
                    continue;
                  }
                const auto slash = path.find('/');
                const auto dot = path.find('.', slash + 1);
                bool valid_number = dot != std::string::npos and dot > slash + 1
                                    and path.find('/', slash + 1) == std::string::npos;
                std::size_t number = 0;
                if(valid_number)
                  {
                    for(std::size_t i = slash + 1; i < dot; ++i)
                      {
                        if(path[i] < '0' or path[i] > '9' or number > maximum)
                          {
                            valid_number = false;
                            break;
                          }
                        number = number * 10 + static_cast<std::size_t>(path[i] - '0');
                      }
                  }
                if(not valid_number or number == 0 or number > maximum)
                  {
                    add_error("invalid_media_index", path,
                              category + " index exceeds document structure");
                  }
              }
            std::function<void(pugi::xml_node)> check_sources = [&](pugi::xml_node node) {
              if(std::string_view(node.name()) == "src")
                {
                  const std::string uri = node.attribute("uri").value();
                  if(uri.find(':') == std::string::npos and uri.rfind("//", 0) != 0
                     and not zip.has(uri))
                    {
                      add_error("missing_source_part", uri, "relative src URI has no package part");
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
      }
    return result;
  }

  struct package_overview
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
  inline std::string package_source_path(const dclx_document& doc)
  {
    const auto path = doc.get_source_path().u8string();
    return std::string(path.begin(), path.end());
  }

  inline package_overview overview(const dclx_document& doc)
  {
    return {
      .valid = doc.valid(),
      .source_path = package_source_path(doc),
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

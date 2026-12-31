#ifndef DOCLANG_NATIVE_SOURCE_H_
#define DOCLANG_NATIVE_SOURCE_H_

#include <stdexcept>
#include <string>
#include <string_view>

#include <doclang/opc.h>

namespace doclang::native
{
  inline bool valid_source_mimetype(std::string_view value)
  {
    const auto slash = value.find('/');
    if(slash == value.npos or slash == 0 or slash + 1 == value.size())
      {
        return false;
      }
    for(std::size_t i = 0; i < value.size(); ++i)
      {
        const char c = value[i];
        if(i != slash
           and not((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9')
                   or std::string_view("!#$&^_.+-").find(c) != value.npos))
          {
            return false;
          }
      }
    return true;
  }

  struct source_info
  {
    std::string part, mimetype;
    std::optional<std::string> name, descriptor;
    std::size_t size = 0;
  };
  inline void check_display_name(const std::string& name)
  {
    if(name.empty() || !utf8_string(name) || name == "." || name == ".."
       || name.find_first_of("/\\") != name.npos
       || std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
      {
        throw std::invalid_argument("invalid source display name");
      }
  }

  inline std::optional<source_info> original_source(const archive& zip, const opc_model& model)
  {
    // Broken relationship metadata cannot be silently reported as no source.
    for(const auto& i : model.problems)
      {
        if((i.path == RELS_PATH && zip.has(RELS_PATH)) || i.code.find("source") != i.code.npos
           || (i.path == TYPES_PATH && model.roles.contains(SOURCE_REL_TYPE)))
          {
            throw std::invalid_argument(i.code + ": " + i.message);
          }
      }
    auto path = model.target(SOURCE_REL_TYPE);
    if(!path)
      {
        return {};
      }
    if(!model.target(DOCLANG_REL_TYPE))
      {
        throw std::invalid_argument("document_relation_count: missing document relationship");
      }
    auto mime = model.type(*path);
    if(!valid_source_mimetype(mime))
      {
        throw std::invalid_argument("invalid_source_type: missing or invalid MIME type for "
                                    + *path);
      }
    auto member = zip.info(*path);
    if(!member)
      {
        throw std::invalid_argument("invalid_source_target: missing " + *path);
      }
    source_info result{ *path, mime, {}, model.target(METADATA_REL_TYPE), member->size };
    if(result.descriptor)
      {
        const auto& part = *result.descriptor;
        if(part == *path || model.type(part) != METADATA_TYPE)
          {
            throw std::invalid_argument("invalid_source_metadata_type: " + part);
          }
        pugi::xml_document doc;
        if(!opc_xml(zip, part, doc) || !opc_node(doc.document_element(), "source", SOURCE_NS))
          {
            throw std::invalid_argument("invalid_source_metadata_root: " + part);
          }
        if(auto name = doc.document_element().attribute("name"))
          {
            check_display_name(name.value());
            result.name = name.value();
          }
      }
    return result;
  }
  inline std::string suggested_part(std::string_view mime, const std::optional<std::string>& name)
  {
    if(name)
      {
        check_display_name(*name);
        std::string rest = ascii_lower(*name), suffix;
        if(rest.front() == '.' || rest.ends_with(".rels"))
          {
            return "source";
          }
        for(int count = 0; count < 2; ++count)
          {
            auto pos = rest.rfind('.');
            if(pos == rest.npos || !pos)
              {
                break;
              }
            auto ext = rest.substr(pos + 1);
            if(ext.empty() || ext.size() > 16
               || !std::all_of(ext.begin(), ext.end(), [](unsigned char c) {
                    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                           || (c >= '0' && c <= '9');
                  }))
              {
                break;
              }
            rest.resize(pos);
            suffix = "." + ext + suffix;
          }
        return "source" + suffix;
      }
    if(mime == "application/pdf")
      {
        return "source.pdf";
      }
    if(mime == "text/html")
      {
        return "source.html";
      }
    if(mime == "text/plain")
      {
        return "source.txt";
      }
    return "source";
  }
  struct part_references
  {
    std::set<std::string> targets;
    bool complete = true;
  };
  inline part_references referenced_parts(const archive& zip, pugi::xml_node root,
                                          const opc_model& model, bool include_source)
  {
    part_references result;
    auto track = [&](std::string_view uri, const std::string& base) {
      if(external_iri(uri))
        {
          return;
        }
      uri = uri.substr(0, uri.find_first_of("?#"));
      if(uri.empty())
        {
          return;
        }
      try
        {
          auto target = resolve_part(zip, (uri.starts_with('/') ? "" : base) + std::string(uri));
          result.targets.insert(target);
        }
      catch(const std::invalid_argument&)
        {
          result.complete = false;
        }
    };
    for(auto node : validation_detail::descendants(root))
      {
        if(std::string_view(node.name()) == "src" || std::string_view(node.name()) == "href")
          {
            track(node.attribute("uri").value(), "");
          }
      }
    auto relations = [&](pugi::xml_node doc, const std::string& base, bool package_root) {
      for(auto n : doc.children())
        {
          if(!opc_node(n, "Relationship", OPC_RELS_NS)
             || std::string_view(n.attribute("TargetMode").value()) == "External")
            {
              continue;
            }
          std::string_view role = n.attribute("Type").value();
          if(!include_source && package_root
             && (role == SOURCE_REL_TYPE || role == METADATA_REL_TYPE))
            {
              continue;
            }
          track(n.attribute("Target").value(), base);
        }
    };
    relations(model.relations.document_element(), {}, true);
    for(auto& part : zip.paths())
      {
        auto pos = part.rfind("_rels/");
        if(part == RELS_PATH || !part.ends_with(".rels") || pos == part.npos
           || (pos != 0 && part[pos - 1] != '/'))
          {
            continue;
          }
        pugi::xml_document related;
        if(!opc_xml(zip, part, related)
           || !opc_node(related.document_element(), "Relationships", OPC_RELS_NS))
          {
            result.complete = false;
            continue;
          }
        relations(related.document_element(), part.substr(0, pos), false);
      }
    return result;
  }
  inline void detach_original(archive& zip, opc_model& model, pugi::xml_node root,
                              const std::string& retained = {})
  {
    auto source = original_source(zip, model);
    if(!source)
      {
        return;
      }
    const auto references = referenced_parts(zip, root, model, false);
    auto remove = [&](const std::string& part) {
      if(part != retained && references.complete && !references.targets.contains(part))
        {
          zip.erase(part);
          model.undeclare(part);
        }
    };
    if(source->part == "source" || source->part.starts_with("source."))
      {
        remove(source->part);
      }
    if(source->descriptor
       && (*source->descriptor == "source-metadata.xml"
           || (source->descriptor->starts_with("source-metadata-")
               && source->descriptor->ends_with(".xml")
               && source->descriptor->find_first_not_of("0123456789", 16)
                      == source->descriptor->size() - 4)))
      {
        remove(*source->descriptor);
      }
    model.detach(SOURCE_REL_TYPE);
    model.detach(METADATA_REL_TYPE);
  }

  inline void attach_original(archive& zip, opc_model& model, const std::string& part,
                              const std::optional<std::string>& name)
  {
    if(!zip.has(part) || !valid_source_mimetype(model.type(part)) || part == TYPES_PATH
       || part == RELS_PATH || part == "document.xml" || part.starts_with("annotations/"))
      {
        throw std::invalid_argument("missing, untyped or reserved source part: " + part);
      }
    model.ensure_document();
    model.relate(SOURCE_REL_TYPE, part);
    if(name)
      {
        check_display_name(*name);
        std::string descriptor = "source-metadata.xml";
        for(size_t i = 1; zip.has(descriptor) || part_alias(zip, descriptor); ++i)
          {
            descriptor = "source-metadata-" + std::to_string(i) + ".xml";
          }
        pugi::xml_document xml;
        auto node = xml.append_child("source");
        node.append_attribute("xmlns") = SOURCE_NS;
        node.append_attribute("name") = name->c_str();
        model.declare(descriptor, METADATA_TYPE);
        model.relate(METADATA_REL_TYPE, descriptor);
        zip.set_text(descriptor, serialize_xml(xml));
      }
    model.save(zip);
  }
}
#endif

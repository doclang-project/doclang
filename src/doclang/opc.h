#ifndef DOCLANG_NATIVE_OPC_H_
#define DOCLANG_NATIVE_OPC_H_

#include <charconv>
#include <string>
#include <string_view>
#include <pugixml.hpp>
#include <doclang/archive.h>
#include <doclang/content.h>
#include <doclang/validation/rules.h>
#include <libxml/xmlstring.h>
#include <map>
#include <set>
#include <optional>

namespace doclang::native
{
  inline constexpr const char* OPC_TYPES_NS
      = "http://schemas.openxmlformats.org/package/2006/content-types";
  inline constexpr const char* OPC_RELS_NS
      = "http://schemas.openxmlformats.org/package/2006/relationships";
  inline constexpr const char* DOCLANG_REL_TYPE
      = "http://doclang.ai/ns/package/2026/relationships/document";

  inline std::string default_part_type(std::string_view path)
  {
    if(path == "document.xml" or (path.size() >= 5 and path.substr(path.size() - 5) == ".dclg"))
      {
        return "application/vnd.doclang.document+xml";
      }
    if(path.size() >= 4 and path.substr(path.size() - 4) == ".csv")
      {
        return "text/csv";
      }
    if(path.size() >= 4 and path.substr(path.size() - 4) == ".bib")
      {
        return "application/x-bibtex";
      }
    if(path.size() >= 4 and path.substr(path.size() - 4) == ".png")
      {
        return "image/png";
      }
    if(path.size() >= 4 and path.substr(path.size() - 4) == ".jpg")
      {
        return "image/jpeg";
      }
    if(path.size() >= 5 and path.substr(path.size() - 5) == ".jpeg")
      {
        return "image/jpeg";
      }
    if(path.size() >= 4 and path.substr(path.size() - 4) == ".xml")
      {
        return "application/xml";
      }
    return "application/octet-stream";
  }

  inline constexpr const char* SOURCE_REL_TYPE
      = "http://doclang.ai/ns/package/2026/relationships/source";
  inline constexpr const char* METADATA_REL_TYPE
      = "http://doclang.ai/ns/package/2026/relationships/source-metadata";
  inline constexpr const char* SOURCE_NS = "http://doclang.ai/ns/package/2026/source-metadata";
  inline constexpr const char* METADATA_TYPE = "application/vnd.doclang.source-metadata+xml";
  inline constexpr const char* DOCUMENT_TYPE = "application/vnd.doclang.document+xml";
  inline constexpr const char* RELS_TYPE
      = "application/vnd.openxmlformats-package.relationships+xml";
  inline constexpr const char* TYPES_PATH = "[Content_Types].xml";
  inline constexpr const char* RELS_PATH = "_rels/.rels";

  inline std::string ascii_lower(std::string value)
  {
    for(auto& c : value)
      {
        if(c >= 'A' && c <= 'Z')
          {
            c += 32;
          }
      }
    return value;
  }

  inline std::string extension(const std::string& name)
  {
    auto dot = name.rfind('.');
    return dot == name.npos || name.find('/', dot) != name.npos ? ""
                                                                : ascii_lower(name.substr(dot + 1));
  }

  inline bool utf8_string(const std::string& name)
  {
    return name.find('\0') == name.npos
           && xmlCheckUTF8(reinterpret_cast<const xmlChar*>(name.c_str()));
  }

  inline std::string part_uri(std::string_view path)
  {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string result;
    for(unsigned char c : path)
      {
        if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
           || std::string_view("/-._~").find(c) != path.npos)
          {
            result += c;
          }
        else
          {
            result += '%';
            result += hex[c >> 4];
            result += hex[c & 15];
          }
      }
    return result;
  }

  inline bool external_iri(std::string_view uri)
  {
    auto pos = uri.find_first_of(":/?#");
    return uri.starts_with("//") || (pos != uri.npos && uri[pos] == ':');
  }

  // OPC root-relative paths only. Decode one segment at a time, never a
  // separator. Dot segments can cancel a component but cannot escape the root.
  inline std::string part_target(std::string_view uri)
  {
    if(external_iri(uri) || uri.find_first_of("?#\\") != uri.npos)
      {
        throw std::invalid_argument("external or ambiguous part target: " + std::string(uri));
      }
    if(uri.starts_with('/'))
      {
        uri.remove_prefix(1);
      }
    auto hex = [](char c) {
      if(c >= '0' && c <= '9')
        {
          return c - '0';
        }
      if(c >= 'a' && c <= 'f')
        {
          return c - 'a' + 10;
        }
      if(c >= 'A' && c <= 'F')
        {
          return c - 'A' + 10;
        }
      throw std::invalid_argument("invalid percent escape in part target");
    };
    std::string path;
    while(!uri.empty())
      {
        auto slash = uri.find('/');
        auto component = uri.substr(0, slash);
        std::string decoded;
        for(size_t i = 0; i < component.size(); ++i)
          {
            unsigned char c = component[i];
            if(c == '%')
              {
                if(i + 2 >= component.size())
                  {
                    throw std::invalid_argument("truncated percent escape");
                  }
                c = static_cast<unsigned char>(hex(component[i + 1]) * 16 + hex(component[i + 2]));
                i += 2;
              }
            if(c < ' ' || c == 127 || c == '/' || c == '\\' || c == ':')
              {
                throw std::invalid_argument("unsafe character in part target");
              }
            decoded += c;
          }
        if(decoded.empty() || (decoded == ".." && path.empty())
           || (slash == uri.npos && (decoded == "." || decoded == "..")))
          {
            throw std::invalid_argument("invalid or escaping part target");
          }
        if(decoded == "..")
          {
            auto last = path.rfind('/');
            path.resize(last == path.npos ? 0 : last);
          }
        else if(decoded != ".")
          {
            if(!path.empty())
              {
                path += '/';
              }
            path += decoded;
          }
        if(slash == uri.npos)
          {
            break;
          }
        uri.remove_prefix(slash + 1);
        if(uri.empty())
          {
            throw std::invalid_argument("part target ends in slash");
          }
      }
    if(!archive::valid_path(path) || !utf8_string(path))
      {
        throw std::invalid_argument("invalid part target");
      }
    return path;
  }

  inline std::string resolve_part(const archive& zip, std::string_view uri)
  {
    auto decoded = part_target(uri);
    if(uri.starts_with('/'))
      {
        uri.remove_prefix(1);
      }
    if(uri != decoded && zip.has(uri))
      {
        if(zip.has(decoded))
          {
            throw std::invalid_argument("ambiguous escaped part target: " + decoded);
          }
        return std::string(uri);
      }
    return decoded;
  }

  inline bool part_alias(const archive& zip, const std::string& path)
  {
    const auto key = ascii_lower(path);
    if((key == "document.xml" && path != key)
       || (key == ascii_lower(TYPES_PATH) && path != TYPES_PATH)
       || (key == RELS_PATH && path != RELS_PATH))
      {
        return true;
      }
    // ZIP names are literal. OPC targets can be percent-encoded. Do not
    // introduce a second interpretation of an existing part's target.
    const auto encoded = ascii_lower(part_uri(path));
    for(const auto& member : zip.paths())
      {
        if(member == path)
          {
            continue;
          }
        const auto lower = ascii_lower(member);
        if(lower == key || lower == encoded
           || (key.find('%') != key.npos && ascii_lower(part_uri(member)) == key))
          {
            return true;
          }
      }
    return false;
  }

  struct positional_part
  {
    std::string kind;
    std::size_t number;
    bool valid;
  };
  // Only positional names identify media. Leave extension directories
  // and unrelated names uninterpreted.
  inline std::optional<positional_part> media_part(const std::string& path)
  {
    const auto slash = path.find('/');
    auto kind = path.substr(0, slash);
    if(slash == path.npos || (kind != "pages" && kind != "audio" && kind != "video")
       || path.find('/', slash + 1) != path.npos)
      {
        return {};
      }
    const auto dot = path.find('.', slash + 1);
    if(dot == path.npos || dot == slash + 1 || dot + 1 == path.size())
      {
        return {};
      }
    const auto first = path.data() + slash + 1, end = path.data() + dot;
    std::size_t n = 0;
    auto parsed = std::from_chars(first, end, n);
    if(parsed.ptr != end)
      {
        return {};
      }
    auto ext = extension(path);
    const bool supported = kind != "pages"
                           || (path.rfind('.') == dot
                               && (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "webp"));
    return positional_part{ kind, n, parsed.ec == std::errc{} && *first != '0' && supported };
  }

  inline bool opc_node(pugi::xml_node node, std::string_view name, std::string_view ns)
  {
    return node.type() == pugi::node_element && validation_detail::local_name(node) == name
           && validation_detail::namespace_uri(node) == ns;
  }

  inline pugi::xml_node opc_child(pugi::xml_node root, const char* name)
  {
    std::string prefix = root.name();
    auto colon = prefix.find(':');
    auto tag = colon == prefix.npos ? std::string(name) : prefix.substr(0, colon + 1) + name;
    auto n = root.append_child(tag.c_str());
    if(!n)
      {
        throw std::bad_alloc();
      }
    return n;
  }

  inline bool opc_xml(const archive& zip, std::string_view part, pugi::xml_document& doc)
  {
    auto value = zip.text(part);
    std::string error;
    if(!value || !parse_document(doc, *value, error))
      {
        return false;
      }
    for(auto child : doc.children())
      {
        if(child.type() == pugi::node_doctype)
          {
            return false;
          }
      }
    return true;
  }

  struct opc_problem
  {
    std::string code, path, message;
  };
  struct opc_model
  {
    /* lookup and validation */
    explicit opc_model(const archive& zip);
    std::string type(const std::string& path) const;
    std::optional<std::string> target(const std::string& role) const;
    void check(const archive& zip);
    void problem(std::string code, std::string path, std::string message);

    /* selective updates */
    void prepare_changes(const archive& zip);
    void ensure_document();
    void declare(const std::string& path, std::string_view type);
    void undeclare(const std::string& path);
    void relate(std::string role, std::string path);
    void detach(const std::string& role);
    void save(archive& zip) const;

    /* metadata */
    pugi::xml_document types, relations;
    std::map<std::string, pugi::xml_node> overrides, defaults, roles;
    std::map<std::string, std::string> targets;
    std::set<std::string> ids;
    std::vector<opc_problem> problems;
    bool types_changed = false, relations_changed = false;
  };

  inline void opc_model::problem(std::string code, std::string path, std::string message)
  {
    problems.push_back({ std::move(code), std::move(path), std::move(message) });
  }
  inline opc_model::opc_model(const archive& zip)
  {
    if(!opc_xml(zip, TYPES_PATH, types))
      {
        problem("invalid_content_types", TYPES_PATH, "missing or invalid content types");
      }
    else if(!opc_node(types.document_element(), "Types", OPC_TYPES_NS))
      {
        problem("invalid_content_types_namespace", TYPES_PATH,
                "unexpected content types namespace");
      }
    else
      {
        for(auto n : types.document_element().children())
          {
            if(n.type() != pugi::node_element)
              {
                continue;
              }
            const bool over = opc_node(n, "Override", OPC_TYPES_NS);
            if(!over && !opc_node(n, "Default", OPC_TYPES_NS))
              {
                problem("invalid_content_types_namespace", TYPES_PATH,
                        "unexpected content type element");
                continue;
              }
            std::string name = n.attribute(over ? "PartName" : "Extension").value();
            try
              {
                if(over)
                  {
                    if(!name.starts_with('/'))
                      {
                        throw std::invalid_argument("non-absolute override");
                      }
                    name = resolve_part(zip, name);
                  }
                if(name.empty() || !*n.attribute("ContentType").value()
                   || !(over ? overrides : defaults).emplace(ascii_lower(name), n).second)
                  {
                    problem("invalid_content_type", TYPES_PATH,
                            "empty or duplicate declaration for " + name);
                  }
              }
            catch(const std::invalid_argument& e)
              {
                problem("invalid_content_type", TYPES_PATH, e.what());
              }
          }
      }
    if(!opc_xml(zip, RELS_PATH, relations))
      {
        problem("invalid_relationships", RELS_PATH, "missing or invalid relationships");
      }
    else if(!opc_node(relations.document_element(), "Relationships", OPC_RELS_NS))
      {
        problem("invalid_relationships_namespace", RELS_PATH, "unexpected relationships namespace");
      }
    else
      {
        for(auto n : relations.document_element().children())
          {
            if(n.type() != pugi::node_element)
              {
                continue;
              }
            if(!opc_node(n, "Relationship", OPC_RELS_NS))
              {
                problem("invalid_relationships_namespace", RELS_PATH,
                        "unexpected relationship element");
                continue;
              }
            std::string id = n.attribute("Id").value(), role = n.attribute("Type").value();
            if(id.empty() || !ids.insert(id).second)
              {
                problem("relationship_id", RELS_PATH, "missing or duplicate relationship ID " + id);
              }
            if(role != SOURCE_REL_TYPE && role != METADATA_REL_TYPE && role != DOCLANG_REL_TYPE)
              {
                continue;
              }
            if(!roles.emplace(role, n).second)
              {
                problem(role == DOCLANG_REL_TYPE ? "document_relation_count"
                                                 : "duplicate_source_role",
                        RELS_PATH, "duplicate relationship " + role);
                continue;
              }
            try
              {
                if(n.attribute("TargetMode")
                   && std::string_view(n.attribute("TargetMode").value()) != "Internal")
                  {
                    throw std::invalid_argument("external relationship target");
                  }
                auto path = resolve_part(zip, n.attribute("Target").value());
                if(role == DOCLANG_REL_TYPE)
                  {
                    if(path != "document.xml")
                      {
                        throw std::invalid_argument("expected document.xml");
                      }
                  }
                else if(!zip.has(path) || path == TYPES_PATH || path == RELS_PATH
                        || path == "document.xml")
                  {
                    throw std::invalid_argument("missing or reserved target " + path);
                  }
                targets[role] = path;
              }
            catch(const std::invalid_argument& e)
              {
                problem(role == DOCLANG_REL_TYPE ? "bad_document_target" : "invalid_source_target",
                        RELS_PATH, role + ": " + e.what());
              }
          }
      }
    if(roles.contains(METADATA_REL_TYPE) && !roles.contains(SOURCE_REL_TYPE))
      {
        problem("orphan_source_metadata", RELS_PATH,
                "source metadata requires a source relationship");
      }
  }
  inline std::optional<std::string> opc_model::target(const std::string& role) const
  {
    auto i = targets.find(role);
    if(i == targets.end())
      {
        return {};
      }
    return i->second;
  }
  inline std::string opc_model::type(const std::string& path) const
  {
    auto o = overrides.find(ascii_lower(path));
    if(o != overrides.end())
      {
        return o->second.attribute("ContentType").value();
      }
    auto d = defaults.find(extension(path));
    if(d != defaults.end())
      {
        return d->second.attribute("ContentType").value();
      }
    return {};
  }
  inline void opc_model::check(const archive& zip)
  {
    if(zip.has(TYPES_PATH))
      {
        if(!overrides.contains("document.xml") || type("document.xml") != DOCUMENT_TYPE)
          {
            problem("invalid_document_type", TYPES_PATH, "main document type missing");
          }
        if(type(RELS_PATH) != RELS_TYPE)
          {
            problem("invalid_relationship_type", TYPES_PATH, "relationship type missing");
          }
      }
    if(zip.has(RELS_PATH) && !roles.contains(DOCLANG_REL_TYPE))
      {
        problem("document_relation_count", RELS_PATH,
                "exactly one main document relationship is required");
      }
    for(auto& path : zip.paths())
      {
        if(path == TYPES_PATH || path == RELS_PATH)
          {
            continue;
          }
        auto mime = type(path);
        if(mime.empty())
          {
            problem("undeclared_part", path, "part has no effective content type");
          }
        else if((path == "annotations/properties.csv" || path == "annotations/instances.csv"
                 || path == "annotations/entities.csv" || path == "annotations/relations.csv")
                && mime != "text/csv")
          {
            problem("invalid_annotation_type", path, "expected text/csv");
          }
        else if((path == "annotations/summary.dclg" || path == "annotations/toc.dclg"
                 || path == "annotations/concepts.dclg" || path == "annotations/references.dclg")
                && mime != DOCUMENT_TYPE)
          {
            problem("invalid_sidecar_type", path, "expected a DocLang document content type");
          }
      }
  }

  inline void opc_model::declare(const std::string& path, std::string_view mime)
  {
    if(!archive::valid_path(path) || !utf8_string(path) || mime.empty()
       || mime.find_first_of("\r\n") != mime.npos || mime.find('\0') != mime.npos
       || mime.find('/') == mime.npos)
      {
        throw std::invalid_argument("invalid part path or content type");
      }
    auto root = types.document_element();
    if(!root)
      {
        root = types.append_child("Types");
        root.append_attribute("xmlns") = OPC_TYPES_NS;
      }
    auto key = ascii_lower(path);
    if(type(path) == mime && (path != "document.xml" || overrides.contains(key)))
      {
        return;
      }
    auto& entry = overrides[key];
    if(!entry)
      {
        entry = opc_child(root, "Override");
        entry.append_attribute("PartName") = ("/" + part_uri(path)).c_str();
        entry.append_attribute("ContentType");
      }
    entry.attribute("ContentType").set_value(mime.data(), mime.size());
    types_changed = true;
  }
  inline void opc_model::undeclare(const std::string& path)
  {
    auto it = overrides.find(ascii_lower(path));
    if(it != overrides.end())
      {
        types.document_element().remove_child(it->second);
        overrides.erase(it);
        types_changed = true;
      }
  }
  inline void opc_model::relate(std::string role, std::string path)
  {
    if(auto old = target(role); old && *old == path)
      {
        return;
      }
    auto root = relations.document_element();
    if(!root)
      {
        root = relations.append_child("Relationships");
        root.append_attribute("xmlns") = OPC_RELS_NS;
      }
    auto& entry = roles[role];
    if(!entry)
      {
        entry = opc_child(root, "Relationship");
        std::string id;
        for(std::size_t i = 1; !ids.insert(id = "rId" + std::to_string(i)).second; ++i)
          {
          }
        entry.append_attribute("Id") = id.c_str();
        entry.append_attribute("Type") = role.c_str();
        entry.append_attribute("Target");
      }
    entry.attribute("Target") = part_uri(path).c_str();
    targets[role] = std::move(path);
    relations_changed = true;
  }
  inline void opc_model::detach(const std::string& role)
  {
    auto it = roles.find(role);
    if(it != roles.end())
      {
        relations.document_element().remove_child(it->second);
        roles.erase(it);
        targets.erase(role);
        relations_changed = true;
      }
  }
  inline void opc_model::prepare_changes(const archive& zip)
  {
    // Older experimental writers emitted empty, unqualified containers.
    // These alone can be initialized without discarding unknown metadata.
    for(const auto& i : problems)
      {
        if(!zip.has(i.path))
          {
            continue;
          }
        bool is_types = i.path == TYPES_PATH;
        auto root = (is_types ? types : relations).document_element();
        if(!root || root.first_attribute() || root.first_child()
           || std::string_view(root.name()) != (is_types ? "Types" : "Relationships"))
          {
            throw std::invalid_argument(i.code + ": " + i.message);
          }
        root.append_attribute("xmlns") = is_types ? OPC_TYPES_NS : OPC_RELS_NS;
        if(is_types)
          {
            types_changed = true;
          }
        else
          {
            relations_changed = true;
          }
      }
  }
  inline void opc_model::ensure_document()
  {
    declare("document.xml", DOCUMENT_TYPE);
    if(type(RELS_PATH).empty())
      {
        auto n = opc_child(types.document_element(), "Default");
        n.append_attribute("Extension") = "rels";
        n.append_attribute("ContentType") = RELS_TYPE;
        defaults["rels"] = n;
        types_changed = true;
      }
    relate(DOCLANG_REL_TYPE, "document.xml");
  }
  inline void opc_model::save(archive& zip) const
  {
    if(types_changed)
      {
        zip.set_text(TYPES_PATH, serialize_xml(types));
      }
    if(relations_changed)
      {
        zip.set_text(RELS_PATH, serialize_xml(relations));
      }
  }
  inline bool prepare_opc(archive& zip, std::string& error)
  {
    try
      {
        opc_model model(zip);
        model.prepare_changes(zip);
        model.ensure_document();
        for(const auto& path : zip.paths())
          {
            if(path == TYPES_PATH || path == RELS_PATH)
              {
                continue;
              }
            if(model.type(path).empty())
              {
                model.declare(path, default_part_type(path));
              }
          }
        model.save(zip);
        return true;
      }
    catch(const std::exception& exc)
      {
        error = exc.what();
        return false;
      }
  }
}
#endif

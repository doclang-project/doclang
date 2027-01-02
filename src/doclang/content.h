//-*-C++-*-

#ifndef DOCLANG_NATIVE_CONTENT_H_
#define DOCLANG_NATIVE_CONTENT_H_

#include <limits>
#include <algorithm>
#include <memory>
#include <libxml/chvalid.h>
#include <libxml/parser.h>
#include <libxml/uri.h>
#include <libxml/xmlstring.h>
#include <stdexcept>
#include <libxml/xmlreader.h>
#include <sstream>
#include <optional>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

#include <pugixml.hpp>

#include <doclang/vocabulary.h>

namespace doclang::native
{

  enum class content_kind
  {
    element,
    text,
    cdata,
    other
  };

  struct content_node
  {
    content_kind kind;
    std::string_view name;
    std::string_view value;
    pugi::xml_node node;
  };

  struct path_lookup_result
  {
    bool found = false;
    pugi::xml_node node;
    std::string error;
  };

  // Older libxml2 builds can race during lazy encoding-handler setup when
  // independent documents are first opened concurrently. Let C++ serialize
  // initialization only. Shared process state must outlive all readers.
  inline void initialize_xml()
  {
    static const bool initialized = [] {
      xmlInitParser();
      return true;
    }();
    (void)initialized;
  }

  inline bool valid_xml_text(std::string_view text)
  {
    initialize_xml();
    while(!text.empty())
      {
        int width = static_cast<int>(std::min<std::size_t>(4, text.size()));
        auto scalar = xmlGetUTF8Char(reinterpret_cast<const unsigned char*>(text.data()), &width);
        if(scalar < 0 || width <= 0 || !xmlIsChar(scalar) || (width == 2 && scalar < 128)
           || (width == 3 && scalar < 2048) || (width == 4 && scalar < 65536))
          {
            return false;
          }
        text.remove_prefix(static_cast<std::size_t>(width));
      }
    return true;
  }

  inline void require_xml_text(std::string_view value)
  {
    if(!valid_xml_text(value))
      {
        throw std::invalid_argument("expected UTF-8 with valid XML characters");
      }
  }

  // Encode new href/src values only. Reading an existing document must never
  // rewrite a producer's IRI spelling. Escaped octets and delimiters retain
  // their meaning, including brackets around an IP literal in the authority.
  inline std::string iri_reference(std::string_view value)
  {
    require_xml_text(value);
    constexpr std::string_view plain = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
                                       "0123456789-._~!$&'()*+,;=:@/?";
    constexpr std::string_view hex = "0123456789ABCDEFabcdef";
    const auto split = value.find_first_of(":/?#");
    const std::size_t start = split != value.npos && value[split] == ':' ? split + 1 : 0;
    const auto end
        = value.substr(start).starts_with("//") ? value.find_first_of("/?#", start + 2) : start;
    const auto fragment = value.find('#');
    std::string result;
    result.reserve(value.size());
    for(std::size_t i = 0; i < value.size(); ++i)
      {
        const auto c = value[i];
        if(plain.find(c) != plain.npos || i == fragment
           || ((c == '[' || c == ']') && i >= start && i < end)
           || (c == '%' && i + 2 < value.size() && hex.find(value[i + 1]) != hex.npos
               && hex.find(value[i + 2]) != hex.npos))
          {
            result += c;
          }
        else
          {
            auto octet = static_cast<unsigned char>(c);
            result += '%';
            result += hex[octet >> 4];
            result += hex[octet & 15];
          }
      }
    // Parsing checks scheme and authority structure without resolving the URI.
    const std::unique_ptr<xmlURI, decltype(&xmlFreeURI)> uri(xmlParseURIRaw(result.c_str(), 1),
                                                             xmlFreeURI);
    if(!uri)
      {
        throw std::invalid_argument(
            "cannot represent this IRI reference without changing its meaning");
      }
    return result;
  }

  inline bool is_xml_whitespace(const char* value)
  {
    if(value == nullptr)
      {
        return true;
      }

    for(const char* ptr = value; *ptr != '\0'; ptr++)
      {
        const char c = *ptr;
        if(c != ' ' and c != '\n' and c != '\r' and c != '\t')
          {
            return false;
          }
      }

    return true;
  }

  inline content_kind to_content_kind(pugi::xml_node_type type)
  {
    switch(type)
      {
      case pugi::node_element:
        return content_kind::element;

      case pugi::node_pcdata:
        return content_kind::text;

      case pugi::node_cdata:
        return content_kind::cdata;

      default:
        return content_kind::other;
      }
  }

  inline std::vector<content_node> child_content(pugi::xml_node parent,
                                                 bool include_whitespace_text = false)
  {
    std::vector<content_node> result;

    for(pugi::xml_node child : parent.children())
      {
        const content_kind kind = to_content_kind(child.type());

        if((kind == content_kind::text or kind == content_kind::cdata)
           and not include_whitespace_text and is_xml_whitespace(child.value()))
          {
            continue;
          }

        result.push_back({ kind, child.name(), child.value(), child });
      }

    return result;
  }

  // Reject unbounded input before any recursive operations. No DTD loading,
  // entity substitution, recovery, external I/O or XML_PARSE_HUGE.
  inline constexpr auto document_flags = pugi::parse_full | pugi::parse_ws_pcdata;
  inline constexpr std::size_t max_xml_bytes = 256u * 1024u * 1024u;
  inline bool parse_document(pugi::xml_document& out, std::string_view source, std::string& error)
  {
    if(source.empty() || source.size() > max_xml_bytes)
      {
        error = "could not parse DocLang XML: empty input or XML byte limit exceeded";
        return false;
      }
    initialize_xml();
    constexpr int flags = XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING;
    auto reader = std::unique_ptr<xmlTextReader, decltype(&xmlFreeTextReader)>(
        xmlReaderForMemory(source.data(), static_cast<int>(source.size()), nullptr, nullptr, flags),
        xmlFreeTextReader);
    std::size_t count = 0;
    int status = -1;
    bool transcode = false;
    while(reader && (status = xmlTextReaderRead(reader.get())) == 1)
      {
        if(count == 0)
          {
            const auto* encoding = xmlTextReaderConstEncoding(reader.get());
            transcode = encoding && xmlStrcasecmp(encoding, BAD_CAST "UTF-8") != 0
                        && xmlStrcasecmp(encoding, BAD_CAST "UTF8") != 0;
          }
        if(xmlTextReaderNodeType(reader.get()) == XML_READER_TYPE_ENTITY_REFERENCE)
          {
            error = "could not parse DocLang XML: DTD declarations and entity references are not "
                    "allowed";
            return false;
          }
        if(xmlTextReaderDepth(reader.get()) > 256
           || (xmlTextReaderNodeType(reader.get()) == XML_READER_TYPE_ELEMENT && ++count > 1000000))
          {
            error = "could not parse DocLang XML: depth or element limit exceeded";
            return false;
          }
      }
    if(status != 0)
      {
        error = "could not parse DocLang XML: malformed XML, invalid encoding or excessive depth";
        return false;
      }
    reader.reset();

    // Pugixml's encoding_auto recognizes a subset of the encodings accepted
    // by libxml2. Decode the exceptional path with the preflight parser,
    // after checking all limits. Never use these bytes for source offsets.
    std::unique_ptr<xmlChar, decltype(xmlFree)> decoded(nullptr, xmlFree);
    if(transcode)
      {
        auto doc = std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)>(
            xmlReadMemory(source.data(), static_cast<int>(source.size()), nullptr, nullptr, flags),
            xmlFreeDoc);
        xmlChar* data = nullptr;
        int length = 0;
        if(doc)
          {
            xmlDocDumpMemoryEnc(doc.get(), &data, &length, "UTF-8");
          }
        decoded.reset(data);
        if(!decoded || length <= 0 || static_cast<std::size_t>(length) > max_xml_bytes)
          {
            error = "could not parse DocLang XML: encoding conversion failed or XML byte limit "
                    "exceeded";
            return false;
          }
        source = { reinterpret_cast<const char*>(data), static_cast<std::size_t>(length) };
      }
    const auto parsed = out.load_buffer(source.data(), source.size(), document_flags);
    if(!parsed)
      {
        error = "could not parse DocLang XML: " + std::string(parsed.description()) + " at offset "
                + std::to_string(parsed.offset);
        out.reset();
        return false;
      }
    // The editable tree and full serialization use UTF-8. A clean buffer
    // retains its original encoding, declaration and BOM.
    for(auto n : out.children())
      {
        if(n.type() == pugi::node_declaration && n.attribute("encoding"))
          {
            n.attribute("encoding") = "UTF-8";
          }
      }
    return true;
  }

  inline std::string compact_xml(pugi::xml_node node)
  {
    std::ostringstream out;
    node.print(out, "", pugi::format_raw, pugi::encoding_utf8);
    auto text = out.str();
    // PCDATA CR from &#13; would become LF on the next XML parse. Literal
    // line endings in comments, PI and CDATA have already been normalized.
    if(text.find('\r') == text.npos)
      {
        return text;
      }
    std::string escaped;
    escaped.reserve(text.size());
    for(char c : text)
      {
        if(c == '\r')
          {
            escaped += "&#13;";
          }
        else
          {
            escaped += c;
          }
      }
    return escaped;
  }

  inline std::string serialize_xml(const pugi::xml_document& doc)
  {
    return compact_xml(doc);
  }

  inline std::string serialize_node(pugi::xml_node node)
  {
    if(node.type() == pugi::node_pcdata or node.type() == pugi::node_cdata)
      {
        return node.value();
      }

    return compact_xml(node);
  }

  inline std::string direct_text_content(pugi::xml_node parent)
  {
    std::ostringstream oss;

    for(pugi::xml_node child : parent.children())
      {
        if(child.type() == pugi::node_pcdata or child.type() == pugi::node_cdata)
          {
            oss << child.value();
          }
      }

    return oss.str();
  }

  inline std::string strip_content(std::string value)
  {
    const auto first = value.find_first_not_of(" \n\r\t");
    if(first == std::string::npos)
      {
        return "";
      }

    const auto last = value.find_last_not_of(" \n\r\t");
    return value.substr(first, last - first + 1);
  }

  inline bool parse_indexed_step(std::string_view step, std::string& name, std::size_t& index,
                                 bool& is_text_step)
  {
    is_text_step = false;
    name.clear();
    index = 0;

    constexpr std::string_view text_prefix = "text()[";
    if(step.rfind(text_prefix, 0) == 0 and step.back() == ']')
      {
        is_text_step = true;
        name = "text()";
        step.remove_prefix(text_prefix.size());
        step.remove_suffix(1);
      }
    else
      {
        const auto open = step.find('[');
        if(open == std::string_view::npos or step.back() != ']' or open == 0)
          {
            return false;
          }

        name = std::string(step.substr(0, open));
        step.remove_prefix(open + 1);
        step.remove_suffix(1);
      }

    if(step.empty())
      {
        return false;
      }

    for(char c : step)
      {
        if(c < '0' or c > '9')
          {
            return false;
          }

        auto digit = static_cast<std::size_t>(c - '0');
        if(index > (std::numeric_limits<std::size_t>::max() - digit) / 10)
          {
            return false;
          }
        index = 10 * index + digit;
      }

    return index > 0;
  }

  inline void append_path_step(std::string& path, std::string_view name, std::size_t index)
  {
    path += '/';
    path += name;
    path += '[';
    path += std::to_string(index);
    path += ']';
  }

  // Accept Annex B paths or the explicitly prefixed Docling spelling.
  // Only the latter can omit the initial root index.
  inline std::string canonical_path(std::string_view path)
  {
    const bool docling = path.starts_with("/d:");
    std::string result;
    while(!path.empty())
      {
        if(!path.starts_with('/'))
          {
            throw std::invalid_argument("expected an absolute DocLang element path");
          }
        path.remove_prefix(1);
        auto next = path.find('/');
        auto step = path.substr(0, next);
        if(docling)
          {
            if(!step.starts_with("d:"))
              {
                throw std::invalid_argument("expected the Docling d: prefix on every step");
              }
            step.remove_prefix(2);
            if(result.empty() && step == "doclang")
              {
                step = "doclang[1]";
              }
          }
        std::string name;
        std::size_t index = 0;
        bool text = false;
        if(!parse_indexed_step(step, name, index, text) || text || !element_tag_from_string(name)
           || (result.empty() && (name != "doclang" || index != 1))
           || (!result.empty() && name == "doclang"))
          {
            throw std::invalid_argument("invalid DocLang element step: " + std::string(step));
          }
        append_path_step(result, name, index);
        if(next == path.npos)
          {
            return result;
          }
        path.remove_prefix(next);
      }
    throw std::invalid_argument("empty DocLang element path");
  }

  inline path_lookup_result resolve_doclang_path(pugi::xml_node root, std::string_view path)
  {
    path_lookup_result result;

    if(not root)
      {
        result.error = "DocLang XML does not contain root <doclang>";
        return result;
      }

    if(path.empty() or path.front() != '/')
      {
        result.error = "DocLang path must be absolute: " + std::string(path);
        return result;
      }

    pugi::xml_node current = root;
    std::size_t pos = 1;
    bool first_step = true;

    while(pos <= path.size())
      {
        const auto next = path.find('/', pos);
        const std::string_view step
            = next == std::string_view::npos ? path.substr(pos) : path.substr(pos, next - pos);

        if(step.empty())
          {
            result.error = "empty DocLang path step: " + std::string(path);
            return result;
          }

        std::string name;
        std::size_t index = 0;
        bool is_text_step = false;
        if(not parse_indexed_step(step, name, index, is_text_step))
          {
            result.error = "unsupported DocLang path step: " + std::string(step);
            return result;
          }

        if(is_text_step)
          {
            std::size_t count = 0;
            for(pugi::xml_node child : current.children())
              {
                if((child.type() == pugi::node_pcdata or child.type() == pugi::node_cdata)
                   and not is_xml_whitespace(child.value()))
                  {
                    count += 1;
                    if(count == index)
                      {
                        current = child;
                        break;
                      }
                  }
              }

            if(count < index)
              {
                result.error = "DocLang path not found: " + std::string(path);
                return result;
              }
          }
        else if(first_step and name == root.name() and index == 1)
          {
            current = root;
          }
        else
          {
            std::size_t count = 0;
            for(pugi::xml_node child : current.children(name.c_str()))
              {
                count += 1;
                if(count == index)
                  {
                    current = child;
                    break;
                  }
              }

            if(count < index)
              {
                result.error = "DocLang path not found: " + std::string(path);
                return result;
              }
          }

        if(next == std::string_view::npos)
          {
            break;
          }

        pos = next + 1;
        first_step = false;
      }

    result.found = true;
    result.node = current;
    return result;
  }

  inline bool is_table_cell_marker(std::string_view name)
  {
    const auto token = otsl_token_from_string(name);
    return token.has_value() and token != otsl_token::nl and to_string_view(token.value()) == name;
  }

  inline std::optional<std::pair<std::size_t, std::size_t>> table_coordinates(pugi::xml_node target)
  {
    pugi::xml_node table = target;
    while(table and std::string_view(table.name()) != "table"
          && std::string_view(table.name()) != "index"
          && std::string_view(table.name()) != "tabular")
      {
        table = table.parent();
      }
    if(!table or target == table)
      {
        return std::nullopt;
      }

    while(target.parent() != table)
      {
        target = target.parent();
      }
    std::size_t row = 0;
    std::size_t column = 0;
    bool in_cell = false;
    for(pugi::xml_node child : table.children())
      {
        const std::string_view name = child.name();
        if(name == "nl")
          {
            if(child == target)
              {
                return std::nullopt;
              }
            ++row;
            column = 0;
            in_cell = false;
          }
        else if(is_table_cell_marker(name))
          {
            if(in_cell)
              {
                ++column;
              }
            in_cell = true;
          }

        if(child == target)
          {
            if(!in_cell)
              {
                return std::nullopt;
              }
            return std::pair{ row, column };
          }
      }
    return std::nullopt;
  }

  inline std::optional<std::pair<std::size_t, std::size_t>>
  table_coordinates(pugi::xml_node root, std::string_view xpath)
  {
    const auto lookup = resolve_doclang_path(root, xpath);
    if(!lookup.found)
      {
        return std::nullopt;
      }
    return table_coordinates(lookup.node);
  }

}

#endif

//-*-C++-*-
#ifndef DOCLANG_NATIVE_XML_RANGES_H_
#define DOCLANG_NATIVE_XML_RANGES_H_
#include <doclang/reading.h>
#include <unordered_map>
#include <optional>
#include <stdexcept>

namespace doclang::native
{
  struct byte_range
  {
    std::size_t begin = 0, end = 0;
  };
  struct element_range
  {
    /* access */
    std::string qualify(std::string_view local) const;
    std::optional<byte_range> attribute(std::string_view xml, std::string_view key) const;
    /* original UTF-8 byte positions */
    std::string_view name;
    std::size_t begin = 0, open_end = 0, close_begin = 0, end = 0;
    bool empty = false;
  };
  inline std::string element_range::qualify(std::string_view local) const
  {
    auto colon = name.find(':');
    return std::string(name.substr(0, colon == name.npos ? 0 : colon + 1)) + std::string(local);
  }
  inline std::optional<byte_range> element_range::attribute(std::string_view xml,
                                                            std::string_view key) const
  {
    auto pos = begin + 1 + name.size();
    while(pos < open_end)
      {
        pos = xml.find_first_not_of(" \t\r\n", pos);
        if(pos >= open_end || xml[pos] == '/' || xml[pos] == '>')
          {
            break;
          }
        auto stop = xml.find_first_of(" \t\r\n=", pos);
        auto q = xml.find_first_of("\"'", stop);
        if(stop >= open_end || q >= open_end)
          {
            break;
          }
        auto end_quote = xml.find(xml[q], q + 1);
        if(end_quote >= open_end)
          {
            break;
          }
        if(xml.substr(pos, stop - pos) == key)
          {
            return byte_range{ q + 1, end_quote };
          }
        pos = end_quote + 1;
      }
    return {};
  }

  // Scan the already parsed bytes, in lockstep with the DOM. No offsets
  // are inferred from decoded text or pugixml's normalized names.
  class xml_ranges
  {
  public:

    /* navigation */
    explicit xml_ranges(std::string_view source);
    element_range open(pugi::xml_node node);
    void close(element_range& range);
    template <typename Enter, typename Exit> void walk(pugi::xml_node root, Enter enter, Exit exit);

  private:

    /* lexing */
    std::size_t tag();
    void skip(std::string_view delimiter);
    template <typename Enter, typename Exit>
    void visit(pugi::xml_node node, std::string& path, Enter& enter, Exit& exit);

  private:

    /* state */
    std::string_view xml;
    std::size_t pos = 0;
  };
  inline xml_ranges::xml_ranges(std::string_view source) : xml(source)
  {
    if(xml.starts_with("\xef\xbb\xbf"))
      {
        pos = 3;
      }
    if(xml.find('\0') != xml.npos || xml.substr(pos).starts_with("\xff\xfe")
       || xml.substr(pos).starts_with("\xfe\xff"))
      {
        throw std::invalid_argument("exact XML ranges require UTF-8 input");
      }
    if(xml.substr(pos).starts_with("<?xml") && pos + 5 < xml.size() && xml_space(xml[pos + 5]))
      {
        auto end = xml.find("?>", pos);
        element_range decl{ "?xml", pos, end };
        if(auto attr = decl.attribute(xml, "encoding"))
          {
            std::string encoding(xml.substr(attr->begin, attr->end - attr->begin));
            for(auto& c : encoding)
              {
                if(c >= 'A' && c <= 'Z')
                  {
                    c += 'a' - 'A';
                  }
              }
            if(encoding != "utf-8" && encoding != "utf8")
              {
                throw std::invalid_argument("exact XML ranges require UTF-8 input, found "
                                            + encoding);
              }
          }
      }
  }
  inline void xml_ranges::skip(std::string_view delimiter)
  {
    auto end = xml.find(delimiter, pos);
    if(end == xml.npos)
      {
        throw std::invalid_argument("unterminated XML token");
      }
    pos = end + delimiter.size();
  }
  inline std::size_t xml_ranges::tag()
  {
    for(;;)
      {
        pos = xml.find('<', pos);
        if(pos == xml.npos)
          {
            throw std::invalid_argument("XML byte ranges do not match the parsed document");
          }
        auto here = xml.substr(pos);
        if(here.starts_with("<!--"))
          {
            skip("-->");
          }
        else if(here.starts_with("<?"))
          {
            skip("?>");
          }
        else if(here.starts_with("<![CDATA["))
          {
            skip("]]>");
          }
        else if(here.starts_with("<!"))
          {
            throw std::invalid_argument("exact XML ranges cannot include a DTD");
          }
        else
          {
            return pos;
          }
      }
  }
  inline element_range xml_ranges::open(pugi::xml_node node)
  {
    element_range t;
    t.begin = tag();
    auto start = t.begin + 1;
    auto end = xml.find_first_of(" />\t\r\n", start);
    if(end == xml.npos || start == end)
      {
        throw std::invalid_argument("expected XML start tag");
      }
    t.name = xml.substr(start, end - start);
    if(t.name != node.name() && t.name.substr(t.name.rfind(':') + 1) != node.name())
      {
        throw std::invalid_argument("XML byte range has an unexpected element name");
      }
    pos = end;
    while(pos < xml.size())
      {
        auto c = xml[pos++];
        if(c == '\'' || c == '"')
          {
            skip(xml.substr(pos - 1, 1));
          }
        else if(c == '>')
          {
            t.open_end = pos;
            t.empty = xml[pos - 2] == '/';
            return t;
          }
      }
    throw std::invalid_argument("unterminated start tag");
  }
  inline void xml_ranges::close(element_range& t)
  {
    if(t.empty)
      {
        t.close_begin = t.open_end - 2;
        t.end = t.open_end;
        return;
      }
    t.close_begin = tag();
    if(!xml.substr(pos).starts_with("</") || xml.substr(pos + 2, t.name.size()) != t.name)
      {
        throw std::invalid_argument("XML byte range has an unexpected end tag");
      }
    skip(">");
    t.end = pos;
  }
  template <typename Enter, typename Exit>
  inline void xml_ranges::visit(pugi::xml_node node, std::string& path, Enter& enter, Exit& exit)
  {
    auto range = open(node);
    enter(node, path, range);
    std::unordered_map<std::string_view, std::size_t> counters;
    auto parent = path.size();
    for(auto child : node.children())
      {
        if(child.type() == pugi::node_element)
          {
            append_path_step(path, child.name(), ++counters[child.name()]);
            visit(child, path, enter, exit);
            path.resize(parent);
          }
      }
    close(range);
    exit(node, path, range);
  }
  template <typename Enter, typename Exit>
  inline void xml_ranges::walk(pugi::xml_node root, Enter enter, Exit exit)
  {
    std::string path = "/doclang[1]";
    visit(root, path, enter, exit);
  }
}
#endif

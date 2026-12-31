//-*-C++-*-
#ifndef DOCLANG_NATIVE_READING_H_
#define DOCLANG_NATIVE_READING_H_
#include <doclang/content.h>
#include <charconv>
#include <stdexcept>
#include <cstdint>
#include <algorithm>

namespace doclang::native
{
  inline bool xml_space(char c)
  {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
  }
  inline bool character_data(pugi::xml_node n)
  {
    return n.type() == pugi::node_pcdata || n.type() == pugi::node_cdata;
  }
  inline bool trivia(pugi::xml_node n)
  {
    return n.type() == pugi::node_comment || n.type() == pugi::node_pi
           || (character_data(n) && is_xml_whitespace(n.value()));
  }
  inline bool head_property(std::string_view name)
  {
    return name == "label" || name == "thread" || name == "xref" || name == "href"
           || name == "layer" || name == "location" || name == "caption" || name == "description"
           || name == "summary" || name == "custom";
  }
  inline bool is_grid(std::string_view name)
  {
    return name == "table" || name == "index" || name == "tabular";
  }
  inline bool is_inline(std::string_view name)
  {
    return name == "bold" || name == "italic" || name == "underline" || name == "strikethrough"
           || name == "superscript" || name == "subscript" || name == "handwriting" || name == "rtl"
           || name == "checkbox" || name == "content" || name == "redaction";
  }
  inline bool raw_text_host(std::string_view name)
  {
    return is_inline(name) || name == "text" || name == "heading" || name == "field_heading"
           || name == "hint" || name == "footnote" || name == "page_header" || name == "page_footer"
           || name == "caption" || name == "formula" || name == "code" || name == "key"
           || name == "value" || name == "voice" || name == "chapter" || name == "description"
           || name == "summary" || name == "marker";
  }

  // A head is a prefix. In particular, a delimiter terminates the enclosing head.
  inline pugi::xml_node after_head(pugi::xml_node first, pugi::xml_node end = {})
  {
    while(first && first != end
          && (trivia(first) || (first.type() == pugi::node_element && head_property(first.name()))))
      {
        first = first.next_sibling();
      }
    return first;
  }
  inline pugi::xml_node property(pugi::xml_node host, std::string_view name)
  {
    for(auto child : host.children())
      {
        if(trivia(child))
          {
            continue;
          }
        if(child.type() != pugi::node_element || !head_property(child.name()))
          {
            break;
          }
        if(name == child.name())
          {
            return child;
          }
      }
    return {};
  }

  struct origin_run
  {
    pugi::xml_node owner;
    std::size_t start = 0, end = 0;
  };
  struct reading
  {
    std::string text;
    std::vector<origin_run> runs;
    std::size_t length = 0;
  };

  // A pending run belongs to the element containing its first character.
  // Node boundaries, CDATA and non-contributing heads never flush a pending run.
  class block_reader
  {
  public:

    /* reading */
    explicit block_reader(bool origins);
    void consume(pugi::xml_node first, pugi::xml_node end = {});
    reading finish();

  private:

    /* decoding */
    void characters(pugi::xml_node node);
    void emit(pugi::xml_node owner, std::string_view bytes);

  private:

    /* state */
    reading result;
    pugi::xml_node pending;
    bool origins;
  };

  inline block_reader::block_reader(bool record) : origins(record)
  {
  }
  inline void block_reader::emit(pugi::xml_node owner, std::string_view bytes)
  {
    if(bytes.empty())
      {
        return;
      }
    result.text.append(bytes);
    const auto start = result.length;
    for(unsigned char c : bytes)
      {
        result.length += (c & 0xc0) != 0x80;
      }
    if(!origins)
      {
        return;
      }
    if(!result.runs.empty() && result.runs.back().owner == owner)
      {
        result.runs.back().end = result.length;
      }
    else
      {
        result.runs.push_back({ owner, start, result.length });
      }
  }
  inline void block_reader::characters(pugi::xml_node node)
  {
    auto owner = node.parent();
    bool literal = std::string_view(owner.name()) == "content";
    std::string_view s = node.value();
    while(!s.empty())
      {
        if(!literal && xml_space(s.front()))
          {
            if(!pending && !result.text.empty())
              {
                pending = owner;
              }
            s.remove_prefix(1);
            continue;
          }
        if(pending)
          {
            emit(pending, " ");
            pending = {};
          }
        const auto n = literal ? s.size() : std::min(s.size(), s.find_first_of(" \r\n\t"));
        emit(owner, s.substr(0, n));
        s.remove_prefix(n);
      }
  }
  inline void block_reader::consume(pugi::xml_node first, pugi::xml_node end)
  {
    for(auto child = first; child && child != end; child = child.next_sibling())
      {
        if(character_data(child))
          {
            characters(child);
          }
        else if(child.type() == pugi::node_element && raw_text_host(child.name())
                && !head_property(child.name()))
          {
            consume(child.first_child());
          }
      }
  }
  inline reading block_reader::finish()
  {
    return std::move(result);
  }

  inline reading read_block(pugi::xml_node host, bool origins = true)
  {
    block_reader reader(origins);
    reader.consume(host.first_child());
    return reader.finish();
  }
  inline bool cue_prefix(std::string_view name);
  inline reading read_virtual(pugi::xml_node marker, pugi::xml_node end, bool origins = true)
  {
    block_reader reader(origins);
    // Early producers put item text inside ldiv, after the marker.
    if(std::string_view(marker.name()) == "ldiv")
      {
        auto child = marker.first_child();
        if(child && std::string_view(child.name()) == "marker")
          {
            child = child.next_sibling();
          }
        reader.consume(child);
      }
    auto first = marker.next_sibling();
    if(std::string_view(marker.name()) == "bdiv")
      {
        while(
            first && first != end
            && (trivia(first) || (first.type() == pugi::node_element && cue_prefix(first.name()))))
          {
            first = first.next_sibling();
          }
      }
    reader.consume(first, end);
    return reader.finish();
  }
  inline bool cue_prefix(std::string_view name)
  {
    return name == "hours" || name == "minutes" || name == "seconds" || name == "msecs"
           || name == "chapter" || name == "frame" || name == "audio";
  }
  // Virtual blocks keep the physical delimiter. A voice starts a new turn.
  template <class Visitor> void visit_virtual(pugi::xml_node host, Visitor visit)
  {
    std::string_view tag = host.name();
    pugi::xml_node marker;
    for(auto n : host.children())
      {
        if(n.type() != pugi::node_element)
          {
            continue;
          }
        const std::string_view name = n.name();
        if((is_grid(tag) && (is_table_cell_marker(name) || name == "nl"))
           || (tag == "list" && name == "ldiv")
           || (tag == "track" && (name == "bdiv" || name == "voice")))
          {
            if(marker)
              {
                visit(marker, n);
              }
            marker = name == "nl" ? pugi::xml_node{} : n;
          }
      }
    if(marker)
      {
        visit(marker, pugi::xml_node{});
      }
  }
  inline std::string semantic_text(pugi::xml_node host)
  {
    if(character_data(host))
      {
        return strip_content(host.value());
      }
    std::string_view name = host.name();
    if(raw_text_host(name) || name == "title")
      {
        return read_block(host, false).text;
      }
    std::string text;
    auto append = [&](const std::string& s) {
      if(s.empty())
        {
          return;
        }
      if(!text.empty())
        {
          text += '\n';
        }
      text += s;
    };
    if(is_grid(name) || name == "track" || name == "list")
      {
        visit_virtual(
            host, [&](auto marker, auto end) { append(read_virtual(marker, end, false).text); });
      }
    else
      {
        for(auto n : host.children())
          {
            if(n.type() != pugi::node_element || std::string_view(n.name()) == "head"
               || head_property(n.name()))
              {
                continue;
              }
            append(semantic_text(n));
          }
      }
    return text;
  }

  // Represent the exact requested reading with a literal only when ordinary
  // text would change it. Pugixml takes care of XML escaping on output.
  inline bool needs_literal(std::string_view s)
  {
    return !s.empty()
           && (s.front() == ' ' || s.back() == ' ' || s.find("  ") != s.npos
               || s.find_first_of("\r\n\t") != s.npos);
  }
  inline void append_reading(pugi::xml_node host, std::string_view value)
  {
    if(value.empty())
      {
        return;
      }
    if(needs_literal(value))
      {
        host = host.append_child("content");
      }
    if(!host.append_child(pugi::node_pcdata).set_value(value.data(), value.size()))
      {
        throw std::bad_alloc();
      }
  }
}
#endif

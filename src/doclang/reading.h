//-*-C++-*-
#ifndef DOCLANG_NATIVE_READING_H_
#define DOCLANG_NATIVE_READING_H_
#include <doclang/version.h>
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

  inline bool has_element_head(std::string_view name,
                               doclang_version version = default_doclang_version)
  {
    if(name == "surface" || name == "hint")
      {
        return version.minor >= 12;
      }
    if(name == "frame" || name == "audio" || name == "cover" || name == "voice" || name == "chapter"
       || name == "track")
      {
        return version.minor >= 8;
      }
    for(auto host : { "marker", "picture", "text", "heading", "code", "formula", "caption",
                      "page_header", "page_footer", "footnote", "group", "list", "table", "index",
                      "field_region", "field_heading", "field_item", "key", "value" })
      {
        if(host == name)
          {
            return true;
          }
      }
    return false;
  }

  // A head is a prefix. In particular, a delimiter terminates the enclosing head.
  // first and end also delimit the content of a virtual list item, cell or turn.
  template <typename Visit>
  inline pugi::xml_node visit_head(pugi::xml_node first, pugi::xml_node end, Visit visit)
  {
    for(auto n = first; n && n != end; n = n.next_sibling())
      {
        if(trivia(n))
          {
            continue;
          }
        if(n.type() != pugi::node_element || !head_property(n.name()))
          {
            return n;
          }
        visit(n);
      }
    return end;
  }
  inline pugi::xml_node after_head(pugi::xml_node first, pugi::xml_node end = {})
  {
    return visit_head(first, end, [](auto) {});
  }
  inline pugi::xml_node property(pugi::xml_node host, std::string_view name)
  {
    pugi::xml_node result;
    visit_head(host.first_child(), {}, [&](auto n) {
      if(!result && name == n.name())
        {
          result = n;
        }
    });
    return result;
  }
  struct head_nodes
  {
    pugi::xml_node label, thread, xref, href, layer, location, description, summary, custom, body,
        before_location, before_description;
    bool ambiguous = false;
  };
  inline head_nodes parse_head(pugi::xml_node first, pugi::xml_node end = {})
  {
    head_nodes nodes;
    int last = 0;
    nodes.body = visit_head(first, end, [&](auto n) {
      auto mark = [&](int rank, pugi::xml_node* slot = nullptr) {
        if(rank < last || (slot && *slot))
          {
            nodes.ambiguous = true;
          }
        if(slot)
          {
            *slot = n;
          }
        if(rank < 5)
          {
            nodes.before_location = n;
          }
        if(rank < 7)
          {
            nodes.before_description = n;
          }
        last = rank;
      };
      std::string_view name = n.name();
      if(name == "label")
        {
          mark(1, &nodes.label);
        }
      else if(name == "thread")
        {
          mark(2, &nodes.thread);
        }
      else if(name == "xref")
        {
          mark(3, &nodes.xref);
        }
      else if(name == "href")
        {
          mark(3, &nodes.href);
        }
      else if(name == "layer")
        {
          mark(4, &nodes.layer);
        }
      else if(name == "location")
        {
          if(!nodes.location)
            {
              nodes.location = n;
            }
          mark(5);
        }
      else if(name == "caption")
        {
          mark(6);
        }
      else if(name == "description")
        {
          mark(7, &nodes.description);
        }
      else if(name == "summary")
        {
          mark(8, &nodes.summary);
        }
      else if(name == "custom")
        {
          mark(9, &nodes.custom);
        }
    });
    if(nodes.href && nodes.xref)
      {
        nodes.ambiguous = true;
      }
    return nodes;
  }
  inline std::size_t positive_number(std::string_view text, const char* what)
  {
    while(!text.empty() && xml_space(text.front()))
      {
        text.remove_prefix(1);
      }
    while(!text.empty() && xml_space(text.back()))
      {
        text.remove_suffix(1);
      }
    if(text.starts_with('+'))
      {
        text.remove_prefix(1);
      }
    std::size_t value = 0;
    if(!text.empty())
      {
        auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
        if(value && parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size())
          {
            return value;
          }
      }
    throw std::invalid_argument(std::string(what) + " must be a positive integer");
  }
  inline bool is_heading(pugi::xml_node host)
  {
    std::string_view name = host.name();
    if(name == "heading")
      {
        return true;
      }
    if(name == "field_heading")
      {
        for(auto p = host.parent(); p; p = p.parent())
          {
            if(std::string_view(p.name()) == "field_region")
              {
                return true;
              }
          }
      }
    return false;
  }

  // A heading's reading ends at its first section block. A linked phrase,
  // inline formula or code, and a text span followed by more title text
  // belong to the title. Layout whitespace alone never decides the split.
  inline pugi::xml_node heading_body(pugi::xml_node heading)
  {
    pugi::xml_node paragraph;
    for(auto n = after_head(heading.first_child()); n; n = n.next_sibling())
      {
        if(trivia(n))
          {
            continue;
          }
        const std::string_view name = n.name();
        if(character_data(n) || is_inline(name) || name == "br")
          {
            paragraph = {};
          }
        else if(name == "formula" || name == "code")
          {
            continue;
          }
        else if(name == "text" && !paragraph)
          {
            const auto head = parse_head(n.first_child());
            if(!head.href && !head.xref)
              {
                paragraph = n;
              }
          }
        else
          {
            return paragraph ? paragraph : n;
          }
      }
    return paragraph;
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
    void consume(pugi::xml_node first, pugi::xml_node end = {}, bool inline_only = false);
    void consume_item(pugi::xml_node first, pugi::xml_node end);
    reading finish();

  private:

    /* decoding */
    void finish_block();
    void characters(pugi::xml_node node);
    void emit(pugi::xml_node owner, std::string_view bytes);

  private:

    /* state */
    reading result;
    pugi::xml_node pending;
    std::size_t block_start = 0;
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
            if(!pending && result.length != block_start)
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
  inline void block_reader::consume(pugi::xml_node first, pugi::xml_node end, bool inline_only)
  {
    for(auto child = first; child && child != end; child = child.next_sibling())
      {
        if(character_data(child))
          {
            characters(child);
          }
        else if(!inline_only && child.type() == pugi::node_element
                && std::string_view(child.name()) == "group")
          {
            consume(after_head(child.first_child()));
          }
        else if(child.type() == pugi::node_element && (!inline_only || is_inline(child.name()))
                && raw_text_host(child.name()) && !head_property(child.name()))
          {
            consume(child.first_child());
          }
      }
  }
  inline void block_reader::finish_block()
  {
    // Drop ordinary trailing whitespace. Keep the output and code-point
    // offsets continuous without inserting a separator between blocks.
    pending = {};
    block_start = result.length;
  }

  inline void block_reader::consume_item(pugi::xml_node first, pugi::xml_node end)
  {
    while(first && first != end)
      {
        // A leading formula or code can be inline. Look ahead only as far
        // as the next independent block in this item, ignoring its heads.
        auto stop = first;
        bool virtual_text = result.length != block_start;
        for(; stop && stop != end; stop = stop.next_sibling())
          {
            if(character_data(stop))
              {
                virtual_text = virtual_text || !is_xml_whitespace(stop.value());
              }
            else if(stop.type() == pugi::node_element)
              {
                const std::string_view name = stop.name();
                if(is_inline(name) || name == "br")
                  {
                    virtual_text = true;
                  }
                else if(name != "formula" && name != "code" && !head_property(name))
                  {
                    break;
                  }
              }
          }
        if(virtual_text)
          {
            consume(first, stop);
          }
        else
          {
            // A sequence of standalone formulas or code blocks has no
            // enclosing virtual text. Ignore the layout between them.
            for(auto n = first; n != stop; n = n.next_sibling())
              {
                const std::string_view name = n.name();
                if(n.type() == pugi::node_element && (name == "formula" || name == "code"))
                  {
                    consume(n.first_child());
                    finish_block();
                  }
              }
          }
        finish_block();
        if(!stop || stop == end)
          {
            break;
          }
        // Only direct text-bearing blocks contribute. Nested lists, images
        // and tables remain independently addressable.
        if(std::string_view(stop.name()) == "group")
          {
            // A group changes XML ownership, not the sequence of virtual blocks.
            consume_item(after_head(stop.first_child()), {});
          }
        else if(raw_text_host(stop.name()))
          {
            consume(stop.first_child());
            finish_block();
          }
        first = stop.next_sibling();
      }
  }

  inline reading block_reader::finish()
  {
    return std::move(result);
  }

  inline reading read_block(pugi::xml_node host, bool origins = true)
  {
    block_reader reader(origins);
    reader.consume(host.first_child(), std::string_view(host.name()) == "heading"
                                           ? heading_body(host)
                                           : pugi::xml_node{});
    return reader.finish();
  }
  inline bool cue_prefix(std::string_view name);
  inline pugi::xml_node virtual_start(pugi::xml_node marker, pugi::xml_node end)
  {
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
    return first;
  }
  inline bool virtual_boundary(std::string_view host, std::string_view tag)
  {
    return (is_grid(host) && (is_table_cell_marker(tag) || tag == "nl"))
           || (host == "list" && tag == "ldiv")
           || (host == "track" && (tag == "bdiv" || tag == "voice"));
  }
  inline reading read_virtual(pugi::xml_node marker, pugi::xml_node end, bool origins = true,
                              bool inline_only = false)
  {
    block_reader reader(origins);
    // Early producers put item text inside ldiv, after the marker.
    if(std::string_view(marker.name()) == "ldiv")
      {
        auto child = marker.first_child();
        while(child && trivia(child))
          {
            child = child.next_sibling();
          }
        if(child && std::string_view(child.name()) == "marker")
          {
            child = child.next_sibling();
          }
        reader.consume(child, {}, inline_only);
      }
    auto first = virtual_start(marker, end);
    if(inline_only)
      {
        reader.consume(first, end, true);
      }
    else
      {
        reader.consume_item(first, end);
      }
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
        if(virtual_boundary(tag, name))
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
  // Aggregate containers include the body of a section as separate blocks.
  // Append directly so deep nesting never rebuilds the same text at each level.
  inline void append_semantic(std::string& text, pugi::xml_node host, bool section_body)
  {
    auto append = [&](const std::string& s) {
      if(!s.empty())
        {
          if(!text.empty())
            {
              text += '\n';
            }
          text += s;
        }
    };
    const std::string_view name = host.name();
    auto first = host.first_child();
    if(character_data(host))
      {
        append(strip_content(host.value()));
        return;
      }
    if(raw_text_host(name) || name == "title")
      {
        append(read_block(host, false).text);
        if(!section_body || name != "heading")
          {
            return;
          }
        first = heading_body(host);
      }
    if(is_grid(name) || name == "track" || name == "list")
      {
        visit_virtual(
            host, [&](auto marker, auto end) { append(read_virtual(marker, end, false).text); });
        return;
      }
    for(auto n = first; n; n = n.next_sibling())
      {
        if(n.type() == pugi::node_element && std::string_view(n.name()) != "head"
           && !head_property(n.name()))
          {
            append_semantic(text, n, true);
          }
      }
  }
  inline std::string semantic_text(pugi::xml_node host)
  {
    std::string text;
    append_semantic(text, host, false);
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
  inline void append_reading(pugi::xml_node host, std::string_view value,
                             pugi::xml_node before = {})
  {
    if(value.empty())
      {
        return;
      }
    require_xml_text(value);
    const std::string_view name = host.name();
    if(name == "checkbox")
      {
        throw std::invalid_argument("checkbox cannot contain text");
      }
    if(needs_literal(value) && name != "content")
      {
        if(name == "redaction"
           || (!raw_text_host(name) && name != "list" && !is_grid(name) && name != "track"))
          {
            throw std::invalid_argument("cannot preserve whitespace in this element");
          }
        host = before ? host.insert_child_before("content", before) : host.append_child("content");
        before = {};
      }
    auto text = before ? host.insert_child_before(pugi::node_pcdata, before)
                       : host.append_child(pugi::node_pcdata);
    if(!text.set_value(value.data(), value.size()))
      {
        throw std::bad_alloc();
      }
  }
}
#endif

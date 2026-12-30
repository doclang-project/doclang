//-*-C++-*-
#ifndef DOCLANG_NATIVE_TOC_H_
#define DOCLANG_NATIVE_TOC_H_

#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doclang/traversal.h>
#include <doclang/validation/rules.h>

namespace doclang::native::toc_detail
{
  // Traverse mixed content in order without descending into element properties.
  template <typename Visitor> void visit_body(pugi::xml_node root, Visitor visit)
  {
    auto node = root.first_child();
    while(node)
      {
        if(not validation_detail::is_head(node, true))
          {
            visit(node);
            if(node.first_child() and std::string_view(node.name()) != "head")
              {
                node = node.first_child();
                continue;
              }
          }
        while(node != root and not node.next_sibling())
          {
            node = node.parent();
          }
        if(node == root)
          {
            break;
          }
        node = node.next_sibling();
      }
  }

  inline std::string label(pugi::xml_node item)
  {
    std::string text;
    visit_body(item, [&](pugi::xml_node node) {
      if(node.type() == pugi::node_pcdata or node.type() == pugi::node_cdata)
        {
          text += node.value();
        }
    });
    return strip_content(std::move(text));
  }

  inline std::string captions(pugi::xml_node item)
  {
    std::vector<std::string> values;
    // A caption after a cell marker belongs to the cell, not the table.
    for(auto child : item.children())
      {
        if(child.type() == pugi::node_pcdata and is_xml_whitespace(child.value()))
          {
            continue;
          }
        if(not validation_detail::is_head(child, true))
          {
            break;
          }
        if(std::string_view(child.name()) == "caption")
          {
            values.push_back(label(child));
          }
      }
    return join_doclang_text(std::move(values));
  }

  inline std::string target_uri(pugi::xml_node node)
  {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string uri = "#";
    for(unsigned char c : detail::doclang_node_xpath(node))
      {
        if((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '-'
           or c == '.' or c == '_' or c == '~')
          {
            uri += c;
          }
        else
          {
            uri += '%';
            uri += hex[c >> 4];
            uri += hex[c & 15];
          }
      }
    return uri;
  }

  inline dclg_document build(pugi::xml_node root, bool with_tables, bool with_pictures)
  {
    auto toc = dclg_document::create_empty();
    const auto add = [&](pugi::xml_node source, const std::string& text) {
      auto entry = toc.root().append_child("heading");
      const auto level = source.attribute("level");
      if(not entry or (level and not entry.append_copy(level))
         or not entry.append_child("href").append_attribute("uri").set_value(
             target_uri(source).c_str())
         or not entry.append_child(pugi::node_pcdata).set_value(text.c_str()))
        {
          throw std::bad_alloc();
        }
    };

    visit_body(root, [&](pugi::xml_node node) {
      const std::string_view name(node.name());
      if(name == "head" and node.parent() == root)
        {
          for(auto title : node.children("title"))
            {
              add(title, label(title));
            }
        }
      else if(name == "heading")
        {
          add(node, label(node));
        }
      else if((with_tables and name == "table") or (with_pictures and is_picture_like_name(name)))
        {
          const auto text = captions(node);
          if(not text.empty())
            {
              add(node, text);
            }
        }
    });
    return toc;
  }
}
#endif

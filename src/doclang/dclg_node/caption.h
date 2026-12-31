#ifndef DOCLANG_NATIVE_DCLG_NODE_CAPTION_H_
#define DOCLANG_NATIVE_DCLG_NODE_CAPTION_H_

#include <string>
#include <string_view>

#include <doclang/dclg_node.h>

namespace doclang::native
{
  inline void set_element_caption(pugi::xml_node element, std::string_view text)
  {
    require_xml_text(text);
    auto caption = property(element, "caption");
    if(not caption)
      {
        pugi::xml_node anchor;
        for(auto child : element.children())
          {
            const std::string_view name = child.name();
            if(trivia(child) || name == "label" || name == "thread" || name == "xref"
               || name == "href" || name == "layer" || name == "location")
              {
                continue;
              }
            anchor = child;
            break;
          }
        caption = anchor ? element.insert_child_before(xml_name(element_tag::caption), anchor)
                         : element.append_child(xml_name(element_tag::caption));
      }
    for(auto child = caption.first_child(); child;)
      {
        const auto next = child.next_sibling();
        if(character_data(child)
           || (child.type() == pugi::node_element && !head_property(child.name())))
          {
            caption.remove_child(child);
          }
        child = next;
      }
    append_reading(caption, text);
  }
}

#endif

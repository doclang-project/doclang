#ifndef DOCLANG_NATIVE_DCLG_NODE_ELEMENT_EDITS_H_
#define DOCLANG_NATIVE_DCLG_NODE_ELEMENT_EDITS_H_

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <doclang/dclg_node.h>

namespace doclang::native::editing_detail
{
  // Only the leading element head belongs to the host. Later metadata may belong
  // to a table cell, list item or transcript turn.
  inline pugi::xml_node head_boundary(pugi::xml_node element)
  {
    return after_head(element.first_child());
  }

  inline pugi::xml_node insert_element(pugi::xml_node parent, element_tag tag,
                                       pugi::xml_node anchor)
  {
    const auto result = anchor ? parent.insert_child_before(xml_name(tag), anchor)
                               : parent.append_child(xml_name(tag));
    if(not result)
      {
        throw std::runtime_error("could not insert DocLang element");
      }
    return result;
  }

  inline void set_picture_classification(dclg_node& picture, std::string_view picture_class,
                                         std::optional<std::string_view> label)
  {
    if(picture_class != "chart" and picture_class != "undefined")
      {
        throw std::invalid_argument("picture class must be chart or undefined");
      }
    auto root = picture.root();
    if(picture_class != "chart" and root.child("tabular"))
      {
        throw std::invalid_argument("clear tabular data before changing the picture class");
      }
    if(label)
      {
        require_xml_text(*label);
      }
    picture.set_attribute(attribute_name::class_, picture_class);
    if(not label)
      {
        return;
      }
    auto current = property(root, "label");
    if(label->empty())
      {
        if(current)
          {
            root.remove_child(current);
          }
        return;
      }
    if(not current)
      {
        current = insert_element(root, element_tag::label, root.first_child());
      }
    auto value = current.attribute("value");
    if(not value)
      {
        value = current.append_attribute("value");
      }
    if(not value.set_value(std::string(*label).c_str()))
      {
        throw std::runtime_error("could not set picture label");
      }
  }

  inline bool set_picture_tabular(dclg_node& picture, const dclg_node* table)
  {
    auto root = picture.root();
    auto tabular = root.child("tabular");
    if(not table)
      {
        return tabular and root.remove_child(tabular);
      }
    if(not validation_detail::named(table->root(), "table", true))
      {
        throw std::invalid_argument("tabular source must be a table node");
      }
    picture.set_attribute(attribute_name::class_, "chart");
    if(not tabular)
      {
        const auto src = root.child("src");
        tabular = insert_element(root, element_tag::tabular,
                                 src ? src.next_sibling() : head_boundary(root));
      }
    tabular.remove_children();
    for(auto child = head_boundary(table->root()); child; child = child.next_sibling())
      {
        if(not tabular.append_copy(child))
          {
            throw std::runtime_error("could not copy table cell data");
          }
      }
    return true;
  }
}

#endif

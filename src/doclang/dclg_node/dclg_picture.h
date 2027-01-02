#ifndef DOCLANG_NATIVE_DCLG_NODE_DCLG_PICTURE_H_
#define DOCLANG_NATIVE_DCLG_NODE_DCLG_PICTURE_H_

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

#include <doclang/dclg_node.h>
#include <doclang/validation/element.h>
#include <doclang/dclg_node/caption.h>
#include <doclang/dclg_node/element_edits.h>

namespace doclang::native
{
  class dclg_picture : public dclg_node
  {
  public:

    explicit dclg_picture(std::string_view src = "");
    /* editing */
    void set_src(std::string_view uri);
    void set_caption(std::string_view text);
    void set_tabular(const dclg_node& table);
    /* validation */
    validation_report validate_local() const;
    std::tuple<bool, std::string> is_valid() const;
    validation_report validate_in(const dclg_document& doc, const insertion_site& site) const;
    std::tuple<bool, std::string> is_valid_in(const dclg_document& doc,
                                              const insertion_site& site) const;
  };

  inline dclg_picture::dclg_picture(std::string_view src)
      : dclg_node(dclg_node::element(element_tag::picture))
  {
    if(not src.empty())
      {
        set_src(src);
      }
  }

  inline void dclg_picture::set_src(std::string_view uri)
  {
    const auto encoded = iri_reference(uri);
    auto src = root().child(xml_name(element_tag::src));
    if(not src)
      {
        src = editing_detail::insert_element(root(), element_tag::src,
                                             editing_detail::head_boundary(root()));
      }
    auto attribute = src.attribute(xml_name(attribute_name::uri));
    if(not attribute)
      {
        attribute = src.append_attribute(xml_name(attribute_name::uri));
      }
    if(!attribute.set_value(encoded.c_str()))
      {
        throw std::bad_alloc();
      }
  }

  inline void dclg_picture::set_caption(std::string_view text)
  {
    set_element_caption(root(), text);
  }

  inline void dclg_picture::set_tabular(const dclg_node& table)
  {
    editing_detail::set_picture_tabular(*this, &table);
  }

  inline validation_report dclg_picture::validate_local() const
  {
    return validate_local_element(*this);
  }

  inline std::tuple<bool, std::string> dclg_picture::is_valid() const
  {
    return validate_local().is_valid();
  }

  inline validation_report dclg_picture::validate_in(const dclg_document& doc,
                                                     const insertion_site& site) const
  {
    return validate_element_in(*this, doc, site);
  }

  inline std::tuple<bool, std::string> dclg_picture::is_valid_in(const dclg_document& doc,
                                                                 const insertion_site& site) const
  {
    return validate_in(doc, site).is_valid();
  }
}

#endif

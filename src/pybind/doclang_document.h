//-*-C++-*-

#ifndef DOCLANG_PYBIND_DOCUMENT_H_
#define DOCLANG_PYBIND_DOCUMENT_H_

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <doclang/traversal.h>

namespace doclang::binding
{

  class DoclangDocument
  {
  public:

    using bounding_box_type = native::bounding_box_type;

    using Iterator = native::document_cursor;

    DoclangDocument();
    explicit DoclangDocument(const std::string& dclg);
    explicit DoclangDocument(std::shared_ptr<doclang::native::dclg_document> value);

    virtual ~DoclangDocument();

    /* reading */
    virtual bool read_xml(const std::string& dclg);

    const native::dclg_document& native_document() const;

    /* editing */
    static DoclangDocument empty();
    std::string append_child(const std::string& parent_xpath, const native::dclg_node& node);
    std::string prepend_child(const std::string& parent_xpath, const native::dclg_node& node);
    std::string insert_before(const std::string& sibling_xpath, const native::dclg_node& node);
    std::string insert_after(const std::string& sibling_xpath, const native::dclg_node& node);
    void delete_at(const std::string& xpath);

    /* validation */
    native::validation_report validate(bool allow_empty_namespace = false, bool xsd_only = false,
                                       bool schematron_only = false) const;
    std::tuple<bool, std::string> is_valid(bool allow_empty_namespace = false,
                                           bool xsd_only = false,
                                           bool schematron_only = false) const;

    /* reading and navigation */
    bool valid() const;
    std::optional<native::doclang_version> version() const;
    std::string xml() const;
    std::string last_error() const;
    std::string at(const std::string& xpath, const std::string& mode = "auto");
    std::optional<bounding_box_type> bounding_box(const std::string& xpath) const;
    std::optional<std::size_t> page_number(const std::string& xpath) const;
    Iterator iterate_items(const std::optional<std::string>& xpath = std::nullopt) const;
    Iterator iterate_items_on_page(int page_no) const;
    pybind11::list iter_nodes(const std::optional<std::string>& xpath = std::nullopt,
                              std::size_t limit = 1000, std::size_t max_text_chars = 65536) const;
    Iterator iter() const;

  private:

    /* state */
    std::shared_ptr<doclang::native::dclg_document> dclg_doc;
  };

  inline const native::dclg_document& DoclangDocument::native_document() const
  {
    return *dclg_doc;
  }

  inline DoclangDocument::DoclangDocument()
      : dclg_doc(std::make_shared<doclang::native::dclg_document>())
  {
  }

  inline DoclangDocument::DoclangDocument(const std::string& dclg) : DoclangDocument()
  {
    read_xml(dclg);
  }

  inline DoclangDocument::DoclangDocument(std::shared_ptr<doclang::native::dclg_document> value)
      : dclg_doc(std::move(value))
  {
  }

  inline DoclangDocument::~DoclangDocument()
  {
  }

  inline bool DoclangDocument::read_xml(const std::string& dclg)
  {
    return dclg_doc->read(dclg);
  }

  inline DoclangDocument DoclangDocument::empty()
  {
    return DoclangDocument(
        std::make_shared<native::dclg_document>(native::dclg_document::create_empty()));
  }

  inline std::string DoclangDocument::append_child(const std::string& parent_xpath,
                                                   const native::dclg_node& node)
  {
    return dclg_doc->append_child(parent_xpath, node);
  }

  inline std::string DoclangDocument::prepend_child(const std::string& parent_xpath,
                                                    const native::dclg_node& node)
  {
    return dclg_doc->prepend_child(parent_xpath, node);
  }

  inline std::string DoclangDocument::insert_before(const std::string& sibling_xpath,
                                                    const native::dclg_node& node)
  {
    return dclg_doc->insert_before(sibling_xpath, node);
  }

  inline std::string DoclangDocument::insert_after(const std::string& sibling_xpath,
                                                   const native::dclg_node& node)
  {
    return dclg_doc->insert_after(sibling_xpath, node);
  }

  inline void DoclangDocument::delete_at(const std::string& xpath)
  {
    dclg_doc->erase(xpath);
  }

  inline native::validation_report
  DoclangDocument::validate(bool allow_empty_namespace, bool xsd_only, bool schematron_only) const
  {
    return dclg_doc->validate({ allow_empty_namespace, xsd_only, schematron_only });
  }

  inline std::tuple<bool, std::string>
  DoclangDocument::is_valid(bool allow_empty_namespace, bool xsd_only, bool schematron_only) const
  {
    return dclg_doc->is_valid({ allow_empty_namespace, xsd_only, schematron_only });
  }

  inline bool DoclangDocument::valid() const
  {
    return dclg_doc->valid();
  }

  inline std::optional<native::doclang_version> DoclangDocument::version() const
  {
    return dclg_doc->version();
  }

  inline std::string DoclangDocument::xml() const
  {
    return dclg_doc->raw();
  }

  inline std::string DoclangDocument::last_error() const
  {
    return dclg_doc->get_last_error();
  }

  inline std::string DoclangDocument::at(const std::string& xpath, const std::string& mode)
  {
    return dclg_doc->at(xpath, mode);
  }

  inline std::optional<DoclangDocument::bounding_box_type>
  DoclangDocument::bounding_box(const std::string& xpath) const
  {
    return native::bounding_box(*dclg_doc, xpath);
  }

  inline std::optional<std::size_t> DoclangDocument::page_number(const std::string& xpath) const
  {
    return native::page_number(*dclg_doc, xpath);
  }

  inline DoclangDocument::Iterator
  DoclangDocument::iterate_items(const std::optional<std::string>& xpath) const
  {
    return native::iterate_items(dclg_doc, xpath);
  }

  inline DoclangDocument::Iterator DoclangDocument::iterate_items_on_page(int page_no) const
  {
    return native::iterate_items_on_page(dclg_doc, page_no);
  }

  inline DoclangDocument::Iterator DoclangDocument::iter() const
  {
    return native::iterate_children(dclg_doc);
  }

  inline pybind11::list DoclangDocument::iter_nodes(const std::optional<std::string>& xpath,
                                                    std::size_t limit,
                                                    std::size_t max_text_chars) const
  {
    pybind11::list result;
    for(const auto& record : native::iter_nodes(*dclg_doc, xpath, limit, max_text_chars))
      {
        pybind11::dict item;
        item["xpath"] = record.xpath;
        item["parent_xpath"] = record.parent_xpath;
        item["name"] = record.name;
        item["text"] = record.text;
        item["truncated"] = record.truncated;
        item["page"] = record.page;
        item["bbox"] = record.bbox;
        result.append(item);
      }
    return result;
  }

  inline pybind11::object next_item(DoclangDocument::Iterator& iterator)
  {
    const auto record = iterator.next();
    if(not record)
      {
        throw pybind11::stop_iteration();
      }
    pybind11::dict item;
    item["name"] = record->name;
    item["xml"] = record->xml;
    item["text"] = record->text;
    if(not record->xpath)
      {
        return item;
      }
    return pybind11::make_tuple(*record->xpath, item, record->page, record->bbox);
  }
}

#endif

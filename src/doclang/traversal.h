//-*-C++-*-
#ifndef DOCLANG_NATIVE_TRAVERSAL_H_
#define DOCLANG_NATIVE_TRAVERSAL_H_

#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doclang/dclg_document.h>

namespace doclang::native
{
  using bounding_box_type = std::pair<std::pair<float, float>, std::pair<float, float>>;

  struct traversal_item
  {
    std::string name;
    std::string xml;
    std::string text;
    std::optional<std::string> xpath;
    std::optional<int> page;
    std::optional<std::array<int, 4>> bbox;
  };

  struct node_record
  {
    std::string xpath;
    std::string parent_xpath;
    std::string name;
    std::string text;
    bool truncated;
    int page;
    std::optional<bounding_box_type> bbox;
  };

  class document_cursor
  {
  public:

    document_cursor(std::shared_ptr<dclg_document> value, pugi::xml_node parent,
                    std::string parent_xpath, int page, bool include_xpath,
                    std::optional<int> page_filter = std::nullopt);

    /* traversal */
    std::optional<traversal_item> next();

  private:

    /* iteration helpers */
    traversal_item next_list_item();

  private:

    /* iteration state */
    std::shared_ptr<dclg_document> doc;
    pugi::xml_node current;
    std::string parent_xpath;
    std::map<std::string, std::size_t> positions;
    int current_page;
    bool with_xpath;
    bool root_scope;
    std::optional<int> only_page;
    pugi::xml_node list_cursor;
    std::string list_xpath;
    std::optional<int> list_page;
    std::size_t list_index;
    std::size_t source_generation;
    validation_detail::default_resolution defaults;
  };

  namespace detail
  {
    struct location_data
    {
      std::vector<double> points;
      std::vector<double> resolutions;
      std::array<float, 4> bounds{};
    };

    // Keep unscaled points and per-coordinate resolutions alongside the
    // envelope. With mixed scales the envelope uses the document's axes.
    inline std::optional<location_data>
    locations(pugi::xml_node loc, const validation_detail::default_resolution& defaults)
    {
      location_data data;
      for(; loc && std::string_view(loc.name()) == "location";
          loc = validation_detail::next_element(loc))
        {
          if(data.points.size() == 8)
            {
              return {};
            }
          double value = validation_detail::number(loc.attribute("value").value());
          const double res = defaults.of(loc, data.points.size() % 2 == 0);
          if(!std::isfinite(value) || !(res > 0) || !std::isfinite(res))
            {
              return {};
            }
          data.points.push_back(value);
          data.resolutions.push_back(res);
        }
      if(data.points.size() != 4 && data.points.size() != 8)
        {
          return {};
        }
      for(std::size_t axis = 0; axis < 2; ++axis)
        {
          double scale = data.resolutions[axis];
          for(std::size_t i = axis; i < data.points.size(); i += 2)
            {
              if(data.resolutions[i] != scale)
                {
                  scale = defaults.axis(axis == 0);
                  break;
                }
            }
          double lo = std::numeric_limits<double>::infinity(), hi = -lo;
          for(std::size_t i = axis; i < data.points.size(); i += 2)
            {
              double value = data.points[i] * (scale / data.resolutions[i]);
              if(!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                {
                  return {};
                }
              lo = std::min(lo, value);
              hi = std::max(hi, value);
            }
          data.bounds[axis] = static_cast<float>(lo);
          data.bounds[axis + 2] = static_cast<float>(hi);
        }
      return data;
    }

    inline std::optional<std::array<float, 4>>
    doclang_location_values(pugi::xml_node node,
                            const validation_detail::default_resolution& defaults,
                            std::string* error = nullptr)
    {
      auto location = locations(property(node, "location"), defaults);
      if(!location)
        {
          if(error)
            {
              *error = "invalid DocLang bounding box or missing four or eight locations at: ";
            }
          return {};
        }
      return location->bounds;
    }

    inline std::optional<std::array<int, 4>>
    rounded_box(const std::optional<std::array<float, 4>>& values)
    {
      if(not values)
        {
          return std::nullopt;
        }
      std::array<int, 4> rounded{};
      for(std::size_t i = 0; i < rounded.size(); ++i)
        {
          auto value = std::round(static_cast<double>((*values)[i]));
          if(value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
            {
              return {};
            }
          rounded[i] = static_cast<int>(value);
        }
      return rounded;
    }

    inline int doclang_page_for_node(pugi::xml_node root, pugi::xml_node node)
    {
      if(not root or node == root)
        {
          return 1;
        }

      while(node.parent() != root)
        {
          node = node.parent();
        }

      int page = 1;
      for(pugi::xml_node sibling = node.previous_sibling(); sibling;
          sibling = sibling.previous_sibling())
        {
          if(sibling.type() == pugi::node_element
             and std::string_view(sibling.name()) == "page_break")
            {
              page += 1;
            }
        }
      return page;
    }

    inline std::string doclang_node_xpath(pugi::xml_node node)
    {
      std::string path;
      for(; node and node.type() == pugi::node_element; node = node.parent())
        {
          std::size_t index = 1;
          for(pugi::xml_node sibling = node.previous_sibling(node.name()); sibling;
              sibling = sibling.previous_sibling(node.name()))
            {
              index += 1;
            }
          path = "/" + std::string(node.name()) + "[" + std::to_string(index) + "]" + path;
        }
      return path;
    }

  }

  inline document_cursor::document_cursor(std::shared_ptr<dclg_document> value,
                                          pugi::xml_node parent, std::string parent_xpath, int page,
                                          bool include_xpath, std::optional<int> page_filter)
      : doc(std::move(value)), current(parent.first_child()), parent_xpath(std::move(parent_xpath)),
        current_page(page), with_xpath(include_xpath), root_scope(parent == doc->root()),
        only_page(page_filter), list_index(0), source_generation(doc->generation()),
        defaults(include_xpath ? validation_detail::default_resolution::read(doc->root())
                               : validation_detail::default_resolution{})
  {
    if(with_xpath and std::string_view(parent.name()) == "list")
      {
        list_cursor = parent.child("ldiv");
        if(list_cursor)
          {
            list_xpath = this->parent_xpath;
            list_page = page;
            current = pugi::xml_node();
          }
      }
  }

  inline traversal_item document_cursor::next_list_item()
  {
    const pugi::xml_node delimiter = list_cursor;
    const pugi::xml_node next_delimiter = delimiter.next_sibling("ldiv");
    list_cursor = next_delimiter;
    list_index += 1;

    pugi::xml_document fragment;
    pugi::xml_node item_node = fragment.append_child("list_item");
    for(pugi::xml_node node = delimiter; node and node != next_delimiter;
        node = node.next_sibling())
      {
        item_node.append_copy(node);
      }

    traversal_item item;
    item.name = "list_item";
    item.xml = serialize_node(item_node);
    item.text = read_virtual(delimiter, next_delimiter, false).text;

    auto first = delimiter.next_sibling();
    while(first
          && (trivia(first)
              || (first.type() == pugi::node_element && head_property(first.name())
                  && std::string_view(first.name()) != "location")))
      {
        first = first.next_sibling();
      }
    const auto item_location = first ? detail::locations(first, defaults) : std::nullopt;
    auto values = item_location ? std::optional(item_location->bounds) : std::nullopt;
    if(not values)
      {
        values = detail::doclang_location_values(delimiter, defaults);
      }
    item.xpath = list_xpath + "/ldiv[" + std::to_string(list_index) + "]";
    item.page = list_page;
    item.bbox = detail::rounded_box(values);
    return item;
  }

  inline std::optional<traversal_item> document_cursor::next()
  {
    if(source_generation != doc->generation())
      {
        throw std::runtime_error("DocLang document changed during iteration");
      }
    while(current or list_cursor)
      {
        if(list_cursor)
          {
            return next_list_item();
          }

        if(root_scope and only_page and current_page > *only_page)
          {
            break;
          }

        const pugi::xml_node node = current;
        current = current.next_sibling();
        if(node.type() != pugi::node_element)
          {
            continue;
          }

        const std::string name = node.name();
        const std::size_t index = ++positions[name];
        std::optional<int> page_no = current_page;
        if(name == "page_break")
          {
            page_no = std::nullopt;
            if(root_scope)
              {
                current_page += 1;
              }
          }
        if(only_page and page_no != only_page)
          {
            continue;
          }

        std::string xpath = parent_xpath + "/" + name + "[" + std::to_string(index) + "]";
        if(with_xpath and name == "list")
          {
            list_cursor = node.child("ldiv");
            if(list_cursor)
              {
                list_xpath = xpath;
                list_page = page_no;
                list_index = 0;
                continue;
              }
          }

        traversal_item item;
        item.name = name;
        item.xml = serialize_node(node);
        item.text = node_text_content(*doc, node);
        if(not with_xpath)
          {
            return item;
          }

        item.xpath = std::move(xpath);
        item.page = page_no;
        item.bbox = detail::rounded_box(detail::doclang_location_values(node, defaults));
        return item;
      }

    return std::nullopt;
  }

  namespace detail
  {
    inline std::optional<bounding_box_type>
    node_bounds(dclg_document& doc, pugi::xml_node node, const std::string& xpath,
                const validation_detail::default_resolution& defaults)
    {
      std::string error;
      const auto values = doclang_location_values(node, defaults, &error);
      if(not values)
        {
          doc.set_last_error(error + xpath);
          return std::nullopt;
        }
      doc.set_last_error("");
      return bounding_box_type{ { (*values)[0], (*values)[1] }, { (*values)[2], (*values)[3] } };
    }
  }

  inline std::optional<bounding_box_type> bounding_box(dclg_document& doc, const std::string& xpath)
  {
    const auto lookup = resolve_doclang_path(doc.root(), xpath);
    if(not lookup.found)
      {
        doc.set_last_error(lookup.error);
        return std::nullopt;
      }
    return detail::node_bounds(doc, lookup.node, xpath,
                               validation_detail::default_resolution::read(doc.root()));
  }

  inline std::optional<std::size_t> page_number(dclg_document& doc, const std::string& xpath)
  {
    const pugi::xml_node root = doc.root();
    const auto lookup = resolve_doclang_path(root, xpath);
    if(not lookup.found)
      {
        doc.set_last_error(lookup.error);
        return std::nullopt;
      }

    doc.set_last_error("");
    return detail::doclang_page_for_node(root, lookup.node);
  }

  inline document_cursor iterate_items(std::shared_ptr<dclg_document> dclg_doc,
                                       const std::optional<std::string>& xpath)
  {
    const pugi::xml_node root = dclg_doc->root();
    pugi::xml_node parent = root;
    if(xpath)
      {
        const auto lookup = resolve_doclang_path(root, *xpath);
        if(not lookup.found)
          {
            throw std::invalid_argument(lookup.error);
          }
        parent = lookup.node;
      }

    return document_cursor(dclg_doc, parent, detail::doclang_node_xpath(parent),
                           detail::doclang_page_for_node(root, parent), true);
  }

  inline document_cursor iterate_items_on_page(std::shared_ptr<dclg_document> dclg_doc, int page_no)
  {
    if(page_no < 1)
      {
        throw std::invalid_argument("page_no must be at least 1");
      }

    const pugi::xml_node root = dclg_doc->root();
    return document_cursor(dclg_doc, root, detail::doclang_node_xpath(root), 1, true, page_no);
  }

  inline document_cursor iterate_children(std::shared_ptr<dclg_document> dclg_doc)
  {
    const pugi::xml_node root = dclg_doc->root();
    return document_cursor(dclg_doc, root, detail::doclang_node_xpath(root), 1, false);
  }

  inline std::vector<node_record> iter_nodes(dclg_document& doc,
                                             const std::optional<std::string>& xpath,
                                             std::size_t limit, std::size_t max_text_chars)
  {
    if(limit == 0 or limit > 100000)
      {
        throw std::invalid_argument("limit must be between 1 and 100000");
      }
    if(max_text_chars == 0 or max_text_chars > 1048576)
      {
        throw std::invalid_argument("max_text_chars must be between 1 and 1048576");
      }
    const pugi::xml_node root = doc.root();
    pugi::xml_node start = root;
    if(xpath)
      {
        const auto lookup = resolve_doclang_path(root, *xpath);
        if(not lookup.found)
          {
            throw std::invalid_argument(lookup.error);
          }
        start = lookup.node;
      }
    const auto defaults = validation_detail::default_resolution::read(root);
    std::vector<node_record> result;
    std::function<void(pugi::xml_node)> visit = [&](pugi::xml_node node) {
      if(result.size() >= limit or node.type() != pugi::node_element)
        {
          return;
        }
      const std::string path = detail::doclang_node_xpath(node);
      node_record item;
      item.xpath = path;
      item.parent_xpath = node == root ? "" : detail::doclang_node_xpath(node.parent());
      item.name = node.name();
      std::string value;
      if(std::string_view(node.name()) != "doclang" and std::string_view(node.name()) != "head"
         and std::string_view(node.name()) != "group")
        {
          value = node_text_content(doc, node);
        }
      // Count UTF-8 code points so a bounded record always ends on a character boundary.
      std::size_t end = 0;
      std::size_t characters = 0;
      while(end < value.size() and characters < max_text_chars)
        {
          ++end;
          while(end < value.size() and (static_cast<unsigned char>(value[end]) & 0xc0) == 0x80)
            {
              ++end;
            }
          ++characters;
        }
      const bool truncated = end < value.size();
      value.resize(end);
      item.text = std::move(value);
      item.truncated = truncated;
      item.page = detail::doclang_page_for_node(root, node);
      item.bbox = detail::node_bounds(doc, node, path, defaults);

      result.push_back(std::move(item));
      for(pugi::xml_node child : node.children())
        {
          if(result.size() >= limit)
            {
              break;
            }
          visit(child);
        }
    };
    visit(start);
    return result;
  }

}
#endif

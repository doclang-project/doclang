//-*-C++-*-

#ifndef DOCLANG_NATIVE_DCLG_DOCUMENT_H_
#define DOCLANG_NATIVE_DCLG_DOCUMENT_H_

#include <atomic>
#include <doclang/quad.h>
#include <doclang/properties.h>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pugixml.hpp>

// The DCLG layer owns XML, editing, and explicit validation.
#include <doclang/utils/hash.h>
#include <doclang/content.h>
#include <doclang/dclg_node.h>
#include <doclang/dclg_node/element_edits.h>
#include <doclang/version.h>
#include <doclang/vocabulary.h>
#include <doclang/validation/full.h>

namespace doclang::native
{

  namespace structure
  {
    class inventory;
    class transaction;
  }
  struct source_positions;
  class document_index;
  struct index_limits;

  class dclg_document
  {
  public:

    dclg_document();

    /* construction and state */
    static dclg_document create_empty(doclang_version version = default_doclang_version);
    static std::uint64_t hash(std::string_view text);
    void clear();

    /* reading */
    bool read(std::string_view dclg);

    bool valid() const;
    std::optional<doclang_version> version() const;
    std::string raw() const;
    std::size_t generation() const;
    std::shared_ptr<const source_positions> positions(const index_limits& limits) const;
    std::shared_ptr<const document_index> index(const index_limits& limits) const;

    pugi::xml_document& xml();
    const pugi::xml_document& xml() const;

    pugi::xml_node root();
    pugi::xml_node root() const;

    /* traversal */
    template <typename callback_type> void iterate_elements(callback_type&& callback) const;

    template <typename callback_type>
    void iterate_elements(std::string_view name, callback_type&& callback) const;

    template <typename callback_type> void iterate_table_text(callback_type&& callback) const;

    template <typename callback_type>
    void iterate_table_text(pugi::xml_node table, callback_type&& callback) const;

    template <typename callback_type> void iterate_picture_text(callback_type&& callback) const;

    template <typename callback_type>
    void iterate_picture_text(pugi::xml_node picture, callback_type&& callback) const;

    std::string at(std::string_view xpath, std::string_view mode = "auto");
    dclg_node node_at(std::string_view xpath) const;

    /* editing */
    std::string append_child(std::string_view parent_path, const dclg_node& node);
    std::string prepend_child(std::string_view parent_path, const dclg_node& node);
    std::string insert_before(std::string_view sibling_path, const dclg_node& node);
    std::string insert_after(std::string_view sibling_path, const dclg_node& node);
    std::string replace(std::string_view element_path, const dclg_node& node);
    void erase(std::string_view element_path);

    /* element properties */
    const structure::inventory& threads() const;
    std::uint64_t identity() const;
    head_values element_head(std::string_view xpath) const;
    std::optional<quad_type> quad(std::string_view xpath) const;
    void set_quad(std::string_view xpath, const std::optional<quad_type>& points,
                  const std::optional<quad_type>& resolutions = std::nullopt);
    change_set apply_edits(std::span<const property_edit> edits, edit_options options = {});
    void undo(const change_set& edits);
    void set_label(std::string_view xpath, std::optional<std::string_view> value);
    void set_heading_level(std::string_view xpath, std::size_t level);
    void set_description(std::string_view xpath, std::optional<std::string_view> text);
    void set_picture_tabular(std::string_view xpath, const dclg_node* table);
    void set_picture_classification(std::string_view xpath, std::string_view picture_class,
                                    std::optional<std::string_view> label);

    /* validation */
    validation_report validate(validation_options options = {}) const;
    std::tuple<bool, std::string> is_valid(validation_options options = {}) const;

    /* diagnostics */
    const std::string& get_last_error() const;
    void set_last_error(std::string msg);

  private:

    friend class structure::transaction;
    /* edit tracking */
    void commit_xml(std::string candidate);
    void mark_edited() noexcept;
    void advance_revision() noexcept;

    /* path helpers */
    pugi::xml_node require_element(std::string_view path) const;
    dclg_node copy_element(std::string_view path, element_tag expected) const;
    static std::string path_of(pugi::xml_node node);

  private:

    /* state */
    inline static std::atomic<std::uint64_t> next_id{ 0 };
    std::uint64_t document_id = ++next_id;
    std::string raw_dclg;
    pugi::xml_document xml_doc;
    std::string last_error;
    bool dirty = false;
    std::size_t edit_generation = 0;
    mutable std::shared_ptr<const structure::inventory> cached_threads;
    mutable std::shared_ptr<const source_positions> cached_positions;
    mutable std::shared_ptr<const document_index> cached_index;
  };

  inline dclg_document::dclg_document() = default;

  inline bool dclg_document::valid() const
  {
    return static_cast<bool>(root());
  }
  inline std::string dclg_document::raw() const
  {
    return dirty ? serialize_xml(xml_doc) : raw_dclg;
  }
  inline std::size_t dclg_document::generation() const
  {
    return edit_generation;
  }
  inline pugi::xml_document& dclg_document::xml()
  {
    return xml_doc;
  }
  inline const pugi::xml_document& dclg_document::xml() const
  {
    return xml_doc;
  }
  inline pugi::xml_node dclg_document::root()
  {
    return xml_doc.child(xml_name(element_tag::doclang));
  }
  inline pugi::xml_node dclg_document::root() const
  {
    return xml_doc.child(xml_name(element_tag::doclang));
  }
  inline const std::string& dclg_document::get_last_error() const
  {
    return last_error;
  }
  inline void dclg_document::set_last_error(std::string msg)
  {
    last_error = std::move(msg);
  }

  inline dclg_document dclg_document::create_empty(doclang_version version)
  {
    if(!supported_version(version))
      {
        throw std::invalid_argument("unsupported DocLang producer version " + version.to_string());
      }
    dclg_document result;
    auto root = result.xml_doc.append_child(xml_name(element_tag::doclang));
    root.append_attribute(xml_name(attribute_name::xmlns)) = "https://www.doclang.ai/ns/v0";
    root.append_attribute(xml_name(attribute_name::version)) = version.to_string().c_str();
    result.dirty = true;
    return result;
  }

  inline std::optional<doclang_version> dclg_document::version() const
  {
    if(not root())
      {
        return std::nullopt;
      }
    const auto attribute = root().attribute(xml_name(attribute_name::version));
    if(!attribute)
      {
        return std::nullopt;
      }
    return doclang_version::parse(attribute.value());
  }

  inline std::uint64_t dclg_document::hash(std::string_view text)
  {
    return reproducible_hash(std::string(text));
  }

  inline void dclg_document::clear()
  {
    raw_dclg.clear();
    xml_doc.reset();
    last_error.clear();
    dirty = false;
    advance_revision();
  }

  inline bool dclg_document::read(std::string_view dclg)
  {
    clear();

    if(!parse_document(xml_doc, dclg, last_error))
      {
        return false;
      }
    if(!normalize_namespace(xml_doc, last_error))
      {
        xml_doc.reset();
        return false;
      }

    if(not root())
      {
        xml_doc.reset();
        last_error = "DocLang XML does not contain root <doclang>";
        return false;
      }

    raw_dclg = std::string(dclg);
    return true;
  }

  inline void dclg_document::advance_revision() noexcept
  {
    cached_threads.reset();
    cached_positions.reset();
    cached_index.reset();
    ++edit_generation;
  }

  inline void dclg_document::mark_edited() noexcept
  {
    dirty = true;
    advance_revision();
    last_error.clear();
  }

  inline pugi::xml_node dclg_document::require_element(std::string_view path) const
  {
    const auto lookup = resolve_doclang_path(root(), path);
    if(not lookup.found)
      {
        throw std::out_of_range(lookup.error);
      }
    if(lookup.node.type() != pugi::node_element)
      {
        throw std::invalid_argument("DocLang path must select an element");
      }
    return lookup.node;
  }

  inline dclg_node dclg_document::node_at(std::string_view xpath) const
  {
    return dclg_node::copy_of(require_element(xpath));
  }

  inline std::string dclg_document::path_of(pugi::xml_node node)
  {
    std::string path;
    for(; node and node.type() == pugi::node_element; node = node.parent())
      {
        std::size_t index = 1;
        for(auto sibling = node.previous_sibling(node.name()); sibling;
            sibling = sibling.previous_sibling(node.name()))
          {
            ++index;
          }
        path = "/" + std::string(node.name()) + "[" + std::to_string(index) + "]" + path;
      }
    return path;
  }

  inline std::string dclg_document::append_child(std::string_view parent_path,
                                                 const dclg_node& node)
  {
    auto parent = require_element(parent_path);
    if(not node.root())
      {
        throw std::invalid_argument("node has no element root");
      }
    const auto inserted = parent.append_copy(node.root());
    if(not inserted)
      {
        throw std::runtime_error("could not append child node");
      }
    mark_edited();
    return path_of(inserted);
  }

  inline std::string dclg_document::prepend_child(std::string_view parent_path,
                                                  const dclg_node& node)
  {
    auto parent = require_element(parent_path);
    if(not node.root())
      {
        throw std::invalid_argument("node has no element root");
      }
    const auto inserted = parent.prepend_copy(node.root());
    if(not inserted)
      {
        throw std::runtime_error("could not prepend child node");
      }
    mark_edited();
    return path_of(inserted);
  }

  inline std::string dclg_document::insert_before(std::string_view sibling_path,
                                                  const dclg_node& node)
  {
    const auto sibling = require_element(sibling_path);
    if(sibling == root() or not node.root())
      {
        throw std::invalid_argument("cannot insert beside the DocLang root");
      }
    const auto inserted = sibling.parent().insert_copy_before(node.root(), sibling);
    if(not inserted)
      {
        throw std::runtime_error("could not insert sibling node");
      }
    mark_edited();
    return path_of(inserted);
  }

  inline std::string dclg_document::insert_after(std::string_view sibling_path,
                                                 const dclg_node& node)
  {
    const auto sibling = require_element(sibling_path);
    if(sibling == root() or not node.root())
      {
        throw std::invalid_argument("cannot insert beside the DocLang root");
      }
    const auto inserted = sibling.parent().insert_copy_after(node.root(), sibling);
    if(not inserted)
      {
        throw std::runtime_error("could not insert sibling node");
      }
    mark_edited();
    return path_of(inserted);
  }

  inline std::string dclg_document::replace(std::string_view element_path, const dclg_node& node)
  {
    const auto target = require_element(element_path);
    if(target == root() or not node.root())
      {
        throw std::invalid_argument("replacement requires a non-root element and a node");
      }
    auto parent = target.parent();
    const auto inserted = parent.insert_copy_before(node.root(), target);
    if(not inserted)
      {
        throw std::runtime_error("could not insert replacement element");
      }

    // Only preceding siblings affect the new XPath. Keep the original until it is ready.
    std::string path;
    try
      {
        path = path_of(inserted);
        if(not parent.remove_child(target))
          {
            throw std::runtime_error("could not remove original element");
          }
      }
    catch(...)
      {
        parent.remove_child(inserted);
        throw;
      }
    mark_edited();
    return path;
  }

  inline void dclg_document::erase(std::string_view element_path)
  {
    const auto node = require_element(element_path);
    if(node == root())
      {
        throw std::invalid_argument("cannot delete the DocLang root");
      }
    if(not node.parent().remove_child(node))
      {
        throw std::runtime_error("could not delete DocLang element");
      }
    mark_edited();
  }

  inline dclg_node dclg_document::copy_element(std::string_view path, element_tag expected) const
  {
    const auto target = require_element(path);
    if(not validation_detail::named(target, to_string_view(expected), true))
      {
        throw std::invalid_argument("DocLang path must select a " + to_string(expected));
      }
    return dclg_node::copy_of(target);
  }

  inline std::uint64_t dclg_document::identity() const
  {
    return document_id;
  }
  inline head_values dclg_document::element_head(std::string_view xpath) const
  {
    auto host = require_element(canonical_path(xpath));
    auto selected = version().value_or(default_doclang_version);
    if(!supported_version(selected) || !has_element_head(host.name(), selected))
      {
        throw std::invalid_argument("this element has no element head in DocLang "
                                    + selected.to_string());
      }
    auto head = parse_head(host.first_child());
    if(head.ambiguous)
      {
        throw std::invalid_argument("ambiguous element head");
      }
    return head_properties(host, head);
  }
  inline std::optional<quad_type> dclg_document::quad(std::string_view xpath) const
  {
    const auto host = require_element(canonical_path(xpath));
    const auto selected = version().value_or(default_doclang_version);
    if(!has_element_head(host.name(), selected))
      {
        return std::nullopt;
      }
    const auto block = geometry_detail::read_block(host, selected);
    if(block.points)
      {
        geometry_detail::validate_quad(root(), block);
      }
    return block.points;
  }
  inline void dclg_document::set_quad(std::string_view xpath,
                                      const std::optional<quad_type>& points,
                                      const std::optional<quad_type>& resolutions)
  {
    const auto host = require_element(canonical_path(xpath));
    const auto selected = version().value_or(default_doclang_version);
    if(!has_element_head(host.name(), selected))
      {
        throw std::invalid_argument("expected an element with a DocLang head");
      }
    auto block = geometry_detail::read_block(host, selected);
    if(!points && resolutions)
      {
        throw std::invalid_argument("resolutions require quad points");
      }
    if(points && selected.minor < 12)
      {
        throw std::invalid_argument("quadrilaterals require DocLang 0.12");
      }
    bool changed = block.points != points;
    block.points = points;
    if(resolutions)
      {
        for(std::size_t i = 0; i < resolutions->size(); ++i)
          {
            changed |= block.resolutions[i] != (*resolutions)[i];
            block.resolutions[i] = (*resolutions)[i];
          }
      }
    if(points)
      {
        geometry_detail::validate_quad(root(), block);
      }
    if(changed)
      {
        std::string serialized;
        if(dirty)
          {
            serialized = serialize_xml(xml_doc);
          }
        commit_xml(geometry_detail::patch_quad(dirty ? serialized : raw_dclg, host, block));
      }
  }
  inline void dclg_document::commit_xml(std::string candidate)
  {
    // Never mutate the loaded tree before the final candidate is parsed.
    // A document under construction can have unfinished regions elsewhere.
    pugi::xml_document parsed;
    std::string error;
    if(!parse_document(parsed, candidate, error) || !normalize_namespace(parsed, error))
      {
        throw std::invalid_argument(error);
      }
    xml_doc = std::move(parsed);
    raw_dclg = std::move(candidate);
    dirty = false;
    last_error.clear();
    advance_revision();
  }
  inline change_set dclg_document::apply_edits(std::span<const property_edit> edits,
                                               edit_options options)
  {
    if(options.stats)
      {
        *options.stats = {};
      }
    if(options.expected_revision && *options.expected_revision != generation())
      {
        throw std::invalid_argument("stale property edit revision");
      }
    change_set result;
    result.identity = document_id;
    result.revision_before = result.revision_after = generation();
    if(edits.empty())
      {
        return result;
      }
    std::string serialized;
    if(dirty || options.reserialize)
      {
        serialized = serialize_xml(xml_doc);
      }
    std::string_view bytes = (dirty || options.reserialize) ? serialized : raw_dclg;
    editing_detail::edit_plan plan(bytes, root(), version().value_or(default_doclang_version),
                                   edits, options.stats);
    result.changes = plan.changes();
    if(result.changes.empty())
      {
        return result;
      }
    const auto start = options.stats ? edit_stats::clock::now() : edit_stats::clock::time_point{};
    auto candidate = plan.assemble();
    if(options.stats)
      {
        options.stats->assemble = edit_stats::clock::now() - start;
      }
    if(options.keep_inverse)
      {
        result.original = dirty ? serialized : raw_dclg;
      }
    try
      {
        commit_xml(std::move(candidate));
      }
    catch(const std::invalid_argument& e)
      {
        throw std::invalid_argument("failed edit at " + result.changes.front().xpath + ": "
                                    + e.what());
      }
    result.revision_after = generation();
    return result;
  }
  inline void dclg_document::undo(const change_set& report)
  {
    if(!report.original)
      {
        throw std::invalid_argument("no inverse was captured");
      }
    if(report.identity != document_id || report.revision_after != generation())
      {
        throw std::invalid_argument("inverse belongs to a different document or stale revision");
      }
    commit_xml(*report.original);
  }
  inline void dclg_document::set_heading_level(std::string_view xpath, std::size_t level)
  {
    property_edit edit{ std::string(xpath), edit_property::level, std::to_string(level) };
    apply_edits({ &edit, 1 });
  }
  inline void dclg_document::set_description(std::string_view xpath,
                                             std::optional<std::string_view> text)
  {
    property_edit edit{ std::string(xpath), edit_property::description,
                        text ? std::optional<std::string>(*text) : std::nullopt };
    apply_edits({ &edit, 1 });
  }
  inline void dclg_document::set_label(std::string_view xpath,
                                       std::optional<std::string_view> value)
  {
    property_edit edit{ std::string(xpath), edit_property::label,
                        value ? std::optional<std::string>(*value) : std::nullopt };
    apply_edits({ &edit, 1 });
  }

  inline void dclg_document::set_picture_tabular(std::string_view xpath, const dclg_node* table)
  {
    auto picture = copy_element(xpath, element_tag::picture);
    if(editing_detail::set_picture_tabular(picture, table))
      {
        replace(xpath, picture);
      }
  }

  inline void dclg_document::set_picture_classification(std::string_view xpath,
                                                        std::string_view picture_class,
                                                        std::optional<std::string_view> label)
  {
    auto picture = copy_element(xpath, element_tag::picture);
    editing_detail::set_picture_classification(picture, picture_class, label);
    replace(xpath, picture);
  }

  inline validation_report dclg_document::validate(validation_options options) const
  {
    return validate_doclang_xml(raw(), options);
  }

  inline std::tuple<bool, std::string> dclg_document::is_valid(validation_options options) const
  {
    return validate(options).is_valid();
  }

  template <typename callback_type>
  void dclg_document::iterate_elements(callback_type&& callback) const
  {
    for(pugi::xml_node node : root().children())
      {
        if(node.type() == pugi::node_element)
          {
            callback(node);
          }
      }
  }

  template <typename callback_type>
  void dclg_document::iterate_elements(std::string_view name, callback_type&& callback) const
  {
    iterate_elements([&](pugi::xml_node node) {
      if(std::string_view(node.name()) == name)
        {
          callback(node);
        }
    });
  }

  template <typename callback_type>
  void dclg_document::iterate_table_text(callback_type&& callback) const
  {
    iterate_elements("table", [&](pugi::xml_node table) { iterate_table_text(table, callback); });
  }

  template <typename callback_type>
  void dclg_document::iterate_table_text(pugi::xml_node table, callback_type&& callback) const
  {
    if(not table or std::string_view(table.name()) != "table")
      {
        return;
      }

    for(pugi::xml_node child : table.children())
      {
        if((child.type() == pugi::node_pcdata or child.type() == pugi::node_cdata)
           and not is_xml_whitespace(child.value()))
          {
            callback(table, child);
          }
      }
  }

  inline bool is_picture_like_name(std::string_view name)
  {
    return name == "picture" or name == "figure";
  }

  inline bool is_picture_text_skip_name(std::string_view name)
  {
    return name == "location" or name == "src" or name == "ldiv" or name == "marker";
  }

  template <typename callback_type>
  void iterate_picture_text_descendants(pugi::xml_node picture, pugi::xml_node node,
                                        callback_type& callback)
  {
    for(pugi::xml_node child : node.children())
      {
        if(child.type() != pugi::node_element)
          {
            continue;
          }

        const std::string_view name = child.name();
        if(is_picture_text_skip_name(name))
          {
            continue;
          }

        const std::string text = direct_text_content(child);
        if(not is_xml_whitespace(text.c_str()))
          {
            callback(picture, child);
          }

        iterate_picture_text_descendants(picture, child, callback);
      }
  }

  template <typename callback_type>
  void dclg_document::iterate_picture_text(callback_type&& callback) const
  {
    iterate_elements([&](pugi::xml_node node) {
      if(is_picture_like_name(node.name()))
        {
          iterate_picture_text(node, callback);
        }
    });
  }

  template <typename callback_type>
  void dclg_document::iterate_picture_text(pugi::xml_node picture, callback_type&& callback) const
  {
    if(not picture or not is_picture_like_name(picture.name()))
      {
        return;
      }

    iterate_picture_text_descendants(picture, picture, callback);
  }

  inline std::string join_doclang_text(std::vector<std::string> values)
  {
    std::ostringstream oss;

    bool first = true;
    for(const auto& value : values)
      {
        if(value.empty())
          {
            continue;
          }

        if(not first)
          {
            oss << "\n";
          }

        oss << value;
        first = false;
      }

    return oss.str();
  }

  inline std::string node_text_content(const dclg_document&, pugi::xml_node node)
  {
    // Preserve the historical aggregate picture view, keeping each caption
    // separate from the image's own body in the semantic index.
    if(is_picture_like_name(node.name()))
      {
        std::vector<std::string> values;
        for(auto n : node.children("caption"))
          {
            values.push_back(semantic_text(n));
          }
        values.push_back(semantic_text(node));
        return join_doclang_text(std::move(values));
      }
    return semantic_text(node);
  }

  inline std::string dclg_document::at(std::string_view xpath, std::string_view mode)
  {
    const auto lookup = resolve_doclang_path(root(), xpath);
    if(not lookup.found)
      {
        set_last_error(lookup.error);
        return "";
      }

    if(mode == "doclang")
      {
        last_error.clear();
        return serialize_node(lookup.node);
      }

    if(mode == "text")
      {
        last_error.clear();
        return node_text_content(*this, lookup.node);
      }

    if(mode == "auto")
      {
        const std::string text = node_text_content(*this, lookup.node);
        if(not text.empty() or lookup.node.type() == pugi::node_pcdata
           or lookup.node.type() == pugi::node_cdata
           or std::string_view(lookup.node.name()) == "table"
           or is_picture_like_name(lookup.node.name()))
          {
            last_error.clear();
            return text;
          }

        last_error.clear();
        return serialize_node(lookup.node);
      }

    set_last_error("unsupported DocLang access mode: " + std::string(mode));
    return "";
  }

}

#endif

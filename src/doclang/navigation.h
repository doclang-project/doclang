//-*-C++-*-
#ifndef DOCLANG_NATIVE_NAVIGATION_H_
#define DOCLANG_NATIVE_NAVIGATION_H_
#include <doclang/dclg_document.h>
#include <map>
#include <type_traits>

namespace doclang::native
{
  struct heading_options
  {
    bool with_fields = false, with_furniture = false, with_tables = false, with_pictures = false,
         with_nested = false;
  };
  struct heading_entry
  {
    std::string xpath, parent_xpath, label, target, tag;
    std::size_t level = 1, depth = 1, page = 1;
    bool explicit_level = false;
  };
  namespace navigation
  {
    inline bool unreserved(unsigned char c)
    {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-'
             || c == '.' || c == '_' || c == '~';
    }
    inline std::string target_uri(std::string_view path)
    {
      static constexpr char hex[] = "0123456789ABCDEF";
      std::string uri = "#";
      for(unsigned char c : path)
        {
          if(unreserved(c))
            {
              uri += static_cast<char>(c);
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
    enum class placement : std::uint8_t
    {
      hidden,
      body,
      nested
    };
    // State for one ancestry chain. Captions and heads are opaque. A true
    // subsection is still in the body, even below another body heading.
    struct context
    {
      context enter(pugi::xml_node node) const;
      placement position = placement::body;
      std::string_view layer = "body";
      bool hidden = false, embedded = false, field_embedded = false, in_field = false;
    };
    inline context context::enter(pugi::xml_node node) const
    {
      auto child = *this;
      const std::string_view name = node.name();
      child.hidden |= name == "head" || head_property(name);
      const bool nested
          = (name == "heading" && embedded) || (name == "field_heading" && field_embedded);
      child.position = child.hidden ? placement::hidden
                       : nested     ? placement::nested
                                    : placement::body;
      child.in_field |= name == "field_region";
      if(name == "surface")
        {
          child.layer = "body";
        }
      if(name == "page_header" || name == "page_footer")
        {
          child.layer = "furniture";
        }
      else if(auto local = property(node, "layer"))
        {
          child.layer = local.attribute("value").as_string("body");
        }
      if(name != "doclang" && name != "group" && name != "surface"
         && !(name == "heading" && child.layer == "body"))
        {
          child.embedded = true;
          child.field_embedded |= name != "field_region";
        }
      return child;
    }

    // The element path is borrowed only for the callback. Each sibling list
    // has its own independent counters, including inside groups and cells.
    template <class Visitor>
    inline void walk(pugi::xml_node node, std::string& path, Visitor& visit, context scope = {})
    {
      if constexpr(std::is_invocable_v<Visitor&, pugi::xml_node, const std::string&, context>)
        {
          scope = scope.enter(node);
          if(!visit(node, path, scope))
            {
              return;
            }
        }
      else if(!visit(node, path))
        {
          return;
        }
      std::map<std::string_view, std::size_t> counts;
      auto parent = path.size();
      for(auto child : node.children())
        {
          if(child.type() != pugi::node_element)
            {
              continue;
            }
          append_path_step(path, child.name(), ++counts[child.name()]);
          walk(child, path, visit, scope);
          path.resize(parent);
        }
    }
    template <class Visitor> inline void walk(pugi::xml_node root, Visitor visit)
    {
      if(!root)
        {
          throw std::invalid_argument("expected a loaded DocLang document");
        }
      std::string path = "/doclang[1]";
      walk(root, path, visit);
    }
    inline std::string caption_text(pugi::xml_node node)
    {
      std::vector<std::string> labels;
      visit_head(node.first_child(), {}, [&](pugi::xml_node child) {
        if(std::string_view(child.name()) == "caption")
          {
            labels.push_back(read_block(child, false).text);
          }
      });
      return join_doclang_text(std::move(labels));
    }
    // Shared by the live outline, semantic index and compact section analysis.
    template <class Level>
    inline void pop_peers(std::vector<std::size_t>& stack, std::size_t value, Level level)
    {
      while(!stack.empty() && level(stack.back()) >= value)
        {
          stack.pop_back();
        }
    }
    class outline
    {
    public:

      /* accumulate document-order entries */
      void add(std::string_view tag, const std::string& path, std::string text,
               std::optional<std::size_t> level, std::size_t page,
               placement scope = placement::body, bool decoration = false);
      std::vector<heading_entry> finish();

    private:

      /* closest preceding heading at a shallower level */
      std::vector<std::size_t> parents;
      std::vector<heading_entry> entries;
    };
    inline void outline::add(std::string_view tag, const std::string& path, std::string text,
                             std::optional<std::size_t> level, std::size_t page, placement scope,
                             bool decoration)
    {
      bool caption = is_grid(tag) || is_picture_like_name(tag);
      if(caption && text.empty())
        {
          return;
        }
      // Captions and embedded headings are leaves under the current body
      // heading. Their source levels never pop or extend the body stack.
      const bool leaf = tag != "heading" || scope == placement::nested || decoration;
      auto value = level.value_or(1);
      if(!leaf)
        {
          pop_peers(parents, value, [&](auto i) { return entries[i].level; });
        }
      auto parent = parents.empty() ? std::string{} : entries[parents.back()].xpath;
      entries.push_back({ path, std::move(parent), std::move(text), target_uri(path),
                          std::string(tag), value, parents.size() + 1, page, level.has_value() });
      if(!leaf)
        {
          parents.push_back(entries.size() - 1);
        }
    }
    inline std::vector<heading_entry> outline::finish()
    {
      return std::move(entries);
    }
  }
  inline std::vector<heading_entry> headings(const dclg_document& doc, heading_options options = {})
  {
    auto selected = doc.version().value_or(default_doclang_version);
    if(!supported_version(selected))
      {
        throw std::invalid_argument("unsupported heading version");
      }
    navigation::outline outline;
    std::size_t page = 1;
    auto root = doc.root();
    auto metadata = root.child("head");
    navigation::walk(
        root, [&](pugi::xml_node node, const std::string& path, navigation::context state) {
          std::string_view tag = node.name();
          if(tag == "page_break" && node.parent() == root)
            {
              ++page;
              return false;
            }
          // Published 0.7–0.12 schemas allow extension metadata in head. A
          // direct title is a compatibility convention, never a required tag.
          if(metadata && node.parent() == metadata)
            {
              if(tag == "title")
                {
                  outline.add(tag, path, read_block(node, false).text, {}, page);
                }
              return false;
            }
          if(head_property(tag))
            {
              return false;
            }
          bool is_entry = tag == "heading"
                          || (options.with_fields && tag == "field_heading" && state.in_field);
          bool caption = (options.with_tables && tag == "table")
                         || (options.with_pictures && is_picture_like_name(tag));
          if((is_entry || caption) && (options.with_furniture || state.layer == "body"))
            {
              const auto scope = state.position;
              if(scope == navigation::placement::hidden
                 || (scope == navigation::placement::nested && !options.with_nested))
                {
                  return true;
                }
              std::optional<std::size_t> level;
              if(auto attr = node.attribute("level"); is_entry && attr)
                {
                  level = positive_number(attr.value(), "heading level");
                }
              auto text = caption ? navigation::caption_text(node) : read_block(node, false).text;
              outline.add(tag, path, std::move(text), level, page, scope, state.layer != "body");
            }
          return true;
        });
    return outline.finish();
  }
}
#endif

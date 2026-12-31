//-*-C++-*-
#ifndef DOCLANG_NATIVE_PROPERTIES_H_
#define DOCLANG_NATIVE_PROPERTIES_H_
#include <doclang/xml_ranges.h>
#include <doclang/version.h>
#include <libxml/chvalid.h>
#include <libxml/xmlstring.h>
#include <array>
#include <chrono>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>

namespace doclang::native
{
  struct head_values
  {
    std::size_t level = 1;
    std::optional<std::size_t> thread;
    std::string label = "undefined", layer = "body";
    std::optional<std::string> description, src;
    bool heading = false, has_level = false, has_label = false, has_layer = false;
  };
  inline head_values head_properties(pugi::xml_node node, const head_nodes& head)
  {
    head_values result;
    result.heading = is_heading(node);
    if(auto level = node.attribute("level"); result.heading && level)
      {
        result.has_level = true;
        result.level = positive_number(level.value(), "heading level");
      }
    if(head.label)
      {
        result.has_label = true;
        result.label = head.label.attribute("value").as_string("undefined");
      }
    if(head.layer)
      {
        result.has_layer = true;
        result.layer = head.layer.attribute("value").as_string("body");
      }
    if(head.thread)
      {
        result.thread = positive_number(head.thread.attribute("thread_id").value(), "thread ID");
      }
    if(head.description)
      {
        result.description = read_block(head.description, false).text;
      }
    if(std::string_view(head.body.name()) == "src" && head.body.attribute("uri"))
      {
        result.src = head.body.attribute("uri").value();
      }
    return result;
  }

  enum class edit_property : std::uint32_t
  {
    level = 1,
    description = 2,
    label = 3
  };
  struct property_edit
  {
    std::string xpath;
    edit_property key;
    std::optional<std::string> value;
  };
  struct property_change
  {
    std::string xpath;
    edit_property key;
    std::optional<std::string> before, after;
  };
  // Optional instrumentation for native tests and benchmarks. The public
  // bindings leave this unset. Timings are part of the same atomic edit.
  struct edit_stats
  {
    using clock = std::chrono::steady_clock;
    std::size_t traversals = 0, visited = 0;
    clock::duration resolve{}, assemble{};
  };
  struct edit_options
  {
    std::optional<std::size_t> expected_revision;
    bool keep_inverse = false, reserialize = false;
    edit_stats* stats = nullptr;
  };
  struct change_set
  {
    std::size_t revision_before = 0, revision_after = 0;
    std::uint64_t identity = 0;
    std::vector<property_change> changes;
    std::optional<std::string> original;
  };

  namespace editing_detail
  {
    using edit_value = std::optional<std::string>;
    inline std::string edit_context(std::size_t i, const std::string& path)
    {
      return "edit " + std::to_string(i) + " at " + path + ": ";
    }
    inline bool valid_xml_text(std::string_view text)
    {
      while(!text.empty())
        {
          int width = static_cast<int>(std::min<std::size_t>(4, text.size()));
          auto scalar = xmlGetUTF8Char(reinterpret_cast<const unsigned char*>(text.data()), &width);
          if(scalar < 0 || width <= 0 || !xmlIsChar(scalar) || (width == 2 && scalar < 128)
             || (width == 3 && scalar < 2048) || (width == 4 && scalar < 65536))
            {
              return false;
            }
          text.remove_prefix(static_cast<std::size_t>(width));
        }
      return true;
    }
    inline std::string attribute_text(std::string_view text)
    {
      std::string escaped;
      for(char c : text)
        {
          switch(c)
            {
            case '&':
              escaped += "&amp;";
              break;
            case '<':
              escaped += "&lt;";
              break;
            case '"':
              escaped += "&quot;";
              break;
            case '\'':
              escaped += "&apos;";
              break;
            case '\n':
              escaped += "&#10;";
              break;
            case '\r':
              escaped += "&#13;";
              break;
            case '\t':
              escaped += "&#9;";
              break;
            default:
              escaped += c;
            }
        }
      return escaped;
    }
    inline std::string description_text(const element_range& context, const std::string& text)
    {
      pugi::xml_document doc;
      auto holder = doc.append_child("description");
      append_reading(holder, text);
      auto body = holder.first_child();
      if(!body)
        {
          return {};
        }
      if(body.type() == pugi::node_element)
        {
          body.set_name(context.qualify("content").c_str());
        }
      return compact_xml(body);
    }
    struct patch
    {
      std::size_t begin, end;
      std::string value;
      std::size_t edit;
    };
    struct target
    {
      pugi::xml_node node;
      head_nodes head;
      std::map<edit_property, std::size_t> requests;
    };

    // A batch retains ranges only for selected hosts, their leading
    // properties and the insertion boundaries that the edits need.
    class edit_plan
    {
    public:

      /* one revision */
      edit_plan(std::string_view bytes, pugi::xml_node root, doclang_version version,
                std::span<const property_edit> edits, edit_stats* stats);
      std::string assemble() const;
      std::vector<property_change> changes() const;

    private:

      /* planning */
      void plan(const target& host, doclang_version version);
      void set_attribute(const element_range& tag, std::string_view key, const std::string& value,
                         std::size_t i);
      void set_body(const element_range& tag, std::string body, std::size_t i);
      void insert(std::size_t pos, std::string data, std::size_t i);
      const element_range& range(pugi::xml_node node) const;
      std::string context(std::size_t index) const;

    private:

      /* inputs and byte edits */
      std::string_view xml;
      std::span<const property_edit> edits;
      std::unordered_map<const void*, element_range> ranges;
      std::vector<patch> patches;
      std::map<std::size_t, property_change> updates;
    };
    inline const element_range& edit_plan::range(pugi::xml_node node) const
    {
      return ranges.at(node.internal_object());
    }
    inline std::string edit_plan::context(std::size_t index) const
    {
      return edit_context(index, edits[index].xpath);
    }
    inline void edit_plan::insert(std::size_t pos, std::string data, std::size_t i)
    {
      patches.push_back({ pos, pos, std::move(data), i });
    }
    inline void edit_plan::set_attribute(const element_range& tag, std::string_view key,
                                         const std::string& value, std::size_t i)
    {
      auto escaped = attribute_text(value);
      if(auto bounds = tag.attribute(xml, key))
        {
          patches.push_back({ bounds->begin, bounds->end, escaped, i });
        }
      else
        {
          insert(tag.begin + 1 + tag.name.size(), " " + std::string(key) + "=\"" + escaped + "\"",
                 i);
        }
    }
    inline void edit_plan::set_body(const element_range& tag, std::string body, std::size_t i)
    {
      if(tag.empty)
        {
          patches.push_back(
              { tag.close_begin, tag.end, ">" + body + "</" + std::string(tag.name) + ">", i });
        }
      else
        {
          patches.push_back({ tag.open_end, tag.close_begin, std::move(body), i });
        }
    }
    inline edit_plan::edit_plan(std::string_view bytes, pugi::xml_node root,
                                doclang_version version, std::span<const property_edit> input,
                                edit_stats* stats)
        : xml(bytes), edits(input)
    {
      if(!root)
        {
          throw std::invalid_argument("property edits require a loaded document");
        }
      if(!supported_version(version))
        {
          throw std::invalid_argument("unsupported property edit version " + version.to_string());
        }
      const auto started = stats ? edit_stats::clock::now() : edit_stats::clock::time_point{};
      std::unordered_map<std::string, target> requested;
      std::vector<const std::string*> order;
      for(std::size_t i = 0; i < edits.size(); ++i)
        {
          const auto& edit = edits[i];
          try
            {
              if(edit.key != edit_property::level && edit.key != edit_property::description
                 && edit.key != edit_property::label)
                {
                  throw std::invalid_argument("unknown edit property");
                }
              if(edit.value && !valid_xml_text(*edit.value))
                {
                  throw std::invalid_argument("invalid XML character in value");
                }
              auto path = canonical_path(edit.xpath);
              auto [entry, created] = requested.try_emplace(std::move(path));
              if(created)
                {
                  order.push_back(&entry->first);
                }
              if(!entry->second.requests.emplace(edit.key, i).second)
                {
                  throw std::invalid_argument("duplicate property write");
                }
            }
          catch(const std::invalid_argument& e)
            {
              throw std::invalid_argument(context(i) + e.what());
            }
        }
      xml_ranges scanner(xml);
      scanner.walk(
          root,
          [&](pugi::xml_node n, const std::string& path, const element_range&) {
            if(stats)
              {
                ++stats->visited;
                stats->traversals += n == root;
              }
            auto it = requested.find(path);
            if(it == requested.end())
              {
                return;
              }
            auto& host = it->second;
            host.node = n;
            host.head = parse_head(n.first_child());
            for(auto child :
                { n, host.head.label, host.head.description, host.head.before_description })
              {
                if(child)
                  {
                    ranges.try_emplace(child.internal_object());
                  }
              }
          },
          [&](pugi::xml_node n, const std::string&, const element_range& token) {
            if(auto it = ranges.find(n.internal_object()); it != ranges.end())
              {
                it->second = token;
              }
          });
      if(stats)
        {
          stats->resolve = edit_stats::clock::now() - started;
        }
      for(auto* key_path : order)
        {
          const auto& path = *key_path;
          auto& host = requested.at(path);
          auto i = host.requests.begin()->second;
          if(!host.node)
            {
              throw std::out_of_range(context(i) + "DocLang path not found: " + path);
            }
          plan(host, version);
          for(auto [key, index] : host.requests)
            {
              if(auto it = updates.find(index); it != updates.end())
                {
                  it->second.xpath = path;
                }
            }
        }
      std::stable_sort(patches.begin(), patches.end(), [](const auto& a, const auto& b) {
        return std::tie(a.begin, a.end) < std::tie(b.begin, b.end);
      });
    }
    inline void edit_plan::plan(const target& host, doclang_version version)
    {
      auto node = host.node;
      auto& tag = range(node);
      const auto& h = host.head;
      auto first = host.requests.begin()->second;
      if(h.ambiguous)
        {
          throw std::invalid_argument(context(first) + "ambiguous element head");
        }
      std::string prefix, suffix;
      for(auto [key, i] : host.requests)
        {
          auto after = edits[i].value;
          edit_value before;
          if(key == edit_property::level)
            {
              if(!is_heading(node))
                {
                  throw std::invalid_argument(context(i)
                                              + "expected a heading or scoped field_heading");
                }
              try
                {
                  auto value = positive_number(after.value_or(""), "heading level");
                  after = std::to_string(value);
                  if(auto attr = node.attribute("level"))
                    {
                      before = attr.value();
                    }
                  if(before)
                    {
                      try
                        {
                          if(positive_number(*before, "heading level") == value)
                            {
                              continue;
                            }
                        }
                      catch(const std::invalid_argument&)
                        {
                          // Replacing a malformed existing level repairs the attribute.
                        }
                    }
                  set_attribute(tag, "level", *after, i);
                }
              catch(const std::invalid_argument& e)
                {
                  throw std::invalid_argument(context(i) + e.what());
                }
            }
          else
            {
              bool description = key == edit_property::description;
              if(!has_element_head(node.name(), version))
                {
                  throw std::invalid_argument(context(i) + "this element does not support a "
                                              + (description ? "description" : "label"));
                }
              auto current = description ? h.description : h.label;
              if(current)
                {
                  before = description
                               ? read_block(current, false).text
                               : std::string(current.attribute("value").as_string("undefined"));
                }
              if(before == after)
                {
                  continue;
                }
              if(current)
                {
                  const auto& item = range(current);
                  if(!after)
                    {
                      patches.push_back({ item.begin, item.end, {}, i });
                    }
                  else if(description)
                    {
                      set_body(item, description_text(item, *after), i);
                    }
                  else
                    {
                      set_attribute(item, "value", *after, i);
                    }
                }
              else if(description)
                {
                  auto name = tag.qualify("description");
                  suffix = "<" + name + ">" + description_text(tag, *after) + "</" + name + ">";
                }
              else
                {
                  prefix
                      = "<" + tag.qualify("label") + " value=\"" + attribute_text(*after) + "\"/>";
                }
            }
          updates.emplace(i, property_change{ {}, key, std::move(before), std::move(after) });
        }
      if(prefix.empty() && suffix.empty())
        {
          return;
        }
      if(tag.empty)
        {
          set_body(tag, prefix + suffix, first);
        }
      else
        {
          if(!prefix.empty())
            {
              insert(tag.open_end, std::move(prefix), host.requests.at(edit_property::label));
            }
          if(!suffix.empty())
            {
              insert(h.before_description ? range(h.before_description).end : tag.open_end,
                     std::move(suffix), host.requests.at(edit_property::description));
            }
        }
    }
    inline std::string edit_plan::assemble() const
    {
      std::string result;
      result.reserve(xml.size());
      std::size_t pos = 0;
      for(auto& patch : patches)
        {
          if(patch.begin < pos || patch.end < patch.begin || patch.end > xml.size())
            {
              throw std::invalid_argument(context(patch.edit) + "overlapping XML edits");
            }
          result.append(xml.substr(pos, patch.begin - pos));
          result += patch.value;
          pos = patch.end;
          if(result.size() > max_xml_bytes)
            {
              throw std::invalid_argument(context(patch.edit) + "document byte limit exceeded");
            }
        }
      result.append(xml.substr(pos));
      return result;
    }
    inline std::vector<property_change> edit_plan::changes() const
    {
      std::vector<property_change> result;
      result.reserve(updates.size());
      for(const auto& [i, value] : updates)
        {
          result.push_back(value);
        }
      return result;
    }
  }
}
#endif

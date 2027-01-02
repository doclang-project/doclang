#ifndef DOCLANG_NATIVE_VALIDATION_RULES_H_
#define DOCLANG_NATIVE_VALIDATION_RULES_H_

#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <pugixml.hpp>

#include <doclang/reading.h>
#include <doclang/version.h>
#include <doclang/content.h>

namespace doclang::native
{
  struct validation_issue
  {
    std::string assertion;
    std::string location;
    std::string message;
  };

  namespace validation_detail
  {
    constexpr std::string_view doclang_namespace = "https://www.doclang.ai/ns/v0";

    inline std::string_view local_name(pugi::xml_node node)
    {
      const std::string_view name(node.name());
      const auto colon = name.find(':');
      return colon == std::string_view::npos ? name : name.substr(colon + 1);
    }

    inline std::string namespace_uri(pugi::xml_node node)
    {
      const std::string_view name(node.name());
      const auto colon = name.find(':');
      const std::string attribute = colon == std::string_view::npos
                                        ? "xmlns"
                                        : "xmlns:" + std::string(name.substr(0, colon));
      for(pugi::xml_node ancestor = node; ancestor; ancestor = ancestor.parent())
        {
          if(const auto declaration = ancestor.attribute(attribute.c_str()))
            {
              return declaration.value();
            }
        }
      return "";
    }

    // Resolve declarations on entry. Each prefix is restored when its scope closes.
    // Extension payloads have their own namespace and content rules.
    template <typename Visit> inline void expanded_names(pugi::xml_node root, Visit visit)
    {
      using sv = std::string_view;
      std::map<sv, std::vector<sv>> bindings;
      auto walk = [&](auto&& self, pugi::xml_node node) -> void {
        std::vector<sv> declared;
        for(auto attr : node.attributes())
          {
            sv name = attr.name();
            if(name == "xmlns" || name.starts_with("xmlns:"))
              {
                sv key = name == "xmlns" ? sv{} : name.substr(6);
                declared.push_back(key);
                bindings[key].push_back(attr.value());
              }
          }
        sv tag = node.name();
        const auto colon = tag.find(':');
        auto it = bindings.find(colon == tag.npos ? sv{} : tag.substr(0, colon));
        sv uri = it == bindings.end() || it->second.empty() ? sv{} : it->second.back();
        if(visit(node, uri) && local_name(node) != "custom")
          {
            for(auto child : node.children())
              {
                if(child.type() == pugi::node_element)
                  {
                    self(self, child);
                  }
              }
          }
        for(auto key : declared)
          {
            bindings[key].pop_back();
          }
      };
      walk(walk, root);
    }

    struct rule_counts
    {
      std::size_t elements = 0, siblings = 0, diagnostic_steps = 0;
    };
    struct rule_position
    {
      std::string_view uri;
      std::size_t ordinal = 1;
      bool region = false, field = false, after_boundary = false;
    };
    class rule_index
    {
    public:

      /* reading */
      rule_index(pugi::xml_node root, bool allow_empty, rule_counts* counts);
      const rule_position& at(pugi::xml_node n) const;
      std::string path(pugi::xml_node node) const;

    private:

      std::map<const void*, rule_position> positions;
      rule_counts* stats;
    };
    inline rule_index::rule_index(pugi::xml_node root, bool allow_empty, rule_counts* counts)
        : stats(counts)
    {
      expanded_names(root, [&](auto node, auto uri) {
        if(stats)
          {
            ++stats->elements;
          }
        positions[node.internal_object()].uri = uri;
        return true;
      });
      auto visit = [&](auto&& self, pugi::xml_node node) -> void {
        auto& parent = at(node);
        auto tag = local_name(node);
        if(tag == "custom")
          {
            return;
          }
        bool recognized = parent.uri == doclang_namespace || (allow_empty && parent.uri.empty());
        std::map<std::pair<std::string_view, std::string_view>, std::size_t> ordinals;
        bool boundary = false;
        for(auto child : node.children())
          {
            if(child.type() != pugi::node_element)
              {
                continue;
              }
            if(stats)
              {
                ++stats->siblings;
              }
            auto& pos = positions.at(child.internal_object());
            auto name = local_name(child);
            pos.ordinal = ++ordinals[{ name, pos.uri }];
            pos.region = parent.region || (recognized && tag == "field_region");
            pos.field = parent.field || (recognized && tag == "field_item");
            pos.after_boundary = boundary;
            if(virtual_boundary(tag, name)
               && (pos.uri == doclang_namespace || (allow_empty && pos.uri.empty())))
              {
                boundary = true;
              }
            self(self, child);
          }
      };
      visit(visit, root);
    }
    inline const rule_position& rule_index::at(pugi::xml_node node) const
    {
      return positions.at(node.internal_object());
    }
    inline std::string rule_index::path(pugi::xml_node node) const
    {
      std::vector<pugi::xml_node> stack;
      for(; node && node.type() == pugi::node_element; node = node.parent())
        {
          stack.push_back(node);
        }
      std::string path;
      for(auto i = stack.rbegin(); i != stack.rend(); ++i)
        {
          if(stats)
            {
              ++stats->diagnostic_steps;
            }
          append_path_step(path, local_name(*i), at(*i).ordinal);
        }
      return path;
    }
    // A single-node reader can omit the index. A document pass always supplies it.
    struct namespaces
    {
      namespaces(bool allow, const rule_index* index = nullptr);
      bool accepts(pugi::xml_node node) const;
      bool allow;
      const rule_index* index;
    };
    inline namespaces::namespaces(bool allow, const rule_index* index) : allow(allow), index(index)
    {
    }
    inline bool namespaces::accepts(pugi::xml_node node) const
    {
      if(node.type() != pugi::node_element)
        {
          return false;
        }
      auto matches = [&](auto uri) { return uri == doclang_namespace || (allow && uri.empty()); };
      return index ? matches(index->at(node).uri) : matches(namespace_uri(node));
    }

    inline bool named(pugi::xml_node node, std::string_view name, namespaces accept_empty_namespace)
    {
      if(node.type() != pugi::node_element or local_name(node) != name)
        {
          return false;
        }
      return accept_empty_namespace.accepts(node);
    }

    inline bool is_head(pugi::xml_node node, namespaces accept_empty_namespace)
    {
      return head_property(local_name(node))
             && named(node, local_name(node), accept_empty_namespace);
    }

    inline bool is_cell(pugi::xml_node node, namespaces accept_empty_namespace)
    {
      return node.type() == pugi::node_element and accept_empty_namespace.accepts(node)
             and is_table_cell_marker(local_name(node));
    }

    inline pugi::xml_node first_child(pugi::xml_node parent, std::string_view name,
                                      namespaces accept_empty_namespace)
    {
      for(pugi::xml_node child : parent.children())
        {
          if(named(child, name, accept_empty_namespace))
            {
              return child;
            }
        }
      return {};
    }

    struct issue_list
    {
      const rule_index& index;
      std::vector<validation_issue> items;
    };
    inline void add(issue_list& issues, std::string_view assertion, pugi::xml_node node,
                    std::string_view message)
    {
      issues.items.push_back(
          { std::string(assertion), issues.index.path(node), std::string(message) });
    }

    inline std::vector<pugi::xml_node> descendants(pugi::xml_node root)
    {
      std::vector<pugi::xml_node> result;
      if(root.type() != pugi::node_element)
        {
          return result;
        }
      result.push_back(root);
      for(std::size_t i = 0; i < result.size(); ++i)
        {
          if(local_name(result[i]) == "custom")
            {
              continue;
            }
          for(pugi::xml_node child : result[i].children())
            {
              if(child.type() == pugi::node_element)
                {
                  result.push_back(child);
                }
            }
        }
      return result;
    }

    inline pugi::xml_node first_body_element(pugi::xml_node parent,
                                             namespaces accept_empty_namespace)
    {
      for(pugi::xml_node child : parent.children())
        {
          if(child.type() == pugi::node_element and not is_head(child, accept_empty_namespace))
            {
              return child;
            }
        }
      return {};
    }

    inline bool text_before_header(pugi::xml_node first, pugi::xml_node stop,
                                   namespaces accept_empty_namespace)
    {
      bool text_seen = false;
      for(pugi::xml_node node = first; node and node != stop; node = node.next_sibling())
        {
          if((node.type() == pugi::node_pcdata or node.type() == pugi::node_cdata)
             and not is_xml_whitespace(node.value()))
            {
              text_seen = true;
            }
          if(text_seen && is_head(node, accept_empty_namespace))
            {
              return true;
            }
        }
      return false;
    }

    inline double number(const char* value)
    {
      if(value == nullptr or *value == '\0')
        {
          return std::numeric_limits<double>::quiet_NaN();
        }
      char* end = nullptr;
      const double parsed = std::strtod(value, &end);
      while(*end == ' ' or *end == '\n' or *end == '\r' or *end == '\t')
        {
          ++end;
        }
      return end != value and * end == '\0' ? parsed : std::numeric_limits<double>::quiet_NaN();
    }

#ifdef DOCLANG_TEST_RESOLUTION_LOOKUPS
    inline thread_local std::size_t resolution_lookups = 0;
#endif
    struct default_resolution
    {
      static default_resolution read(pugi::xml_node root, namespaces accept_empty_namespace = true);
      static default_resolution from_head(pugi::xml_node head, namespaces accept_empty_namespace);
      double axis(bool x_axis) const;
      double of(pugi::xml_node location, bool x_axis) const;

      double width = 512.0, height = 512.0;
    };

    inline default_resolution default_resolution::read(pugi::xml_node root,
                                                       namespaces accept_empty_namespace)
    {
      return from_head(first_child(root, "head", accept_empty_namespace), accept_empty_namespace);
    }

    inline default_resolution default_resolution::from_head(pugi::xml_node head,
                                                            namespaces accept_empty_namespace)
    {
#ifdef DOCLANG_TEST_RESOLUTION_LOOKUPS
      ++resolution_lookups;
#endif
      const auto resolution = first_child(head, "default_resolution", accept_empty_namespace);
      const auto value = [&](const char* name) {
        const auto attribute = resolution.attribute(name);
        return attribute ? number(attribute.value()) : 512.0;
      };
      return { value("width"), value("height") };
    }

    inline double default_resolution::axis(bool x_axis) const
    {
      return x_axis ? width : height;
    }

    inline double default_resolution::of(pugi::xml_node location, bool x_axis) const
    {
      const auto attribute = location.attribute("resolution");
      return attribute ? number(attribute.value()) : axis(x_axis);
    }

    inline std::size_t own_key_count(pugi::xml_node field_item, namespaces accept_empty_namespace)
    {
      std::size_t count = 0;
      std::vector<pugi::xml_node> pending{ field_item };
      while(not pending.empty())
        {
          const pugi::xml_node parent = pending.back();
          pending.pop_back();
          for(pugi::xml_node child : parent.children())
            {
              if(child.type() != pugi::node_element
                 or named(child, "field_item", accept_empty_namespace)
                 or named(child, "custom", accept_empty_namespace))
                {
                  continue;
                }
              if(named(child, "key", accept_empty_namespace))
                {
                  ++count;
                }
              pending.push_back(child);
            }
        }
      return count;
    }

    // Compare the value of xs:positiveInteger independently of its spelling
    // or the size of an integer in the host language.
    inline std::string thread_key(pugi::xml_node node, doclang_version version)
    {
      std::string id = node.attribute("thread_id").value();
      if(version.minor >= 12)
        {
          id = strip_content(std::move(id));
          auto first = id.find_first_not_of('0', id.starts_with('+') ? 1 : 0);
          if(first != id.npos)
            {
              id.erase(0, first);
            }
        }
      return id;
    }

    inline std::string thread_host(pugi::xml_node thread, namespaces accept_empty_namespace,
                                   doclang_version version)
    {
      const auto host = local_name(thread.parent());
      if(host == "list" || host == "table" || host == "index"
         || (version.minor >= 12 && (host == "tabular" || host == "track")))
        {
          if(accept_empty_namespace.index->at(thread).after_boundary)
            {
              return host == "list" ? "list-item" : host == "track" ? "turn" : "table-cell";
            }
        }
      return std::string(host);
    }

    inline bool conflicting_links(pugi::xml_node node, namespaces accept_empty_namespace,
                                  doclang_version version)
    {
      bool href = false, xref = false;
      for(auto child : node.children())
        {
          if(child.type() != pugi::node_element)
            {
              continue;
            }
          if(version.minor >= 12 && virtual_boundary(local_name(node), local_name(child)))
            {
              href = xref = false;
            }
          else if(named(child, "href", accept_empty_namespace))
            {
              href = true;
            }
          else if(named(child, "xref", accept_empty_namespace))
            {
              xref = true;
            }
          if(href && xref)
            {
              return true;
            }
        }
      return false;
    }

    // Before the first delimiter and after a row boundary, no item or
    // cell owns raw text. The container head is allowed only at the start.
    inline bool orphan_content(pugi::xml_node host, namespaces accept_empty_namespace)
    {
      bool in_head = local_name(host) != "tabular";
      const bool list = local_name(host) == "list";
      bool active = false;
      for(auto n : host.children())
        {
          if(trivia(n) || (in_head && is_head(n, accept_empty_namespace)))
            {
              continue;
            }
          in_head = false;
          if(list ? named(n, "ldiv", accept_empty_namespace) : is_cell(n, accept_empty_namespace))
            {
              active = true;
            }
          else if(!active)
            {
              return true;
            }
          else if(!list && named(n, "nl", accept_empty_namespace))
            {
              active = false;
            }
        }
      return false;
    }

    inline pugi::xml_node previous_element(pugi::xml_node node)
    {
      for(node = node.previous_sibling(); node; node = node.previous_sibling())
        {
          if(node.type() == pugi::node_element)
            {
              return node;
            }
        }
      return {};
    }

    inline pugi::xml_node next_element(pugi::xml_node node)
    {
      for(node = node.next_sibling(); node; node = node.next_sibling())
        {
          if(node.type() == pugi::node_element)
            {
              return node;
            }
        }
      return {};
    }

    inline double timestamp_ms(pugi::xml_node seconds, namespaces accept_empty_namespace)
    {
      if(not seconds)
        {
          return std::numeric_limits<double>::quiet_NaN();
        }
      double hours = 0;
      double minutes = 0;
      double msecs = 0;
      auto before = previous_element(seconds);
      if(named(before, "minutes", accept_empty_namespace))
        {
          minutes = number(before.attribute("value").value());
          before = previous_element(before);
        }
      if(named(before, "hours", accept_empty_namespace))
        {
          hours = number(before.attribute("value").value());
        }
      const auto after = next_element(seconds);
      if(named(after, "msecs", accept_empty_namespace))
        {
          msecs = number(after.attribute("value").value());
        }
      return 3600000 * hours + 60000 * minutes + 1000 * number(seconds.attribute("value").value())
             + msecs;
    }

    // Page y increases downwards. Every turn, including the closing ones, must be positive.
    inline bool clockwise_quad(const std::array<double, 8>& coords)
    {
      for(std::size_t a = 0; a < coords.size(); a += 2)
        {
          const auto b = (a + 2) % coords.size();
          const auto c = (b + 2) % coords.size();
          const double turn = (coords[b] - coords[a]) * (coords[c + 1] - coords[b + 1])
                              - (coords[b + 1] - coords[a + 1]) * (coords[c] - coords[b]);
          if(not(turn > 0))
            {
              return false;
            }
        }
      return true;
    }

    inline void validate_location_block(pugi::xml_node first, const default_resolution& defaults,
                                        doclang_version version, namespaces accept_empty_namespace,
                                        issue_list& issues)
    {
      std::array<double, 8> coords{};
      std::size_t count = 0;
      for(auto node = first; named(node, "location", accept_empty_namespace);
          node = next_element(node))
        {
          if(count < coords.size())
            {
              const auto value = number(node.attribute("value").value());
              const auto limit = defaults.of(node, count % 2 == 0);
              if(version.minor < 12 && !(value >= 0 && value < limit))
                {
                  add(issues, "location-value-range", node,
                      "Coordinate " + std::string(node.attribute("value").value()) + " outside [0, "
                          + std::to_string(limit) + ").");
                }
              if(!(limit > 0))
                {
                  add(issues, "location-resolution", node,
                      "Effective resolution must be positive.");
                }
              coords[count] = value / limit;
            }
          ++count;
        }
      if(count == 4)
        {
          if(not(coords[0] <= coords[2] and coords[1] <= coords[3]))
            {
              add(issues, "location-block-order", first,
                  "A bounding box must have ordered normalized x and y coordinates.");
            }
          return;
        }
      if(count != 8 || version.minor < 12)
        {
          add(issues, "location-block-size", first,
              version.minor < 12 ? "A location block must contain four coordinates."
                                 : "A location block must contain four or eight coordinates.");
          return;
        }

      if(!clockwise_quad(coords))
        {
          add(issues, "location-block-convexity", first,
              "Location corners must form a strictly convex clockwise quadrilateral.");
        }
    }

    // These are the patterns implemented by the native rule visitors. Check
    // the selected resource, so a new pattern cannot silently appear covered.
    inline bool supported_rules(std::string_view rules, doclang_version version)
    {
      static const std::set<std::string_view> known = { "document-head",
                                                        "list-structure",
                                                        "table-structure",
                                                        "table-rectangular-grid",
                                                        "element-head-placement",
                                                        "xref-href-mutual-exclusivity",
                                                        "xref-thread-defined",
                                                        "location-block",
                                                        "location-value-range",
                                                        "location-block-order",
                                                        "thread-host-type-consistency",
                                                        "list-virtual-text-element-head",
                                                        "table-virtual-text-element-head",
                                                        "field-structure-placement",
                                                        "picture-body",
                                                        "track-structure",
                                                        "track-cue-block",
                                                        "track-cue-block-timestamp-order",
                                                        "track-cue-block-sequence",
                                                        "track-chapter-strictly-increasing",
                                                        "track-audio-requires-end",
                                                        "track-virtual-text-element-head" };
      constexpr std::string_view pattern = "<sch:pattern id=\"";
      std::size_t count = 0;
      while(true)
        {
          auto pos = rules.find(pattern);
          if(pos == rules.npos)
            {
              break;
            }
          rules.remove_prefix(pos + pattern.size());
          if(!known.contains(rules.substr(0, rules.find('"'))))
            {
              return false;
            }
          ++count;
        }
      return count
             == (version.minor == 7    ? 13
                 : version.minor <= 10 ? 19
                 : version.minor == 11 ? 18
                                       : 18);
    }
    inline void validate_track(pugi::xml_node track, namespaces accept_empty_namespace,
                               doclang_version version, issue_list& issues)
    {
      const auto first_body = first_body_element(track, accept_empty_namespace);
      if(first_body and not named(first_body, "cover", accept_empty_namespace)
         and not named(first_body, "bdiv", accept_empty_namespace))
        {
          add(issues, "track-structure", track,
              "Track must begin with a cue block, optionally preceded by a cover.");
        }

      pugi::xml_node first_bdiv;
      for(const auto child : track.children())
        {
          if(named(child, "bdiv", accept_empty_namespace))
            {
              first_bdiv = child;
              break;
            }
        }
      if(version.minor >= 12 && !first_bdiv && named(first_body, "cover", accept_empty_namespace))
        {
          add(issues, "track-structure", track, "A track cover must precede a cue block.");
        }
      for(auto child = track.first_child(); child && child != first_bdiv;
          child = child.next_sibling())
        {
          if(character_data(child) && !is_xml_whitespace(child.value()))
            {
              add(issues, "track-structure", track,
                  "Track must not contain text before its first cue block.");
              break;
            }
        }
      double previous = -1, chapter_time = -1;
      for(auto bdiv = first_bdiv; bdiv;)
        {
          pugi::xml_node next_bdiv;
          std::vector<pugi::xml_node> seconds;
          bool audio = false, chapter = false;
          bool text_seen = false, misplaced = false, seen_element = false;
          for(auto child = bdiv.next_sibling(); child; child = child.next_sibling())
            {
              if(named(child, "bdiv", accept_empty_namespace))
                {
                  next_bdiv = child;
                  break;
                }
              if(child.type() == pugi::node_element)
                {
                  const auto name = local_name(child);
                  if(text_seen
                     && (version.minor >= 12
                             ? cue_prefix(name)
                             : !seen_element
                                   && (name == "hours" || name == "minutes" || name == "seconds")))
                    {
                      misplaced = true;
                    }
                  seen_element = true;
                  if(named(child, "seconds", accept_empty_namespace))
                    {
                      seconds.push_back(child);
                    }
                  audio = audio or named(child, "audio", accept_empty_namespace);
                  chapter = chapter || named(child, "chapter", accept_empty_namespace);
                }
              else if(character_data(child) && !is_xml_whitespace(child.value()))
                {
                  text_seen = true;
                }
            }
          if(misplaced)
            {
              add(issues, "track-cue-block", bdiv,
                  "Transcript text must follow the cue timestamps, chapter, frame and audio.");
            }
          if(seconds.size() == 2
             and not(timestamp_ms(seconds[1], accept_empty_namespace)
                     >= timestamp_ms(seconds[0], accept_empty_namespace)))
            {
              add(issues, "track-cue-block-timestamp-order", bdiv,
                  "A track cue block end time must not be earlier than its start time.");
            }
          if(audio and seconds.size() == 1)
            {
              add(issues, "track-audio-requires-end", bdiv,
                  "A timed track cue block with audio must have an end time.");
            }
          if(version.minor <= 10 && !seconds.empty())
            {
              auto start = timestamp_ms(seconds.front(), accept_empty_namespace);
              if(start < previous)
                {
                  add(issues, "track-cue-block-sequence", bdiv,
                      "Cue start precedes the previous start at " + std::to_string(previous)
                          + " ms.");
                }
              if(chapter)
                {
                  if(start <= chapter_time)
                    {
                      add(issues, "track-chapter-strictly-increasing", bdiv,
                          "Chapter times must strictly increase.");
                    }
                  chapter_time = start;
                }
              previous = start;
            }
          bdiv = next_bdiv;
        }
    }
  }

  // Match the expanded name, then use local names internally so unqualified
  // DocLang paths select the same nodes for a prefixed input. Leave custom
  // payloads and the original byte buffer alone.
  inline bool normalize_namespace(pugi::xml_document& doc, std::string& error)
  {
    auto root = doc.document_element();
    auto base = validation_detail::namespace_uri(root);
    if(!base.empty() && base != validation_detail::doclang_namespace)
      {
        error = "conflicting DocLang namespace: " + base;
        return false;
      }
    std::vector<pugi::xml_node> prefixed;
    bool valid = true;
    validation_detail::expanded_names(root, [&](auto node, std::string_view uri) {
      if(!valid)
        {
          return false;
        }
      const auto name = std::string_view(node.name());
      if((uri.empty() && (!base.empty() || name.find(':') != name.npos))
         || (!uri.empty() && uri != validation_detail::doclang_namespace))
        {
          error = "conflicting DocLang namespace at " + std::string(name) + ": " + std::string(uri);
          valid = false;
          return false;
        }
      if(name.find(':') != name.npos)
        {
          prefixed.push_back(node);
        }
      return true;
    });
    if(!valid)
      {
        return false;
      }
    for(auto node : prefixed)
      {
        auto name = std::string(validation_detail::local_name(node));
        if(!node.set_name(name.c_str()))
          {
            throw std::bad_alloc();
          }
        if(node.attribute("xmlns"))
          {
            node.attribute("xmlns") = validation_detail::doclang_namespace.data();
          }
      }
    if(!prefixed.empty() && !root.attribute("xmlns"))
      {
        root.append_attribute("xmlns") = validation_detail::doclang_namespace.data();
      }
    return true;
  }

  inline std::vector<validation_issue>
  validate_schematron(const pugi::xml_document& document, bool allow_empty_namespace = false,
                      doclang_version version = default_doclang_version,
                      validation_detail::rule_counts* counts = nullptr)
  {
    namespace detail = validation_detail;
    const auto root = document.document_element();
    if(!root)
      {
        return {};
      }
    const bool allow_empty = allow_empty_namespace && detail::namespace_uri(root).empty();
    detail::rule_index index(root, allow_empty, counts);
    detail::issue_list issues{ index, {} };
    const detail::namespaces accept_empty_namespace(allow_empty, &index);
    const auto nodes = detail::descendants(root);

    const auto head = detail::first_child(root, "head", accept_empty_namespace);
    if(version.minor >= 12)
      {
        for(auto child : head.children())
          {
            const auto name = detail::local_name(child);
            if((character_data(child) && !is_xml_whitespace(child.value()))
               || (child.type() == pugi::node_element && name != "default_resolution"
                   && name != "summary" && element_tag_from_string(name)))
              {
                detail::add(issues, "document-head", head,
                            "The document head can contain metadata only.");
                break;
              }
          }
      }

    // list-structure, track-structure, and table-structure
    for(const auto node : nodes)
      {
        if(detail::named(node, "list", accept_empty_namespace))
          {
            const auto first = detail::first_body_element(node, accept_empty_namespace);
            if((first && !detail::named(first, "ldiv", accept_empty_namespace))
               || (version.minor >= 12 && detail::orphan_content(node, accept_empty_namespace)))
              {
                detail::add(issues, "list-structure", node,
                            "List must have ldiv as first element after optional element head.");
              }
          }
        if(version.minor >= 8 && detail::named(node, "track", accept_empty_namespace))
          {
            detail::validate_track(node, accept_empty_namespace, version, issues);
          }
      }
    for(const auto node : nodes)
      {
        if(!detail::named(node, "table", accept_empty_namespace)
           && !detail::named(node, "index", accept_empty_namespace)
           && !(version.minor >= 12 && detail::named(node, "tabular", accept_empty_namespace)))
          {
            continue;
          }
        const auto first = detail::first_body_element(node, accept_empty_namespace);
        if((first && !detail::is_cell(first, accept_empty_namespace))
           || (version.minor >= 12 && detail::orphan_content(node, accept_empty_namespace)))
          {
            detail::add(issues, "table-structure", node,
                        "Grid content must follow a cell token in its own row.");
          }

        // A last row without a trailing nl still contributes its width.
        std::size_t first_row = 0;
        std::size_t cells = 0;
        bool seen_first_nl = false;
        bool mismatch = false;
        for(const auto child : node.children())
          {
            if(detail::is_cell(child, accept_empty_namespace))
              {
                ++cells;
              }
            if(detail::named(child, "nl", accept_empty_namespace))
              {
                if(not seen_first_nl)
                  {
                    first_row = cells;
                    seen_first_nl = true;
                  }
                else if(cells != first_row)
                  {
                    mismatch = true;
                  }
                cells = 0;
              }
          }
        if(mismatch || (version.minor >= 12 && seen_first_nl && cells && cells != first_row))
          {
            detail::add(issues, "table-rectangular-grid", node,
                        "Each grid row must contain " + std::to_string(first_row) + " cells.");
          }
      }

    // element-head-placement
    for(const auto node : nodes)
      {
        if(!accept_empty_namespace.accepts(node))
          {
            continue;
          }
        if(!has_element_head(detail::local_name(node), version))
          {
            continue;
          }
        // Text is misplaced when a head element follows it among its siblings. Containers only
        // check their own head, which ends at their first body element: heads after it belong to
        // their items, cells or cue blocks, which the virtual text rules check.
        const bool container = detail::named(node, "list", accept_empty_namespace)
                               or detail::named(node, "table", accept_empty_namespace)
                               or detail::named(node, "index", accept_empty_namespace)
                               or detail::named(node, "track", accept_empty_namespace);
        pugi::xml_node last_head;
        for(const auto child : node.children())
          {
            if(detail::is_head(child, accept_empty_namespace))
              {
                last_head = child;
              }
            else if(container and child.type() == pugi::node_element)
              {
                break;
              }
          }
        if(not last_head)
          {
            continue;
          }
        for(auto child = node.first_child(); child != last_head; child = child.next_sibling())
          {
            if((child.type() == pugi::node_pcdata or child.type() == pugi::node_cdata)
               and not is_xml_whitespace(child.value()))
              {
                detail::add(issues, "element-head-placement", node,
                            "Property elements in the element head must appear before any "
                            "non-whitespace text content.");
                break;
              }
          }
      }

    // xref-href-mutual-exclusivity and xref-thread-defined
    std::set<std::string> thread_ids;
    for(const auto node : nodes)
      {
        if(detail::named(node, "thread", accept_empty_namespace))
          {
            if(node.attribute("thread_id"))
              {
                thread_ids.insert(detail::thread_key(node, version));
              }
          }
        if(detail::conflicting_links(node, accept_empty_namespace, version))
          {
            detail::add(issues, "xref-href-mutual-exclusivity", node,
                        "Element head must not contain both xref and href elements; they are "
                        "mutually exclusive.");
          }
      }
    for(const auto node : nodes)
      {
        if(detail::named(node, "xref", accept_empty_namespace))
          {
            const auto id = node.attribute("thread_id");
            if(!id || !thread_ids.contains(detail::thread_key(node, version)))
              {
                detail::add(issues, "xref-thread-defined", node,
                            "Element xref references undefined thread_id '"
                                + std::string(id.value()) + "'.");
              }
          }
      }

    // Each run of consecutive location elements has its own coordinate axes.
    const auto defaults = detail::default_resolution::from_head(head, accept_empty_namespace);
    for(const auto node : nodes)
      {
        if(detail::named(node, "location", accept_empty_namespace)
           and not detail::named(detail::previous_element(node), "location",
                                 accept_empty_namespace))
          {
            detail::validate_location_block(node, defaults, version, accept_empty_namespace,
                                            issues);
          }
      }

    // thread-host-type-consistency
    std::map<std::string, std::set<std::string>> hosts;
    for(const auto node : nodes)
      {
        if(detail::named(node, "thread", accept_empty_namespace))
          {
            hosts[detail::thread_key(node, version)].insert(
                detail::thread_host(node, accept_empty_namespace, version));
          }
      }
    for(const auto& [id, types] : hosts)
      {
        if(types.size() > 1)
          {
            detail::add(issues, "thread-host-type-consistency", root,
                        "Thread " + id + " mixes host types " + *types.begin() + " and "
                            + *types.rbegin() + ".");
          }
      }

    // Virtual text in transcript turns, list items and table cells.
    for(const auto node : nodes)
      {
        if(version.minor >= 11
           && (detail::named(node, "bdiv", accept_empty_namespace)
               or detail::named(node, "voice", accept_empty_namespace))
           and detail::named(node.parent(), "track", accept_empty_namespace))
          {
            auto stop = node.next_sibling();
            while(stop and not detail::named(stop, "bdiv", accept_empty_namespace)
                  and not detail::named(stop, "voice", accept_empty_namespace))
              {
                stop = stop.next_sibling();
              }
            if(detail::text_before_header(node.next_sibling(), stop, accept_empty_namespace))
              {
                detail::add(issues, "track-virtual-text-element-head", node,
                            "Transcript turn properties must precede non-whitespace text.");
              }
          }
        if(detail::named(node, "ldiv", accept_empty_namespace)
           and detail::named(node.parent(), "list", accept_empty_namespace))
          {
            pugi::xml_node stop;
            for(auto next = node.next_sibling(); next; next = next.next_sibling())
              {
                if(detail::named(next, "ldiv", accept_empty_namespace))
                  {
                    stop = next;
                    break;
                  }
              }
            if(detail::text_before_header(node.next_sibling(), stop, accept_empty_namespace))
              {
                detail::add(issues, "list-virtual-text-element-head", node,
                            "In list items, property elements in the element head must appear "
                            "before non-whitespace text content.");
              }
          }
        if(detail::is_cell(node, accept_empty_namespace)
           and (detail::named(node.parent(), "table", accept_empty_namespace)
                or detail::named(node.parent(), "index", accept_empty_namespace)
                or (version.minor >= 12
                    && detail::named(node.parent(), "tabular", accept_empty_namespace))))
          {
            pugi::xml_node stop;
            for(auto next = node.next_sibling(); next; next = next.next_sibling())
              {
                if(detail::is_cell(next, accept_empty_namespace)
                   or detail::named(next, "nl", accept_empty_namespace))
                  {
                    stop = next;
                    break;
                  }
              }
            if(detail::text_before_header(node.next_sibling(), stop, accept_empty_namespace))
              {
                detail::add(issues, "table-virtual-text-element-head", node,
                            "Cell properties must precede non-whitespace text.");
              }
          }
      }

    // Field ancestry and the per-field-item key limit.
    for(const auto node : nodes)
      {
        if(version.minor >= 12 && detail::named(node, "hint", accept_empty_namespace)
           && !index.at(node).region)
          {
            detail::add(issues, "hint-region", node, "A hint must be within a field_region.");
          }
        if(detail::named(node, "field_heading", accept_empty_namespace)
           and not index.at(node).region)
          {
            detail::add(issues, "field-heading-region", node,
                        "field_heading and field_item must be descendants of field_region.");
          }
        if(detail::named(node, "field_item", accept_empty_namespace))
          {
            if(not index.at(node).region)
              {
                detail::add(issues, "field-item-region", node,
                            "field_heading and field_item must be descendants of field_region.");
              }
            if(detail::own_key_count(node, accept_empty_namespace) > 1)
              {
                detail::add(issues, "field-item-own-key", node,
                            "A field_item may contain at most one own descendant key.");
              }
          }
        if(detail::named(node, "key", accept_empty_namespace) and not index.at(node).field)
          {
            detail::add(issues, "key-field-item", node,
                        "key and value must be descendants of field_item.");
          }
        if(detail::named(node, "value", accept_empty_namespace) and not index.at(node).field)
          {
            detail::add(issues, "value-field-item", node,
                        "key and value must be descendants of field_item.");
          }
      }

    // Picture body rules.
    for(const auto node : nodes)
      {
        if(not detail::named(node, "picture", accept_empty_namespace))
          {
            continue;
          }
        const auto src = detail::first_child(node, "src", accept_empty_namespace);
        const auto tabular = detail::first_child(node, "tabular", accept_empty_namespace);
        const auto body = detail::first_body_element(node, accept_empty_namespace);
        if(tabular and std::string_view(node.attribute("class").value()) != "chart")
          {
            detail::add(issues, "picture-tabular-chart", node,
                        "Element tabular is only allowed in picture with class=\"chart\".");
          }
        if(src and src != body)
          {
            detail::add(issues, "picture-src-first", node,
                        "Element src must be the first element of the picture body when present.");
          }
        if(tabular)
          {
            pugi::xml_node after_src;
            for(auto next = src.next_sibling(); next; next = next.next_sibling())
              {
                if(next.type() == pugi::node_element)
                  {
                    after_src = next;
                    break;
                  }
              }
            if((not src and tabular != body) or (src and tabular != after_src))
              {
                detail::add(issues, "picture-tabular-after-src", node,
                            "Element tabular must immediately follow src when src is present, "
                            "otherwise it may be the first body element.");
              }
          }
      }

    return std::move(issues.items);
  }

  inline std::vector<validation_issue> validate_schematron_xml(std::string_view xml,
                                                               bool allow_empty_namespace = false)
  {
    pugi::xml_document document;
    std::string error;
    if(!parse_document(document, xml, error))
      {
        throw std::invalid_argument(error);
      }
    return validate_schematron(document, allow_empty_namespace);
  }
}

#endif

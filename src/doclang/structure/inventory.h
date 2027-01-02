//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_INVENTORY_H_
#define DOCLANG_NATIVE_STRUCTURE_INVENTORY_H_

#include <doclang/dclg_document.h>
#include <map>
#include <set>
#include <tuple>

namespace doclang::native::structure
{
  using node_id = std::size_t;
  // Zero is the document sentinel. Real elements have preorder IDs, starting at one.
  struct target
  {
    node_id id = 0;
    bool item = false;
    auto operator<=>(const target&) const = default;
  };
  struct work
  {
    std::size_t conflict_members = 0, conflict_references = 0;
    std::size_t section_nodes = 0, pushes = 0, pops = 0, title_bytes = 0;
    std::size_t builds = 0, copied = 0, components = 0, changed_members = 0, changed_references = 0;
    std::size_t nodes = 0, heads = 0, memberships = 0, references = 0, steps = 0, path_bytes = 0;
  };
  struct address
  {
    node_id parent;
    std::string name;
    std::size_t ordinal;
  };
  // The address book can outlive the DOM. It never owns a flattened copy of each path.
  class addresses
  {
  public:

    /* construction */
    node_id add(node_id parent, const char* name);
    /* lookup */
    node_id resolve(std::string_view xpath, work* stats = nullptr) const;
    std::string path(node_id id, work* stats = nullptr) const;
    const address& at(node_id id) const;
    std::size_t size() const;

  private:

    std::vector<address> entries{ { 0, {}, 0 } };
    std::map<std::pair<node_id, std::string>, std::vector<node_id>> children;
  };
  inline node_id addresses::add(node_id parent, const char* name)
  {
    const auto id = entries.size();
    auto& siblings = children[{ parent, name }];
    siblings.push_back(id);
    entries.push_back({ parent, name, siblings.size() });
    return id;
  }
  inline node_id addresses::resolve(std::string_view xpath, work* stats) const
  {
    const auto canonical = canonical_path(xpath);
    std::string_view remaining = canonical;
    node_id id = 0;
    while(!remaining.empty())
      {
        remaining.remove_prefix(1);
        auto next = remaining.find('/');
        std::string name;
        std::size_t index;
        bool text;
        if(!parse_indexed_step(remaining.substr(0, next), name, index, text) || text)
          {
            throw std::invalid_argument("expected an element path");
          }
        if(stats)
          {
            ++stats->steps;
          }
        auto entry = children.find({ id, name });
        if(entry == children.end() || index > entry->second.size())
          {
            throw std::out_of_range("DocLang path not found: " + canonical);
          }
        id = entry->second[index - 1];
        if(next == remaining.npos)
          {
            break;
          }
        remaining.remove_prefix(next);
      }
    return id;
  }
  inline std::string addresses::path(node_id id, work* stats) const
  {
    std::vector<node_id> ancestry;
    for(; id; id = at(id).parent)
      {
        ancestry.push_back(id);
      }
    std::string result;
    for(auto it = ancestry.rbegin(); it != ancestry.rend(); ++it)
      {
        const auto& item = at(*it);
        append_path_step(result, item.name, item.ordinal);
      }
    if(stats)
      {
        stats->path_bytes += result.size();
      }
    return result;
  }
  inline const address& addresses::at(node_id id) const
  {
    return entries.at(id);
  }
  inline std::size_t addresses::size() const
  {
    return entries.size() - 1;
  }

  inline std::string decimal(std::string_view s)
  {
    while(!s.empty() && xml_space(s.front()))
      {
        s.remove_prefix(1);
      }
    while(!s.empty() && xml_space(s.back()))
      {
        s.remove_suffix(1);
      }
    if(s.starts_with('+'))
      {
        s.remove_prefix(1);
      }
    while(s.starts_with('0'))
      {
        s.remove_prefix(1);
      }
    if(s.empty() || s.find_first_not_of("0123456789") != s.npos)
      {
        throw std::invalid_argument("expected a positive decimal thread ID");
      }
    return std::string(s);
  }
  struct decimal_less
  {
    bool operator()(const std::string& a, const std::string& b) const;
  };
  inline bool decimal_less::operator()(const std::string& a, const std::string& b) const
  {
    return a.size() != b.size() ? a.size() < b.size() : a < b;
  }
  struct component
  {
    std::string host, spelling;
    std::vector<target> members, incoming;
    std::size_t first_page = 0, last_page = 0;
    std::string diagnostic;
    node_id issue_at = 0;
  };
  struct host
  {
    std::string kind;
    head_nodes head;
    // For virtual items, insert after the delimiter and any cue prefix.
    pugi::xml_node prefix, stop;
    std::string membership, reference;
  };
  struct element
  {
    pugi::xml_node node;
    std::size_t page = 0;
    node_id item = 0;
    bool opaque = false;
  };
  class inventory
  {
  public:

    /* construction */
    explicit inventory(const dclg_document& document, work* stats = nullptr);
    /* lookup */
    node_id id(pugi::xml_node node) const;
    const host& require(target selected) const;
    std::string available() const;
    void check() const;

    std::shared_ptr<addresses> paths = std::make_shared<addresses>();
    std::vector<element> elements{ {} };
    std::map<target, host> hosts;
    std::map<std::string, component, decimal_less> groups;
    std::vector<std::string> ids;
    std::string diagnostic;
    doclang_version version;

  private:

    /* reading */
    void scan(pugi::xml_node node, node_id parent, node_id item, bool opaque, work* stats);
    void read_head(target selected, std::string kind, pugi::xml_node prefix, pugi::xml_node first,
                   pugi::xml_node stop, work* stats);
    void issue(target selected, const std::string& message, component* group = nullptr);

  private:

    std::map<const void*, node_id> by_node;
    std::size_t page = 1;
  };
  inline inventory::inventory(const dclg_document& doc, work* stats)
      : version(doc.version().value_or(default_doclang_version))
  {
    if(!doc.root() || !supported_version(version))
      {
        throw std::invalid_argument("thread inventory requires a supported document");
      }
    scan(doc.root(), 0, 0, false, stats);
    for(auto& [key, group] : groups)
      {
        if(group.members.empty())
          {
            issue(group.incoming.front(), "undefined thread " + key, &group);
          }
        else
          {
            ids.push_back(key);
          }
      }
  }
  inline node_id inventory::id(pugi::xml_node node) const
  {
    return node ? by_node.at(node.internal_object()) : 0;
  }
  inline const host& inventory::require(target selected) const
  {
    auto it = hosts.find(selected);
    if(it == hosts.end())
      {
        throw std::invalid_argument(
            paths->path(selected.id)
            + (selected.item ? ": expected a virtual item" : ": element cannot have a thread"));
      }
    return it->second;
  }
  inline std::string inventory::available() const
  {
    std::size_t candidate = 1;
    for(const auto& id : ids)
      {
        if(id != std::to_string(candidate))
          {
            break;
          }
        ++candidate;
      }
    return std::to_string(candidate);
  }
  inline void inventory::check() const
  {
    if(!diagnostic.empty())
      {
        throw std::invalid_argument(diagnostic);
      }
  }
  inline void inventory::issue(target selected, const std::string& message, component* group)
  {
    if(!diagnostic.empty() && (!group || !group->diagnostic.empty()))
      {
        return;
      }
    if(group && group->diagnostic.empty())
      {
        group->diagnostic = message;
        group->issue_at = selected.id;
      }
    if(diagnostic.empty())
      {
        diagnostic = paths->path(selected.id) + ": " + message;
      }
  }
  inline void inventory::read_head(target selected, std::string kind, pugi::xml_node prefix,
                                   pugi::xml_node first, pugi::xml_node stop, work* stats)
  {
    if(stats)
      {
        ++stats->heads;
      }
    auto& data = hosts[selected];
    data.kind = std::move(kind);
    data.prefix = prefix;
    data.stop = stop;
    data.head = parse_head(first, stop);
    if(data.head.ambiguous)
      {
        issue(selected, "ambiguous element head");
      }
    auto record = [&](pugi::xml_node property, bool incoming) {
      if(!property)
        {
          return;
        }
      std::string spelling = property.attribute("thread_id").value();
      std::string key;
      try
        {
          key = decimal(spelling);
        }
      catch(const std::invalid_argument& e)
        {
          issue(selected, e.what());
          return;
        }
      auto& group = groups[key];
      if(group.spelling.empty())
        {
          group.spelling = spelling;
        }
      if(version.minor < 12 && group.spelling != spelling)
        {
          issue(selected, "ambiguous thread ID spellings for " + key, &group);
        }
      if(incoming)
        {
          data.reference = key;
          group.incoming.push_back(selected);
          if(stats)
            {
              ++stats->references;
            }
        }
      else
        {
          data.membership = key;
          if(group.members.empty())
            {
              group.host = data.kind;
              group.first_page = page;
            }
          else if(group.host != data.kind)
            {
              issue(selected, "thread " + key + " mixes host types", &group);
            }
          group.last_page = page;
          group.members.push_back(selected);
          if(stats)
            {
              ++stats->memberships;
            }
        }
    };
    record(data.head.thread, false);
    record(data.head.xref, true);
  }
  inline void inventory::scan(pugi::xml_node node, node_id parent, node_id item, bool opaque,
                              work* stats)
  {
    const auto current = paths->add(parent, node.name());
    if(stats)
      {
        ++stats->nodes;
      }
    const std::string_view name = node.name();
    opaque = opaque || name == "custom";
    elements.push_back({ node, page, item, opaque });
    by_node.emplace(node.internal_object(), current);
    if(!opaque && has_element_head(name, version))
      {
        read_head({ current }, node.name(), {}, node.first_child(), {}, stats);
      }
    node_id active = 0;
    for(auto child : node.children())
      {
        if(child.type() != pugi::node_element)
          {
            continue;
          }
        const std::string_view tag = child.name();
        const bool boundary = !opaque && virtual_boundary(name, tag);
        if(boundary)
          {
            active = 0;
          }
        auto anchor = elements.size();
        scan(child, current, active, opaque, stats);
        if(!boundary || tag == "nl")
          {
            continue;
          }
        auto end = child.next_sibling();
        while(end && !(end.type() == pugi::node_element && virtual_boundary(name, end.name())))
          {
            end = end.next_sibling();
          }
        auto first = virtual_start(child, end);
        if(tag == "bdiv" && first == end)
          {
            continue;
          }
        active = anchor;
        auto prefix = child;
        for(auto n = child.next_sibling(); n && n != first; n = n.next_sibling())
          {
            if(n.type() == pugi::node_element)
              {
                prefix = n;
              }
          }
        read_head({ anchor, true },
                  name == "list"    ? "list-item"
                  : name == "track" ? "turn"
                                    : "table-cell",
                  prefix, first, end, stats);
      }
    if(parent == 1 && name == "page_break")
      {
        ++page;
      }
  }
}
namespace doclang::native
{
  inline const structure::inventory& dclg_document::threads() const
  {
    if(!cached_threads)
      {
        cached_threads = std::make_shared<structure::inventory>(*this);
      }
    return *cached_threads;
  }
}
#endif

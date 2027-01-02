//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_SECTIONS_H_
#define DOCLANG_NATIVE_STRUCTURE_SECTIONS_H_

#include <doclang/navigation.h>
#include <doclang/structure/inventory.h>

namespace doclang::native::structure
{
  // The logical hierarchy spans the whole instance. Physical parentage is
  // possible only within one page and one authored container.
  struct section
  {
    node_id id = 0, parent = 0, explicit_parent = 0, scope = 0, body = 0;
    std::size_t level = 1, depth = 1, page = 1;
    bool has_level = false, ambiguous = false;
    std::string implicit_reason, diagnostic;
  };
  struct analysis
  {
    /* inspection */
    explicit analysis(const inventory& tree, work* stats = nullptr);
    const section& at(node_id id) const;

    std::vector<section> sections;
    std::vector<std::size_t> positions;
    std::vector<bool> body_layer, pinned;
    std::size_t max_depth = 0;
    bool flat = true, nested = true;
  };
  inline const section& analysis::at(node_id id) const
  {
    return sections.at(positions.at(id) - 1);
  }
  inline analysis::analysis(const inventory& tree, work* stats)
      : positions(tree.elements.size()), body_layer(positions.size()), pinned(positions.size())
  {
    std::vector<navigation::context> contexts(positions.size());
    std::vector<node_id> logical;
    // Each heading also enters one local stack. A parent left behind in a
    // different group cannot be reopened across an intervening peer.
    std::vector<std::vector<node_id>> local(positions.size());
    std::vector<node_id> surfaces(positions.size()), layer_break(positions.size());
    for(node_id id = 1; id < tree.elements.size(); ++id)
      {
        const auto& source = tree.elements[id];
        const auto& address = tree.paths->at(id);
        const auto owner = address.parent;
        const auto node = source.node;
        if(stats)
          {
            ++stats->section_nodes;
          }
        auto& state = contexts[id];
        state = contexts[owner].enter(node);
        surfaces[id] = address.name == "surface" ? id : surfaces[owner];
        body_layer[id] = state.layer == "body";
        // A block inheriting a non-body layer cannot move under a body
        // heading. Close that scope without discarding the logical outline.
        if(!body_layer[id] && !body_layer[owner] && !local[owner].empty()
           && !property(node, "layer"))
          {
            local[owner].clear();
            pinned[id] = true;
            layer_break[owner] = id;
          }
        if(address.name != "heading" || state.position != navigation::placement::body
           || state.layer != "body")
          {
            continue;
          }
        section entry;
        entry.id = id;
        entry.page = source.page;
        entry.explicit_parent = positions[owner] ? owner : 0;
        entry.scope = entry.explicit_parent ? at(owner).scope : owner;
        if(auto level = node.attribute("level"))
          {
            entry.level = positive_number(level.value(), "heading level");
            entry.has_level = true;
          }
        auto before = logical.size();
        navigation::pop_peers(logical, entry.level, [&](auto i) { return at(i).level; });
        if(stats)
          {
            ++stats->pushes;
            stats->pops += before - logical.size();
          }
        entry.depth = logical.size() + 1;
        entry.parent = logical.empty() ? 0 : logical.back();
        max_depth = std::max(max_depth, entry.depth);
        auto& stack = local[entry.scope];
        while(!stack.empty() && stack.back() != entry.parent)
          {
            stack.pop_back();
          }
        if(entry.parent)
          {
            auto& parent = at(entry.parent);
            if(parent.page != entry.page)
              {
                entry.implicit_reason = "page";
              }
            else if(surfaces[id] != surfaces[entry.parent])
              {
                entry.implicit_reason = "surface";
              }
            else if(entry.scope == parent.scope && layer_break[entry.scope] > entry.parent)
              {
                entry.implicit_reason = "layer";
              }
            else if(entry.scope != parent.scope || stack.empty())
              {
                entry.implicit_reason = "group";
              }
          }
        if(!entry.implicit_reason.empty())
          {
            stack.clear();
          }
        if(entry.explicit_parent)
          {
            flat = false;
            if(entry.explicit_parent != entry.parent || !entry.implicit_reason.empty())
              {
                entry.diagnostic = "explicit parent disagrees with heading levels";
                nested = false;
              }
          }
        else if(entry.parent && entry.implicit_reason.empty())
          {
            nested = false;
          }
        auto body = heading_body(node);
        entry.body = tree.id(body);
        for(auto n = body; n; n = n.next_sibling())
          {
            if(!trivia(n)
               && (character_data(n) || is_inline(n.name()) || std::string_view(n.name()) == "br"))
              {
                entry.ambiguous = true;
                entry.diagnostic = "ambiguous title text after a section block";
                break;
              }
          }
        logical.push_back(id);
        stack.push_back(id);
        sections.push_back(std::move(entry));
        positions[id] = sections.size();
      }
  }
}
#endif

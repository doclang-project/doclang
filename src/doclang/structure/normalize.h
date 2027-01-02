//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_NORMALIZE_H_
#define DOCLANG_NATIVE_STRUCTURE_NORMALIZE_H_
#include <doclang/structure/sections.h>
#include <doclang/structure/transaction.h>

namespace doclang::native::structure
{
  // Headings are the only elements whose closing tags may move. Every
  // surviving start tag keeps its preorder identity, including inline runs,
  // virtual anchors, protected groups, surfaces and opaque extensions.
  struct destination
  {
    node_id parent = 0, first_block = 0, last_block = 0;
    node_id old_last = 0, new_last = 0;
    std::size_t end = 0;
  };

  inline void plan_parents(const inventory& tree, const analysis& outline, bool nested,
                           std::vector<destination>& layout)
  {
    std::vector<node_id> current(layout.size());
    for(node_id id = 1; id < layout.size(); ++id)
      {
        auto& out = layout[id];
        out.old_last = out.new_last = id;
        const auto& address = tree.paths->at(id);
        auto scope = out.parent = address.parent;
        if(outline.positions[id])
          {
            const auto& s = outline.at(id);
            out.parent = nested && s.parent && s.implicit_reason.empty() ? s.parent : s.scope;
            current[s.scope] = id;
          }
        else
          {
            if(outline.positions[scope])
              {
                const auto& s = outline.at(scope);
                if(!s.body || id < s.body)
                  {
                    continue; // Title and properties always stay with their heading.
                  }
                scope = s.scope;
              }
            if((scope == 1 && address.name == "page_break") || outline.pinned[id])
              {
                current[scope] = 0;
              }
            out.parent = nested && current[scope] ? current[scope] : scope;
          }
        if(outline.positions[out.parent])
          {
            auto& heading = layout[out.parent];
            if(!heading.first_block)
              {
                heading.first_block = id;
              }
            heading.last_block = id;
          }
      }
  }

  inline void move_closings(transaction& tx, const analysis& outline,
                            std::vector<destination>& layout)
  {
    // In reverse order the new end of every child is known before its
    // parent. Equal insertion offsets are emitted innermost first. No
    // subtree is serialized separately, even in a chain of headings.
    for(node_id id = layout.size() - 1; id; --id)
      {
        auto& out = layout[id];
        auto& original = layout[tx.tree.paths->at(id).parent];
        original.old_last = std::max(original.old_last, out.old_last);
        auto& parent = layout[out.parent];
        parent.new_last = std::max(parent.new_last, out.new_last);
        const auto& span = tx.range(id);
        out.end = span.end;
        if(!outline.positions[id] || out.new_last == out.old_last)
          {
            continue;
          }
        for(auto attr : tx.tree.elements[id].node.attributes())
          {
            const std::string_view key = attr.name();
            if(key == "xmlns" || key.starts_with("xmlns:") || key.starts_with("xml:"))
              {
                throw std::invalid_argument("cannot change a local XML or namespace scope at "
                                            + tx.tree.paths->path(id));
              }
          }
        // If the last block left, close just before the old first block.
        // This includes trailing literal text, comments and inline markup.
        out.end = out.last_block ? layout[out.last_block].end : tx.range(outline.at(id).body).begin;
        if(span.empty)
          {
            tx.patch(span.close_begin, span.end, ">");
            tx.patch(out.end, out.end, "</" + std::string(span.name) + ">");
          }
        else
          {
            tx.patch(span.close_begin, span.end);
            tx.patch(out.end, out.end,
                     tx.source.substr(span.close_begin, span.end - span.close_begin));
          }
      }
  }
  inline void normalize(transaction& tx, bool nested)
  {
    const auto& tree = tx.tree;
    analysis outline(tree, tx.settings.stats);
    for(const auto& s : outline.sections)
      {
        if(nested && tx.settings.strict && !s.implicit_reason.empty())
          {
            throw std::invalid_argument("cannot make section parent explicit across "
                                        + s.implicit_reason + " boundary at "
                                        + tree.paths->path(s.id));
          }
      }
    if(nested ? outline.nested : outline.flat)
      {
        return;
      }
    for(const auto& s : outline.sections)
      {
        if(s.ambiguous || (!s.diagnostic.empty() && !tx.settings.repair))
          {
            throw std::invalid_argument(s.diagnostic + " at " + tree.paths->path(s.id));
          }
        tx.verify_readings.push_back({ s.id });
      }
    std::vector<destination> layout(tree.elements.size());
    plan_parents(tree, outline, nested, layout);
    move_closings(tx, outline, layout);
    tx.verify_structure = [&tree, nested, before = std::move(outline), expected = std::move(layout),
                           stats = tx.settings.stats](const inventory& next) {
      const analysis after(next, stats);
      for(node_id id = 1; id < expected.size(); ++id)
        {
          if(next.paths->at(id).parent != expected[id].parent
             || tree.elements[id].page != next.elements[id].page
             || before.body_layer[id] != after.body_layer[id])
            {
              throw std::invalid_argument("section edit would alter containment, page or layer at "
                                          + tree.paths->path(id));
            }
        }
      if(before.sections.size() != after.sections.size() || !(nested ? after.nested : after.flat))
        {
          throw std::invalid_argument("section hierarchy changed after serialization");
        }
      for(std::size_t i = 0; i < before.sections.size(); ++i)
        {
          const auto& a = before.sections[i];
          const auto& b = after.sections[i];
          if(a.id != b.id || a.parent != b.parent || a.scope != b.scope || a.level != b.level
             || a.has_level != b.has_level || b.body != expected[a.id].first_block || b.ambiguous)
            {
              throw std::invalid_argument("ambiguous heading title or section boundary at "
                                          + tree.paths->path(a.id));
            }
        }
    };
  }
}
#endif

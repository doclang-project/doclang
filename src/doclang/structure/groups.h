//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_GROUPS_H_
#define DOCLANG_NATIVE_STRUCTURE_GROUPS_H_
#include <doclang/structure/threads.h>

namespace doclang::native::structure
{
  inline bool primary(std::string_view tag, doclang_version version)
  {
    return has_element_head(tag, version) && !head_property(tag) && !cue_prefix(tag)
           && tag != "voice";
  }
  // Walk the two ancestor chains once to explain a rejected cross-parent selection.
  inline std::string range_error(const inventory& tree, node_id a, node_id b)
  {
    const auto& paths = *tree.paths;
    auto ancestors = [&](node_id id) {
      std::vector<node_id> branch;
      for(; id; id = paths.at(id).parent)
        {
          branch.push_back(id);
        }
      return branch;
    };
    auto left = ancestors(a), right = ancestors(b);
    while(left.size() > 1 && right.size() > 1 && left.back() == right.back())
      {
        left.pop_back();
        right.pop_back();
      }
    if(paths.at(left.back()).parent != paths.at(right.back()).parent)
      {
        left.back() = right.back() = std::min(a, b);
      }
    return "range endpoints must be siblings (parents " + paths.path(paths.at(a).parent) + " and "
           + paths.path(paths.at(b).parent) + "). Smallest complete range: "
           + paths.path(left.back()) + " to " + paths.path(right.back());
  }
  inline void guard_container(transaction& tx, node_id id)
  {
    const auto& tree = tx.tree;
    while(id)
      {
        const auto parent = tree.paths->at(id).parent;
        const auto& entry = tree.elements.at(id);
        if(entry.item)
          {
            tx.verify_readings.push_back({ entry.item, true });
            return;
          }
        const auto& tag = tree.paths->at(parent).name;
        if(tag == "group")
          {
            id = parent;
            continue;
          }
        if(raw_text_host(tag))
          {
            tx.verify_readings.push_back({ parent });
          }
        return;
      }
  }
  inline void group_range(transaction& tx, node_id start, node_id end)
  {
    const auto& tree = tx.tree;
    const auto& paths = *tree.paths;
    const auto parent = paths.at(start).parent;
    if(!parent || !paths.at(end).parent)
      {
        throw std::invalid_argument("cannot group the document root");
      }
    if(start > end)
      {
        throw std::invalid_argument("reversed group range");
      }
    if(parent != paths.at(end).parent)
      {
        throw std::invalid_argument(range_error(tree, start, end));
      }
    const auto& first = tree.elements.at(start);
    const auto& last = tree.elements.at(end);
    const auto& container = paths.at(parent).name;
    if(first.opaque || last.opaque || first.item != last.item
       || (!first.item && (is_grid(container) || container == "list" || container == "track"))
       || container == "head" || container == "ldiv" || head_property(container)
       || !primary(first.node.name(), tree.version) || !primary(last.node.name(), tree.version))
      {
        throw std::invalid_argument(
            "group endpoints must be complete blocks in one logical container");
      }
    // Keep page breaks and any empty pages in place. Each nonempty run gets one wrapper.
    std::vector<byte_range> segments;
    std::optional<std::size_t> begin;
    std::size_t finish = 0;
    for(auto node = first.node; node; node = node.next_sibling())
      {
        if(trivia(node))
          {
            continue;
          }
        const std::string_view tag = node.name();
        if(tag == "page_break" && parent == 1)
          {
            if(begin)
              {
                segments.push_back({ *begin, finish });
                begin.reset();
              }
            continue;
          }
        if(node.type() != pugi::node_element || !primary(tag, tree.version))
          {
            throw std::invalid_argument(
                "a group cannot absorb raw text, inline spans, heads or delimiters");
          }
        if((container == "heading" || container == "text" || first.item)
           && (tag == "formula" || tag == "code" || (tag == "text" && property(node, "href"))))
          {
            // Do not split a phrase such as 'see <formula>…</formula> here'.
            auto inline_neighbor = [](pugi::xml_node n) {
              return character_data(n) || (n.type() == pugi::node_element && is_inline(n.name()));
            };
            auto previous = node.previous_sibling(), next = node.next_sibling();
            while(previous && trivia(previous))
              {
                previous = previous.previous_sibling();
              }
            while(next && trivia(next))
              {
                next = next.next_sibling();
              }
            if(inline_neighbor(previous) || inline_neighbor(next))
              {
                throw std::invalid_argument("cannot group part of an inline phrase");
              }
          }
        const auto& range = tx.range(node);
        if(!begin)
          {
            begin = range.begin;
          }
        finish = range.end;
        if(node == last.node)
          {
            break;
          }
      }
    if(begin)
      {
        segments.push_back({ *begin, finish });
      }
    guard_container(tx, start);
    const auto& source = tx.range(parent);
    const auto name = source.qualify("group");
    auto opening = "<" + name + ">";
    if(segments.size() > 1)
      {
        tx.result.thread_id = tree.available();
        tx.affect(tx.result.thread_id);
        opening += "<" + source.qualify("thread") + " thread_id=\"" + tx.result.thread_id + "\"/>";
      }
    for(auto [a, b] : segments)
      {
        tx.patch(a, a, opening, segments.size() > 1 ? 2 : 1);
        tx.patch(b, b, "</" + name + ">");
      }
  }
  inline void ungroup(transaction& tx, node_id id, bool whole)
  {
    const auto& tree = tx.tree;
    if(tree.paths->at(id).name != "group" || tree.elements.at(id).opaque)
      {
        throw std::invalid_argument("expected a group");
      }
    const auto& group = tree.require({ id });
    std::vector<target> targets{ { id } };
    if(whole)
      {
        if(group.membership.empty())
          {
            throw std::invalid_argument("expected a page continuation thread");
          }
        auto& parts = existing(tree, group.membership);
        if(parts.members.size() < 2)
          {
            throw std::invalid_argument("expected multiple page fragments");
          }
        if(!parts.incoming.empty())
          {
            tx.block("cannot release a referenced grouping thread", { group.membership });
            return;
          }
        targets = parts.members;
        tx.affect(group.membership);
      }
    else
      {
        guard_container(tx, id);
      }
    std::size_t page = 0;
    for(auto part : targets)
      {
        const auto& value = tree.elements.at(part.id);
        if(whole && (value.page == page || tree.paths->at(part.id).parent != 1))
          {
            throw std::invalid_argument("expected one root group on each occupied page");
          }
        page = value.page;
        auto node = value.node;
        if(value.opaque || std::string_view(node.name()) != "group" || node.first_attribute())
          {
            throw std::invalid_argument(
                "cannot drop protected group attributes or namespace bindings");
          }
        for(auto child : node.children())
          {
            if(child.type() != pugi::node_element || !head_property(child.name()))
              {
                continue;
              }
            if(whole && std::string_view(child.name()) == "thread" && !child.first_child()
               && !child.first_attribute().next_attribute())
              {
                tx.erase(tree.id(child));
              }
            else
              {
                throw std::invalid_argument(tree.paths->path(part.id)
                                            + ": protected group metadata");
              }
          }
        const auto& span = tx.range(part.id);
        tx.patch(span.begin, span.open_end);
        if(!span.empty)
          {
            tx.patch(span.close_begin, span.end);
          }
        tx.remove_tag(part.id);
      }
  }
}
#endif

//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_THREADS_H_
#define DOCLANG_NATIVE_STRUCTURE_THREADS_H_
#include <doclang/structure/transaction.h>

namespace doclang::native::structure
{
  inline const component& existing(const inventory& tree, const std::string& id)
  {
    auto it = tree.groups.find(id);
    if(it == tree.groups.end() || it->second.members.empty())
      {
        throw std::out_of_range("unknown thread " + id);
      }
    return it->second;
  }
  inline void write_id(transaction& tx, target selected, bool reference, const std::string& value)
  {
    const auto& entry = tx.tree.require(selected);
    const auto& head = entry.head;
    auto property = reference ? head.xref : head.thread;
    const auto& before = reference ? entry.reference : entry.membership;
    tx.affect(before);
    tx.affect(value);
    if(before == value)
      {
        return;
      }
    if(reference && head.href)
      {
        throw std::invalid_argument(tx.tree.paths->path(selected.id)
                                    + ": cannot replace href with xref");
      }
    if(value.empty())
      {
        tx.erase(tx.tree.id(property));
        return;
      }
    auto it = tx.tree.groups.find(value);
    const std::string& spelling
        = tx.tree.version.minor < 12 && it != tx.tree.groups.end() ? it->second.spelling : value;
    if(property)
      {
        auto attr = tx.range(property).attribute(tx.source, "thread_id");
        if(!attr)
          {
            throw std::invalid_argument("missing thread_id attribute");
          }
        tx.patch(attr->begin, attr->end, spelling);
        return;
      }
    auto parent = selected.item ? tx.tree.paths->at(selected.id).parent : selected.id;
    const auto& element = tx.range(parent);
    auto tag = element.qualify(reference ? "xref" : "thread");
    auto xml = "<" + tag + " thread_id=\"" + spelling + "\"/>";
    if(element.empty)
      {
        tx.patch(element.close_begin, element.end,
                 ">" + xml + "</" + std::string(element.name) + ">", 1);
      }
    else
      {
        auto prefix = reference && head.thread ? head.thread
                      : head.label             ? head.label
                                               : entry.prefix;
        auto at = prefix ? tx.range(prefix).end : element.open_end;
        tx.patch(at, at, std::move(xml), 1);
      }
  }
  inline void assign(transaction& tx, target selected, bool reference, const std::string& key)
  {
    const auto& entry = tx.tree.require(selected);
    if(!key.empty())
      {
        tx.result.thread_id = key;
      }
    if(reference)
      {
        if(!key.empty())
          {
            existing(tx.tree, key);
          }
      }
    else
      {
        auto found = tx.tree.groups.find(key);
        if(found != tx.tree.groups.end() && found->second.host != entry.kind)
          {
            throw std::invalid_argument(tx.tree.paths->path(selected.id)
                                        + ": incompatible host for thread " + key);
          }
        const auto& old = entry.membership;
        if(!old.empty() && old != key)
          {
            const auto& group = existing(tx.tree, old);
            if(group.members.size() == 1 && !group.incoming.empty())
              {
                tx.block("cannot remove the last member of a referenced thread", { old });
                return;
              }
          }
      }
    write_id(tx, selected, reference, key);
  }
  inline void replace_component(transaction& tx, const std::string& key, const std::string& next)
  {
    const auto& group = existing(tx.tree, key);
    tx.affect(key);
    if(next == key)
      {
        return;
      }
    if(next.empty() && !group.incoming.empty())
      {
        tx.block("cannot delete a referenced thread", { key });
        return;
      }
    if(tx.settings.stats)
      {
        ++tx.settings.stats->components;
        tx.settings.stats->changed_members += group.members.size();
        tx.settings.stats->changed_references += group.incoming.size();
      }
    for(auto member : group.members)
      {
        write_id(tx, member, false, next);
      }
    for(auto ref : group.incoming)
      {
        write_id(tx, ref, true, next);
      }
  }
  inline void rename(transaction& tx, const std::string& key, const std::string& next)
  {
    if(key != next && tx.tree.groups.contains(next))
      {
        throw std::invalid_argument("destination thread already exists: " + next);
      }
    tx.result.thread_id = next;
    replace_component(tx, key, next);
  }
  inline void connect(transaction& tx, const std::vector<target>& selected,
                      const std::string& merge_into)
  {
    std::set<target> distinct;
    std::set<std::string, decimal_less> keys;
    std::vector<target> unassigned;
    std::string kind;
    for(auto member : selected)
      {
        if(!distinct.insert(member).second)
          {
            continue;
          }
        auto& h = tx.tree.require(member);
        if(kind.empty())
          {
            kind = h.kind;
          }
        if(kind != h.kind)
          {
            throw std::invalid_argument(tx.tree.paths->path(member.id)
                                        + ": incompatible thread hosts " + kind + " and " + h.kind);
          }
        if(h.membership.empty())
          {
            unassigned.push_back(member);
          }
        else
          {
            keys.insert(h.membership);
          }
      }
    if(distinct.size() < 2)
      {
        throw std::invalid_argument("connect requires at least two distinct members");
      }
    if(!merge_into.empty() && !keys.contains(merge_into))
      {
        throw std::invalid_argument("merge_into must name a selected thread");
      }
    if(keys.size() > 1 && merge_into.empty())
      {
        tx.block("multiple threads selected, choose merge_into", keys);
        return;
      }
    auto& survivor = tx.result.thread_id;
    survivor = keys.empty() ? tx.tree.available() : merge_into.empty() ? *keys.begin() : merge_into;
    tx.affect(survivor);
    for(const auto& key : keys)
      {
        if(key != survivor)
          {
            replace_component(tx, key, survivor);
          }
      }
    for(auto member : unassigned)
      {
        write_id(tx, member, false, survivor);
      }
  }
}
#endif

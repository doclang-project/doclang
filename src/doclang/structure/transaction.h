//-*-C++-*-
#ifndef DOCLANG_NATIVE_STRUCTURE_TRANSACTION_H_
#define DOCLANG_NATIVE_STRUCTURE_TRANSACTION_H_
#include <doclang/structure/inventory.h>
#include <functional>

namespace doclang::native::structure
{
  struct options
  {
    std::optional<std::size_t> expected_revision;
    bool keep_inverse = false, exact = true, preview = false, strict = false, repair = false;
    work* stats = nullptr;
  };
  class archive_update;
  struct edit_result
  {
    /* lookup */
    std::optional<std::string> translate(std::string_view path, bool item = false) const;

    std::uint64_t identity = 0;
    std::size_t before = 0, after = 0;
    bool changed = false, preview = false;
    std::string thread_id, conflict;
    std::vector<std::string> affected, groups, parts;
    std::vector<target> members, incoming;
    std::set<node_id> virtual_items;
    std::vector<node_id> inserted, removed, translated;
    std::shared_ptr<const addresses> original_paths, final_paths;
    std::optional<std::string> inverse;
    std::shared_ptr<archive_update> archive_inverse;
  };
  inline std::optional<std::string> edit_result::translate(std::string_view path, bool item) const
  {
    auto id = original_paths->resolve(path);
    if(item && !virtual_items.contains(id))
      {
        throw std::invalid_argument("not a virtual item");
      }
    if(!translated.empty())
      {
        id = translated.at(id);
      }
    return id ? std::optional(final_paths->path(id)) : std::nullopt;
  }

  // Structural edits preserve the source order of surviving opening tags. Track their
  // identities as we emit bytes, never by matching content or reusing an old XPath.
  class transaction
  {
  public:

    /* construction */
    transaction(dclg_document& source, options settings);

    /* planning */
    const element_range& range(node_id id) const;
    const element_range& range(pugi::xml_node node) const;
    void patch(std::size_t begin, std::size_t end, std::string value = {}, std::size_t added = 0);
    void erase(node_id id);
    void remove_tag(node_id id);
    void affect(const std::string& id);
    void block(std::string message, const std::set<std::string, decimal_less>& ids);
    template <typename Inspect> edit_result finish(Inspect inspect);
    edit_result finish();
    static void undo(dclg_document& doc, const edit_result& result);

    // Verify the reading, offsets and physical owners of an edited mixed host.
    std::vector<target> verify_readings;
    std::function<void(const inventory&)> verify_structure;
    const inventory& tree;
    const options settings;
    edit_result result;
    std::string source;

  private:

    /* output */
    std::string assemble();
    static void commit(dclg_document& doc, dclg_document& candidate) noexcept;
    struct change
    {
      std::size_t begin, end;
      std::string value;
      std::size_t added;
    };

  private:

    dclg_document& document;
    std::vector<element_range> ranges;
    std::vector<change> changes;
    std::set<std::string, decimal_less> affected;
    std::size_t additions = 0;
  };
  inline transaction::transaction(dclg_document& doc, options opts)
      : tree(doc.threads()), settings(opts), document(doc)
  {
    if(settings.expected_revision && *settings.expected_revision != doc.generation())
      {
        throw std::invalid_argument("stale structural edit revision");
      }
    tree.check();
    result.identity = doc.identity();
    result.before = result.after = doc.generation();
    result.preview = opts.preview;
    result.original_paths = result.final_paths = tree.paths;
    for(const auto& [target, host] : tree.hosts)
      {
        if(target.item)
          {
            result.virtual_items.insert(target.id);
          }
      }
    source = opts.exact ? doc.raw() : serialize_xml(doc.xml());
    xml_ranges scanner(source);
    ranges.resize(tree.elements.size());
    std::vector<node_id> open;
    auto close = [&]() {
      scanner.close(ranges.at(open.back()));
      open.pop_back();
    };
    for(node_id id = 1; id < tree.elements.size(); ++id)
      {
        const auto parent = tree.paths->at(id).parent;
        while(!open.empty() && open.back() != parent)
          {
            close();
          }
        ranges[id] = scanner.open(tree.elements[id].node);
        open.push_back(id);
      }
    while(!open.empty())
      {
        close();
      }
  }
  inline const element_range& transaction::range(node_id id) const
  {
    return ranges.at(id);
  }
  inline const element_range& transaction::range(pugi::xml_node node) const
  {
    return range(tree.id(node));
  }
  inline void transaction::affect(const std::string& id)
  {
    if(!id.empty())
      {
        affected.insert(id);
      }
  }
  inline void transaction::block(std::string message,
                                 const std::set<std::string, decimal_less>& ids)
  {
    result.conflict = std::move(message);
    for(const auto& key : ids)
      {
        affect(key);
        const auto& group = tree.groups.at(key);
        if(settings.stats)
          {
            ++settings.stats->components;
            settings.stats->conflict_members += group.members.size();
            settings.stats->conflict_references += group.incoming.size();
          }
        result.members.insert(result.members.end(), group.members.begin(), group.members.end());
        result.incoming.insert(result.incoming.end(), group.incoming.begin(), group.incoming.end());
      }
  }
  inline void transaction::patch(std::size_t begin, std::size_t end, std::string value,
                                 std::size_t added)
  {
    if(begin > end || end > source.size())
      {
        throw std::invalid_argument("invalid structural span");
      }
    if(value.size() > max_xml_bytes - additions)
      {
        throw std::invalid_argument("structural output exceeds XML limit");
      }
    additions += value.size();
    changes.push_back({ begin, end, std::move(value), added });
  }
  inline void transaction::erase(node_id id)
  {
    auto& token = range(id);
    patch(token.begin, token.end);
    remove_tag(id);
  }
  inline void transaction::remove_tag(node_id id)
  {
    result.removed.push_back(id);
  }
  inline std::string transaction::assemble()
  {
    std::stable_sort(changes.begin(), changes.end(), [](const change& a, const change& b) {
      return std::tie(a.begin, a.end) < std::tie(b.begin, b.end);
    });
    std::size_t pos = 0, total = source.size();
    for(const auto& change : changes)
      {
        if(change.begin < pos)
          {
            throw std::invalid_argument("overlapping structural edits");
          }
        total -= change.end - change.begin;
        pos = change.end;
      }
    if(total > max_xml_bytes - additions)
      {
        throw std::invalid_argument("structural output exceeds XML limit");
      }
    std::string xml;
    xml.reserve(total + additions);
    std::vector<bool> deleted(ranges.size());
    for(auto id : result.removed)
      {
        deleted.at(id) = true;
      }
    result.translated.resize(ranges.size());
    node_id current = 1, emitted = 0;
    auto retain = [&](std::size_t boundary) {
      while(current < ranges.size() && ranges[current].begin < boundary)
        {
          if(!deleted[current])
            {
              result.translated[current] = ++emitted;
            }
          ++current;
        }
    };
    pos = 0;
    for(const auto& change : changes)
      {
        retain(change.begin);
        for(std::size_t i = 0; i < change.added; ++i)
          {
            result.inserted.push_back(++emitted);
          }
        xml.append(source, pos, change.begin - pos);
        xml += change.value;
        pos = change.end;
      }
    retain(source.size());
    xml.append(source, pos);
    if(settings.stats)
      {
        ++settings.stats->builds;
        settings.stats->copied += xml.size();
      }
    return xml;
  }
  inline void transaction::commit(dclg_document& doc, dclg_document& candidate) noexcept
  {
    doc.xml_doc = std::move(candidate.xml_doc);
    doc.raw_dclg = std::move(candidate.raw_dclg);
    doc.dirty = false;
    doc.last_error.clear();
    doc.advance_revision();
  }
  template <typename Inspect> inline edit_result transaction::finish(Inspect inspect)
  {
    result.affected.assign(affected.begin(), affected.end());
    if(!result.conflict.empty() || changes.empty())
      {
        return std::move(result);
      }
    dclg_document candidate;
    if(!candidate.read(assemble()))
      {
        throw std::invalid_argument(candidate.get_last_error());
      }
    const auto validation = candidate.validate();
    if(!validation.ok())
      {
        throw std::invalid_argument("invalid structural edit: " + validation.first_error());
      }
    auto& next = candidate.threads();
    next.check();
    result.final_paths = next.paths;
    if(next.paths->size() + result.removed.size() != tree.paths->size() + result.inserted.size())
      {
        throw std::invalid_argument("structural edit lost element identity");
      }
    for(node_id id = 1; id < ranges.size(); ++id)
      {
        auto translated = result.translated[id];
        if(translated && tree.paths->at(id).name != next.paths->at(translated).name)
          {
            throw std::invalid_argument("unexpected structural element change");
          }
      }
    for(auto id : result.inserted)
      {
        if(next.paths->at(id).name == "group")
          {
            result.groups.push_back(next.paths->path(id, settings.stats));
          }
      }
    if(verify_structure)
      {
        verify_structure(next);
      }
    for(auto item : verify_readings)
      {
        auto read = [](const inventory& inv, target t) {
          auto node = inv.elements.at(t.id).node;
          return t.item ? read_virtual(node, inv.require(t).stop) : read_block(node);
        };
        const auto before = read(tree, item);
        const auto after = read(next, { result.translated.at(item.id), item.item });
        if(settings.stats && tree.paths->at(item.id).name == "heading")
          {
            settings.stats->title_bytes += before.text.size() + after.text.size();
          }
        if(before.text != after.text || before.runs.size() != after.runs.size())
          {
            throw std::invalid_argument("structural change would alter the reading at "
                                        + tree.paths->path(item.id));
          }
        for(std::size_t i = 0; i < before.runs.size(); ++i)
          {
            const auto& a = before.runs[i];
            const auto& b = after.runs[i];
            if(a.start != b.start || a.end != b.end
               || result.translated.at(tree.id(a.owner)) != next.id(b.owner))
              {
                throw std::invalid_argument("structural change would alter text offsets at "
                                            + tree.paths->path(item.id));
              }
          }
      }
    result.changed = true;
    if(!settings.preview)
      {
        result.after++;
        if(settings.keep_inverse)
          {
            result.inverse = document.raw();
          }
      }
    inspect(candidate, result);
    if(!settings.preview)
      {
        commit(document, candidate);
      }
    return std::move(result);
  }
  inline edit_result transaction::finish()
  {
    return finish([](auto&, auto&) {});
  }
  inline void transaction::undo(dclg_document& doc, const edit_result& result)
  {
    if(!result.inverse)
      {
        throw std::invalid_argument("no structural inverse was captured");
      }
    if(doc.identity() != result.identity || doc.generation() != result.after)
      {
        throw std::invalid_argument("inverse belongs to a different document or stale revision");
      }
    dclg_document original;
    if(!original.read(*result.inverse))
      {
        throw std::invalid_argument(original.get_last_error());
      }
    commit(doc, original);
  }
}
#endif

#include "internal.h"
#include <doclang/structure/threads.h>
#include <doclang/structure/archive.h>
#include <doclang/structure/normalize.h>
#include <doclang/structure/groups.h>
#include <doclang/structure/sections.h>
using namespace doclang::capi;
namespace structure = doclang::native::structure;
struct dclg_thread_ids
{
  std::vector<std::string> ids;
};
struct dclg_thread_info
{
  std::string id, host, diagnostic;
  size_t first_page = 0, last_page = 0;
  std::vector<std::pair<std::string, bool>> members, incoming;
};
extern "C"
{
  dclg_status dclg_document_thread_ids(const dclg_document* doc, dclg_thread_ids** out)
  {
    return guarded([&] {
      auto& slot = output(out);
      slot = new dclg_thread_ids{ required(doc).value->threads().ids };
      return DCLG_OK;
    });
  }
  size_t dclg_thread_ids_size(const dclg_thread_ids* ids)
  {
    return ids ? ids->ids.size() : 0;
  }
  dclg_status dclg_thread_ids_get(const dclg_thread_ids* ids, size_t index, dclg_span* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      slot = view(required(ids).ids.at(index));
      return DCLG_OK;
    });
  }
  void dclg_thread_ids_release(dclg_thread_ids* ids)
  {
    delete ids;
  }
  dclg_status dclg_document_thread_info(const dclg_document* doc, dclg_span id,
                                        dclg_thread_info** out)
  {
    return guarded([&] {
      auto& slot = output(out);
      const auto& inventory = required(doc).value->threads();
      auto info = std::make_unique<dclg_thread_info>();
      info->id = structure::decimal(text(id));
      const auto it = inventory.groups.find(info->id);
      if(it == inventory.groups.end())
        {
          throw std::out_of_range("unknown thread " + info->id);
        }
      const auto& group = it->second;
      info->host = group.host;
      if(group.issue_at)
        {
          info->diagnostic = inventory.paths->path(group.issue_at) + ": " + group.diagnostic;
        }
      info->first_page = group.first_page;
      info->last_page = group.last_page;
      auto copy = [&](const auto& from, auto& to) {
        to.reserve(from.size());
        for(auto member : from)
          {
            to.emplace_back(inventory.paths->path(member.id), member.item);
          }
      };
      copy(group.members, info->members);
      copy(group.incoming, info->incoming);
      slot = info.release();
      return DCLG_OK;
    });
  }
  dclg_status dclg_thread_info_get(const dclg_thread_info* info, dclg_thread_info_view* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      auto& value = required(info);
      slot = { view(value.id),  view(value.host),     view(value.diagnostic), value.first_page,
               value.last_page, value.members.size(), value.incoming.size() };
      return DCLG_OK;
    });
  }
  dclg_status dclg_thread_info_target(const dclg_thread_info* info, uint8_t incoming, size_t index,
                                      dclg_thread_target* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      auto& value = required(info);
      if(incoming > 1)
        {
          throw std::invalid_argument("invalid thread target selector");
        }
      auto& [path, item] = (incoming ? value.incoming : value.members).at(index);
      slot = { view(path), static_cast<uint8_t>(item) };
      return DCLG_OK;
    });
  }
  void dclg_thread_info_release(dclg_thread_info* info)
  {
    delete info;
  }
}

struct dclg_structure_edit
{
  structure::edit_result data;
};
namespace
{
  structure::options settings(const dclg_structure_options* opts)
  {
    if(!opts)
      {
        return {};
      }
    if(opts->struct_size < sizeof(*opts) || opts->has_expected_revision > 1
       || opts->keep_inverse > 1 || opts->reserialize > 1 || opts->preview > 1 || opts->strict > 1
       || opts->repair > 1)
      {
        throw std::invalid_argument("invalid structure options");
      }
    structure::options result;
    if(opts->has_expected_revision)
      {
        result.expected_revision = opts->expected_revision;
      }
    result.keep_inverse = opts->keep_inverse;
    result.exact = !opts->reserialize;
    result.preview = opts->preview;
    result.strict = opts->strict;
    result.repair = opts->repair;
    return result;
  }
  template <class Plan>
  dclg_status perform(dclg_document* doc, const dclg_structure_options* opts,
                      dclg_structure_edit** out, Plan plan)
  {
    return guarded([&] {
      auto& slot = output(out);
      auto report = std::make_unique<dclg_structure_edit>();
      structure::transaction tx(*required(doc).value, settings(opts));
      plan(tx);
      report->data = structure::finish(tx, doc->dclx.get());
      slot = report.release();
      return DCLG_OK;
    });
  }
  structure::target locate(const structure::transaction& tx, dclg_thread_target target)
  {
    if(target.is_virtual > 1)
      {
        throw std::invalid_argument("invalid virtual target flag");
      }
    return { tx.tree.paths->resolve(text(target.xpath), tx.settings.stats),
             target.is_virtual != 0 };
  }
}
extern "C"
{
  dclg_status dclg_structure_edit_get(const dclg_structure_edit* edit,
                                      dclg_structure_edit_view* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      const auto& r = required(edit).data;
      slot = { r.before,
               r.after,
               r.changed,
               r.preview,
               r.inverse.has_value(),
               view(r.thread_id),
               view(r.conflict),
               r.affected.size(),
               r.groups.size(),
               r.parts.size(),
               r.inserted.size(),
               r.removed.size(),
               r.members.size(),
               r.incoming.size() };
      return DCLG_OK;
    });
  }
  dclg_status dclg_structure_edit_at(const dclg_structure_edit* edit, uint32_t field, size_t index,
                                     uint8_t* is_virtual, dclg_buffer** out)
  {
    return guarded([&] {
      auto& slot = output(out);
      if(is_virtual)
        {
          *is_virtual = 0;
        }
      auto& r = required(edit).data;
      auto result = std::make_unique<dclg_buffer>();
      switch(field)
        {
        case DCLG_EDIT_THREAD_IDS:
          result->bytes = r.affected.at(index);
          break;
        case DCLG_EDIT_GROUP_PATHS:
          result->bytes = r.groups.at(index);
          break;
        case DCLG_EDIT_ARCHIVE_PARTS:
          result->bytes = r.parts.at(index);
          break;
        case DCLG_EDIT_INSERTED:
          result->bytes = r.final_paths->path(r.inserted.at(index));
          break;
        case DCLG_EDIT_REMOVED:
          result->bytes = r.original_paths->path(r.removed.at(index));
          break;
        case DCLG_EDIT_CONFLICT_MEMBERS:
        case DCLG_EDIT_CONFLICT_XREFS:
          {
            auto target = (field == DCLG_EDIT_CONFLICT_MEMBERS ? r.members : r.incoming).at(index);
            result->bytes = r.original_paths->path(target.id);
            if(is_virtual)
              {
                *is_virtual = target.item;
              }
            break;
          }
        default:
          throw std::invalid_argument("unknown structure report field");
        }
      slot = result.release();
      return DCLG_OK;
    });
  }
  dclg_status dclg_structure_edit_translate(const dclg_structure_edit* edit,
                                            dclg_thread_target target, dclg_buffer** out)
  {
    return guarded([&] {
      auto& slot = output(out);
      if(target.is_virtual > 1)
        {
          throw std::invalid_argument("invalid virtual target flag");
        }
      auto path = required(edit).data.translate(text(target.xpath), target.is_virtual != 0);
      if(path)
        {
          slot = new dclg_buffer{ std::move(*path) };
        }
      return DCLG_OK;
    });
  }
  void dclg_structure_edit_release(dclg_structure_edit* edit)
  {
    delete edit;
  }
  dclg_status dclg_document_undo_structure(dclg_document* doc, const dclg_structure_edit* edit)
  {
    return guarded([&] {
      auto& owner = required(doc);
      const auto& result = required(edit).data;
      if(result.archive_inverse)
        {
          result.archive_inverse->undo(required(owner.dclx.get()), result);
        }
      else
        {
          structure::transaction::undo(*owner.value, result);
        }
      return DCLG_OK;
    });
  }
  dclg_status dclg_document_set_thread_id(dclg_document* doc, dclg_thread_target target,
                                          dclg_span id, const dclg_structure_options* opts,
                                          dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      structure::assign(tx, locate(tx, target), false, structure::decimal(text(id)));
    });
  }
  dclg_status dclg_document_clear_thread(dclg_document* doc, dclg_thread_target target,
                                         const dclg_structure_options* opts,
                                         dclg_structure_edit** out)
  {
    return perform(doc, opts, out,
                   [&](auto& tx) { structure::assign(tx, locate(tx, target), false, {}); });
  }
  dclg_status dclg_document_set_xref(dclg_document* doc, dclg_thread_target target, dclg_span id,
                                     const dclg_structure_options* opts, dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      structure::assign(tx, locate(tx, target), true, structure::decimal(text(id)));
    });
  }
  dclg_status dclg_document_clear_xref(dclg_document* doc, dclg_thread_target target,
                                       const dclg_structure_options* opts,
                                       dclg_structure_edit** out)
  {
    return perform(doc, opts, out,
                   [&](auto& tx) { structure::assign(tx, locate(tx, target), true, {}); });
  }
  dclg_status dclg_document_connect(dclg_document* doc, const dclg_thread_target* targets,
                                    size_t count, const dclg_span* merge_into,
                                    const dclg_structure_options* opts, dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      std::vector<structure::target> members;
      if((count && !targets) || count > members.max_size()
         || count > std::numeric_limits<std::size_t>::max() / sizeof(dclg_thread_target))
        {
          throw std::invalid_argument("invalid connection targets");
        }
      members.reserve(count);
      for(size_t i = 0; i < count; ++i)
        {
          members.push_back(locate(tx, targets[i]));
        }
      structure::connect(tx, members,
                         merge_into ? structure::decimal(text(*merge_into)) : std::string{});
    });
  }
  dclg_status dclg_document_rename_thread(dclg_document* doc, dclg_span old_id, dclg_span new_id,
                                          const dclg_structure_options* opts,
                                          dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      structure::rename(tx, structure::decimal(text(old_id)), structure::decimal(text(new_id)));
    });
  }
  dclg_status dclg_document_delete_thread(dclg_document* doc, dclg_span id,
                                          const dclg_structure_options* opts,
                                          dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      structure::replace_component(tx, structure::decimal(text(id)), {});
    });
  }
}

extern "C"
{
  dclg_status dclg_document_group_range(dclg_document* doc, dclg_span start, dclg_span end,
                                        const dclg_structure_options* opts,
                                        dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      const auto& paths = *tx.tree.paths;
      structure::group_range(tx, paths.resolve(text(start)), paths.resolve(text(end)));
    });
  }
  dclg_status dclg_document_ungroup(dclg_document* doc, dclg_span group, uint8_t whole,
                                    const dclg_structure_options* opts, dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [&](auto& tx) {
      if(whole > 1)
        {
          throw std::invalid_argument("invalid whole_thread flag");
        }
      structure::ungroup(tx, tx.tree.paths->resolve(text(group)), whole != 0);
    });
  }
}

struct dclg_structure
{
  dclg_structure_view info;
  std::vector<structure::section> sections;
  std::vector<std::string> paths;
};
extern "C"
{
  dclg_status dclg_document_is_flat(const dclg_document* doc, uint8_t* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      slot = structure::analysis(required(doc).value->threads()).flat;
      return DCLG_OK;
    });
  }
  dclg_status dclg_document_is_nested(const dclg_document* doc, uint8_t* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      slot = structure::analysis(required(doc).value->threads()).nested;
      return DCLG_OK;
    });
  }
  dclg_status dclg_document_structure(const dclg_document* doc, dclg_structure** out)
  {
    return guarded([&] {
      auto& slot = output(out);
      const auto& tree = required(doc).value->threads();
      structure::analysis result(tree);
      auto data = std::make_unique<dclg_structure>();
      data->info = { result.sections.size(), result.max_depth, static_cast<uint8_t>(result.flat),
                     static_cast<uint8_t>(result.nested) };
      // Expand each reported heading once. Parent spans borrow that same path.
      // Account for repeated paths that language bindings copy into their result.
      std::size_t remaining = doclang::native::max_xml_bytes;
      auto charge = [&](std::size_t n) {
        if(n > remaining)
          {
            throw std::invalid_argument("section paths exceed the output limit");
          }
        remaining -= n;
      };
      data->paths.resize(tree.elements.size());
      for(const auto& s : result.sections)
        {
          auto& path = data->paths.at(s.id);
          path = tree.paths->path(s.id);
          charge(path.size());
          charge(data->paths.at(s.parent).size());
          charge(data->paths.at(s.explicit_parent).size());
        }
      data->sections = std::move(result.sections);
      slot = data.release();
      return DCLG_OK;
    });
  }
  dclg_status dclg_structure_get(const dclg_structure* data, dclg_structure_view* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      slot = required(data).info;
      return DCLG_OK;
    });
  }
  dclg_status dclg_structure_section(const dclg_structure* data, size_t index,
                                     dclg_section_link* out)
  {
    return guarded([&] {
      auto& slot = output(out);
      const auto& result = required(data);
      const auto& s = result.sections.at(index);
      slot = { view(result.paths[s.id]),
               view(result.paths[s.parent]),
               view(result.paths[s.explicit_parent]),
               view(s.implicit_reason),
               view(s.diagnostic),
               s.level,
               s.depth,
               s.page,
               static_cast<uint8_t>(s.has_level) };
      return DCLG_OK;
    });
  }
  void dclg_structure_release(dclg_structure* data)
  {
    delete data;
  }
}

extern "C"
{
  dclg_status dclg_document_set_flat(dclg_document* doc, const dclg_structure_options* opts,
                                     dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [](auto& tx) { structure::normalize(tx, false); });
  }
  dclg_status dclg_document_set_nested(dclg_document* doc, const dclg_structure_options* opts,
                                       dclg_structure_edit** out)
  {
    return perform(doc, opts, out, [](auto& tx) { structure::normalize(tx, true); });
  }
}

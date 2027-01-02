#include "internal.h"
#include <doclang/structure/inventory.h>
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
      info->diagnostic = group.diagnostic;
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

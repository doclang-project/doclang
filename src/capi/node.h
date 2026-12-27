#ifndef DOCLANG_CAPI_NODE_H
#define DOCLANG_CAPI_NODE_H
#include "internal.h"

struct dclg_node
{
  std::unique_ptr<doclang::native::dclg_node> value;
  std::size_t references = 1;
};
namespace doclang::capi
{
  inline const native::dclg_node& node(const dclg_node* handle)
  {
    return *required(handle).value;
  }
  inline native::dclg_node& node(dclg_node* handle)
  {
    return *required(handle).value;
  }
}
#endif

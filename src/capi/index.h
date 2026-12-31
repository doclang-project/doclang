#ifndef DOCLANG_CAPI_INDEX_H_
#define DOCLANG_CAPI_INDEX_H_
#include "internal.h"
#include <doclang/index.h>
struct dclg_index
{
  std::shared_ptr<const doclang::native::document_index> data;
};
struct dclg_element
{
  std::shared_ptr<const doclang::native::element_record> data;
};
#endif

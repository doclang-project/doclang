//-*-C++-*-
#ifndef DOCLANG_NATIVE_TOC_H_
#define DOCLANG_NATIVE_TOC_H_

#include <doclang/navigation.h>

namespace doclang::native::toc_detail
{
  inline dclg_document build(const dclg_document& doc, bool with_tables, bool with_pictures)
  {
    auto toc = dclg_document::create_empty(doc.version().value_or(default_doclang_version));
    for(const auto& source :
        headings(doc, { .with_tables = with_tables, .with_pictures = with_pictures }))
      {
        auto entry = toc.root().append_child("heading");
        if(!entry
           || (source.explicit_level
               && !entry.append_attribute("level").set_value(std::to_string(source.level).c_str()))
           || !entry.append_child("href").append_attribute("uri").set_value(source.target.c_str()))
          {
            throw std::bad_alloc();
          }
        append_reading(entry, source.label);
      }
    return toc;
  }
}
#endif

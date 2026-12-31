//-*-C++-*-
#ifndef DOCLANG_NATIVE_TOC_H_
#define DOCLANG_NATIVE_TOC_H_

#include <doclang/navigation.h>

namespace doclang::native::toc_detail
{
  inline dclg_document build(const dclg_document& doc, heading_options options)
  {
    auto toc = dclg_document::create_empty(doc.version().value_or(default_doclang_version));
    for(const auto& source : headings(doc, options))
      {
        // A flat TOC has no enclosing picture or cell to mark scope. When
        // including nested leaves, encode the outline depth so reindexing
        // the sidecar restores the same parentage.
        const auto level = options.with_nested ? source.depth : source.level;
        auto entry = toc.root().append_child("heading");
        if(!entry
           || ((options.with_nested || source.explicit_level)
               && !entry.append_attribute("level").set_value(std::to_string(level).c_str()))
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

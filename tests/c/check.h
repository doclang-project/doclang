#ifndef DOCLANG_C_CHECK_H
#define DOCLANG_C_CHECK_H
#include <doclang.h>
#include <stdio.h>
#include <string.h>

/* Keep checks active when building with NDEBUG. */
#define CHECK(condition)                                                                           \
  do                                                                                               \
    {                                                                                              \
      if(!(condition))                                                                             \
        {                                                                                          \
          fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #condition, dclg_last_error());  \
          return 1;                                                                                \
        }                                                                                          \
    }                                                                                              \
  while(0)

static inline dclg_span span(const char* s)
{
  dclg_span v = { s, s ? strlen(s) : 0 };
  return v;
}
#endif

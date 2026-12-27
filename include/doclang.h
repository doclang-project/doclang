#ifndef DOCLANG_H
#define DOCLANG_H

#include <stddef.h>
#include <stdint.h>

#include <doclang_version.h>

#ifdef _WIN32
#ifdef DCLG_BUILDING
#define DCLG_API __declspec(dllexport)
#else
#define DCLG_API __declspec(dllimport)
#endif
#else
#define DCLG_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#define DCLG_ABI_VERSION 0

  typedef int32_t dclg_status;
#define DCLG_OK 0
#define DCLG_INVALID_ARGUMENT 1
#define DCLG_VERSION_MISMATCH 2
#define DCLG_INVALID_XML 3
#define DCLG_OUT_OF_MEMORY 4
#define DCLG_INTERNAL_ERROR 5

  typedef struct dclg_document dclg_document;
  typedef struct dclg_buffer dclg_buffer;

  DCLG_API uint32_t dclg_abi_version(void);

  /* Borrowed thread-local UTF-8 message. Copy before the next status call. */
  DCLG_API const char* dclg_last_error(void);

  /* Pass the header's ABI, major and minor constants. A failure clears *out.
     A new document has no XML. Serialize access through all aliases. */
  DCLG_API dclg_status dclg_document_create(uint32_t abi, uint32_t major, uint32_t minor,
                                            dclg_document** out);
  DCLG_API dclg_status dclg_document_retain(dclg_document* document);
  DCLG_API void dclg_document_release(dclg_document* document);

  /* Borrow exactly size bytes for the call. A parse failure clears the document. */
  DCLG_API dclg_status dclg_document_read_xml(dclg_document* document, const char* xml,
                                              size_t size);

  /* Transfer one immutable snapshot, independent of subsequent reads or release.
     On failure *out is NULL. The length excludes any terminating zero. */
  DCLG_API dclg_status dclg_document_xml(const dclg_document* document, dclg_buffer** out);
  DCLG_API const char* dclg_buffer_data(const dclg_buffer* buffer);
  DCLG_API size_t dclg_buffer_size(const dclg_buffer* buffer);
  DCLG_API void dclg_buffer_release(dclg_buffer* buffer);

#ifdef __cplusplus
}
#endif

#endif

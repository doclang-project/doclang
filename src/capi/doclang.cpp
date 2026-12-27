#include <doclang.h>

#include <doclang/dclg_document.h>

#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <string_view>

struct dclg_document
{
  doclang::native::dclg_document value;
  std::size_t references = 1;
};

struct dclg_buffer
{
  std::string bytes;
};

namespace
{
  // Even reporting an allocation failure must work without heap storage.
  thread_local char diagnostic[1024] = {};

  dclg_status fail(dclg_status status, std::string_view message) noexcept
  {
    if(message.size() >= sizeof(diagnostic))
      {
        message = "DocLang diagnostic exceeds the message limit";
      }
    std::memcpy(diagnostic, message.data(), message.size());
    diagnostic[message.size()] = '\0';
    return status;
  }

  template <typename Operation> dclg_status guarded(Operation operation) noexcept
  {
    diagnostic[0] = '\0';
    try
      {
        return operation();
      }
    catch(const std::bad_alloc&)
      {
        return fail(DCLG_OUT_OF_MEMORY, "DocLang allocation failed");
      }
    catch(...)
      {
        return fail(DCLG_INTERNAL_ERROR, "unexpected DocLang error");
      }
  }
}

extern "C"
{
  uint32_t dclg_abi_version(void)
  {
    return DCLG_ABI_VERSION;
  }

  const char* dclg_last_error(void)
  {
    return diagnostic;
  }

  dclg_status dclg_document_create(uint32_t abi, uint32_t major, uint32_t minor,
                                   dclg_document** out)
  {
    return guarded([&]() -> dclg_status {
      if(not out)
        {
          return fail(DCLG_INVALID_ARGUMENT, "document output is required");
        }
      *out = nullptr;
      if(abi != DCLG_ABI_VERSION or major != DCLG_VERSION_MAJOR or minor != DCLG_VERSION_MINOR)
        {
          return fail(DCLG_VERSION_MISMATCH, "incompatible DocLang ABI or release");
        }
      *out = new dclg_document;
      return DCLG_OK;
    });
  }

  dclg_status dclg_document_retain(dclg_document* document)
  {
    return guarded([&]() -> dclg_status {
      if(not document)
        {
          return fail(DCLG_INVALID_ARGUMENT, "document is required");
        }
      if(document->references == std::numeric_limits<std::size_t>::max())
        {
          return fail(DCLG_INTERNAL_ERROR, "document reference count exhausted");
        }
      ++document->references;
      return DCLG_OK;
    });
  }

  void dclg_document_release(dclg_document* document)
  {
    if(document and --document->references == 0)
      {
        delete document;
      }
  }

  dclg_status dclg_document_read_xml(dclg_document* document, const char* xml, size_t size)
  {
    return guarded([&]() -> dclg_status {
      if(not document or (not xml and size != 0))
        {
          return fail(DCLG_INVALID_ARGUMENT, "invalid document or XML span");
        }
      if(not document->value.read(std::string_view(xml ? xml : "", size)))
        {
          return fail(DCLG_INVALID_XML, document->value.get_last_error());
        }
      return DCLG_OK;
    });
  }

  dclg_status dclg_document_xml(const dclg_document* document, dclg_buffer** out)
  {
    return guarded([&]() -> dclg_status {
      if(not out)
        {
          return fail(DCLG_INVALID_ARGUMENT, "buffer output is required");
        }
      *out = nullptr;
      if(not document)
        {
          return fail(DCLG_INVALID_ARGUMENT, "document is required");
        }
      *out = new dclg_buffer{ document->value.raw() };
      return DCLG_OK;
    });
  }

  const char* dclg_buffer_data(const dclg_buffer* buffer)
  {
    return buffer ? buffer->bytes.data() : nullptr;
  }

  size_t dclg_buffer_size(const dclg_buffer* buffer)
  {
    return buffer ? buffer->bytes.size() : 0;
  }

  void dclg_buffer_release(dclg_buffer* buffer)
  {
    delete buffer;
  }
}

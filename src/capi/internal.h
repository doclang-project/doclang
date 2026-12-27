#ifndef DOCLANG_CAPI_INTERNAL_H
#define DOCLANG_CAPI_INTERNAL_H

#include <doclang.h>

#include <doclang/dclg_document.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <filesystem>
#include <limits>
#include <new>
#include <string>
#include <string_view>

namespace doclang::native
{
  class package_document;
}

struct dclg_document
{
  std::shared_ptr<doclang::native::dclg_document> value
      = std::make_shared<doclang::native::dclg_document>();
  std::size_t references = 1;
  // A package shares its base document with editing and traversal operations.
  std::shared_ptr<doclang::native::package_document> package;
};

struct dclg_buffer
{
  std::string bytes;
};

namespace doclang::capi
{
  bool read_xml(dclg_document& owner, std::string_view xml);
  native::package_document& package_of(const dclg_document* handle);
  // Even reporting an allocation failure must work without heap storage.
  inline thread_local char diagnostic[1024] = {};

  inline dclg_status fail(dclg_status status, std::string_view message) noexcept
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
    catch(const std::invalid_argument& error)
      {
        return fail(DCLG_INVALID_ARGUMENT, error.what());
      }
    catch(const std::out_of_range& error)
      {
        return fail(DCLG_OUT_OF_RANGE, error.what());
      }
    catch(const std::filesystem::filesystem_error& error)
      {
        return fail(DCLG_IO_ERROR, error.what());
      }
    catch(const std::runtime_error& error)
      {
        return fail(DCLG_INTERNAL_ERROR, error.what());
      }
    catch(...)
      {
        return fail(DCLG_INTERNAL_ERROR, "unexpected DocLang error");
      }
  }

  template <typename T> T& required(T* pointer)
  {
    if(not pointer)
      {
        throw std::invalid_argument("a required handle or output is null");
      }
    return *pointer;
  }

  template <typename T> T& output(T* pointer)
  {
    auto& slot = required(pointer);
    slot = {};
    return slot;
  }

  inline std::string_view bytes(dclg_span value)
  {
    if(not value.data and value.size)
      {
        throw std::invalid_argument("nonempty span requires data");
      }
    return { value.data ? value.data : "", value.size };
  }

  inline std::string_view text(dclg_span value)
  {
    const auto data = bytes(value);
    if(data.find('\0') != std::string_view::npos)
      {
        throw std::invalid_argument("embedded NUL in text");
      }
    return data;
  }

  inline std::optional<std::string> path_filter(const dclg_span* path)
  {
    if(not path)
      {
        return std::nullopt;
      }
    return std::string(text(*path));
  }

  inline dclg_span view(const std::string& value) noexcept
  {
    return { value.data(), value.size() };
  }

  template <typename Operation> dclg_status call(Operation operation) noexcept
  {
    return guarded([&]() -> dclg_status {
      operation();
      return DCLG_OK;
    });
  }

  template <typename T, typename Operation> dclg_status result(T* out, Operation operation) noexcept
  {
    return call([&] {
      auto& slot = output(out);
      slot = operation();
    });
  }

  template <typename Operation>
  dclg_status buffer_result(dclg_buffer** out, Operation operation) noexcept
  {
    return result(out, [&] { return new dclg_buffer{ operation() }; });
  }
  template <typename T> dclg_status retain(T* handle) noexcept
  {
    return guarded([&]() -> dclg_status {
      if(not handle)
        {
          return fail(DCLG_INVALID_ARGUMENT, "handle is required");
        }
      if(handle->references == std::numeric_limits<std::size_t>::max())
        {
          return fail(DCLG_INTERNAL_ERROR, "handle reference count exhausted");
        }
      ++handle->references;
      return DCLG_OK;
    });
  }

  template <typename T> void release(T* handle) noexcept
  {
    if(handle and --handle->references == 0)
      {
        delete handle;
      }
  }

}

#endif

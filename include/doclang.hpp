#ifndef DOCLANG_HPP
#define DOCLANG_HPP

#include <doclang.h>

#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace doclang
{
  class Error : public std::runtime_error
  {
  public:

    Error(dclg_status status, const char* message);
    dclg_status status() const noexcept;

  private:

    dclg_status code;
  };

  class InvalidArgument : public Error
  {
  public:

    using Error::Error;
  };

  class VersionMismatch : public Error
  {
  public:

    using Error::Error;
  };

  class InvalidXml : public Error
  {
  public:

    using Error::Error;
  };

  inline Error::Error(dclg_status status, const char* message)
      : std::runtime_error(message), code(status)
  {
  }

  inline dclg_status Error::status() const noexcept
  {
    return code;
  }

  namespace detail
  {
    inline void check(dclg_status status)
    {
      switch(status)
        {
        case DCLG_OK:
          return;
        case DCLG_INVALID_ARGUMENT:
          throw InvalidArgument(status, dclg_last_error());
        case DCLG_VERSION_MISMATCH:
          throw VersionMismatch(status, dclg_last_error());
        case DCLG_INVALID_XML:
          throw InvalidXml(status, dclg_last_error());
        case DCLG_OUT_OF_MEMORY:
          throw std::bad_alloc();
        default:
          throw Error(status, dclg_last_error());
        }
    }
  }

  // Copies retain the same mutable document. Serialize calls across all aliases.
  class Document
  {
  public:

    Document();
    explicit Document(std::string_view xml);
    Document(const Document& other);
    Document(Document&& other) noexcept;
    Document& operator=(Document other) noexcept;
    ~Document() noexcept;

    /* C interoperability */
    static Document adopt(dclg_document* owned);
    static std::optional<Document> adopt_optional(dclg_document* owned);
    dclg_document* get() const noexcept;

    /* XML */
    void read_xml(std::string_view xml);
    std::string xml() const;

  private:

    explicit Document(dclg_document* owned);

  private:

    dclg_document* handle;
  };

  inline Document::Document() : handle(nullptr)
  {
    detail::check(
        dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &handle));
  }

  inline Document::Document(std::string_view xml) : Document()
  {
    read_xml(xml);
  }

  inline Document::Document(dclg_document* owned) : handle(owned)
  {
    if(not handle)
      {
        throw InvalidArgument(DCLG_INVALID_ARGUMENT, "cannot adopt a null document");
      }
  }

  inline Document Document::adopt(dclg_document* owned)
  {
    return Document(owned);
  }

  inline std::optional<Document> Document::adopt_optional(dclg_document* owned)
  {
    if(not owned)
      {
        return std::nullopt;
      }
    return adopt(owned);
  }

  inline dclg_document* Document::get() const noexcept
  {
    return handle;
  }

  inline Document::Document(const Document& other) : handle(other.handle)
  {
    if(handle)
      {
        detail::check(dclg_document_retain(handle));
      }
  }

  inline Document::Document(Document&& other) noexcept
      : handle(std::exchange(other.handle, nullptr))
  {
  }

  inline Document& Document::operator=(Document other) noexcept
  {
    std::swap(handle, other.handle);
    return *this;
  }

  inline Document::~Document() noexcept
  {
    dclg_document_release(handle);
  }

  inline void Document::read_xml(std::string_view xml)
  {
    detail::check(dclg_document_read_xml(handle, xml.data(), xml.size()));
  }

  inline std::string Document::xml() const
  {
    dclg_buffer* raw = nullptr;
    detail::check(dclg_document_xml(handle, &raw));
    const std::unique_ptr<dclg_buffer, decltype(&dclg_buffer_release)> snapshot(
        raw, dclg_buffer_release);
    return std::string(dclg_buffer_data(snapshot.get()), dclg_buffer_size(snapshot.get()));
  }
}

#endif

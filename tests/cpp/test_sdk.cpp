#include <doclang.hpp>

#include "test_support.h"

#include <string>
#include <type_traits>
#include <utility>

using doclang::Document;

static_assert(std::is_nothrow_move_constructible_v<Document>);
static_assert(std::is_nothrow_move_assignable_v<Document>);
static_assert(std::is_nothrow_destructible_v<Document>);

namespace
{
  void aliases_and_snapshots()
  {
    std::string before;
    {
      Document survivor;
      {
        Document original("<doclang><text>First</text></doclang>");
        before = original.xml();
        Document alias(original);
        survivor = alias;
        alias.read_xml("<doclang><text>Second</text></doclang>");
        CHECK(original.xml() == alias.xml());
        CHECK(original.get() == survivor.get());
      }
      CHECK(survivor.xml() == "<doclang><text>Second</text></doclang>");
    }
    CHECK(before == "<doclang><text>First</text></doclang>");
  }

  void assignment_and_move()
  {
    Document first("<doclang/>");
    auto* handle = first.get();
    auto& self = first;
    first = self;
    CHECK(first.get() == handle);
    first = std::move(self);
    CHECK(first.get() == handle);
    Document moved(std::move(first));
    CHECK(first.get() == nullptr);
    CHECK_THROWS_AS(first.xml(), doclang::InvalidArgument);
    Document last;
    last = std::move(moved);
    CHECK(moved.get() == nullptr);
    CHECK(last.get() == handle);
    first = last;
    CHECK(first.xml() == "<doclang/>");
  }

  void adopt_and_release()
  {
    CHECK_THROWS_AS(Document::adopt(nullptr), doclang::InvalidArgument);
    CHECK(not Document::adopt_optional(nullptr).has_value());
    dclg_document* owned = nullptr;
    CHECK(dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &owned)
          == DCLG_OK);
    auto value = Document::adopt_optional(owned);
    CHECK(value.has_value());
    CHECK(value->xml().empty());
    CHECK(dclg_document_retain(value->get()) == DCLG_OK);
    auto alias = Document::adopt(value->get());
    value.reset();
    alias.read_xml("<doclang/>");
    CHECK(alias.xml() == "<doclang/>");
  }

  void diagnostics_and_recovery()
  {
    CHECK_THROWS_AS(Document("<doclang>"), doclang::InvalidXml);
    Document doc("<doclang/>");
    try
      {
        doc.read_xml("<doclang><text>");
        CHECK(false);
      }
    catch(const doclang::InvalidXml& error)
      {
        CHECK(error.status() == DCLG_INVALID_XML);
        const std::string message = error.what();
        CHECK(not message.empty());
        CHECK(doc.xml().empty());
        doc.read_xml("<doclang/>");
        CHECK(message == error.what());
        CHECK(doc.xml() == "<doclang/>");
      }
    dclg_document* rejected = nullptr;
    CHECK_THROWS_AS(doclang::detail::check(dclg_document_create(
                        DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR + 1, &rejected)),
                    doclang::VersionMismatch);
    CHECK(rejected == nullptr);
  }
}

int main()
{
  return test_support::run({ { "aliases and snapshots", aliases_and_snapshots },
                             { "assignment and move", assignment_and_move },
                             { "adopt and release", adopt_and_release },
                             { "diagnostics and recovery", diagnostics_and_recovery } });
}

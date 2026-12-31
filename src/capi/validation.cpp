#include "node.h"

#include <doclang/dclx_queries.h>
#include <doclang/validation/element.h>
#include <doclang/validation/full.h>

using namespace doclang::capi;
namespace native = doclang::native;

struct dclg_report
{
  native::validation_report data;
  std::string first = data.first_error();
  std::vector<native::diagnostic> issues = data.issues();
};

namespace
{
  native::validation_options options(uint32_t flags)
  {
    if((flags & ~(DCLG_ALLOW_EMPTY_NAMESPACE | DCLG_XSD_ONLY | DCLG_SCHEMATRON_ONLY))
       or ((flags & DCLG_XSD_ONLY) and (flags & DCLG_SCHEMATRON_ONLY)))
      {
        throw std::invalid_argument("unknown or conflicting validation options");
      }
    return { bool(flags & DCLG_ALLOW_EMPTY_NAMESPACE), bool(flags & DCLG_XSD_ONLY),
             bool(flags & DCLG_SCHEMATRON_ONLY) };
  }
  native::validation_options selected(const dclg_validation_options* input)
  {
    if(!input)
      {
        return {};
      }
    if(input->struct_size < sizeof(dclg_validation_options) || input->tolerant > 1)
      {
        throw std::invalid_argument("invalid validation options");
      }
    auto value = options(input->flags);
    value.spec_version = text(input->spec_version);
    value.strict = !input->tolerant;
    return value;
  }
  native::insertion_site site(uint32_t kind, dclg_span xpath)
  {
    std::string path(text(xpath));
    switch(kind)
      {
      case DCLG_APPEND_CHILD:
        return native::insertion_site::append_child(std::move(path));
      case DCLG_PREPEND_CHILD:
        return native::insertion_site::prepend_child(std::move(path));
      case DCLG_BEFORE:
        return native::insertion_site::before(std::move(path));
      case DCLG_AFTER:
        return native::insertion_site::after(std::move(path));
      case DCLG_REPLACE:
        return native::insertion_site::replace(std::move(path));
      default:
        throw std::invalid_argument("unknown insertion site");
      }
  }
}

extern "C"
{
  dclg_status dclg_validate_xml_with(dclg_span xml, const dclg_validation_options* input,
                                     dclg_report** out)
  {
    return result(out, [&] {
      return new dclg_report{ native::validate_doclang_xml(bytes(xml), selected(input)) };
    });
  }
  dclg_status dclx_document_validate_with(const dclx_document* dclx,
                                          const dclg_validation_options* input, dclg_report** out)
  {
    return result(out, [&] {
      return new dclg_report{ native::validate_archive(dclx_of(dclx), selected(input)) };
    });
  }
  dclg_status dclg_document_validate_with(const dclg_document* doc,
                                          const dclg_validation_options* input, dclg_report** out)
  {
    return result(
        out, [&] { return new dclg_report{ required(doc).value->validate(selected(input)) }; });
  }
  dclg_status dclg_report_info(const dclg_report* report, dclg_validation_info* out)
  {
    return call([&] {
      auto& info = output(out);
      const auto& r = required(report);
      const auto& d = r.data;
      info = { view(d.declared), view(d.requested), view(d.effective),
               r.issues.size(),  d.has_declaration, d.loaded,
               d.complete,       d.xsd_checked,     d.rules_checked };
    });
  }
  dclg_status dclg_report_issue(const dclg_report* report, size_t index, dclg_issue* out)
  {
    return call([&] {
      auto& info = output(out);
      const auto& i = required(report).issues.at(index);
      info = { view(i.code),         view(i.severity), view(i.phase),
               view(i.spec_version), view(i.part),     view(i.xpath),
               view(i.message),      i.line,           i.column };
    });
  }
  dclg_status dclg_validate_xml(dclg_span xml, uint32_t flags, dclg_report** out)
  {
    return result(out, [&] {
      return new dclg_report{ native::validate_doclang_xml(bytes(xml), options(flags)) };
    });
  }
  dclg_status dclg_document_validate(const dclg_document* doc, uint32_t flags, dclg_report** out)
  {
    return result(out,
                  [&] { return new dclg_report{ required(doc).value->validate(options(flags)) }; });
  }
  dclg_status dclg_node_validate_local(const dclg_node* element, dclg_report** out)
  {
    return result(out,
                  [&] { return new dclg_report{ native::validate_local_element(node(element)) }; });
  }
  dclg_status dclg_node_validate_in(const dclg_node* element, const dclg_document* doc,
                                    uint32_t kind, dclg_span xpath, dclg_report** out)
  {
    return result(out, [&] {
      return new dclg_report{ native::validate_element_in(node(element), *required(doc).value,
                                                          site(kind, xpath)) };
    });
  }
  dclg_status dclg_report_get(const dclg_report* report, dclg_report_view* out)
  {
    return call([&] {
      auto& info = output(out);
      const auto& r = required(report);
      const auto& data = r.data;
      info = { view(data.scope), view(r.first), data.xsd_errors.size(),
               data.schematron_errors.size(), static_cast<uint8_t>(data.ok()) };
    });
  }
  dclg_status dclg_report_xsd(const dclg_report* report, size_t index, dclg_xsd_issue* out)
  {
    return call([&] {
      auto& issue = output(out);
      const auto& entry = required(report).data.xsd_errors.at(index);
      issue = { entry.line, view(entry.message) };
    });
  }
  dclg_status dclg_report_schematron(const dclg_report* report, size_t index,
                                     dclg_schematron_issue* out)
  {
    return call([&] {
      auto& issue = output(out);
      const auto& entry = required(report).data.schematron_errors.at(index);
      issue = { view(entry.assertion), view(entry.location), view(entry.message) };
    });
  }
  void dclg_report_release(dclg_report* report)
  {
    delete report;
  }
}

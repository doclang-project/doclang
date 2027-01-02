#ifndef DOCLANG_NATIVE_FULL_VALIDATION_H_
#define DOCLANG_NATIVE_FULL_VALIDATION_H_

#include <map>
#include <mutex>
#include <optional>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <libxml/parser.h>
#include <libxml/xmlschemas.h>
#include <libxml/xmlversion.h>

#include <doclang/content.h>
#include <doclang/validation/rules.h>
#include <doclang/validation/schema_data.h>

namespace doclang::native
{
  struct xsd_issue
  {
    int line = 0;
    std::string message;
    std::string xpath;
    int column = 0;
    std::string code = "xsd.invalid";
  };

  struct diagnostic
  {
    std::string code, severity, phase, spec_version, part, xpath, message;
    int line = 0, column = 0;
  };

  struct validation_options
  {
    bool allow_empty_namespace = false;
    bool xsd_only = false;
    bool schematron_only = false;
    std::string spec_version;
    bool strict = true;
    bool local = false;
    std::string part;
  };

  struct validation_report
  {
    /* validation */
    bool ok() const;
    std::vector<diagnostic> issues() const;
    std::string first_error() const;
    std::tuple<bool, std::string> is_valid() const;

    /* state */
    std::vector<xsd_issue> xsd_errors;
    std::vector<validation_issue> schematron_errors;
    std::string scope = "document";
    std::string declared, requested, effective, part;
    bool loaded = false, complete = false, xsd_checked = false, rules_checked = false,
         has_declaration = false;
    std::vector<diagnostic> notices;
  };

  inline std::vector<diagnostic> validation_report::issues() const
  {
    auto result = notices;
    for(const auto& issue : xsd_errors)
      {
        result.push_back({ issue.code, "error", issue.code.starts_with("xml.") ? "load" : "xsd",
                           effective, part, issue.xpath, issue.message, issue.line, issue.column });
      }
    for(const auto& issue : schematron_errors)
      {
        result.push_back({ issue.assertion, "error", "semantic", effective, part, issue.location,
                           issue.message });
      }
    return result;
  }

  inline bool validation_report::ok() const
  {
    return xsd_errors.empty() and schematron_errors.empty()
           && std::none_of(notices.begin(), notices.end(),
                           [](const auto& issue) { return issue.severity == "error"; });
  }

  inline std::string validation_report::first_error() const
  {
    for(const auto& i : notices)
      {
        if(i.severity == "error")
          {
            return i.message;
          }
      }
    if(not xsd_errors.empty())
      {
        const auto& issue = xsd_errors.front();
        return "XSD" + (issue.line > 0 ? " line " + std::to_string(issue.line) : "") + ": "
               + issue.message;
      }
    if(not schematron_errors.empty())
      {
        const auto& issue = schematron_errors.front();
        return "Schematron " + issue.location + ": " + issue.message;
      }
    return "";
  }

  inline std::tuple<bool, std::string> validation_report::is_valid() const
  {
    return { ok(), first_error() };
  }

  namespace validation_detail
  {
    // libxml2 2.12 changed xmlStructuredErrorFunc to take a const xmlError*.
#if LIBXML_VERSION >= 21200
    using xml_error_ptr = const xmlError*;
#else
    using xml_error_ptr = xmlError*;
#endif

    inline void collect_xsd_error(void* context, xml_error_ptr error)
    {
      if(not context or not error)
        {
          return;
        }
      auto& issues = *static_cast<std::vector<xsd_issue>*>(context);
      std::string message = error->message ? error->message : "XML Schema validation failed";
      while(not message.empty() and (message.back() == '\n' or message.back() == '\r'))
        {
          message.pop_back();
        }
      std::string path;
      for(auto node = static_cast<xmlNodePtr>(error->node); node && node->type == XML_ELEMENT_NODE;
          node = node->parent)
        {
          std::size_t position = 1;
          for(auto prev = node->prev; prev; prev = prev->prev)
            {
              if(prev->type == XML_ELEMENT_NODE && xmlStrEqual(node->name, prev->name))
                {
                  ++position;
                }
            }
          path = "/" + std::string(reinterpret_cast<const char*>(node->name)) + "["
                 + std::to_string(position) + "]" + path;
        }
      issues.push_back({ error->line, std::move(message), std::move(path), error->int2,
                         "xsd." + std::to_string(error->code) });
    }

    inline xmlSchemaPtr compiled_schema(doclang_version version)
    {
      using owner = std::unique_ptr<xmlSchema, decltype(&xmlSchemaFree)>;
      static std::map<std::uint32_t, owner> compiled;
      static std::mutex lock;
      std::lock_guard guard(lock);
      auto existing = compiled.find(version.minor);
      if(existing != compiled.end())
        {
          return existing->second.get();
        }
      const auto source = schema_sources[version.minor - 7].xsd;
      auto parser = std::unique_ptr<xmlSchemaParserCtxt, decltype(&xmlSchemaFreeParserCtxt)>(
          xmlSchemaNewMemParserCtxt(source.data(), static_cast<int>(source.size())),
          xmlSchemaFreeParserCtxt);
      if(!parser)
        {
          throw std::runtime_error("could not create DocLang XSD parser");
        }
      owner schema(xmlSchemaParse(parser.get()), xmlSchemaFree);
      if(!schema)
        {
          throw std::runtime_error("could not compile DocLang XSD " + version.to_string());
        }
      return compiled.emplace(version.minor, std::move(schema)).first->second.get();
    }

    inline std::vector<xsd_issue> validate_xsd_xml(std::string_view xml, doclang_version version)
    {
      std::vector<xsd_issue> issues;
      initialize_xml();
      auto document = std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)>(
          xmlReadMemory(xml.data(), static_cast<int>(xml.size()), "doclang.xml", nullptr,
                        XML_PARSE_NONET),
          &xmlFreeDoc);
      if(not document)
        {
          issues.push_back({ 0, "could not parse DocLang XML" });
          return issues;
        }
      auto validator = std::unique_ptr<xmlSchemaValidCtxt, decltype(&xmlSchemaFreeValidCtxt)>(
          xmlSchemaNewValidCtxt(compiled_schema(version)), &xmlSchemaFreeValidCtxt);
      if(not validator)
        {
          throw std::runtime_error("could not create XSD validator");
        }
      xmlSchemaSetValidStructuredErrors(validator.get(), collect_xsd_error, &issues);
      const int result = xmlSchemaValidateDoc(validator.get(), document.get());
      if(result != 0 and issues.empty())
        {
          issues.push_back({ 0, "XML Schema validation failed" });
        }
      return issues;
    }
  }

  inline validation_report validate_doclang_xml(std::string_view xml,
                                                validation_options options = {})
  {
    validation_report report;
    report.requested = options.spec_version;
    report.part = options.part;
    pugi::xml_document document;
    std::string error;
    if(!parse_document(document, xml, error))
      {
        report.xsd_errors.push_back({ 0, error, {}, 0, "xml.parse" });
        return report;
      }
    for(auto child : document.children())
      {
        if(child.type() == pugi::node_doctype)
          {
            report.xsd_errors.push_back(
                { 0,
                  "DTD declarations and entity references are not allowed in DocLang documents",
                  {},
                  0,
                  "xml.dtd" });
            return report;
          }
      }
    report.loaded = true;
    if(!normalize_namespace(document, error))
      {
        report.xsd_errors.push_back({ 0, error, {}, 0, "xml.namespace" });
        return report;
      }
    auto root = document.document_element();
    if(!options.local && std::string_view(root.name()) != "doclang")
      {
        report.xsd_errors.push_back({ 0, "expected a doclang document root", {}, 0, "xml.root" });
        return report;
      }
    auto version = default_doclang_version;
    const auto attr = root.attribute("version");
    report.has_declaration = bool(attr);
    report.declared = attr.value();
    std::optional<doclang_version> declared;
    auto notice = [&](std::string code, std::string message, bool fatal) {
      report.notices.push_back({ std::move(code), fatal ? "error" : "warning", "version",
                                 report.effective, report.part, "/doclang[1]",
                                 std::move(message) });
    };
    if(attr)
      {
        try
          {
            declared = doclang_version::parse(report.declared);
          }
        catch(const std::invalid_argument&)
          {
            notice("version.malformed", "Expected MAJOR.MINOR, found '" + report.declared + "'",
                   true);
            return report;
          }
        version = *declared;
      }
    if(!options.spec_version.empty())
      {
        try
          {
            version = doclang_version::parse(options.spec_version);
          }
        catch(const std::invalid_argument&)
          {
            notice("version.request", "Invalid requested version '" + options.spec_version + "'",
                   true);
            return report;
          }
      }
    bool fallback = false;
    if(!supported_version(version))
      {
        if(options.strict || !options.spec_version.empty())
          {
            notice("version.unsupported", "No DocLang schema for " + version.to_string(), true);
            return report;
          }
        fallback = true;
        version = default_doclang_version;
      }
    report.effective = version.to_string();
    if(fallback)
      {
        notice("version.unsupported",
               "No schema for " + report.declared + ", checked " + report.effective + " only",
               false);
      }
    if(!attr && !options.local)
      {
        notice("version.missing", "Unspecified DocLang version, checked " + report.effective,
               false);
      }
    if(declared && *declared != version && !options.spec_version.empty())
      {
        notice("version.override", "Declared " + report.declared + ", checked " + report.effective,
               false);
      }

    // Only modify a validation copy. Version 0.7 enumerates allowed values.
    const bool absent = validation_detail::namespace_uri(root).empty();
    bool use_copy = absent;
    if(absent)
      {
        auto ns = root.attribute("xmlns");
        if(!ns)
          {
            ns = root.append_attribute("xmlns");
          }
        ns = validation_detail::doclang_namespace.data();
      }
    if(version.minor == 7 && attr && report.declared != "0.7")
      {
        root.attribute("version") = "0.7";
        use_copy = true;
      }
    try
      {
        if(!options.schematron_only)
          {
            if(use_copy)
              {
                report.xsd_errors
                    = validation_detail::validate_xsd_xml(serialize_xml(document), version);
              }
            else
              {
                report.xsd_errors = validation_detail::validate_xsd_xml(xml, version);
              }
            report.xsd_checked = true;
          }
        if(!options.xsd_only)
          {
            const auto rules = schema_sources[version.minor - 7].rules;
            report.schematron_errors = validate_schematron(document, true, version);
            report.rules_checked = validation_detail::supported_rules(rules, version);
            if(!report.rules_checked)
              {
                notice("validation.incomplete",
                       "Unsupported semantic checks for " + report.effective, options.strict);
              }
          }
      }
    catch(const std::runtime_error& failure)
      {
        notice("validation.incomplete", failure.what(), options.strict);
      }
    report.complete = !fallback && (report.xsd_checked || options.schematron_only)
                      && (report.rules_checked || options.xsd_only);
    return report;
  }
}

#endif

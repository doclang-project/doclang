#include <doclang.hpp>
#include <algorithm>
#include <array>
#include <exception>
#include <nanobind/nanobind.h>
#include <nanobind/operators.h>
#include <nanobind/stl/array.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/pair.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/vector.h>

namespace nb = nanobind;
using namespace nb::literals;
using namespace doclang;

namespace
{
  ThreadTarget thread_target(nb::handle value)
  {
    if(PyUnicode_Check(value.ptr()))
      {
        return ThreadTarget(nb::cast<std::string>(value));
      }
    if(!nb::isinstance<ThreadTarget>(value))
      {
        throw nb::type_error("expected an XPath or ThreadTarget");
      }
    return nb::cast<ThreadTarget>(value);
  }
  std::string thread_key(nb::handle value)
  {
    if(!PyLong_CheckExact(value.ptr()) && !PyUnicode_Check(value.ptr()))
      {
        throw nb::type_error("expected an integer or decimal thread ID");
      }
    return nb::cast<std::string>(nb::str(value));
  }
  nb::int_ thread_number(const std::string& id)
  {
    return nb::int_(nb::str(id.c_str()));
  }

  void translate(const std::exception_ptr& error, void*)
  {
    try
      {
        std::rethrow_exception(error);
      }
    catch(const Error& e)
      {
        PyObject* type = PyExc_ValueError;
        if(e.status() == DCLG_OUT_OF_RANGE)
          {
            type = PyExc_IndexError;
          }
        else if(e.status() == DCLG_STALE_CURSOR || e.status() == DCLG_INTERNAL_ERROR)
          {
            type = PyExc_RuntimeError;
          }
        PyErr_SetString(type, e.what());
      }
  }

  // The legacy readers and file writer report failures through last_error().
  template <class Operation> bool succeeded(Operation operation)
  {
    try
      {
        operation();
        return true;
      }
    catch(const InvalidXml&)
      {
        return false;
      }
    catch(const InvalidDclxDocument&)
      {
        return false;
      }
    catch(const IoError&)
      {
        return false;
      }
    catch(const StaleDclxDocument&)
      {
        return false;
      }
  }

  std::string_view bytes(const nb::bytes& data)
  {
    return { static_cast<const char*>(data.data()), data.size() };
  }
  nb::bytes binary(const std::string& data)
  {
    return nb::bytes(data.data(), data.size());
  }

  template <typename T, typename Convert>
  nb::list rows(const std::vector<T>& values, Convert convert)
  {
    nb::list result;
    for(const auto& value : values)
      {
        result.append(convert(value));
      }
    return result;
  }
  nb::list issues(const std::vector<SchematronIssue>& values)
  {
    return rows(values, [](const auto& issue) {
      nb::dict row;
      row["assertion"] = issue.assertion;
      row["location"] = issue.location;
      row["message"] = issue.message;
      return row;
    });
  }

  nb::object box(const std::optional<BoundingBox>& value)
  {
    if(!value)
      {
        return nb::none();
      }
    const auto& b = *value;
    return nb::make_tuple(nb::make_tuple(b[0], b[1]), nb::make_tuple(b[2], b[3]));
  }

  nb::object next_item(Cursor& cursor)
  {
    auto item = cursor.next();
    if(!item)
      {
        throw nb::stop_iteration();
      }
    nb::dict row;
    row["name"] = item->name;
    row["xml"] = item->xml;
    row["text"] = item->text;
    if(!item->xpath)
      {
        return row;
      }
    return nb::make_tuple(*item->xpath, row, item->page, item->bbox);
  }

  nb::list nodes(const DoclangDocument& doc, std::optional<std::string_view> xpath,
                 std::size_t limit, std::size_t max_text_chars)
  {
    return rows(doc.iter_nodes(xpath, limit, max_text_chars), [](const NodeRecord& v) {
      nb::dict row;
      row["xpath"] = v.xpath;
      row["parent_xpath"] = v.parent_xpath;
      row["name"] = v.name;
      row["text"] = v.text;
      row["truncated"] = v.truncated;
      row["page"] = v.page;
      row["bbox"] = box(v.bbox);
      return row;
    });
  }

  template <class T> auto typed_node(nb::module_& module, const char* name)
  {
    nb::class_<T, Node> cls(module, name);
    cls.def("validate_local", &T::validate_local)
        .def("is_valid", &T::is_valid)
        .def("validate_in", &T::validate_in, "document"_a, "site"_a)
        .def("is_valid_in", &T::is_valid_in, "document"_a, "site"_a);
    return cls;
  }

  // Python's zero-based values predate the explicitly numbered C ABI.
  enum class PyElementTag : unsigned
  {
  };
  constexpr std::array ElementTag_values{ std::pair{ "audio", ElementTag::audio },
                                          std::pair{ "bdiv", ElementTag::bdiv },
                                          std::pair{ "bold", ElementTag::bold },
                                          std::pair{ "caption", ElementTag::caption },
                                          std::pair{ "chapter", ElementTag::chapter },
                                          std::pair{ "checkbox", ElementTag::checkbox },
                                          std::pair{ "ched", ElementTag::ched },
                                          std::pair{ "code", ElementTag::code },
                                          std::pair{ "content", ElementTag::content },
                                          std::pair{ "corn", ElementTag::corn },
                                          std::pair{ "cover", ElementTag::cover },
                                          std::pair{ "custom", ElementTag::custom },
                                          std::pair{ "default_resolution",
                                                     ElementTag::default_resolution },
                                          std::pair{ "description", ElementTag::description },
                                          std::pair{ "doclang", ElementTag::doclang },
                                          std::pair{ "ecel", ElementTag::ecel },
                                          std::pair{ "fcel", ElementTag::fcel },
                                          std::pair{ "field_heading", ElementTag::field_heading },
                                          std::pair{ "field_item", ElementTag::field_item },
                                          std::pair{ "field_region", ElementTag::field_region },
                                          std::pair{ "footnote", ElementTag::footnote },
                                          std::pair{ "formula", ElementTag::formula },
                                          std::pair{ "frame", ElementTag::frame },
                                          std::pair{ "group", ElementTag::group },
                                          std::pair{ "handwriting", ElementTag::handwriting },
                                          std::pair{ "head", ElementTag::head },
                                          std::pair{ "heading", ElementTag::heading },
                                          std::pair{ "hint", ElementTag::hint },
                                          std::pair{ "href", ElementTag::href },
                                          std::pair{ "hours", ElementTag::hours },
                                          std::pair{ "index", ElementTag::index },
                                          std::pair{ "italic", ElementTag::italic },
                                          std::pair{ "key", ElementTag::key },
                                          std::pair{ "label", ElementTag::label },
                                          std::pair{ "layer", ElementTag::layer },
                                          std::pair{ "lcel", ElementTag::lcel },
                                          std::pair{ "ldiv", ElementTag::ldiv },
                                          std::pair{ "list", ElementTag::list },
                                          std::pair{ "location", ElementTag::location },
                                          std::pair{ "marker", ElementTag::marker },
                                          std::pair{ "meta", ElementTag::meta },
                                          std::pair{ "minutes", ElementTag::minutes },
                                          std::pair{ "msecs", ElementTag::msecs },
                                          std::pair{ "nl", ElementTag::nl },
                                          std::pair{ "page_break", ElementTag::page_break },
                                          std::pair{ "page_footer", ElementTag::page_footer },
                                          std::pair{ "page_header", ElementTag::page_header },
                                          std::pair{ "picture", ElementTag::picture },
                                          std::pair{ "rhed", ElementTag::rhed },
                                          std::pair{ "rtl", ElementTag::rtl },
                                          std::pair{ "seconds", ElementTag::seconds },
                                          std::pair{ "src", ElementTag::src },
                                          std::pair{ "srow", ElementTag::srow },
                                          std::pair{ "strikethrough", ElementTag::strikethrough },
                                          std::pair{ "subscript", ElementTag::subscript },
                                          std::pair{ "summary", ElementTag::summary },
                                          std::pair{ "superscript", ElementTag::superscript },
                                          std::pair{ "table", ElementTag::table },
                                          std::pair{ "tabular", ElementTag::tabular },
                                          std::pair{ "text", ElementTag::text },
                                          std::pair{ "thread", ElementTag::thread },
                                          std::pair{ "track", ElementTag::track },
                                          std::pair{ "ucel", ElementTag::ucel },
                                          std::pair{ "underline", ElementTag::underline },
                                          std::pair{ "value", ElementTag::value },
                                          std::pair{ "voice", ElementTag::voice },
                                          std::pair{ "xcel", ElementTag::xcel },
                                          std::pair{ "xref", ElementTag::xref },
                                          std::pair{ "redaction", ElementTag::redaction },
                                          std::pair{ "surface", ElementTag::surface } };
  ElementTag to_sdk(PyElementTag value)
  {
    return ElementTag_values.at(static_cast<unsigned>(value)).second;
  }
  enum class PyAttributeName : unsigned
  {
  };
  constexpr std::array AttributeName_values{ std::pair{ "class_", AttributeName::class_ },
                                             std::pair{ "height", AttributeName::height },
                                             std::pair{ "level", AttributeName::level },
                                             std::pair{ "resolution", AttributeName::resolution },
                                             std::pair{ "thread_id", AttributeName::thread_id },
                                             std::pair{ "uri", AttributeName::uri },
                                             std::pair{ "value", AttributeName::value },
                                             std::pair{ "version", AttributeName::version },
                                             std::pair{ "width", AttributeName::width },
                                             std::pair{ "xmlns", AttributeName::xmlns } };
  AttributeName to_sdk(PyAttributeName value)
  {
    return AttributeName_values.at(static_cast<unsigned>(value)).second;
  }
  enum class PyOtslToken : unsigned
  {
  };
  constexpr std::array OtslToken_values{
    std::pair{ "fc", OtslToken::fc }, std::pair{ "ec", OtslToken::ec },
    std::pair{ "ch", OtslToken::ch }, std::pair{ "rh", OtslToken::rh },
    std::pair{ "co", OtslToken::co }, std::pair{ "sr", OtslToken::sr },
    std::pair{ "lc", OtslToken::lc }, std::pair{ "uc", OtslToken::uc },
    std::pair{ "xc", OtslToken::xc }, std::pair{ "nl", OtslToken::nl }
  };
  OtslToken to_sdk(PyOtslToken value)
  {
    return OtslToken_values.at(static_cast<unsigned>(value)).second;
  }
  enum class PyRole : unsigned
  {
  };
  constexpr std::array Role_values{ std::pair{ "SUMMARY", Role::summary },
                                    std::pair{ "TABLE_OF_CONTENTS", Role::table_of_contents },
                                    std::pair{ "CONCEPTS", Role::concepts },
                                    std::pair{ "REFERENCES", Role::references } };
  Role to_sdk(PyRole value)
  {
    return Role_values.at(static_cast<unsigned>(value)).second;
  }

  template <class E, class Values>
  void register_enum(nb::module_& module, const char* name, const Values& values)
  {
    nb::enum_<E> type(module, name);
    for(unsigned i = 0; i < values.size(); ++i)
      {
        type.value(values[i].first, static_cast<E>(i));
      }
    type.def("__int__", [](E value) { return static_cast<unsigned>(value); })
        .def("__index__", [](E value) { return static_cast<unsigned>(value); });
  }

  template <class E, class Values, class Parse>
  void bind_enum(nb::module_& module, const char* name, const Values& values, const char* parser,
                 Parse parse)
  {
    register_enum<E>(module, name, values);
    module.def("xml_name", [](E v) { return xml_name(to_sdk(v)); });
    module.def(parser, [parse, &values](std::string_view input) -> std::optional<E> {
      const auto match = parse(input);
      if(!match)
        {
          return std::nullopt;
        }
      const auto found = std::find_if(values.begin(), values.end(),
                                      [&](const auto& entry) { return entry.second == *match; });
      if(found == values.end())
        {
          throw nb::value_error("unregistered vocabulary value");
        }
      return static_cast<E>(found - values.begin());
    });
  }

  void bind_vocabulary(nb::module_& m)
  {
    nb::class_<Version>(m, "DoclangVersion")
        .def(nb::init<uint32_t, uint32_t>(), "major"_a, "minor"_a)
        .def_static("parse", &Version::parse, "value"_a)
        .def_ro("major", &Version::major)
        .def_ro("minor", &Version::minor)
        .def("__str__", &Version::to_string)
        .def("__repr__", [](const Version& v) { return "DoclangVersion('" + v.to_string() + "')"; })
        .def(nb::self == nb::self)
        .def(nb::self != nb::self)
        .def(nb::self < nb::self)
        .def(nb::self <= nb::self)
        .def(nb::self > nb::self)
        .def(nb::self >= nb::self);
    m.def("_hash", &DoclangXDocument::hash);
    bind_enum<PyElementTag>(m, "ElementTag", ElementTag_values, "element_tag_from_string",
                            &element_tag_from_string);
    bind_enum<PyAttributeName>(m, "AttributeName", AttributeName_values,
                               "attribute_name_from_string", &attribute_name_from_string);
    bind_enum<PyOtslToken>(m, "OtslToken", OtslToken_values, "otsl_token_from_string",
                           &otsl_token_from_string);
    register_enum<PyRole>(m, "DocLangXDocumentRole", Role_values);
  }

  ValidationReport validate(const DoclangDocument& doc, bool allow_empty_namespace, bool xsd_only,
                            bool schematron_only, std::optional<std::string> version, bool strict)
  {
    if(xsd_only && schematron_only)
      {
        // Both legacy switches skip their opposite checks. Keep parse and DTD diagnostics.
        auto report
            = doc.validate({ allow_empty_namespace, false, true, version.value_or(""), strict });
        report.schematron_errors.clear();
        report.rules_checked = false;
        report.complete = false;
        std::erase_if(report.issues, [](const auto& i) { return i.phase == "semantic"; });
        if(report.xsd_errors.empty())
          {
            report.first_message.clear();
          }
        return report;
      }
    return doc.validate(
        { allow_empty_namespace, xsd_only, schematron_only, version.value_or(""), strict });
  }

  nb::list schematron_xml(std::string_view xml, bool allow_empty_namespace)
  {
    const auto report = validate_xml(xml, { allow_empty_namespace, false, true });
    if(!report.xsd_errors.empty())
      {
        throw nb::value_error(report.xsd_errors.front().message.c_str());
      }
    return issues(report.schematron_errors);
  }

  nb::dict head_row(const ElementHead& head)
  {
    nb::dict row;
    row["heading_level"] = head.heading_level;
    row["has_level"] = head.has_level;
    row["thread_id"] = head.thread_id;
    row["label"] = head.label;
    row["has_label"] = head.has_label;
    row["content_layer"] = head.content_layer;
    row["has_layer"] = head.has_layer;
    row["source_uri"] = head.source_uri;
    row["description"] = head.description;
    return row;
  }

  const char* property_name(EditProperty key)
  {
    switch(key)
      {
      case EditProperty::level:
        return "heading_level";
      case EditProperty::description:
        return "description";
      case EditProperty::label:
        return "label";
      }
    throw nb::value_error("unknown edit property");
  }

  void bind_edits(nb::module_& m)
  {
    m.def("canonical_path", &canonical_path, "xpath"_a);
    nb::class_<Edit>(m, "Edit")
        .def_ro("xpath", &Edit::xpath)
        .def_ro("value", &Edit::value)
        .def_prop_ro("property", [](const Edit& edit) { return property_name(edit.property); });
    m.def("HeadingLevel", &Edit::heading_level, "xpath"_a, "level"_a);
    m.def("Description", &Edit::description, "xpath"_a, "text"_a.none());
    m.def("Label", &Edit::label, "xpath"_a, "value"_a.none());
    nb::class_<EditReport>(m, "EditReport")
        .def_ro("revision_before", &EditReport::revision_before)
        .def_ro("revision_after", &EditReport::revision_after)
        .def_ro("annotations_stale", &EditReport::annotations_stale)
        .def_ro("sidecars_stale", &EditReport::sidecars_stale)
        .def_ro("has_inverse", &EditReport::has_inverse)
        .def_prop_ro("changes", [](const EditReport& report) {
          return rows(report.changes, [](const Change& change) {
            nb::dict row;
            row["xpath"] = change.xpath;
            row["property"] = property_name(change.property);
            row["before"] = change.before;
            row["after"] = change.after;
            return row;
          });
        });
  }

  template <class T>
  ElementCursor iterate_elements(const T& doc, std::optional<std::size_t> page,
                                 const std::string& tag, const std::string& kind,
                                 const std::string& within, const std::string& container,
                                 std::size_t start, std::optional<std::size_t> limit,
                                 std::optional<std::size_t> max_text_chars)
  {
    if(page && !*page)
      {
        throw nb::value_error("page numbers start at one");
      }
    return doc.iter_elements(
        { within, container, tag, kind, start, page.value_or(0), limit, max_text_chars });
  }
  template <class T>
  std::vector<HeadingEntry> query_headings(const T& doc, bool with_fields, bool with_furniture,
                                           bool with_tables, bool with_pictures, bool with_nested)
  {
    return doc.headings({ with_fields, with_furniture, with_tables, with_pictures, with_nested });
  }
  void bind_index(nb::module_& m)
  {
    nb::class_<TextRun>(m, "TextRun")
        .def(nb::self == nb::self)
        .def_ro("xpath", &TextRun::xpath)
        .def_ro("start", &TextRun::start)
        .def_ro("end", &TextRun::end);
    nb::class_<ElementStatus>(m, "ElementStatus")
        .def(nb::self == nb::self)
        .def_ro("document_id", &ElementStatus::document_id)
        .def_ro("revision", &ElementStatus::revision)
        .def_ro("emitted", &ElementStatus::emitted)
        .def_ro("next_start", &ElementStatus::next_start)
        .def_ro("complete", &ElementStatus::complete)
        .def_ro("traversal_truncated", &ElementStatus::traversal_truncated)
        .def_ro("text_truncated", &ElementStatus::text_truncated)
        .def_ro("diagnostic", &ElementStatus::diagnostic);
    nb::class_<HeadingEntry>(m, "HeadingEntry")
        .def(nb::self == nb::self)
        .def_ro("xpath", &HeadingEntry::xpath)
        .def_ro("parent_xpath", &HeadingEntry::parent_xpath)
        .def_ro("label", &HeadingEntry::label)
        .def_ro("target", &HeadingEntry::target)
        .def_ro("tag", &HeadingEntry::tag)
        .def_ro("level", &HeadingEntry::level)
        .def_ro("depth", &HeadingEntry::depth)
        .def_ro("page", &HeadingEntry::page)
        .def_ro("has_level", &HeadingEntry::has_level);
    nb::class_<Fragment>(m, "Fragment")
        .def(nb::self == nb::self)
        .def_ro("xpath", &Fragment::xpath)
        .def_ro("order", &Fragment::order)
        .def_ro("page", &Fragment::page)
        .def_ro("is_virtual", &Fragment::is_virtual);
    nb::class_<ThreadTarget>(m, "ThreadTarget")
        .def(nb::init<std::string, bool>(), "xpath"_a, "is_virtual"_a = false)
        .def_ro("xpath", &ThreadTarget::xpath)
        .def_ro("is_virtual", &ThreadTarget::is_virtual)
        .def(nb::self == nb::self);
    nb::class_<ThreadInfo>(m, "ThreadInfo")
        .def_prop_ro("thread_id",
                     [](const ThreadInfo& info) { return thread_number(info.thread_id); })
        .def_ro("host", &ThreadInfo::host)
        .def_ro("first_page", &ThreadInfo::first_page)
        .def_ro("last_page", &ThreadInfo::last_page)
        .def_ro("members", &ThreadInfo::members)
        .def_ro("incoming", &ThreadInfo::incoming)
        .def_ro("diagnostic", &ThreadInfo::diagnostic);
    nb::class_<SectionLink>(m, "SectionLink")
        .def_ro("xpath", &SectionLink::xpath)
        .def_ro("parent_xpath", &SectionLink::parent_xpath)
        .def_ro("explicit_parent_xpath", &SectionLink::explicit_parent_xpath)
        .def_ro("implicit_reason", &SectionLink::implicit_reason)
        .def_ro("diagnostic", &SectionLink::diagnostic)
        .def_ro("level", &SectionLink::level)
        .def_ro("depth", &SectionLink::depth)
        .def_ro("page", &SectionLink::page)
        .def_ro("has_level", &SectionLink::has_level);
    nb::class_<DocumentStructure>(m, "DocumentStructure")
        .def_ro("section_count", &DocumentStructure::section_count)
        .def_ro("max_depth", &DocumentStructure::max_depth)
        .def_ro("is_flat", &DocumentStructure::is_flat)
        .def_ro("is_nested", &DocumentStructure::is_nested)
        .def_ro("sections", &DocumentStructure::sections);
    nb::class_<StructureEdit>(m, "StructureEdit")
        .def_ro("revision_before", &StructureEdit::revision_before)
        .def_ro("revision_after", &StructureEdit::revision_after)
        .def_ro("changed", &StructureEdit::changed)
        .def_ro("preview", &StructureEdit::preview)
        .def_ro("has_inverse", &StructureEdit::has_inverse)
        .def_ro("conflict", &StructureEdit::conflict)
        .def_prop_ro("thread_id",
                     [](const StructureEdit& report) -> nb::object {
                       if(report.thread_id.empty())
                         {
                           return nb::none();
                         }
                       return thread_number(report.thread_id);
                     })
        .def_prop_ro("affected_ids",
                     [](const StructureEdit& report) {
                       nb::list ids;
                       for(auto& id : report.affected_ids())
                         {
                           ids.append(thread_number(id));
                         }
                       return ids;
                     })
        .def_prop_ro("group_paths", &StructureEdit::group_paths)
        .def_prop_ro("affected_parts", &StructureEdit::affected_parts)
        .def_prop_ro("inserted_paths", &StructureEdit::inserted_paths)
        .def_prop_ro("removed_paths", &StructureEdit::removed_paths)
        .def_prop_ro("members", &StructureEdit::members)
        .def_prop_ro("incoming", &StructureEdit::incoming)
        .def(
            "translate",
            [](const StructureEdit& report, nb::handle xpath) {
              return report.translate(thread_target(xpath));
            },
            "xpath"_a);
    nb::class_<LogicalThread>(m, "LogicalThread")
        .def(nb::self == nb::self)
        .def_ro("host", &LogicalThread::host)
        .def_ro("text", &LogicalThread::text)
        .def_ro("thread_id", &LogicalThread::thread_id)
        .def_ro("first_page", &LogicalThread::first_page)
        .def_ro("last_page", &LogicalThread::last_page)
        .def_ro("consistent", &LogicalThread::consistent)
        .def_ro("fragments", &LogicalThread::fragments);
    nb::class_<Element>(m, "Element")
        .def(nb::self == nb::self)
        .def_ro("xpath", &Element::xpath)
        .def_ro("parent_xpath", &Element::parent_xpath)
        .def_ro("container_xpath", &Element::container_xpath)
        .def_ro("surface_xpath", &Element::surface_xpath)
        .def_ro("tag", &Element::tag)
        .def_ro("kind", &Element::kind)
        .def_ro("text", &Element::text)
        .def_ro("marker", &Element::marker)
        .def_ro("diagnostic", &Element::diagnostic)
        .def_ro("order", &Element::order)
        .def_ro("page", &Element::page)
        .def_ro("last_page", &Element::last_page)
        .def_ro("ordinal", &Element::ordinal)
        .def_ro("length", &Element::length)
        .def_ro("is_virtual", &Element::is_virtual)
        .def_ro("container_virtual", &Element::container_virtual)
        .def_ro("truncated", &Element::truncated)
        .def_ro("furniture", &Element::furniture)
        .def_ro("byte_range", &Element::byte_range)
        .def_ro("locations", &Element::locations)
        .def_ro("resolutions", &Element::resolutions)
        .def_prop_ro("bbox", [](const Element& e) { return box(e.bbox); })
        .def_ro("runs", &Element::runs)
        .def_ro("captions", &Element::captions)
        .def_prop_ro("head", [](const Element& e) { return head_row(e.head); })
        .def_prop_ro("heading_level", [](const Element& e) { return e.head.heading_level; })
        .def_prop_ro("thread_id", [](const Element& e) { return e.head.thread_id; })
        .def_prop_ro("has_level", [](const Element& e) { return e.head.has_level; })
        .def_prop_ro("has_label", [](const Element& e) { return e.head.has_label; })
        .def_prop_ro("has_layer", [](const Element& e) { return e.head.has_layer; })
        .def_prop_ro("label", [](const Element& e) { return e.head.label; })
        .def_prop_ro("content_layer", [](const Element& e) { return e.head.content_layer; })
        .def_prop_ro("description", [](const Element& e) { return e.head.description; })
        .def_prop_ro("source_uri", [](const Element& e) { return e.head.source_uri; });
    nb::class_<ElementCursor>(m, "ElementCursor")
        .def(
            "__iter__", [](ElementCursor& c) -> ElementCursor& { return c; },
            nb::rv_policy::reference)
        .def("__next__",
             [](ElementCursor& c) {
               auto item = c.next();
               if(!item)
                 {
                   throw nb::stop_iteration();
                 }
               return std::move(*item);
             })
        .def("status", &ElementCursor::status)
        .def("resume", &ElementCursor::resume, "limit"_a);
    nb::class_<Cell>(m, "Cell")
        .def(nb::self == nb::self)
        .def_ro("xpath", &Cell::xpath)
        .def_ro("fragment_xpath", &Cell::fragment_xpath)
        .def_ro("token", &Cell::token)
        .def_ro("header_role", &Cell::header_role)
        .def_ro("text", &Cell::text)
        .def_ro("anchor_xpath", &Cell::anchor_xpath)
        .def_ro("anchor_row", &Cell::anchor_row)
        .def_ro("anchor_column", &Cell::anchor_column)
        .def_ro("row", &Cell::row)
        .def_ro("column", &Cell::column)
        .def_ro("local_row", &Cell::local_row)
        .def_ro("local_column", &Cell::local_column)
        .def_ro("page", &Cell::page)
        .def_ro("row_span", &Cell::row_span)
        .def_ro("column_span", &Cell::column_span)
        .def_ro("covered", &Cell::covered)
        .def_ro("ambiguous", &Cell::ambiguous)
        .def_ro("components", &Cell::components)
        .def_ro("element", &Cell::element);
    nb::class_<TableView>(m, "TableView")
        .def("cells", &TableView::cells)
        .def("cell_at", &TableView::cell_at, "row"_a, "column"_a)
        .def("position_at", &TableView::position_at, "row"_a, "column"_a)
        .def("headers_at", &TableView::headers_at, "row"_a, "column"_a)
        .def_prop_ro("diagnostics", &TableView::diagnostics)
        .def_prop_ro("fragments", &TableView::fragments)
        .def_prop_ro("rows", [](const TableView& grid) { return grid.info().rows; })
        .def_prop_ro("columns", [](const TableView& grid) { return grid.info().columns; })
        .def_prop_ro("count", [](const TableView& grid) { return grid.info().count; })
        .def_prop_ro("complete", [](const TableView& grid) { return grid.info().complete; })
        .def_prop_ro("combined", [](const TableView& grid) { return grid.info().combined; });
    nb::class_<DocumentIndex>(m, "DocumentIndex")
        .def("table_at", &DocumentIndex::table_at, "xpath"_a, nb::kw_only(), "combined"_a = false)
        .def_prop_ro("document_id", [](const DocumentIndex& d) { return d.info().document_id; })
        .def_prop_ro("revision", [](const DocumentIndex& d) { return d.info().revision; })
        .def_prop_ro("count", [](const DocumentIndex& d) { return d.info().count; })
        .def_prop_ro("bytes", [](const DocumentIndex& d) { return d.info().bytes; })
        .def_prop_ro("complete", [](const DocumentIndex& d) { return d.info().complete; })
        .def_prop_ro("diagnostics", [](const DocumentIndex& d) { return d.diagnostics(); })
        .def("item_text", &DocumentIndex::item_text, "xpath"_a,
             "Read a virtual item at its delimiter XPath, including inline formulas and excluding "
             "the marker.")
        .def("at", &DocumentIndex::at, "xpath"_a, nb::kw_only(), "is_virtual"_a = false)
        .def("span_matches", &DocumentIndex::span_matches, "xpath"_a, "begin"_a, "end"_a, "value"_a,
             nb::kw_only(), "is_virtual"_a = false)
        .def("threads", &DocumentIndex::threads)
        .def("thread_at", &DocumentIndex::thread_at, "host"_a, "thread_id"_a)
        .def("iter_elements", &iterate_elements<DocumentIndex>, nb::kw_only(),
             "page"_a = nb::none(), "tag"_a = "", "kind"_a = "", "within"_a = "",
             "container"_a = "", "start"_a = 0, "limit"_a = nb::none(),
             "max_text_chars"_a = nb::none())
        .def("headings", &query_headings<DocumentIndex>, nb::kw_only(), "with_fields"_a = false,
             "with_furniture"_a = false, "with_tables"_a = false, "with_pictures"_a = false,
             "with_nested"_a = false);
  }

  void bind_document(nb::module_& m)
  {
    bind_edits(m);
    bind_index(m);
    nb::class_<Cursor>(m, "_DoclangIterator")
        .def(
            "__iter__", [](Cursor& c) -> Cursor& { return c; }, nb::rv_policy::reference)
        .def("__next__", &next_item);

    nb::class_<DoclangDocument>(m, "DoclangDocument")
        .def(nb::init<>())
        .def(
            "__init__",
            [](DoclangDocument* self, std::string_view xml) {
              DoclangDocument doc;
              succeeded([&] { doc.read_xml(xml); });
              new(self) DoclangDocument(std::move(doc));
            },
            "dclg"_a)
        .def_static(
            "empty",
            [](nb::object value) {
              if(value.is_none())
                {
                  return DoclangDocument::empty();
                }
              if(nb::isinstance<nb::str>(value))
                {
                  return DoclangDocument::empty(Version::parse(nb::cast<std::string>(value)));
                }
              return DoclangDocument::empty(nb::cast<Version>(value));
            },
            "version"_a = nb::none())
        .def(
            "read_xml",
            [](DoclangDocument& doc, std::string_view xml) {
              return succeeded([&] { doc.read_xml(xml); });
            },
            "dclg"_a)
        .def(
            "read_xml_bytes",
            [](DoclangDocument& doc, nb::bytes xml) {
              return succeeded([&] { doc.read_xml(bytes(xml)); });
            },
            "xml"_a)
        .def("append_child", &DoclangDocument::append_child, "parent_xpath"_a, "node"_a)
        .def("prepend_child", &DoclangDocument::prepend_child, "parent_xpath"_a, "node"_a)
        .def("insert_before", &DoclangDocument::insert_before, "sibling_xpath"_a, "node"_a)
        .def("insert_after", &DoclangDocument::insert_after, "sibling_xpath"_a, "node"_a)
        .def("node_at", &DoclangDocument::node_at, "xpath"_a)
        .def("replace", &DoclangDocument::replace, "xpath"_a, "node"_a)
        .def("iter_elements", &iterate_elements<DoclangDocument>, nb::kw_only(),
             "page"_a = nb::none(), "tag"_a = "", "kind"_a = "", "within"_a = "",
             "container"_a = "", "start"_a = 0, "limit"_a = nb::none(),
             "max_text_chars"_a = nb::none())
        .def("headings", &query_headings<DoclangDocument>, nb::kw_only(), "with_fields"_a = false,
             "with_furniture"_a = false, "with_tables"_a = false, "with_pictures"_a = false,
             "with_nested"_a = false)
        .def(
            "document_index",
            [](const DoclangDocument& d, std::optional<std::size_t> max_elements,
               std::optional<std::size_t> max_bytes) {
              return d.document_index({ max_elements, max_bytes });
            },
            nb::kw_only(), "max_elements"_a = nb::none(), "max_bytes"_a = nb::none())
        .def("revision", &DoclangDocument::revision)
        .def(
            "element_head",
            [](const DoclangDocument& doc, std::string_view xpath) {
              return head_row(doc.element_head(xpath));
            },
            "xpath"_a)
        .def("heading_level", &DoclangDocument::heading_level, "xpath"_a)
        .def("description", &DoclangDocument::description, "xpath"_a)
        .def("label", &DoclangDocument::label, "xpath"_a)
        .def("has_label", &DoclangDocument::has_label, "xpath"_a)
        .def("content_layer", &DoclangDocument::content_layer, "xpath"_a)
        .def("source_uri", &DoclangDocument::source_uri, "xpath"_a)
        .def("thread_id", &DoclangDocument::thread_id, "xpath"_a)
        .def("thread_ids",
             [](const DoclangDocument& doc) {
               nb::list ids;
               for(auto& id : doc.thread_ids())
                 {
                   ids.append(thread_number(id));
                 }
               return ids;
             })
        .def("structure", &DoclangDocument::structure)
        .def("is_flat", &DoclangDocument::is_flat)
        .def("is_nested", &DoclangDocument::is_nested)
        .def(
            "thread_info",
            [](const DoclangDocument& doc, nb::handle id) {
              return doc.thread_info(thread_key(id));
            },
            "id"_a)
        .def("set_label", &DoclangDocument::set_label, "xpath"_a, "value"_a.none())
        .def(
            "apply_edits",
            [](DoclangDocument& doc, const std::vector<Edit>& edits,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact) {
              return doc.apply_edits(edits, { expected_revision, keep_inverse, exact });
            },
            "edits"_a, nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true)
        .def(
            "set_thread_id",
            [](DoclangDocument& doc, nb::handle xpath, nb::handle id,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              return doc.set_thread_id(
                  thread_target(xpath), thread_key(id),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "xpath"_a, "id"_a, nb::kw_only(), "expected_revision"_a = nb::none(),
            "keep_inverse"_a = false, "exact"_a = true, "preview"_a = false)
        .def(
            "clear_thread",
            [](DoclangDocument& doc, nb::handle xpath, std::optional<std::size_t> expected_revision,
               bool keep_inverse, bool exact, bool preview) {
              return doc.clear_thread(
                  thread_target(xpath),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "xpath"_a, nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true, "preview"_a = false)
        .def(
            "set_xref",
            [](DoclangDocument& doc, nb::handle xpath, nb::handle id,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              return doc.set_xref(
                  thread_target(xpath), thread_key(id),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "xpath"_a, "id"_a, nb::kw_only(), "expected_revision"_a = nb::none(),
            "keep_inverse"_a = false, "exact"_a = true, "preview"_a = false)
        .def(
            "clear_xref",
            [](DoclangDocument& doc, nb::handle xpath, std::optional<std::size_t> expected_revision,
               bool keep_inverse, bool exact, bool preview) {
              return doc.clear_xref(
                  thread_target(xpath),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "xpath"_a, nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true, "preview"_a = false)
        .def(
            "rename_thread",
            [](DoclangDocument& doc, nb::handle old_id, nb::handle new_id,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              return doc.rename_thread(
                  thread_key(old_id), thread_key(new_id),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "old_id"_a, "new_id"_a, nb::kw_only(), "expected_revision"_a = nb::none(),
            "keep_inverse"_a = false, "exact"_a = true, "preview"_a = false)
        .def(
            "delete_thread",
            [](DoclangDocument& doc, nb::handle id, std::optional<std::size_t> expected_revision,
               bool keep_inverse, bool exact, bool preview) {
              return doc.delete_thread(
                  thread_key(id),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "id"_a, nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true, "preview"_a = false)
        .def(
            "connect",
            [](DoclangDocument& doc, nb::iterable xpaths, nb::handle merge_into,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              std::vector<ThreadTarget> targets;
              for(auto part : xpaths)
                {
                  targets.push_back(thread_target(part));
                }
              auto key = merge_into.is_none() ? std::string{} : thread_key(merge_into);
              return doc.connect(
                  targets,
                  merge_into.is_none() ? std::nullopt : std::optional<std::string_view>(key),
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "xpaths"_a, nb::kw_only(), "merge_into"_a = nb::none(),
            "expected_revision"_a = nb::none(), "keep_inverse"_a = false, "exact"_a = true,
            "preview"_a = false)
        .def(
            "group_range",
            [](DoclangDocument& doc, std::string_view start_xpath, std::string_view end_xpath,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              return doc.group_range(
                  start_xpath, end_xpath,
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "start_xpath"_a, "end_xpath"_a, nb::kw_only(), "expected_revision"_a = nb::none(),
            "keep_inverse"_a = false, "exact"_a = true, "preview"_a = false)
        .def(
            "ungroup",
            [](DoclangDocument& doc, std::string_view group_xpath, bool whole_thread,
               std::optional<std::size_t> expected_revision, bool keep_inverse, bool exact,
               bool preview) {
              return doc.ungroup(
                  group_xpath, whole_thread,
                  StructureOptions{ expected_revision, keep_inverse, exact, preview });
            },
            "group_xpath"_a, nb::kw_only(), "whole_thread"_a = false,
            "expected_revision"_a = nb::none(), "keep_inverse"_a = false, "exact"_a = true,
            "preview"_a = false)
        .def(
            "set_flat",
            [](DoclangDocument& doc, std::optional<std::size_t> expected_revision,
               bool keep_inverse, bool exact, bool preview, bool repair) {
              return doc.set_flat(StructureOptions{ expected_revision, keep_inverse, exact, preview,
                                                    false, repair });
            },
            nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true, "preview"_a = false, "repair"_a = false)
        .def(
            "set_nested",
            [](DoclangDocument& doc, std::optional<std::size_t> expected_revision,
               bool keep_inverse, bool exact, bool preview, bool strict, bool repair) {
              return doc.set_nested(StructureOptions{ expected_revision, keep_inverse, exact,
                                                      preview, strict, repair });
            },
            nb::kw_only(), "expected_revision"_a = nb::none(), "keep_inverse"_a = false,
            "exact"_a = true, "preview"_a = false, "strict"_a = false, "repair"_a = false)
        .def("undo", nb::overload_cast<const EditReport&>(&DoclangDocument::undo), "report"_a)
        .def("undo", nb::overload_cast<const StructureEdit&>(&DoclangDocument::undo), "report"_a)
        .def("set_heading_level", &DoclangDocument::set_heading_level, "xpath"_a, "level"_a)
        .def("set_description", &DoclangDocument::set_description, "xpath"_a, "text"_a.none())
        .def("set_picture_tabular", &DoclangDocument::set_picture_tabular, "xpath"_a,
             "table"_a.none())
        .def("set_picture_classification", &DoclangDocument::set_picture_classification, "xpath"_a,
             "picture_class"_a, "label"_a = nb::none())
        .def("delete", &DoclangDocument::erase, "xpath"_a)
        .def("validate", &validate, "allow_empty_namespace"_a = false, "xsd_only"_a = false,
             "schematron_only"_a = false, "spec_version"_a = nb::none(), "strict"_a = true)
        .def(
            "is_valid",
            [](const DoclangDocument& doc, bool ns, bool xsd, bool sch,
               std::optional<std::string> version,
               bool strict) { return validate(doc, ns, xsd, sch, version, strict).is_valid(); },
            "allow_empty_namespace"_a = false, "xsd_only"_a = false, "schematron_only"_a = false,
            "spec_version"_a = nb::none(), "strict"_a = true)
        .def("valid", &DoclangDocument::valid)
        .def("version", &DoclangDocument::version)
        .def("xml", &DoclangDocument::xml)
        .def("xml_bytes", [](const DoclangDocument& doc) { return binary(doc.xml()); })
        .def("last_error", &DoclangDocument::last_error)
        .def("at", &DoclangDocument::at, nb::kw_only(), "xpath"_a, "mode"_a = "auto")
        .def(
            "bounding_box",
            [](const DoclangDocument& doc, std::string_view path) {
              return box(doc.bounding_box(path));
            },
            "xpath"_a)
        .def(
            "quad",
            [](const DoclangDocument& doc, std::string_view xpath) -> nb::object {
              if(auto q = doc.quad(xpath))
                {
                  return nb::make_tuple((*q)[0], (*q)[1], (*q)[2], (*q)[3]);
                }
              return nb::none();
            },
            "xpath"_a,
            "Return four raw (x, y) pairs in clockwise reading order, or None for a box or no "
            "location.")
        .def("set_quad", &DoclangDocument::set_quad, "xpath"_a, "points"_a.none(), nb::kw_only(),
             "resolutions"_a = nb::none(),
             "Set a DocLang 0.12 quad in clockwise order or clear a quad with None. "
             "Omit resolutions to preserve existing quad scales or use the document defaults.")
        .def("page_number", &DoclangDocument::page_number, "xpath"_a)
        .def("iterate_items", &DoclangDocument::iterate_items, "xpath"_a = nb::none())
        .def("iterate_items_on_page", &DoclangDocument::iterate_items_on_page, "page_no"_a)
        .def("iter_nodes", &nodes, "xpath"_a = nb::none(), "limit"_a = 1000,
             "max_text_chars"_a = 65536)
        .def("__iter__", &DoclangDocument::children)
        .def(
            "schematron_errors",
            [](const DoclangDocument& doc, bool ns) {
              if(!doc.valid())
                {
                  throw nb::value_error("cannot validate an invalid DocLang document");
                }
              return issues(doc.schematron_errors(ns));
            },
            "allow_empty_namespace"_a = false);
  }

  void bind_validation(nb::module_& m)
  {
    nb::class_<ValidationReport>(m, "ValidationReport")
        .def_ro("scope", &ValidationReport::scope)
        .def_ro("declared_version", &ValidationReport::declared_version)
        .def_ro("requested_version", &ValidationReport::requested_version)
        .def_ro("effective_version", &ValidationReport::effective_version)
        .def_ro("loaded", &ValidationReport::loaded)
        .def_ro("complete", &ValidationReport::complete)
        .def_ro("xsd_checked", &ValidationReport::xsd_checked)
        .def_ro("rules_checked", &ValidationReport::rules_checked)
        .def_prop_ro("issues",
                     [](const ValidationReport& r) {
                       return rows(r.issues, [](const Issue& i) {
                         nb::dict row;
                         row["code"] = i.code;
                         row["severity"] = i.severity;
                         row["phase"] = i.phase;
                         row["spec_version"] = i.spec_version;
                         row["part"] = i.part;
                         row["xpath"] = i.xpath;
                         row["line"] = i.line ? nb::cast(i.line) : nb::none();
                         row["column"] = i.column ? nb::cast(i.column) : nb::none();
                         row["message"] = i.message;
                         return row;
                       });
                     })
        .def_prop_ro("xsd_errors",
                     [](const ValidationReport& r) {
                       return rows(r.xsd_errors, [](const auto& issue) {
                         nb::dict row;
                         row["line"] = issue.line;
                         row["message"] = issue.message;
                         return row;
                       });
                     })
        .def_prop_ro("schematron_errors",
                     [](const ValidationReport& r) { return issues(r.schematron_errors); })
        .def("ok", &ValidationReport::ok)
        .def("first_error", &ValidationReport::first_error);
    m.def(
        "validate_xml",
        [](nb::bytes xml, std::optional<std::string> version, bool strict) {
          return validate_xml(std::string_view(xml.c_str(), xml.size()),
                              { .spec_version = version.value_or(""), .strict = strict });
        },
        "xml"_a, "spec_version"_a = nb::none(), "strict"_a = true);

    m.def(
        "_schematron_errors_xml",
        [](std::string_view xml, bool ns) { return schematron_xml(xml, ns); }, "xml"_a,
        "allow_empty_namespace"_a = false);
    m.def(
        "_schematron_errors_xml",
        [](nb::bytes xml, bool ns) { return schematron_xml(bytes(xml), ns); }, "xml"_a,
        "allow_empty_namespace"_a = false);
    nb::class_<InsertionSite>(m, "InsertionSite")
        .def_static("append_child", &InsertionSite::append_child, "parent_xpath"_a)
        .def_static("prepend_child", &InsertionSite::prepend_child, "parent_xpath"_a)
        .def_static("before", &InsertionSite::before, "sibling_xpath"_a)
        .def_static("after", &InsertionSite::after, "sibling_xpath"_a)
        .def_static("replace", &InsertionSite::replace, "xpath"_a);
  }

  void bind_nodes(nb::module_& m)
  {
    nb::class_<Node>(m, "DoclangNode")
        .def_static("element", nb::overload_cast<std::string_view>(&Node::element), "name"_a)
        .def_static(
            "element", [](PyElementTag tag) { return Node::element(to_sdk(tag)); }, "tag"_a)
        .def_static("from_xml", &Node::from_xml, "fragment"_a)
        .def("name", &Node::name)
        .def("to_xml", &Node::to_xml)
        .def("set_attribute",
             nb::overload_cast<std::string_view, std::string_view>(&Node::set_attribute), "name"_a,
             "value"_a)
        .def(
            "set_attribute",
            [](Node& n, PyAttributeName key, std::string_view value) {
              n.set_attribute(to_sdk(key), value);
            },
            "name"_a, "value"_a)
        .def("remove_attribute", nb::overload_cast<std::string_view>(&Node::remove_attribute),
             "name"_a)
        .def(
            "remove_attribute",
            [](Node& n, PyAttributeName key) { n.remove_attribute(to_sdk(key)); }, "name"_a)
        .def("validate_in", &Node::validate_in, "document"_a, "site"_a)
        .def("is_valid_in", &Node::is_valid_in, "document"_a, "site"_a)
        .def("set_text", &Node::set_text, "text"_a)
        .def("append_text", &Node::append_text, "text"_a)
        .def("append_child", &Node::append_child, "child"_a)
        .def("prepend_child", &Node::prepend_child, "child"_a)
        .def("insert_before", &Node::insert_before, "child_xpath"_a, "sibling"_a)
        .def("insert_after", &Node::insert_after, "child_xpath"_a, "sibling"_a);
    typed_node<Text>(m, "DoclangTextNode").def(nb::init<std::string_view>(), "text"_a = "");
    typed_node<Formula>(m, "DoclangFormulaNode").def(nb::init<std::string_view>(), "text"_a = "");
    typed_node<Heading>(m, "DoclangHeadingNode")
        .def(nb::init<std::string_view, std::size_t>(), "text"_a = "", "level"_a = 1);
    typed_node<Footnote>(m, "DoclangFootnoteNode").def(nb::init<std::string_view>(), "text"_a = "");
    typed_node<FieldRegion>(m, "DoclangFieldRegionNode").def(nb::init<>());
    typed_node<FieldItem>(m, "DoclangFieldItemNode").def(nb::init<>());
    typed_node<Picture>(m, "DoclangPictureNode")
        .def(nb::init<std::string_view>(), "src"_a = "")
        .def("set_src", &Picture::set_src, "uri"_a)
        .def("set_caption", &Picture::set_caption, "text"_a)
        .def("set_tabular", &Picture::set_tabular, "table"_a);
    typed_node<List>(m, "DoclangListNode")
        .def(nb::init<std::string_view>(), "kind"_a = "unordered")
        .def("item_count", &List::item_count)
        .def("append_item", &List::append_item, "content"_a)
        .def("insert_item", &List::insert_item, "index"_a, "content"_a)
        .def("append_item_text", &List::append_item_text, "text"_a)
        .def("insert_item_text", &List::insert_item_text, "index"_a, "text"_a)
        .def("append_to_item", &List::append_to_item, "index"_a, "content"_a)
        .def("delete_item", &List::delete_item, "index"_a);
    typed_node<Table>(m, "DoclangTableNode")
        .def(nb::init<std::size_t, std::size_t>(), "rows"_a, "columns"_a)
        .def("set_caption", &Table::set_caption, "text"_a)
        .def("row_count", &Table::row_count)
        .def("column_count", &Table::column_count)
        .def("insert_row", &Table::insert_row, "index"_a)
        .def("delete_row", &Table::delete_row, "index"_a)
        .def("insert_column", &Table::insert_column, "index"_a)
        .def("delete_column", &Table::delete_column, "index"_a)
        .def("append_to_cell", &Table::append_to_cell, "row"_a, "column"_a, "content"_a)
        .def("set_cell", &Table::set_cell, "row"_a, "column"_a, "content"_a)
        .def("clear_cell", &Table::clear_cell, "row"_a, "column"_a);
  }

  nb::dict record(const PropertyRecord& v)
  {
    nb::dict row;
    row["type"] = v.type;
    row["xpath"] = v.xpath;
    row["label"] = v.label;
    row["confidence"] = v.confidence;
    return row;
  }
  nb::list properties(const std::vector<PropertyRecord>& records)
  {
    return rows(records, [](const auto& value) { return record(value); });
  }
  nb::dict record(const EntityRecord& v)
  {
    nb::dict row;
    row["type"] = v.type;
    row["subtype"] = v.subtype;
    row["name"] = v.name;
    row["ehash"] = v.ehash;
    row["count"] = v.count;
    return row;
  }
  nb::list entities(const std::vector<EntityRecord>& records)
  {
    return rows(records, [](const auto& value) { return record(value); });
  }
  nb::dict record(const InstanceRecord& v)
  {
    nb::dict row;
    row["type"] = v.type;
    row["subtype"] = v.subtype;
    row["xpath"] = v.xpath;
    row["conf"] = v.conf;
    row["ehash"] = v.ehash;
    row["ihash"] = v.ihash;
    row["char_i"] = v.char_i;
    row["char_j"] = v.char_j;
    row["name"] = v.name;
    row["original"] = v.original;
    return row;
  }
  nb::list instances(const std::vector<InstanceRecord>& records)
  {
    return rows(records, [](const auto& value) { return record(value); });
  }
  nb::dict record(const RelationRecord& v)
  {
    nb::dict row;
    row["name"] = v.name;
    row["conf"] = v.conf;
    row["hash_i"] = v.hash_i;
    row["hash_j"] = v.hash_j;
    return row;
  }
  nb::list relations(const std::vector<RelationRecord>& records)
  {
    return rows(records, [](const auto& value) { return record(value); });
  }

  template <class T> T field(const nb::dict& row, const char* name)
  {
    if(!row.contains(name))
      {
        throw nb::key_error(name);
      }
    T value;
    if(!nb::try_cast(row[name], value))
      {
        throw nb::type_error(("invalid annotation field: " + std::string(name)).c_str());
      }
    return value;
  }

  template <class Record>
  std::vector<Record> parse_rows(const std::vector<nb::dict>& rows,
                                 Record (*parse)(const nb::dict&))
  {
    std::vector<Record> values;
    values.reserve(rows.size());
    for(const auto& row : rows)
      {
        values.push_back(parse(row));
      }
    return values;
  }

  PropertyRecord parse_property(const nb::dict& row)
  {
    PropertyRecord value{ field<std::string>(row, "type"), field<std::string>(row, "xpath"),
                          field<std::string>(row, "label"), field<float>(row, "confidence") };
    if(row.size() != 4)
      {
        throw nb::value_error("unexpected fields in property record");
      }
    return value;
  }

  InstanceRecord parse_instance(const nb::dict& row)
  {
    InstanceRecord value{
      field<std::string>(row, "type"),     field<std::string>(row, "subtype"),
      field<std::string>(row, "xpath"),    field<float>(row, "conf"),
      field<std::uint64_t>(row, "ehash"),  field<std::uint64_t>(row, "ihash"),
      field<std::uint64_t>(row, "char_i"), field<std::uint64_t>(row, "char_j"),
      field<std::string>(row, "name"),     field<std::string>(row, "original")
    };
    if(row.size() != 10)
      {
        throw nb::value_error("unexpected fields in instance record");
      }
    return value;
  }

  EntityRecord parse_entity(const nb::dict& row)
  {
    EntityRecord value{ field<std::string>(row, "type"), field<std::string>(row, "subtype"),
                        field<std::string>(row, "name"), field<std::uint64_t>(row, "ehash"),
                        field<std::uint32_t>(row, "count") };
    if(row.size() != 5)
      {
        throw nb::value_error("unexpected fields in entity record");
      }
    return value;
  }

  RelationRecord parse_relation(const nb::dict& row)
  {
    RelationRecord value{ field<std::string>(row, "name"), field<float>(row, "conf"),
                          field<std::uint64_t>(row, "hash_i"),
                          field<std::uint64_t>(row, "hash_j") };
    if(row.size() != 4)
      {
        throw nb::value_error("unexpected fields in relation record");
      }
    return value;
  }

  void bind_annotation_edits(nb::class_<DoclangXDocument, DoclangDocument>& cls)
  {
    cls.def(
           "set_properties",
           [](DoclangXDocument& doc, const std::vector<nb::dict>& rows) {
             doc.set_properties(parse_rows(rows, parse_property));
           },
           "rows"_a)
        .def(
            "append_property",
            [](DoclangXDocument& doc, const nb::dict& row) {
              doc.append_property(parse_property(row));
            },
            "row"_a)
        .def(
            "update_property",
            [](DoclangXDocument& doc, std::size_t index, const nb::dict& row) {
              doc.update_property(index, parse_property(row));
            },
            "index"_a, "row"_a)
        .def("delete_property", &DoclangXDocument::delete_property, "index"_a);
    cls.def(
           "set_instances",
           [](DoclangXDocument& doc, const std::vector<nb::dict>& rows) {
             doc.set_instances(parse_rows(rows, parse_instance));
           },
           "rows"_a)
        .def(
            "append_instance",
            [](DoclangXDocument& doc, const nb::dict& row) {
              doc.append_instance(parse_instance(row));
            },
            "row"_a)
        .def(
            "update_instance",
            [](DoclangXDocument& doc, std::size_t index, const nb::dict& row) {
              doc.update_instance(index, parse_instance(row));
            },
            "index"_a, "row"_a)
        .def("delete_instance", &DoclangXDocument::delete_instance, "index"_a);
    cls.def(
           "set_entities",
           [](DoclangXDocument& doc, const std::vector<nb::dict>& rows) {
             doc.set_entities(parse_rows(rows, parse_entity));
           },
           "rows"_a)
        .def(
            "append_entity",
            [](DoclangXDocument& doc, const nb::dict& row) {
              doc.append_entity(parse_entity(row));
            },
            "row"_a)
        .def(
            "update_entity",
            [](DoclangXDocument& doc, std::size_t index, const nb::dict& row) {
              doc.update_entity(index, parse_entity(row));
            },
            "index"_a, "row"_a)
        .def("delete_entity", &DoclangXDocument::delete_entity, "index"_a);
    cls.def(
           "set_relations",
           [](DoclangXDocument& doc, const std::vector<nb::dict>& rows) {
             doc.set_relations(parse_rows(rows, parse_relation));
           },
           "rows"_a)
        .def(
            "append_relation",
            [](DoclangXDocument& doc, const nb::dict& row) {
              doc.append_relation(parse_relation(row));
            },
            "row"_a)
        .def(
            "update_relation",
            [](DoclangXDocument& doc, std::size_t index, const nb::dict& row) {
              doc.update_relation(index, parse_relation(row));
            },
            "index"_a, "row"_a)
        .def("delete_relation", &DoclangXDocument::delete_relation, "index"_a);
  }

  void bind_queries(nb::class_<DoclangXDocument, DoclangDocument>& cls)
  {
    cls.def("properties", [](const DoclangXDocument& p) { return properties(p.properties()); })
        .def(
            "query_properties",
            [](const DoclangXDocument& p, std::string type, std::string label, std::string xpath,
               float min_conf) {
              return properties(p.query_properties({ type, label, xpath, min_conf }));
            },
            "type"_a = "", "label"_a = "", "xpath"_a = "", "min_conf"_a = 0.0f);
    cls.def("entities", [](const DoclangXDocument& p) { return entities(p.entities()); })
        .def(
            "query_entities",
            [](const DoclangXDocument& p, std::string type, std::string subtype, std::string name,
               std::string name_contains, std::size_t min_count) {
              return entities(p.query_entities({ type, subtype, name, name_contains, min_count }));
            },
            "type"_a = "", "subtype"_a = "", "name"_a = "", "name_contains"_a = "",
            "min_count"_a = 0);
    cls.def("instances", [](const DoclangXDocument& p) { return instances(p.instances()); })
        .def(
            "query_instances",
            [](const DoclangXDocument& p, std::string type, std::string subtype, std::string name,
               std::string name_contains, std::string xpath, float min_conf,
               std::uint64_t entity_hash) {
              return instances(p.query_instances(
                  { type, subtype, name, name_contains, xpath, min_conf, entity_hash }));
            },
            "type"_a = "", "subtype"_a = "", "name"_a = "", "name_contains"_a = "", "xpath"_a = "",
            "min_conf"_a = 0.0f, "entity_hash"_a = 0);
    cls.def("relations", [](const DoclangXDocument& p) { return relations(p.relations()); })
        .def(
            "query_relations",
            [](const DoclangXDocument& p, std::string name, std::string name_contains,
               float min_conf, std::uint64_t hash_i, std::uint64_t hash_j) {
              return relations(
                  p.query_relations({ name, name_contains, min_conf, hash_i, hash_j }));
            },
            "name"_a = "", "name_contains"_a = "", "min_conf"_a = 0.0f, "hash_i"_a = 0,
            "hash_j"_a = 0);
  }

  nb::object part_info(const std::optional<PartInfo>& info)
  {
    if(!info)
      {
        return nb::none();
      }
    nb::dict row;
    row["part_path"] = info->part_path;
    row["name"] = info->name;
    row["mimetype"] = info->mimetype;
    row["metadata_path"] = info->metadata_path;
    row["size"] = info->size;
    row["compressed_size"] = info->compressed_size;
    row["crc32"] = info->crc32;
    row["compression_method"] = info->compression_method;
    return row;
  }

  using Source = std::optional<nb::bytes>;
  using Mime = std::optional<std::string>;
  DoclangXDocument make_dclx(std::optional<std::string_view> xml, Source source, const Mime& mime,
                             const Mime& name)
  {
    if(source.has_value() != mime.has_value() || (name && !source))
      {
        throw nb::value_error("source and source_mimetype must be supplied together");
      }
    DoclangXDocument dclx;
    if(source)
      {
        dclx.set_source(bytes(*source), *mime, name);
      }
    if(xml)
      {
        succeeded([&] { dclx.read_xml(*xml); });
      }
    return dclx;
  }

  void bind_dclx(nb::module_& m)
  {
    nb::class_<ArchiveLimits>(m, "ArchiveLimits")
        .def(nb::init<>())
        .def_rw("max_archive_bytes", &ArchiveLimits::max_archive_bytes)
        .def_rw("max_entries", &ArchiveLimits::max_entries)
        .def_rw("max_entry_bytes", &ArchiveLimits::max_entry_bytes)
        .def_rw("max_total_bytes", &ArchiveLimits::max_total_bytes)
        .def_rw("max_compression_ratio", &ArchiveLimits::max_compression_ratio);
    nb::class_<DoclangXDocument, DoclangDocument> cls(m, "DocLangXDocument");
    cls.def(
           "__init__",
           [](DoclangXDocument* self, Source source, const Mime& mime, const Mime& name) {
             new(self) DoclangXDocument(make_dclx(std::nullopt, source, mime, name));
           },
           nb::kw_only(), "source"_a = nb::none(), "source_mimetype"_a = nb::none(),
           "source_name"_a = nb::none())
        .def(
            "__init__",
            [](DoclangXDocument* self, std::string_view xml, Source source, const Mime& mime,
               const Mime& name) {
              new(self) DoclangXDocument(make_dclx(xml, source, mime, name));
            },
            "xml"_a, nb::kw_only(), "source"_a = nb::none(), "source_mimetype"_a = nb::none(),
            "source_name"_a = nb::none())
        .def(
            "__init__",
            [](DoclangXDocument* self, const DoclangDocument& doc, Source source, const Mime& mime,
               const Mime& name) {
              new(self) DoclangXDocument(make_dclx(doc.xml(), source, mime, name));
            },
            "dclg"_a, nb::kw_only(), "source"_a = nb::none(), "source_mimetype"_a = nb::none(),
            "source_name"_a = nb::none())
        .def("has_source", &DoclangXDocument::has_source)
        .def("get_source",
             [](const DoclangXDocument& p) -> nb::object {
               auto source = p.get_source();
               if(!source)
                 {
                   return nb::none();
                 }
               return nb::make_tuple(binary(source->first), source->second);
             })
        .def(
            "set_source",
            [](DoclangXDocument& p, nb::bytes data, std::string_view mime, const Mime& name) {
              p.set_source(bytes(data), mime, name);
            },
            "data"_a, "mimetype"_a, nb::kw_only(), "name"_a = nb::none())
        .def("source_info", [](const DoclangXDocument& p) { return part_info(p.source_info()); })
        .def(
            "part_info",
            [](const DoclangXDocument& p, std::string_view path) {
              return part_info(p.part_info(path));
            },
            "path"_a)
        .def("extract_source", &DoclangXDocument::extract_source, "destination"_a)
        .def("bind_source", &DoclangXDocument::bind_source, "part"_a, nb::kw_only(),
             "name"_a = nb::none())
        .def("page_images", &DoclangXDocument::page_images)
        .def("resolve_src", &DoclangXDocument::resolve_src, "uri"_a)
        .def("clear_source", &DoclangXDocument::clear_source)
        .def_static("hash", &DoclangXDocument::hash, "text"_a)
        .def(
            "read",
            [](DoclangXDocument& p, std::string_view path, const ArchiveLimits& limits) {
              return succeeded([&] { p.read(path, limits); });
            },
            "path"_a, "limits"_a = ArchiveLimits{})
        .def(
            "read_bytes",
            [](DoclangXDocument& p, nb::bytes data, const ArchiveLimits& limits) {
              return succeeded([&] { p.read_bytes(bytes(data), limits); });
            },
            "data"_a, "limits"_a = ArchiveLimits{})
        .def(
            "read_xml",
            [](DoclangXDocument& p, std::string_view xml) {
              return succeeded([&] { p.read_xml(xml); });
            },
            "xml"_a)
        .def(
            "write",
            [](DoclangXDocument& p, std::string_view path, bool annotations, bool sidecars) {
              return succeeded([&] { p.write(path, { annotations, sidecars }); });
            },
            "path"_a, "allow_stale_annotations"_a = false, "allow_stale_sidecars"_a = false)
        .def(
            "write_bytes",
            [](DoclangXDocument& p, bool annotations, bool sidecars) {
              return binary(p.write_bytes({ annotations, sidecars }));
            },
            "allow_stale_annotations"_a = false, "allow_stale_sidecars"_a = false)
        .def(
            "write_updated",
            [](DoclangXDocument& p, std::string_view destination, bool verify, bool annotations,
               bool sidecars) { p.write_updated(destination, { verify, annotations, sidecars }); },
            "destination"_a, nb::kw_only(), "verify"_a = false, "allow_stale_annotations"_a = false,
            "allow_stale_sidecars"_a = false)
        .def(
            "write_updated_bytes",
            [](DoclangXDocument& p, bool verify, bool annotations, bool sidecars) {
              return binary(p.write_updated_bytes({ verify, annotations, sidecars }));
            },
            nb::kw_only(), "verify"_a = false, "allow_stale_annotations"_a = false,
            "allow_stale_sidecars"_a = false)
        .def("annotations_stale", &DoclangXDocument::annotations_stale)
        .def("sidecars_stale", &DoclangXDocument::sidecars_stale)
        .def("has_archive", &DoclangXDocument::has_archive)
        .def("has_annotations", &DoclangXDocument::has_annotations)
        .def("source_path", &DoclangXDocument::source_path)
        .def("archive_paths", &DoclangXDocument::archive_paths)
        .def(
            "get_part_bytes",
            [](const DoclangXDocument& p, std::string_view path) -> nb::object {
              const auto part = p.get_part_bytes(path);
              if(!part)
                {
                  return nb::none();
                }
              return binary(*part);
            },
            "path"_a)
        .def(
            "get_part_text",
            [](const DoclangXDocument& p, std::string_view path) -> nb::object {
              auto data = p.get_part_bytes(path);
              if(!data)
                {
                  return nb::none();
                }
              return binary(*data).attr("decode")("utf-8");
            },
            "path"_a)
        .def(
            "set_part_bytes",
            [](DoclangXDocument& p, std::string_view path, nb::bytes data, std::string_view type) {
              p.set_part_bytes(path, bytes(data), type);
            },
            "path"_a, "data"_a, "content_type"_a)
        .def("set_part_text", &DoclangXDocument::set_part_text, "path"_a, "data"_a,
             "content_type"_a)
        .def("remove_part", &DoclangXDocument::remove_part, "path"_a)
        .def(
            "validate_archive",
            [](const DoclangXDocument& doc, const std::optional<std::string>& version,
               bool strict) {
              return doc.validate_archive(
                  { .spec_version = version.value_or(""), .strict = strict });
            },
            "spec_version"_a = nb::none(), "strict"_a = true)
        .def("validate_dclx",
             [](const DoclangXDocument& p) {
               const auto report = p.validate_dclx();
               auto issue_record = [](const DclxIssue& e) {
                 nb::dict row;
                 row["code"] = e.code;
                 row["path"] = e.path;
                 row["message"] = e.message;
                 return row;
               };
               nb::dict row;
               row["ok"] = report.ok();
               row["errors"] = rows(report.errors, issue_record);
               row["warnings"] = rows(report.warnings, issue_record);
               return row;
             })
        .def("create_toc", &DoclangXDocument::create_toc, "with_tables"_a = false,
             "with_pictures"_a = false, "force"_a = false, "with_nested"_a = false)
        .def("annotation_paths",
             [](const DoclangXDocument&) { return DoclangXDocument::annotation_paths(); })
        .def(
            "set",
            [](DoclangXDocument& p, PyRole role, const DoclangDocument& value) {
              return succeeded([&] { p.set(to_sdk(role), value); });
            },
            "role"_a, "document"_a)
        .def(
            "get", [](const DoclangXDocument& p, PyRole role) { return p.get(to_sdk(role)); },
            "role"_a)
        .def(
            "clear", [](DoclangXDocument& p, PyRole role) { p.clear(to_sdk(role)); }, "role"_a)
        .def("overview",
             [](const DoclangXDocument& p) {
               const auto v = p.overview();
               nb::dict row;
               row["valid"] = v.valid;
               row["source_path"] = v.source_path;
               row["has_archive"] = v.has_archive;
               row["has_annotations"] = v.has_annotations;
               row["properties"] = v.properties;
               row["instances"] = v.instances;
               row["entities"] = v.entities;
               row["relations"] = v.relations;
               row["has_references"] = v.has_references;
               row["has_summary"] = v.has_summary;
               row["has_toc"] = v.has_toc;
               row["has_concepts"] = v.has_concepts;
               return row;
             })
        .def("table_coordinates", &DoclangXDocument::table_coordinates, "xpath"_a);
    bind_queries(cls);
    bind_annotation_edits(cls);
  }
}

NB_MODULE(_native, m)
{
  nb::register_exception_translator(translate);
  bind_vocabulary(m);
  bind_validation(m);
  bind_document(m);
  bind_nodes(m);
  bind_dclx(m);
}

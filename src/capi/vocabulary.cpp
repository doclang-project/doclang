#include "internal.h"

using namespace doclang::capi;
namespace native = doclang::native;

namespace
{
  constexpr std::pair<uint32_t, native::element_tag> element_tag_codes[] = {
    { DCLG_ELEMENT_AUDIO, native::element_tag::audio },
    { DCLG_ELEMENT_BDIV, native::element_tag::bdiv },
    { DCLG_ELEMENT_BOLD, native::element_tag::bold },
    { DCLG_ELEMENT_CAPTION, native::element_tag::caption },
    { DCLG_ELEMENT_CHAPTER, native::element_tag::chapter },
    { DCLG_ELEMENT_CHECKBOX, native::element_tag::checkbox },
    { DCLG_ELEMENT_CHED, native::element_tag::ched },
    { DCLG_ELEMENT_CODE, native::element_tag::code },
    { DCLG_ELEMENT_CONTENT, native::element_tag::content },
    { DCLG_ELEMENT_CORN, native::element_tag::corn },
    { DCLG_ELEMENT_COVER, native::element_tag::cover },
    { DCLG_ELEMENT_CUSTOM, native::element_tag::custom },
    { DCLG_ELEMENT_DEFAULT_RESOLUTION, native::element_tag::default_resolution },
    { DCLG_ELEMENT_DESCRIPTION, native::element_tag::description },
    { DCLG_ELEMENT_DOCLANG, native::element_tag::doclang },
    { DCLG_ELEMENT_ECEL, native::element_tag::ecel },
    { DCLG_ELEMENT_FCEL, native::element_tag::fcel },
    { DCLG_ELEMENT_FIELD_HEADING, native::element_tag::field_heading },
    { DCLG_ELEMENT_FIELD_ITEM, native::element_tag::field_item },
    { DCLG_ELEMENT_FIELD_REGION, native::element_tag::field_region },
    { DCLG_ELEMENT_FOOTNOTE, native::element_tag::footnote },
    { DCLG_ELEMENT_FORMULA, native::element_tag::formula },
    { DCLG_ELEMENT_FRAME, native::element_tag::frame },
    { DCLG_ELEMENT_GROUP, native::element_tag::group },
    { DCLG_ELEMENT_HANDWRITING, native::element_tag::handwriting },
    { DCLG_ELEMENT_HEAD, native::element_tag::head },
    { DCLG_ELEMENT_HEADING, native::element_tag::heading },
    { DCLG_ELEMENT_HINT, native::element_tag::hint },
    { DCLG_ELEMENT_HREF, native::element_tag::href },
    { DCLG_ELEMENT_HOURS, native::element_tag::hours },
    { DCLG_ELEMENT_INDEX, native::element_tag::index },
    { DCLG_ELEMENT_ITALIC, native::element_tag::italic },
    { DCLG_ELEMENT_KEY, native::element_tag::key },
    { DCLG_ELEMENT_LABEL, native::element_tag::label },
    { DCLG_ELEMENT_LAYER, native::element_tag::layer },
    { DCLG_ELEMENT_LCEL, native::element_tag::lcel },
    { DCLG_ELEMENT_LDIV, native::element_tag::ldiv },
    { DCLG_ELEMENT_LIST, native::element_tag::list },
    { DCLG_ELEMENT_LOCATION, native::element_tag::location },
    { DCLG_ELEMENT_MARKER, native::element_tag::marker },
    { DCLG_ELEMENT_META, native::element_tag::meta },
    { DCLG_ELEMENT_MINUTES, native::element_tag::minutes },
    { DCLG_ELEMENT_MSECS, native::element_tag::msecs },
    { DCLG_ELEMENT_NL, native::element_tag::nl },
    { DCLG_ELEMENT_PAGE_BREAK, native::element_tag::page_break },
    { DCLG_ELEMENT_PAGE_FOOTER, native::element_tag::page_footer },
    { DCLG_ELEMENT_PAGE_HEADER, native::element_tag::page_header },
    { DCLG_ELEMENT_PICTURE, native::element_tag::picture },
    { DCLG_ELEMENT_RHED, native::element_tag::rhed },
    { DCLG_ELEMENT_RTL, native::element_tag::rtl },
    { DCLG_ELEMENT_SECONDS, native::element_tag::seconds },
    { DCLG_ELEMENT_SRC, native::element_tag::src },
    { DCLG_ELEMENT_SROW, native::element_tag::srow },
    { DCLG_ELEMENT_STRIKETHROUGH, native::element_tag::strikethrough },
    { DCLG_ELEMENT_SUBSCRIPT, native::element_tag::subscript },
    { DCLG_ELEMENT_SUMMARY, native::element_tag::summary },
    { DCLG_ELEMENT_SUPERSCRIPT, native::element_tag::superscript },
    { DCLG_ELEMENT_TABLE, native::element_tag::table },
    { DCLG_ELEMENT_TABULAR, native::element_tag::tabular },
    { DCLG_ELEMENT_TEXT, native::element_tag::text },
    { DCLG_ELEMENT_THREAD, native::element_tag::thread },
    { DCLG_ELEMENT_TRACK, native::element_tag::track },
    { DCLG_ELEMENT_UCEL, native::element_tag::ucel },
    { DCLG_ELEMENT_UNDERLINE, native::element_tag::underline },
    { DCLG_ELEMENT_VALUE, native::element_tag::value },
    { DCLG_ELEMENT_VOICE, native::element_tag::voice },
    { DCLG_ELEMENT_XCEL, native::element_tag::xcel },
    { DCLG_ELEMENT_XREF, native::element_tag::xref },
    { DCLG_ELEMENT_REDACTION, native::element_tag::redaction },
    { DCLG_ELEMENT_SURFACE, native::element_tag::surface },
  };
  constexpr std::pair<uint32_t, native::attribute_name> attribute_name_codes[] = {
    { DCLG_ATTRIBUTE_CLASS, native::attribute_name::class_ },
    { DCLG_ATTRIBUTE_HEIGHT, native::attribute_name::height },
    { DCLG_ATTRIBUTE_LEVEL, native::attribute_name::level },
    { DCLG_ATTRIBUTE_RESOLUTION, native::attribute_name::resolution },
    { DCLG_ATTRIBUTE_THREAD_ID, native::attribute_name::thread_id },
    { DCLG_ATTRIBUTE_URI, native::attribute_name::uri },
    { DCLG_ATTRIBUTE_VALUE, native::attribute_name::value },
    { DCLG_ATTRIBUTE_VERSION, native::attribute_name::version },
    { DCLG_ATTRIBUTE_WIDTH, native::attribute_name::width },
    { DCLG_ATTRIBUTE_XMLNS, native::attribute_name::xmlns },
  };
  constexpr std::pair<uint32_t, native::otsl_token> otsl_token_codes[] = {
    { DCLG_OTSL_FC, native::otsl_token::fc }, { DCLG_OTSL_EC, native::otsl_token::ec },
    { DCLG_OTSL_CH, native::otsl_token::ch }, { DCLG_OTSL_RH, native::otsl_token::rh },
    { DCLG_OTSL_CO, native::otsl_token::co }, { DCLG_OTSL_SR, native::otsl_token::sr },
    { DCLG_OTSL_LC, native::otsl_token::lc }, { DCLG_OTSL_UC, native::otsl_token::uc },
    { DCLG_OTSL_XC, native::otsl_token::xc }, { DCLG_OTSL_NL, native::otsl_token::nl },
  };

  template <class T, size_t N>
  uint32_t code_for(const std::pair<uint32_t, T> (&codes)[N], std::optional<T> value)
  {
    if(value)
      {
        for(const auto& [code, tag] : codes)
          {
            if(tag == *value)
              {
                return code;
              }
          }
      }
    return 0;
  }
  template <class T, size_t N>
  const char* name_for(const std::pair<uint32_t, T> (&codes)[N], uint32_t value)
  {
    for(const auto& [code, tag] : codes)
      {
        if(code == value)
          {
            return native::xml_name(tag);
          }
      }
    throw std::invalid_argument("unknown vocabulary ID");
  }
}
extern "C"
{
  dclg_status dclg_version_parse(dclg_span input, dclg_version* out)
  {
    return call([&] {
      auto& result = output(out);
      const auto v = native::doclang_version::parse(text(input));
      result = { v.major, v.minor };
    });
  }
  dclg_status dclg_version_format(dclg_version v, dclg_buffer** out)
  {
    return buffer_result(out,
                         [&] { return native::doclang_version{ v.major, v.minor }.to_string(); });
  }
  dclg_status dclg_vocabulary_lookup(uint32_t family, dclg_span spelling, uint32_t* out)
  {
    return call([&] {
      auto& id = output(out);
      const auto name = text(spelling);
      switch(family)
        {
        case DCLG_ELEMENT:
          id = code_for(element_tag_codes, native::element_tag_from_string(name));
          break;
        case DCLG_ATTRIBUTE:
          id = code_for(attribute_name_codes, native::attribute_name_from_string(name));
          break;
        case DCLG_OTSL:
          id = code_for(otsl_token_codes, native::otsl_token_from_string(name));
          break;

        default:
          throw std::invalid_argument("unknown vocabulary family");
        }
    });
  }
  dclg_status dclg_vocabulary_name(uint32_t family, uint32_t code, const char** out)
  {
    return call([&] {
      auto& name = output(out);
      switch(family)
        {
        case DCLG_ELEMENT:
          name = name_for(element_tag_codes, code);
          break;
        case DCLG_ATTRIBUTE:
          name = name_for(attribute_name_codes, code);
          break;
        case DCLG_OTSL:
          name = name_for(otsl_token_codes, code);
          break;

        default:
          throw std::invalid_argument("unknown vocabulary family");
        }
    });
  }
}

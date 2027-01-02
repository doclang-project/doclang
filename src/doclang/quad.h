//-*-C++-*-
#ifndef DOCLANG_NATIVE_QUAD_H_
#define DOCLANG_NATIVE_QUAD_H_

#include <doclang/validation/rules.h>
#include <doclang/xml_ranges.h>
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>

namespace doclang::native
{
  using quad_type = std::array<std::int64_t, 8>;

  namespace geometry_detail
  {
    // Keep explicit resolutions distinct from inherited ones. A coordinate
    // edit must not freeze a document default into a location attribute.
    struct location_block
    {
      pugi::xml_node before;
      std::array<pugi::xml_node, 8> nodes{};
      std::size_t count = 0;
      std::optional<quad_type> points;
      std::array<std::optional<std::int64_t>, 8> resolutions{};
    };

    inline std::int64_t coordinate(std::string_view text)
    {
      while(!text.empty() && xml_space(text.front()))
        {
          text.remove_prefix(1);
        }
      while(!text.empty() && xml_space(text.back()))
        {
          text.remove_suffix(1);
        }
      if(text.size() > 1 && text.front() == '+' && text[1] >= '0' && text[1] <= '9')
        {
          text.remove_prefix(1);
        }
      std::int64_t value = 0;
      const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
      if(parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        {
          throw std::invalid_argument("quad coordinates and resolutions require 64-bit integers");
        }
      return value;
    }

    inline location_block read_block(pugi::xml_node host, doclang_version version)
    {
      if(!supported_version(version))
        {
          throw std::invalid_argument("unsupported DocLang version " + version.to_string());
        }
      auto head = parse_head(host.first_child());
      if(head.ambiguous)
        {
          throw std::invalid_argument("ambiguous element head");
        }
      location_block block;
      block.before = head.before_location;
      for(auto n = head.location; n && n != head.body; n = n.next_sibling())
        {
          if(trivia(n))
            {
              continue;
            }
          if(std::string_view(n.name()) != "location")
            {
              break;
            }
          if(block.count == block.nodes.size())
            {
              throw std::invalid_argument("too many locations in element head");
            }
          block.nodes[block.count++] = n;
        }
      if(block.count == 0 || block.count == 4)
        {
          return block;
        }
      if(block.count != 8 || version.minor < 12)
        {
          throw std::invalid_argument("invalid location block for DocLang " + version.to_string());
        }
      auto& points = block.points.emplace();
      for(std::size_t i = 0; i < points.size(); ++i)
        {
          points[i] = coordinate(block.nodes[i].attribute("value").value());
          if(auto attr = block.nodes[i].attribute("resolution"))
            {
              block.resolutions[i] = coordinate(attr.value());
            }
        }
      return block;
    }

    inline void validate_quad(pugi::xml_node root, const location_block& block)
    {
      const auto defaults = validation_detail::default_resolution::read(root);
      std::array<double, 8> normalized{};
      for(std::size_t i = 0; i < normalized.size(); ++i)
        {
          const double scale = block.resolutions[i] ? static_cast<double>(*block.resolutions[i])
                                                    : defaults.axis(i % 2 == 0);
          if(!std::isfinite(scale) || !(scale > 0) || std::trunc(scale) != scale)
            {
              throw std::invalid_argument("quad resolution must be a positive integer");
            }
          normalized[i] = static_cast<double>((*block.points)[i]) / scale;
        }
      if(!validation_detail::clockwise_quad(normalized))
        {
          throw std::invalid_argument("quad must be strictly convex and clockwise");
        }
    }

    // Patch only the physical head. Retain the host's namespace prefix and
    // all bytes between locations, including comments and processing instructions.
    inline std::string patch_quad(std::string_view xml, pugi::xml_node host,
                                  const location_block& block)
    {
      element_range tag;
      std::array<element_range, 8> locations{};
      std::size_t pos = 0, next = 0;
      xml_ranges(xml).walk(
          host.root().child("doclang"), [](auto, const auto&, const auto&) {},
          [&](auto node, const auto&, const element_range& range) {
            if(node == host)
              {
                tag = range;
              }
            else if(node == block.before)
              {
                pos = range.end;
              }
            else if(next < block.count && node == block.nodes[next])
              {
                locations[next++] = range;
              }
          });
      if(!tag.end || next != block.count)
        {
          throw std::invalid_argument("cannot locate quad in source XML");
        }
      const auto name = tag.qualify("location");
      std::string result;
      result.reserve(xml.size());
      std::size_t from = 0;
      if(!block.count)
        {
          from = tag.empty ? tag.end : (pos ? pos : tag.open_end);
          result.append(xml.substr(0, tag.empty ? tag.close_begin : from));
          if(tag.empty)
            {
              result += ">";
            }
        }
      for(std::size_t i = 0; i < locations.size(); ++i)
        {
          if(i < block.count)
            {
              result.append(xml.substr(from, locations[i].begin - from));
              from = locations[i].end;
            }
          if(block.points)
            {
              result += "<" + name + " value=\"" + std::to_string((*block.points)[i]) + "\"";
              if(block.resolutions[i])
                {
                  result += " resolution=\"" + std::to_string(*block.resolutions[i]) + "\"";
                }
              result += "/>";
            }
        }
      if(tag.empty)
        {
          result += "</" + std::string(tag.name) + ">";
        }
      result.append(xml.substr(from));
      return result;
    }
  }
}
#endif

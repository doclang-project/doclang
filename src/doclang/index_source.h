//-*-C++-*-
#ifndef DOCLANG_NATIVE_INDEX_SOURCE_H_
#define DOCLANG_NATIVE_INDEX_SOURCE_H_
#include <doclang/navigation.h>
#include <doclang/traversal.h>
#include <unordered_map>

namespace doclang::native
{
  // The byte budget accounts for document positions, records, variable
  // payload and lookup keys. It does not include the already loaded DOM.
  struct index_limits
  {
    std::size_t max_elements = 2000000;
    std::size_t max_bytes = 1024u * 1024u * 1024u;
  };
  inline void check_index_size(const index_limits& limits, std::size_t count, std::size_t bytes)
  {
    if(count > limits.max_elements)
      {
        throw std::invalid_argument("document index element limit exceeded");
      }
    if(bytes > limits.max_bytes)
      {
        throw std::invalid_argument("document index byte limit exceeded");
      }
  }

  // Cache compact source positions, never normalized character offsets.
  // The 256 MiB XML and one million element parser limits fit in 32 bits.
  struct source_position
  {
    std::uint32_t ordinal = 0, begin = 0, close = 0, end = 0;
  };
  struct source_positions
  {
    /* immutable after construction */
    explicit source_positions(const dclg_document& doc, std::string_view bytes,
                              const index_limits& limits);
    const source_position& at(pugi::xml_node node) const;
    std::string path(pugi::xml_node node) const;
    std::size_t bytes() const;

    /* positions belong only to the source revision */
    std::unordered_map<const void*, source_position> nodes;
    std::string diagnostic;
    std::size_t pages = 1;
  };
  inline std::size_t source_positions::bytes() const
  {
    return nodes.size() * (sizeof(source_position) + 3 * sizeof(void*));
  }
  inline const source_position& source_positions::at(pugi::xml_node node) const
  {
    return nodes.at(node.internal_object());
  }
  inline source_positions::source_positions(const dclg_document& doc, std::string_view input,
                                            const index_limits& limits)
  {
    auto root = doc.root();
    if(!root)
      {
        throw std::invalid_argument("document index requires a loaded document");
      }
    std::optional<xml_ranges> scanner;
    try
      {
        scanner.emplace(input);
        for(auto child : doc.xml().children())
          {
            if(child.type() == pugi::node_doctype)
              {
                throw std::invalid_argument("source ranges unavailable with a DTD");
              }
          }
      }
    catch(const std::invalid_argument& e)
      {
        diagnostic = e.what();
        scanner.reset();
      }
    auto record = [&](auto&& self, pugi::xml_node node, std::uint32_t ordinal) -> void {
      auto range = scanner ? scanner->open(node) : element_range{};
      auto& pos = nodes[node.internal_object()];
      pos.ordinal = ordinal;
      check_index_size(limits, nodes.size(), bytes());
      std::unordered_map<std::string_view, std::uint32_t> counts;
      for(auto child : node.children())
        {
          if(child.type() != pugi::node_element)
            {
              continue;
            }
          if(node == root && std::string_view(child.name()) == "page_break")
            {
              ++pages;
            }
          self(self, child, ++counts[child.name()]);
        }
      if(scanner)
        {
          scanner->close(range);
          pos.begin = static_cast<std::uint32_t>(range.begin);
          pos.end = static_cast<std::uint32_t>(range.end);
          pos.close = static_cast<std::uint32_t>(range.close_begin);
        }
    };
    record(record, root, 1);
  }
  inline std::string source_positions::path(pugi::xml_node node) const
  {
    if(!node || node.type() != pugi::node_element)
      {
        return {};
      }
    auto result = path(node.parent());
    append_path_step(result, node.name(), at(node).ordinal);
    return result;
  }

  inline std::shared_ptr<const source_positions>
  dclg_document::positions(const index_limits& limits) const
  {
    if(!cached_positions)
      {
        std::string serialized;
        if(dirty)
          {
            serialized = serialize_xml(xml_doc);
          }
        cached_positions
            = std::make_shared<source_positions>(*this, dirty ? serialized : raw_dclg, limits);
      }
    check_index_size(limits, cached_positions->nodes.size(), cached_positions->bytes());
    return cached_positions;
  }

  struct text_run
  {
    std::string xpath;
    std::size_t start = 0, end = 0;
  };
  struct element_record
  {
    std::string xpath, parent_xpath, container_xpath, surface_xpath, tag, kind, text, marker;
    std::vector<text_run> runs;
    std::vector<std::string> captions;
    std::vector<double> locations, resolutions;
    std::optional<std::array<float, 4>> bounds;
    std::optional<byte_range> bytes;
    head_values head;
    std::size_t order = 0, page = 1, last_page = 1, ordinal = 0, length = 0;
    bool virtual_item = false, container_virtual = false, truncated = false, furniture = false,
         decoration = false;
    navigation::placement outline_scope = navigation::placement::hidden;
    std::string diagnostic;
  };

  namespace index_detail
  {
    // A loose text node has no element path of its own. Report unassigned
    // input so that a malformed grid cannot look like a complete reading.
    inline std::string grid_issue(pugi::xml_node node)
    {
      bool chart = std::string_view(node.name()) == "tabular";
      if(chart
         && (std::string_view(node.parent().name()) != "picture"
             || std::string_view(node.parent().attribute("class").value()) != "chart"))
        {
          return "tabular requires a chart picture";
        }
      bool in_cell = false;
      auto first = chart ? node.first_child() : after_head(node.first_child());
      for(auto n = first; n; n = n.next_sibling())
        {
          if(trivia(n))
            {
              continue;
            }
          auto tag = std::string_view(n.name());
          if(tag == "nl")
            {
              in_cell = false;
            }
          else if(is_table_cell_marker(tag))
            {
              in_cell = true;
            }
          else if(!in_cell)
            {
              return "unassigned content before a cell delimiter";
            }
        }
      return {};
    }
    inline std::string kind(std::string_view name, doclang_version version)
    {
      if(name == "doclang")
        {
          return "document";
        }
      if(head_property(name))
        {
          return "property";
        }
      if(is_inline(name))
        {
          return "inline";
        }
      if(has_element_head(name, version) || name == "tabular")
        {
          return "component";
        }
      if(is_table_cell_marker(name) || name == "ldiv" || name == "bdiv" || name == "nl"
         || name == "page_break")
        {
          return "marker";
        }
      if(name == "head" || name == "default_resolution" || name == "title")
        {
          return "metadata";
        }
      return "structure";
    }
    struct context
    {
      pugi::xml_node container, surface;
      bool virtual_parent = false;
      bool opaque = false;
      navigation::context outline;
    };
    struct frame
    {
      pugi::xml_node node, next;
      context scope;
      pugi::xml_node marker, first, stop;
      std::size_t ordinal = 0;
      bool pending = false, active = false;
    };
    // Source-order records are yielded one by one. The live walker holds
    // only its ancestor stack and reuses parsed source positions.
    class reader
    {
    public:

      /* traversal */
      reader(const dclg_document& source, const index_limits& limits);
      std::optional<element_record> next(std::string* item_text = nullptr);

      /* source state */
      std::shared_ptr<const source_positions> positions;

    private:

      /* building one record */
      element_record enter(pugi::xml_node node, context scope);
      element_record make(pugi::xml_node node, context scope, const frame* item);
      void start_item(frame& parent, pugi::xml_node marker);
      void head(element_record& row, pugi::xml_node node, pugi::xml_node first, pugi::xml_node stop,
                bool heading) const;
      void set_reading(element_record& row, reading value) const;

    private:

      /* cursor */
      const dclg_document& doc;
      validation_detail::default_resolution defaults;
      doclang_version version;
      std::size_t revision, page = 1, order = 0;
      std::vector<frame> stack;
    };
    inline reader::reader(const dclg_document& source, const index_limits& limits)
        : positions(source.positions(limits)), doc(source),
          defaults(validation_detail::default_resolution::read(source.root())),
          version(source.version().value_or(default_doclang_version)), revision(source.generation())
    {
      if(!supported_version(version))
        {
          throw std::invalid_argument("unsupported document index version");
        }
    }
    inline void reader::set_reading(element_record& row, reading value) const
    {
      row.text = std::move(value.text);
      row.length = value.length;
      row.runs.reserve(value.runs.size());
      for(const auto& run : value.runs)
        {
          row.runs.push_back({ positions->path(run.owner), run.start, run.end });
        }
    }
    inline void reader::head(element_record& row, pugi::xml_node node, pugi::xml_node first,
                             pugi::xml_node stop, bool heading) const
    {
      auto add_issue = [&](std::string_view issue) {
        if(!row.diagnostic.empty())
          {
            row.diagnostic += ". ";
          }
        row.diagnostic += issue;
      };
      auto parsed = parse_head(first, stop);
      if(parsed.ambiguous)
        {
          add_issue("ambiguous element head");
        }
      try
        {
          row.head = head_properties(node, parsed, heading);
        }
      catch(const std::invalid_argument& e)
        {
          add_issue(e.what());
        }
      visit_head(first, stop, [&](auto n) {
        if(std::string_view(n.name()) == "caption")
          {
            row.captions.push_back(positions->path(n));
          }
      });
      if(parsed.location)
        {
          if(auto loc = detail::locations(parsed.location, defaults))
            {
              row.locations = std::move(loc->points);
              row.resolutions = std::move(loc->resolutions);
              row.bounds = loc->bounds;
            }
          else
            {
              add_issue("invalid location or resolution");
            }
        }
    }
    inline element_record reader::make(pugi::xml_node node, context scope, const frame* item)
    {
      element_record row;
      row.order = order++;
      row.page = page;
      row.last_page = node == doc.root() ? positions->pages : page;
      row.xpath = positions->path(node);
      row.parent_xpath = positions->path(node.parent());
      row.container_xpath = positions->path(scope.container);
      row.container_virtual = scope.virtual_parent;
      row.virtual_item = item != nullptr;
      auto name = std::string_view(node.name());
      const auto& pos = positions->at(node);
      if(positions->diagnostic.empty())
        {
          row.bytes = byte_range{ pos.begin, pos.end };
        }
      row.surface_xpath = positions->path(scope.surface);
      if(item)
        {
          auto host = std::string_view(item->node.name());
          row.tag = "text";
          row.kind = is_grid(host) ? "cell" : host == "list" ? "list_item" : "turn";
          row.ordinal = item->ordinal;
          if(row.bytes)
            {
              row.bytes->end
                  = item->stop ? positions->at(item->stop).begin : positions->at(item->node).close;
            }
          if(row.kind == "cell")
            {
              row.marker = name;
            }
          else if(name == "voice")
            {
              row.marker = read_block(node, false).text;
            }
          else if(auto marker = node.child("marker"))
            {
              row.marker = read_block(marker, false).text;
            }
          head(row, node, item->first, item->stop, false);
          set_reading(row, read_virtual(node, item->stop, true, true));
        }
      else
        {
          row.tag = name;
          row.kind = kind(name, version);
          if(!scope.opaque && has_element_head(name, version))
            {
              head(row, node, node.first_child(), {},
                   name == "heading" || (name == "field_heading" && scope.outline.in_field));
            }
          if(is_grid(name))
            {
              if(auto issue = grid_issue(node); !issue.empty())
                {
                  if(!row.diagnostic.empty())
                    {
                      row.diagnostic += ". ";
                    }
                  row.diagnostic += issue;
                }
            }
          if(raw_text_host(name) || name == "title")
            {
              set_reading(row, read_block(node));
            }
        }
      if(!item
         && (name == "heading" || name == "field_heading" || name == "table"
             || is_picture_like_name(name)))
        {
          row.outline_scope = scope.outline.position;
        }
      else if(name == "title" && std::string_view(node.parent().name()) == "head"
              && node.parent().parent() == doc.root())
        {
          row.outline_scope = navigation::placement::body;
        }
      const auto layer
          = row.head.has_layer ? std::string_view(row.head.layer) : scope.outline.layer;
      row.furniture = layer == "furniture";
      row.decoration = layer != "body";
      return row;
    }
    inline element_record reader::enter(pugi::xml_node node, context scope)
    {
      scope.outline = scope.outline.enter(node);
      auto row = make(node, scope, nullptr);
      if(row.tag == "surface")
        {
          scope.surface = node;
        }
      if((row.kind == "component" && !(row.tag == "group" && scope.virtual_parent))
         || row.kind == "document" || row.tag == "caption" || row.tag == "description"
         || row.tag == "summary")
        {
          scope.container = node;
          scope.virtual_parent = false;
        }
      scope.opaque = scope.opaque || row.tag == "custom";
      stack.push_back({ node, node.first_child(), scope });
      return row;
    }
    inline void reader::start_item(frame& parent, pugi::xml_node marker)
    {
      std::string_view name = marker.name(), host = parent.node.name();
      if(parent.scope.opaque || !virtual_boundary(host, name))
        {
          return;
        }
      parent.active = false;
      if(name == "nl")
        {
          return;
        }
      auto end = marker.next_sibling();
      while(end && !(end.type() == pugi::node_element && virtual_boundary(host, end.name())))
        {
          end = end.next_sibling();
        }
      auto first = virtual_start(marker, end);
      if(name == "bdiv" && first == end)
        {
          return;
        }
      parent.marker = marker;
      parent.first = first;
      parent.stop = end;
      ++parent.ordinal;
      parent.pending = true;
    }
    inline std::optional<element_record> reader::next(std::string* item_text)
    {
      if(revision != doc.generation())
        {
          throw std::runtime_error("document changed during element iteration");
        }
      if(order == 0)
        {
          return enter(doc.root(), {});
        }
      while(!stack.empty())
        {
          auto& top = stack.back();
          if(top.pending)
            {
              top.pending = false;
              // Only snapshots request the complete item. Keep the live
              // cursor's own-text records and their offset space unchanged.
              if(item_text)
                {
                  *item_text = read_virtual(top.marker, top.stop, false).text;
                }
              return make(top.marker, top.scope, &top);
            }
          auto child = top.next;
          if(!child)
            {
              if(std::string_view(top.node.name()) == "page_break"
                 && top.node.parent() == doc.root())
                {
                  ++page;
                }
              stack.pop_back();
              continue;
            }
          top.next = child.next_sibling();
          if(child == top.first)
            {
              top.active = true;
            }
          if(child.type() != pugi::node_element)
            {
              continue;
            }
          start_item(top, child);
          auto scope = top.scope;
          if(top.active)
            {
              scope.container = top.marker;
              scope.virtual_parent = true;
            }
          return enter(child, scope);
        }
      return {};
    }
  }
}
#endif

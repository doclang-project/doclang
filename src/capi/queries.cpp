#include "internal.h"

#include <doclang/package_document.h>
#include <doclang/package_queries.h>

using namespace doclang::capi;
namespace native = doclang::native;

namespace
{
  template <typename Filter> dclg_status init_filter(size_t size, Filter* out)
  {
    return call([&] {
      if(size < sizeof(Filter))
        {
          throw std::invalid_argument("incomplete query filter");
        }
      required(out) = {};
      out->struct_size = sizeof(Filter);
    });
  }
}

extern "C"
{
  dclg_status dclg_hash(dclg_span input, uint64_t* out)
  {
    return result(out, [&] { return native::dclg_document::hash(bytes(input)); });
  }
  dclg_status dclx_document_table_coordinates(dclx_document* doc, dclg_span xpath,
                                              dclg_table_position* out)
  {
    return call([&] {
      auto& row = output(out);
      if(const auto pos = native::table_coordinates(package_of(doc), text(xpath)))
        {
          row = { pos->first, pos->second, 1 };
        }
    });
  }
  dclg_status dclx_document_overview(const dclx_document* doc, dclg_overview* out)
  {
    return call([&] {
      auto& slot = output(out);
      auto summary = native::overview(package_of(doc));
      slot = { new dclg_buffer{ std::move(summary.source_path) },
               summary.valid,
               summary.has_archive,
               summary.has_annotations,
               summary.properties,
               summary.instances,
               summary.entities,
               summary.relations,
               summary.has_references,
               summary.has_summary,
               summary.has_toc,
               summary.has_concepts };
    });
  }
  dclg_status dclg_property_filter_init(size_t size, dclg_property_filter* out)
  {
    return init_filter(size, out);
  }
  dclg_status dclg_instance_filter_init(size_t size, dclg_instance_filter* out)
  {
    return init_filter(size, out);
  }
  dclg_status dclg_entity_filter_init(size_t size, dclg_entity_filter* out)
  {
    return init_filter(size, out);
  }
  dclg_status dclg_relation_filter_init(size_t size, dclg_relation_filter* out)
  {
    return init_filter(size, out);
  }
  struct dclg_properties
  {
    std::vector<native::base_property> rows;
  };

  dclg_status dclx_document_query_properties(const dclx_document* handle,
                                             const dclg_property_filter* filter,
                                             dclg_properties** out)
  {
    return result(out, [&] {
      auto& doc = package_of(handle);
      if(!filter)
        {
          return new dclg_properties{ doc.get_properties() };
        }
      if(filter->struct_size < sizeof(*filter))
        {
          throw std::invalid_argument("short property filter");
        }
      return new dclg_properties{ native::query_properties(
          doc, std::string(text(filter->type)), std::string(text(filter->label)),
          std::string(text(filter->xpath)), filter->min_conf) };
    });
  }
  size_t dclg_properties_size(const dclg_properties* records)
  {
    return records ? records->rows.size() : 0;
  }
  dclg_status dclg_properties_get(const dclg_properties* records, size_t index,
                                  dclg_property_view* out)
  {
    return call([&] {
      auto& slot = output(out);
      const auto& record = required(records).rows.at(index);
      slot = { view(record.get_type()), view(record.get_xpath()), view(record.get_label()),
               record.get_conf() };
    });
  }
  void dclg_properties_release(dclg_properties* records)
  {
    delete records;
  }
  struct dclg_instances
  {
    std::vector<native::base_instance> rows;
  };

  dclg_status dclx_document_query_instances(const dclx_document* handle,
                                            const dclg_instance_filter* filter,
                                            dclg_instances** out)
  {
    return result(out, [&] {
      auto& doc = package_of(handle);
      if(!filter)
        {
          return new dclg_instances{ doc.get_instances() };
        }
      if(filter->struct_size < sizeof(*filter))
        {
          throw std::invalid_argument("short instance filter");
        }
      return new dclg_instances{ native::query_instances(
          doc, std::string(text(filter->type)), std::string(text(filter->subtype)),
          std::string(text(filter->name)), std::string(text(filter->name_contains)),
          std::string(text(filter->xpath)), filter->min_conf, filter->entity_hash) };
    });
  }
  size_t dclg_instances_size(const dclg_instances* records)
  {
    return records ? records->rows.size() : 0;
  }
  dclg_status dclg_instances_get(const dclg_instances* records, size_t index,
                                 dclg_instance_view* out)
  {
    return call([&] {
      auto& slot = output(out);
      const auto& record = required(records).rows.at(index);
      slot = { view(record.get_type()),    view(record.get_subtype()), view(record.get_xpath()),
               record.get_conf(),          record.get_ehash(),         record.get_ihash(),
               record.get_char_i(),        record.get_char_j(),        view(record.get_name()),
               view(record.get_original()) };
    });
  }
  void dclg_instances_release(dclg_instances* records)
  {
    delete records;
  }
  struct dclg_entities
  {
    std::vector<native::base_entity> rows;
  };

  dclg_status dclx_document_query_entities(const dclx_document* handle,
                                           const dclg_entity_filter* filter, dclg_entities** out)
  {
    return result(out, [&] {
      auto& doc = package_of(handle);
      if(!filter)
        {
          return new dclg_entities{ doc.get_entities() };
        }
      if(filter->struct_size < sizeof(*filter))
        {
          throw std::invalid_argument("short entity filter");
        }
      return new dclg_entities{ native::query_entities(
          doc, std::string(text(filter->type)), std::string(text(filter->subtype)),
          std::string(text(filter->name)), std::string(text(filter->name_contains)),
          filter->min_count) };
    });
  }
  size_t dclg_entities_size(const dclg_entities* records)
  {
    return records ? records->rows.size() : 0;
  }
  dclg_status dclg_entities_get(const dclg_entities* records, size_t index, dclg_entity_view* out)
  {
    return call([&] {
      auto& slot = output(out);
      const auto& record = required(records).rows.at(index);
      slot = { view(record.get_type()), view(record.get_subtype()), view(record.get_name()),
               record.get_ehash(), record.get_count() };
    });
  }
  void dclg_entities_release(dclg_entities* records)
  {
    delete records;
  }
  struct dclg_relations
  {
    std::vector<native::base_relation> rows;
  };

  dclg_status dclx_document_query_relations(const dclx_document* handle,
                                            const dclg_relation_filter* filter,
                                            dclg_relations** out)
  {
    return result(out, [&] {
      auto& doc = package_of(handle);
      if(!filter)
        {
          return new dclg_relations{ doc.get_relations() };
        }
      if(filter->struct_size < sizeof(*filter))
        {
          throw std::invalid_argument("short relation filter");
        }
      return new dclg_relations{ native::query_relations(
          doc, std::string(text(filter->name)), std::string(text(filter->name_contains)),
          filter->min_conf, filter->hash_i, filter->hash_j) };
    });
  }
  size_t dclg_relations_size(const dclg_relations* records)
  {
    return records ? records->rows.size() : 0;
  }
  dclg_status dclg_relations_get(const dclg_relations* records, size_t index,
                                 dclg_relation_view* out)
  {
    return call([&] {
      auto& slot = output(out);
      const auto& record = required(records).rows.at(index);
      slot = { view(record.get_name()), record.get_conf(), record.get_hash_i(),
               record.get_hash_j() };
    });
  }
  void dclg_relations_release(dclg_relations* records)
  {
    delete records;
  }
}

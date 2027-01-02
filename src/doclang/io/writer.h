//-*-C++-*-

#ifndef DOCLANG_NATIVE_WRITER_H_
#define DOCLANG_NATIVE_WRITER_H_

#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include <doclang/annotations.h>
#include <doclang/content.h>
#include <doclang/dclx_model.h>
#include <doclang/opc.h>

namespace doclang::native
{

  struct writer_options
  {
    bool include_annotations = true;
    bool verify = false;
    bool replace = true;
    archive::write_stats* stats = nullptr;
  };

  class writer
  {
  public:

    /* writing */
    static bool write_dclx(const std::filesystem::path& path, dclx_document& doc,
                           const writer_options& options = writer_options());

    static bool write_dclx_buffer(dclx_document& doc, std::vector<std::byte>& out,
                                  const writer_options& options = writer_options());

  private:

    /* preparation */
    static archive prepare(dclx_document& doc, const writer_options& options);
  };

  inline archive writer::prepare(dclx_document& doc, const writer_options& options)
  {
    if(!doc.valid())
      {
        throw std::invalid_argument("cannot save a DCLX without a loaded main document");
      }
    // Copy the index and share immutable payloads. Nothing below mutates the
    // working revision, even if building the archive or closing output fails.
    archive zip = doc.has_archive() ? doc.artifacts() : archive{};
    opc_model model(zip);
    model.prepare_changes(zip);
    model.ensure_document();
    auto update = [&](const std::string& part, const std::string& value) {
      if(zip.text(part) != value)
        {
          zip.set_text(part, value);
        }
      model.declare(part, default_part_type(part));
    };
    auto remove = [&](const std::string& part) {
      if(zip.has(part))
        {
          zip.erase(part);
          model.undeclare(part);
        }
    };
    update("document.xml", doc.raw());
    auto table = [&](const std::string& part, const auto& rows) {
      if(!options.include_annotations)
        {
          remove(part);
        }
      else if(rows.changed())
        {
          update(part, records_csv(rows.rows()));
        }
    };
    table(PROPERTIES_CSV, doc.edit_properties());
    table(INSTANCES_CSV, doc.edit_instances());
    if(doc.has_entity_table())
      {
        table(ENTITIES_CSV, doc.edit_entities());
      }
    table(RELATIONS_CSV, doc.edit_relations());
    auto sidecar = [&](const std::string& part, const dclx_document::sidecar_type& value) {
      if(!options.include_annotations || !value)
        {
          remove(part);
        }
      else
        {
          update(part, (*value)->raw());
        }
    };
    sidecar(REFERENCES_DCLG, doc.get_references());
    sidecar(SUMMARY_DCLG, doc.get_summary());
    sidecar(TOC_DCLG, doc.get_toc());
    sidecar(CONCEPTS_DCLG, doc.get_concepts());
    // Supply declarations for legacy inputs only where none exists.
    for(const auto& path : zip.paths())
      {
        if(path != TYPES_PATH && path != RELS_PATH && model.type(path).empty())
          {
            model.declare(path, default_part_type(path));
          }
      }
    model.save(zip);
    return zip;
  }

  inline bool writer::write_dclx(const std::filesystem::path& path, dclx_document& doc,
                                 const writer_options& options)
  {
    try
      {
        auto archive = prepare(doc, options);
        publish_file(
            path,
            [&](std::ostream& stream) {
              zip_detail::output out;
              out.file = &stream;
              archive.write(out, options.verify, options.stats);
              return true;
            },
            options.replace);
        doc.set_last_error("");
        return true;
      }
    catch(const std::exception& error)
      {
        doc.set_last_error(error.what());
        return false;
      }
  }

  inline bool writer::write_dclx_buffer(dclx_document& doc, std::vector<std::byte>& data,
                                        const writer_options& options)
  {
    try
      {
        auto archive = prepare(doc, options);
        archive::bytes_type result;
        zip_detail::output out;
        out.bytes = &result;
        archive.write(out, options.verify, options.stats);
        data.swap(result);
        doc.set_last_error("");
        return true;
      }
    catch(const std::exception& error)
      {
        doc.set_last_error(error.what());
        return false;
      }
  }

}

#endif

#include <doclang.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char** argv)
{
  char xml[4096];
  dclg_document* document = NULL;
  dclg_buffer* snapshot = NULL;
  dclg_structure* structure = NULL;
  dclg_structure_view summary;
  dclg_structure_edit *wrap = NULL, *unwrap = NULL;
  const char text[] = "/doclang[1]/text[1]";
  const char group[] = "/doclang[1]/group[1]";
  dclg_span a = { text, sizeof text - 1 };
  dclg_span b = { group, sizeof group - 1 };
  int result = EXIT_FAILURE;
  FILE* input = argc == 2 ? fopen(argv[1], "rb") : NULL;
  if(!input)
    {
      return EXIT_FAILURE;
    }
  size_t length = fread(xml, 1, sizeof(xml), input);
  int complete = feof(input) && !ferror(input);
  fclose(input);
  if(!complete)
    {
      return EXIT_FAILURE;
    }

  if(dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &document)
         != DCLG_OK
     || dclg_document_read_xml(document, xml, length) != DCLG_OK
     || dclg_document_structure(document, &structure) != DCLG_OK
     || dclg_structure_get(structure, &summary) != DCLG_OK || !summary.is_flat || !summary.is_nested
     || dclg_document_group_range(document, a, a, NULL, &wrap) != DCLG_OK
     || dclg_document_ungroup(document, b, 0, NULL, &unwrap) != DCLG_OK
     || dclg_document_xml(document, &snapshot) != DCLG_OK)
    {
      fprintf(stderr, "%s\n", dclg_last_error());
    }
  else if(dclg_buffer_size(snapshot) == length
          && memcmp(xml, dclg_buffer_data(snapshot), length) == 0)
    {
      result = EXIT_SUCCESS;
    }
  dclg_structure_edit_release(unwrap);
  dclg_structure_edit_release(wrap);
  dclg_structure_release(structure);
  dclg_buffer_release(snapshot);
  dclg_document_release(document);
  return result;
}

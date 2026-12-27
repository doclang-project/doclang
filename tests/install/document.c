#include <doclang.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char** argv)
{
  char xml[4096];
  dclg_document* document = NULL;
  dclg_buffer* snapshot = NULL;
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
     || dclg_document_xml(document, &snapshot) != DCLG_OK)
    {
      fprintf(stderr, "%s\n", dclg_last_error());
    }
  else if(dclg_buffer_size(snapshot) == length
          && memcmp(xml, dclg_buffer_data(snapshot), length) == 0)
    {
      result = EXIT_SUCCESS;
    }
  dclg_buffer_release(snapshot);
  dclg_document_release(document);
  return result;
}

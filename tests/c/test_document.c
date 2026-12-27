#include <doclang.h>

#include <stdio.h>
#include <string.h>

/* Keep checks active when building with NDEBUG. */
#define CHECK(condition)                                                                           \
  do                                                                                               \
    {                                                                                              \
      if(!(condition))                                                                             \
        {                                                                                          \
          fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #condition, dclg_last_error());  \
          return 1;                                                                                \
        }                                                                                          \
    }                                                                                              \
  while(0)

int main(void)
{
  static const char xml[] = "<doclang><text>Gr\xc3\xbc\xc3\x9f"
                            "e \xe4\xb8\x96\xe7\x95\x8c</text></doclang>";
  static const char malformed[] = "<doclang><text>";
  dclg_document* doc = NULL;
  dclg_document* rejected = NULL;
  dclg_buffer* snapshot = NULL;
  dclg_buffer* empty = NULL;

  CHECK(dclg_abi_version() == DCLG_ABI_VERSION);
  CHECK(dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, NULL)
        == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &doc)
        == DCLG_OK);
  CHECK(doc != NULL);
  rejected = doc;
  CHECK(
      dclg_document_create(DCLG_ABI_VERSION + 1, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR, &rejected)
      == DCLG_VERSION_MISMATCH);
  CHECK(rejected == NULL);
  CHECK(
      dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR + 1, DCLG_VERSION_MINOR, &rejected)
      == DCLG_VERSION_MISMATCH);
  CHECK(
      dclg_document_create(DCLG_ABI_VERSION, DCLG_VERSION_MAJOR, DCLG_VERSION_MINOR + 1, &rejected)
      == DCLG_VERSION_MISMATCH);
  CHECK(rejected == NULL);
  CHECK(dclg_document_retain(NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_retain(doc) == DCLG_OK);
  dclg_document_release(doc);

  CHECK(dclg_document_read_xml(NULL, xml, sizeof(xml) - 1) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_read_xml(doc, NULL, 1) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_read_xml(doc, NULL, 0) == DCLG_INVALID_XML);
  CHECK(dclg_document_read_xml(doc, xml, sizeof(xml) - 1) == DCLG_OK);
  CHECK(dclg_last_error()[0] == 0);
  CHECK(dclg_document_xml(doc, NULL) == DCLG_INVALID_ARGUMENT);
  CHECK(dclg_document_xml(doc, &snapshot) == DCLG_OK);
  CHECK(snapshot != NULL);
  empty = snapshot;
  CHECK(dclg_document_xml(NULL, &empty) == DCLG_INVALID_ARGUMENT);
  CHECK(empty == NULL);

  CHECK(dclg_document_read_xml(doc, malformed, sizeof(malformed) - 1) == DCLG_INVALID_XML);
  CHECK(strstr(dclg_last_error(), "parse") != NULL);
  CHECK(dclg_document_xml(doc, &empty) == DCLG_OK);
  CHECK(empty != NULL && dclg_buffer_size(empty) == 0);
  dclg_buffer_release(empty);

  /* Use an explicit length, excluding trailing bytes in the input allocation. */
  CHECK(dclg_document_read_xml(doc, "<doclang/>extra", sizeof("<doclang/>") - 1) == DCLG_OK);
  dclg_document_release(doc);
  CHECK(dclg_buffer_size(snapshot) == sizeof(xml) - 1);
  CHECK(memcmp(dclg_buffer_data(snapshot), xml, sizeof(xml) - 1) == 0);
  dclg_buffer_release(snapshot);
  dclg_buffer_release(NULL);
  dclg_document_release(NULL);
  CHECK(dclg_buffer_data(NULL) == NULL && dclg_buffer_size(NULL) == 0);
  return 0;
}

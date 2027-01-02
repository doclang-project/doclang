#include <doclang.hpp>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

int main(int argc, char** argv)
{
  if(argc != 2)
    {
      return EXIT_FAILURE;
    }
  std::ifstream input(argv[1], std::ios::binary);
  if(not input)
    {
      return EXIT_FAILURE;
    }
  const std::string xml(std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{});
  doclang::DoclangDocument document(xml);
  auto thread = document.set_thread_id("/doclang[1]/text[1]", 7, { .keep_inverse = true });
  if(document.thread_info(7).members.size() != 1 || !document.is_flat() || !document.is_nested())
    {
      return EXIT_FAILURE;
    }
  document.undo(thread);
  return document.xml() == xml ? EXIT_SUCCESS : EXIT_FAILURE;
}

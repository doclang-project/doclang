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
  const doclang::DoclangDocument document(xml);
  return document.xml() == xml ? EXIT_SUCCESS : EXIT_FAILURE;
}

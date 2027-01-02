#ifndef DOCLANG_TEST_SPEC_CASES_H
#define DOCLANG_TEST_SPEC_CASES_H
#include "test_support.h"
#include <fstream>
#include <sstream>
#include <vector>
namespace test_support
{
  inline std::string decode(std::string value)
  {
    std::string text;
    for(std::size_t i = 0; i < value.size(); ++i)
      {
        if(value[i] == '\\')
          {
            char c = value.at(++i);
            text += c == 'n' ? '\n' : c == 'r' ? '\r' : '\t';
          }
        else
          {
            text += value[i];
          }
      }
    return text;
  }
  inline std::vector<std::vector<std::string>> cases(std::string file)
  {
    std::ifstream input(fixture("../conformance/" + file + ".tsv"));
    std::string line;
    CHECK(std::getline(input, line).good());
    std::vector<std::vector<std::string>> result;
    while(std::getline(input, line))
      {
        if(line.ends_with('\r'))
          {
            line.pop_back();
          }
        std::istringstream row(line);
        auto& fields = result.emplace_back();
        std::string value;
        while(std::getline(row, value, '\t'))
          {
            fields.push_back(decode(value));
          }
        CHECK(fields.size() == (file == "readings" || file == "virtual" ? 4 : 3));
      }
    CHECK(!result.empty());
    return result;
  }
}
#endif

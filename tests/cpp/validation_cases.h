#ifndef DOCLANG_TEST_VALIDATION_CASES_H
#define DOCLANG_TEST_VALIDATION_CASES_H

#include "test_support.h"

#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace test_support
{
  struct assertion_case
  {
    std::string id, valid, invalid;
  };
  inline std::vector<assertion_case> validation_cases()
  {
    std::ifstream file(fixture("../conformance/validation.tsv"));
    std::vector<assertion_case> result;
    std::string row;
    if(!std::getline(file, row) or row != "assertion\tvalid_body\tinvalid_body")
      {
        throw std::runtime_error("cannot read validation matrix");
      }
    while(std::getline(file, row))
      {
        const auto first = row.find('\t');
        const auto second = row.find('\t', first + 1);
        if(first == std::string::npos or second == std::string::npos
           or row.find('\t', second + 1) != std::string::npos)
          {
            throw std::runtime_error("malformed validation matrix row: " + row);
          }
        result.push_back({ row.substr(0, first), row.substr(first + 1, second - first - 1),
                           row.substr(second + 1) });
      }
    return result;
  }
}
#endif

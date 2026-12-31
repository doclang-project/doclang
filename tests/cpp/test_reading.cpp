#include <doclang/dclg_document.h>
#include "spec_cases.h"
using namespace doclang::native;
int main()
{
  for(auto& row : test_support::cases("readings"))
    {
      dclg_document doc;
      CHECK(doc.read("<doclang><text>" + row[1] + "</text></doclang>"));
      auto host = doc.root().child("text");
      auto value = read_block(host);
      CHECK(value.text == row[2]);
      std::string owners;
      for(auto run : value.runs)
        {
          if(!owners.empty())
            {
              owners += ",";
            }
          owners += run.owner == host ? "self" : run.owner.name();
          owners += ":" + std::to_string(run.start) + "-" + std::to_string(run.end);
        }
      CHECK(owners == row[3]);
    }
}

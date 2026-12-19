// extract_into() must reject a flattened member that is not a structure, as
// get() does, instead of leaving it empty.
#include "simdjson.h"
#include <string>

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct Name {
  std::string name{};
};

struct Person {
#if COMPILATION_TEST_USE_FAILING_CODE
  [[= simdjson::flatten]] std::string name{};
#else
  [[= simdjson::flatten]] Name person{};
#endif
};

int main() {
  auto json = R"({"name":"ada"})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Person person{};
  return doc.extract_into<"name">(person) == SUCCESS ? 0 : 1;
}

#else
int main() { return 0; }
#endif

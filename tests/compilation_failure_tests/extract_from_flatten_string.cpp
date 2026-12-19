// extract_from() must reject a flattened member that is not a structure, as
// to_json() does, instead of leaving it out.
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
  Person person{};
  std::string json;
  return extract_from<"name">(person).get(json) == SUCCESS ? 0 : 1;
}

#else
int main() { return 0; }
#endif

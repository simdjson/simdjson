// A transparent structure with base classes cannot be deserialized.

#include "simdjson.h"

using namespace simdjson;

struct base {
  int b{};
};

struct [[= simdjson::transparent]] T
#if COMPILATION_TEST_USE_FAILING_CODE
    : base
#endif
{
  int value{};
};

int main() {
  auto json = R"({"value":42})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  T t{};
  if (doc.get<T>().get(t)) { return 1; }
  return t.value == 42 ? 0 : 1;
}

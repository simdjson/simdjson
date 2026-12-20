// An alias of an inherited member that matches a derived member's JSON key
// makes two fields accept the same key. Deserialization must reject it at
// compile time with a message that names the duplicate key.

#include "simdjson.h"

using namespace simdjson;

struct base {
  [[= simdjson::alias<"y">]] int x{};
};

struct derived : base {
#if COMPILATION_TEST_USE_FAILING_CODE
  int y{};
#else
  int z{};
#endif
};

int main() {
  ondemand::parser parser;
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != SUCCESS) { return 1; }
  derived d{};
  return doc.get<derived>().get(d) == SUCCESS ? 0 : 1;
}

// Requesting a flatten member by its own name selects all of its fields, so
// duplicate keys inside the flattened structure are rejected at compile time.

#include "simdjson.h"

using namespace simdjson;

struct left {
  int x{};
};

struct right {
#if COMPILATION_TEST_USE_FAILING_CODE
  int x{};
#else
  [[= simdjson::rename<"y">]] int x{};
#endif
};

struct inner : left, right {};

struct outer {
  [[= simdjson::flatten]] inner nested{};
};

int main() {
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  outer o{};
  auto error = doc.extract_into<"nested">(o);
  return error == SUCCESS && static_cast<left &>(o.nested).x == 1 &&
         static_cast<right &>(o.nested).x == 2 ? 0 : 1;
}

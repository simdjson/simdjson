// Requesting a flatten member selects all of its fields, so duplicate keys
// inside the flattened structure are rejected by extract_from() at compile time.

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
  outer o{};
  std::string out;
#if COMPILATION_TEST_USE_FAILING_CODE
  if (simdjson::extract_from<"nested">(o).get(out) != SUCCESS) { return 1; }
  return 0;
#else
  if (simdjson::extract_from<"nested">(o).get(out) != SUCCESS) { return 1; }
  return out == R"({"x":0,"y":0})" ? 0 : 1;
#endif
}

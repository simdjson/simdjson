// extract_from rejects inherited duplicate keys it would emit, independently
// of the to_json check.

#include "simdjson.h"

using namespace simdjson;

struct base {
  int x{};
};

struct derived : base {
#if COMPILATION_TEST_USE_FAILING_CODE
  int x{};
  int y{};
#else
  [[= simdjson::rename<"y">]] int x{};
  int z{};
#endif
};

int main() {
  derived d{};
  std::string out;
  return simdjson::extract_from<"y">(d).get(out) == SUCCESS ? 0 : 1;
}

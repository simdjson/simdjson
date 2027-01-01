// extract_from rejects a structure with duplicate inherited keys, independently
// of the to_json check. The duplicate is outside the requested field.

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

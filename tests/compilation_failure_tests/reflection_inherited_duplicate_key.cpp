// A derived member that hides a base member produces two fields with the same
// JSON key. Serialization must reject it at compile time with a message that
// names the duplicate key.

#include "simdjson.h"

using namespace simdjson;

struct base {
  int x{};
};

struct derived : base {
#if COMPILATION_TEST_USE_FAILING_CODE
  int x{};
#else
  [[= simdjson::rename<"y">]] int x{};
#endif
};

int main() {
  derived d{};
  std::string out;
  return builder::to_json(d, out) == SUCCESS ? 0 : 1;
}

// A derived member that hides a base member emits the same JSON key twice.
// Serialization rejects it at compile time; the rename avoids the collision.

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
  if (builder::to_json(d, out) != SUCCESS) { return 1; }
  if (simdjson::extract_from<"x">(d).get(out) != SUCCESS) { return 1; }
  return 0;
}

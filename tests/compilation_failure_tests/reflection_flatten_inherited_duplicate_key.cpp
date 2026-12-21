// A derived member colliding with a key of a flattened member in a base.
#include "simdjson.h"

using namespace simdjson;

struct part {
  int x{};
};

struct base {
  [[= simdjson::flatten]] part p{};
};

struct derived : base {
#if COMPILATION_TEST_USE_FAILING_CODE
  int x{};
#else
  int y{};
#endif
};

int main() {
  derived d{};
  std::string out;
#if COMPILATION_TEST_USE_FAILING_CODE
  if (builder::to_json(d, out)) { return 1; }
  return 0;
#else
  d.y = 2;
  if (builder::to_json(d, out)) { return 1; }
  return out == R"({"x":0,"y":2})" ? 0 : 1;
#endif
}

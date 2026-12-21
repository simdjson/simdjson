// A derived member that hides an inherited member makes two fields accept the
// same JSON key during deserialization.

#include "simdjson.h"

using namespace simdjson;

struct base {
  int x{};
};

struct derived : base {
#if COMPILATION_TEST_USE_FAILING_CODE
  int x{};
#else
  int y{};
#endif
};

int main() {
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  derived d{};
  if (doc.get<derived>().get(d) != SUCCESS) { return 1; }
#if COMPILATION_TEST_USE_FAILING_CODE
  return 0;
#else
  return static_cast<base &>(d).x == 1 && d.y == 2 ? 0 : 1;
#endif
}

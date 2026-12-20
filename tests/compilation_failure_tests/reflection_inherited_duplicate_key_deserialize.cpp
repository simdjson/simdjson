// Two bases that declare a member with the same JSON key collide during
// deserialization. A renamed member avoids the collision. The message must
// name the duplicate key.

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

struct derived : left, right {};

int main() {
  ondemand::parser parser;
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != SUCCESS) { return 1; }
  derived d{};
  if (doc.get<derived>().get(d) != SUCCESS) { return 1; }
  return static_cast<left &>(d).x == 1 && static_cast<right &>(d).x == 2 ? 0 : 1;
}

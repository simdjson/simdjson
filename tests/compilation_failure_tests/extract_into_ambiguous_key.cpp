// A requested field name that matches more than one member names the
// conflicting members.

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
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  derived d{};
  auto error = doc.extract_into<"x">(d);
  return error == SUCCESS && static_cast<left &>(d).x == 1 ? 0 : 1;
}

// A derived member that hides a base member produces two fields with the same
// JSON key. Both serialization and deserialization must reject it at compile
// time with a message that names the duplicate key.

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
  ondemand::parser parser;
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != SUCCESS) { return 1; }
  return doc.get<derived>().get(d) == SUCCESS ? 0 : 1;
}

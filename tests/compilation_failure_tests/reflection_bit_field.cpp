// A bit-field cannot bind to the reference the deserializer writes through.
// It must fail to compile with a message that names the member. Serialization
// still supports bit-fields.

#include "simdjson.h"
using namespace simdjson;

struct T {
#if COMPILATION_TEST_USE_FAILING_CODE
  int a : 3;
#else
  int a{};
#endif
  int b{};
};

int main() {
  ondemand::parser parser;
  auto json = R"({"a":1,"b":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != simdjson::SUCCESS) { return 1; }
  T t{};
  return doc.get<T>().get(t) == simdjson::SUCCESS ? 0 : 1;
}

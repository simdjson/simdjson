// An unnamed member (an anonymous union or struct) cannot be keyed or bound
// to a reference. It must fail to compile with a message that names the
// problem instead of throwing inside identifier_of.

#include "simdjson.h"
using namespace simdjson;

struct T {
  int x{};
#if COMPILATION_TEST_USE_FAILING_CODE
  union {
    int y;
  };
#else
  int y{};
#endif
};

int main() {
  ondemand::parser parser;
  auto json = R"({"x":1,"y":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != simdjson::SUCCESS) { return 1; }
  T t{};
  return doc.get<T>().get(t) == simdjson::SUCCESS ? 0 : 1;
}

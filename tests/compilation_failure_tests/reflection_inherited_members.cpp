// Reflection only walks direct data members. A base class would silently lose
// its members, so it must fail to compile with a message that names the type.
// The passing variant shows the intended workaround: flatten the base.

#include "simdjson.h"
using namespace simdjson;

struct base {
  int b{};
};

struct T
#if COMPILATION_TEST_USE_FAILING_CODE
    : base
#endif
{
#if !COMPILATION_TEST_USE_FAILING_CODE
  [[= simdjson::flatten]] base b{};
#endif
  int d{};
};

int main() {
  ondemand::parser parser;
  auto json = R"({"b":1,"d":2})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != simdjson::SUCCESS) { return 1; }
  T t{};
  return doc.get<T>().get(t) == simdjson::SUCCESS ? 0 : 1;
}

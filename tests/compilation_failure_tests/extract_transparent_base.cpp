// A transparent structure with base classes is invalid. extract_from() and
// extract_into() must reject it with the same diagnostic as to_json() and
// get<T>().

#include "simdjson.h"

using namespace simdjson;

struct base {
  int b{};
};

struct [[= simdjson::transparent]] T
#if COMPILATION_TEST_USE_FAILING_CODE
    : base
#endif
{
  int value{};
};

int main() {
  T t{};
  auto out = simdjson::extract_from<"value">(t);
  if (out.error() != SUCCESS) { return 1; }
  auto json = R"({"value":42})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  auto error = doc.extract_into<"value">(t);
  return error == SUCCESS && t.value == 42 ? 0 : 1;
}

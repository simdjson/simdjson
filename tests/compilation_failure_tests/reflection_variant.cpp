// std::variant and std::tuple have no reflectable data members. Reflection
// would return SUCCESS without touching the value, so the type must be
// rejected with a message that names std::variant and std::tuple.

#include "simdjson.h"
#include <string>
#include <variant>
using namespace simdjson;

struct T {
#if COMPILATION_TEST_USE_FAILING_CODE
  std::variant<int, std::string> v{};
#else
  int v{};
#endif
};

int main() {
  ondemand::parser parser;
  auto json = R"({"v":1})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != simdjson::SUCCESS) { return 1; }
  T t{};
  return doc.get<T>().get(t) == simdjson::SUCCESS ? 0 : 1;
}

// std::array has no public data members, so reflection would deserialize its
// private storage and fail deep inside the value accessors. The member must be
// rejected with a message that names it and suggests std::vector.

#include "simdjson.h"
#include <array>
#include <vector>
using namespace simdjson;

struct T {
#if COMPILATION_TEST_USE_FAILING_CODE
  std::array<int, 3> a{};
#else
  std::vector<int> a{};
#endif
};

int main() {
  ondemand::parser parser;
  auto json = R"({"a":[1,2,3]})"_padded;
  ondemand::document doc;
  if (parser.iterate(json).get(doc) != simdjson::SUCCESS) { return 1; }
  T t{};
  return doc.get<T>().get(t) == simdjson::SUCCESS ? 0 : 1;
}

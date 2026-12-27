// A std::string_view taken from the temporary returned by simdjson::from points
// into the parser, which is reused by the next simdjson::from.
#include "simdjson.h"
#include <string>
#include <string_view>

#if SIMDJSON_SUPPORTS_CONCEPTS
using namespace simdjson;

int main() {
  auto json = R"("abc")"_padded;
#if COMPILATION_TEST_USE_FAILING_CODE
  std::string_view out;
#else
  std::string out;
#endif
  return simdjson::from(json).get(out) == SUCCESS ? 0 : 1;
}
#else
int main() { return 0; }
#endif

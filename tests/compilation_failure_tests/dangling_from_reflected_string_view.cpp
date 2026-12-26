// simdjson::from cannot return a reflected structure with a std::string_view
// member: the view points into the parser buffer, which does not outlive the
// parse here.
#include "simdjson.h"
#include <string>
#include <string_view>

#if SIMDJSON_STATIC_REFLECTION
using namespace simdjson;

struct Record {
#if COMPILATION_TEST_USE_FAILING_CODE
  std::string_view name{};
#else
  std::string name{};
#endif
};

int main() {
  auto json = R"({"name":"ada"})"_padded;
  Record record{};
  return simdjson::from(json).get(record) == SUCCESS ? 0 : 1;
}
#else
int main() { return 0; }
#endif

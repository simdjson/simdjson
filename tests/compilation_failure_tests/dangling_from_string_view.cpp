// simdjson::from cannot return a value that holds std::string_view: the view
// points into the parser buffer, which does not outlive the parse here.
#include "simdjson.h"
#include <string>
#include <string_view>
#include <vector>

#if SIMDJSON_SUPPORTS_CONCEPTS
using namespace simdjson;

int main() {
  padded_string json(std::string(R"(["a","b"])"));
#if COMPILATION_TEST_USE_FAILING_CODE
  std::vector<std::string_view> out;
#else
  std::vector<std::string> out;
#endif
  return simdjson::from(json).get(out) == SUCCESS ? 0 : 1;
}
#else
int main() { return 0; }
#endif

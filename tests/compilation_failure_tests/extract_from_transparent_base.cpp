// A transparent structure with base classes is invalid. extract_from() must
// reject it with the same diagnostic as to_json().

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
  std::string out;
  if (simdjson::extract_from<"value">(t).get(out) != SUCCESS) { return 1; }
  return out == R"({"value":0})" ? 0 : 1;
}

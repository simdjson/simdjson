// The extract_from duplicate check includes non-public members of a flattened
// member, matching what to_json would write for that member.

#include "simdjson.h"

using namespace simdjson;

struct inner {
  int a{};
private:
  int b{};
};

struct outer {
#if COMPILATION_TEST_USE_FAILING_CODE
  int b{};
#else
  [[= simdjson::rename<"c">]] int b{};
#endif
  [[= simdjson::flatten]] inner in{};
};

int main() {
  outer o{};
  std::string out;
  return simdjson::extract_from<"in">(o).get(out) == SUCCESS ? 0 : 1;
}

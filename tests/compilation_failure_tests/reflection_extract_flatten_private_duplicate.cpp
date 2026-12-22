// A requested flatten member is written as to_json writes it, including its
// non-public members. extract_from rejects a key that collides with those.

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

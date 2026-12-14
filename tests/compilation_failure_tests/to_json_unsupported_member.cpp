// A member that the builder cannot write must fail to compile with a message
// that names the member and its type. Members that are skipped or written by
// a with<Adapter> annotation are exempt.

#include "simdjson.h"

struct pointer_as_int {
  static void serialize(simdjson::builder::string_builder &b, int *const &p) {
    b.append(p ? int64_t(*p) : int64_t(0));
  }
};

struct inner {
#if COMPILATION_TEST_USE_FAILING_CODE
  int *p = nullptr;
#else
  int p = 0;
#endif
};

struct outer {
  int a = 1;
  inner in{};
  [[= simdjson::skip]] int *skipped = nullptr;
  [[= simdjson::with<pointer_as_int>]] int *adapted = nullptr;
};

int main() {
  outer s;
  std::string json;
  return simdjson::to_json(s).get(json) == simdjson::SUCCESS ? 0 : 1;
}

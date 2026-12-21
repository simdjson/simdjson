// extract_from() rejects a repeated emitted key among the requested members,
// and ignores duplicates among the members that are not requested.

#include "simdjson.h"

using namespace simdjson;

struct left {
  int x{};
  int other{};
};

struct right {
  int x{};
};

struct derived : left, right {};

int main() {
  derived d{};
  d.other = 7;
  std::string out;
#if COMPILATION_TEST_USE_FAILING_CODE
  if (simdjson::extract_from<"x">(d).get(out) != SUCCESS) { return 1; }
  return 0;
#else
  if (simdjson::extract_from<"other">(d).get(out) != SUCCESS) { return 1; }
  return out == R"({"other":7})" ? 0 : 1;
#endif
}

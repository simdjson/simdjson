// A transparent structure is serialized as its single data member. Base
// classes would be silently dropped, so a transparent structure with bases
// must fail to compile with a message that names the restriction.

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
  return builder::to_json(t, out) == SUCCESS ? 0 : 1;
}

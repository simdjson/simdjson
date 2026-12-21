// A member marked skip is never serialized, so extract_from() must refuse to
// compile when it is requested.
//
// The CMake harness compiles this twice: with COMPILATION_TEST_USE_FAILING_CODE
// unset (the member that is not skipped is requested, which must compile) and
// set to 1 (the skipped member is requested, which must fail to compile).
#include "simdjson.h"

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct Account {
  std::string name{};
  [[= simdjson::skip]] std::string secret{};
};

int main() {
  Account account{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto output = simdjson::extract_from<"secret">(account);
#else
  auto output = simdjson::extract_from<"name">(account);
#endif
  return output.error() == SUCCESS ? 0 : 1;
}

#else
int main() { return 0; }
#endif

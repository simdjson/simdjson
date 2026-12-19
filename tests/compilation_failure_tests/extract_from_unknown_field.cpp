// A field name passed to extract_from() that matches no member of the
// structure must fail to compile instead of being silently left out of the
// JSON. Member names are matched after applying rename and alias, as in the
// positive case below.
//
// The CMake harness compiles this twice: with COMPILATION_TEST_USE_FAILING_CODE
// unset (field names that match, which must compile) and set to 1 (a typo,
// which must fail to compile with the static_assert message below).
#include "simdjson.h"

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct User {
  [[= simdjson::rename<"e_mail">]] std::string email{};
  std::string model{};
};

int main() {
  User user{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto json = simdjson::extract_from<"e_mail", "modle">(user);
#else
  auto json = simdjson::extract_from<"e_mail", "model">(user);
#endif
  return json.error() == SUCCESS ? 0 : 1;
}

#else
int main() { return 0; }
#endif

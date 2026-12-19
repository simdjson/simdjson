// A field name passed to extract_into() that matches no member of the target
// structure must fail to compile instead of returning SUCCESS without
// extracting anything. Member names are matched after applying rename and
// alias, as in the positive case below.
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
  auto json = R"({"e_mail":"ada@example.com","model":"Camry"})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  User user{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"e_mail", "modle">(user);
#else
  auto error = doc.extract_into<"e_mail", "model">(user);
#endif
  return error == SUCCESS ? 0 : 1;
}

#else
int main() { return 0; }
#endif

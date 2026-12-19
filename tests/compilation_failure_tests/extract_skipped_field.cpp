// A member marked skip is never deserialized nor serialized, so extract_into()
// and extract_from() must refuse to compile when it is requested.
//
// The CMake harness compiles this twice: with COMPILATION_TEST_USE_FAILING_CODE
// unset (only the member that is not skipped is requested, which must compile)
// and set to 1 (the skipped member is requested, which must fail to compile
// with the static_assert message).
#include "simdjson.h"

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct Account {
  std::string name{};
  [[= simdjson::skip]] std::string secret{};
};

int main() {
  auto json = R"({"name":"ada","secret":"hunter2"})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Account account{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"secret">(account);
  auto output = simdjson::extract_from<"secret">(account);
#else
  auto error = doc.extract_into<"name">(account);
  auto output = simdjson::extract_from<"name">(account);
#endif
  return (error == SUCCESS && output.error() == SUCCESS) ? 0 : 1;
}

#else
int main() { return 0; }
#endif

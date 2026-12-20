// extract_into() is noexcept: the deserialize function of a with<Adapter>
// annotation on a member of a base class must be noexcept too.
//
// The CMake harness compiles this twice: with COMPILATION_TEST_USE_FAILING_CODE
// unset (a noexcept adapter, which must compile) and set to 1 (an adapter that
// may throw, which must fail to compile with the static_assert message).
#include "simdjson.h"

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct yes_no {
#if COMPILATION_TEST_USE_FAILING_CODE
  static error_code deserialize(ondemand::value &v, bool &out) {
#else
  static error_code deserialize(ondemand::value &v, bool &out) noexcept {
#endif
    std::string_view s;
    SIMDJSON_TRY(v.get_string().get(s));
    out = (s == "yes");
    return SUCCESS;
  }
};

struct Base {
  [[= simdjson::with<yes_no>]] bool enabled{};
};

struct Derived : Base {
  int count{};
};

int main() {
  auto json = R"({"enabled":"yes","count":2})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Derived derived{};
  auto error = doc.extract_into<"enabled", "count">(derived);
  return (error == SUCCESS && derived.enabled && derived.count == 2) ? 0 : 1;
}

#else
int main() { return 0; }
#endif

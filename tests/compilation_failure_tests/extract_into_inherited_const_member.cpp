// A const member of a public base is not accepted by extract_into().

#include "simdjson.h"

using namespace simdjson;

struct Base {
  const int version = 2;
  int base_id{};
};

struct Derived : Base {
  int other{};
};

int main() {
  auto json = R"({"base_id":1,"other":2})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Derived d{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"version">(d);
#else
  auto error = doc.extract_into<"base_id", "other">(d);
#endif
  return error == SUCCESS && d.base_id == 1 && d.other == 2 && d.version == 2 ? 0 : 1;
}

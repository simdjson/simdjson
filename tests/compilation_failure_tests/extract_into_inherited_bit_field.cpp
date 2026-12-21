// A bit-field in a public base cannot be deserialized by extract_into().

#include "simdjson.h"

using namespace simdjson;

struct BitBase {
  unsigned bits : 4;
  int base_value{};
};

struct BitDerived : BitBase {
  int other{};
};

int main() {
  auto json = R"({"bits":3,"base_value":1,"other":4})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  BitDerived d{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"bits">(d);
#else
  auto error = doc.extract_into<"other">(d);
#endif
  return error == SUCCESS && static_cast<BitBase &>(d).bits == 0 && d.other == 4 ? 0 : 1;
}

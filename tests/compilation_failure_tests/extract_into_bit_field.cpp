// A bit-field cannot be deserialized, not even by extract_into().

#include "simdjson.h"

using namespace simdjson;

struct Flags {
  unsigned value : 4;
  int other{};
};

int main() {
  auto json = R"({"value":3,"other":4})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Flags flags{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"value">(flags);
#else
  auto error = doc.extract_into<"other">(flags);
#endif
  return error == SUCCESS && flags.value == 0 && flags.other == 4 ? 0 : 1;
}

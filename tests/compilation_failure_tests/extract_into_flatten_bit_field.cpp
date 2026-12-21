// A bit-field inside a flattened member cannot be deserialized by extract_into().

#include "simdjson.h"

using namespace simdjson;

struct BitInner {
  unsigned bits : 4;
};

struct BitsHolder {
  [[= simdjson::flatten]] BitInner inner{};
  int other{};
};

int main() {
  auto json = R"({"bits":3,"other":4})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  BitsHolder holder{};
#if COMPILATION_TEST_USE_FAILING_CODE
  auto error = doc.extract_into<"bits">(holder);
#else
  auto error = doc.extract_into<"other">(holder);
#endif
  return error == SUCCESS && holder.inner.bits == 0 && holder.other == 4 ? 0 : 1;
}

// A transparent bit-field member serializes but cannot be deserialized.

#include "simdjson.h"

using namespace simdjson;

struct [[= simdjson::transparent]] Flags {
  unsigned value : 4;
};

int main() {
  Flags flags{};
  flags.value = 3;
#if COMPILATION_TEST_USE_FAILING_CODE
  auto json = R"({"value":3})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Flags out{};
  if (doc.get<Flags>().get(out)) { return 1; }
  return out.value == 3 ? 0 : 1;
#else
  std::string out;
  if (builder::to_json(flags, out)) { return 1; }
  return out == "3" ? 0 : 1;
#endif
}

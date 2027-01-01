// A compiled JSON Pointer must start with '/' unless it is empty.

#include "simdjson.h"

using namespace simdjson;

int main() {
  padded_string json = R"({"name":1})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
#if COMPILATION_TEST_USE_FAILING_CODE
  auto result = ondemand::json_path::at_pointer_compiled<"name">(doc);
#else
  auto result = ondemand::json_path::at_pointer_compiled<"/name">(doc);
#endif
  return result.error();
}

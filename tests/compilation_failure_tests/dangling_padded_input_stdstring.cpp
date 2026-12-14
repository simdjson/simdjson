// A padded_input built from a std::string may point into the string. A
// temporary std::string is destroyed at the end of the full-expression, so
// using the padded_input afterwards would read freed memory. It must not
// compile.

#include <string>

#include "simdjson.h"

std::string make_json() { return R"({"a":1})"; }

int main() {
#if COMPILATION_TEST_USE_FAILING_CODE
  simdjson::padded_input input(make_json());
#else
  std::string json = make_json();
  simdjson::padded_input input(json);
#endif
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  if (parser.iterate(input).get(doc)) { return 1; }
  int64_t a;
  return doc["a"].get_int64().get(a) == simdjson::SUCCESS && a == 1 ? 0 : 1;
}

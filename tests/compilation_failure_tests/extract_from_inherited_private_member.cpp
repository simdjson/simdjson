// A private member of a public base is not accepted by extract_from().

#include "simdjson.h"

using namespace simdjson;

struct Base {
  int base_id{};
private:
  int secret = 7;
};

struct Derived : Base {
  int other{};
};

int main() {
  Derived d{};
  std::string out;
#if COMPILATION_TEST_USE_FAILING_CODE
  if (simdjson::extract_from<"secret">(d).get(out) != SUCCESS) { return 1; }
  return 0;
#else
  if (simdjson::extract_from<"base_id", "other">(d).get(out) != SUCCESS) { return 1; }
  return out == R"({"base_id":0,"other":0})" ? 0 : 1;
#endif
}

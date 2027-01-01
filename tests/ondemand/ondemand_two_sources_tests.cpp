// This program has two source files that include simdjson.h: an inline
// variable must be the same object in both.
#include "simdjson.h"
#include "test_ondemand.h"

#if SIMDJSON_SUPPORTS_CONCEPTS
const void *address_of_from_in_other_source();
#endif

namespace two_sources_tests {
#if SIMDJSON_SUPPORTS_CONCEPTS
  bool from_is_shared() {
    TEST_START();
    const void *here = &simdjson::from;
    ASSERT_TRUE(here == address_of_from_in_other_source());
    TEST_SUCCEED();
  }
#endif

  bool run() {
    return
#if SIMDJSON_SUPPORTS_CONCEPTS
      from_is_shared() &&
#endif
      true;
  }
} // namespace two_sources_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, two_sources_tests::run);
}

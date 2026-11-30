// Checks that padded_string_builder::convert() returns a string whose padding
// is zeroed and that printing a padded_string writes exactly size() bytes.
// The array forms of operator new are replaced so that fresh memory holds
// 0xAA, as a reused heap block would, instead of the zeros many allocators
// hand out for new pages.
#include "simdjson.h"
#include "test_macros.h"
#include "test_main.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <sstream>
#include <string>

namespace {
// Number of nothrow array allocations that went through our operator new.
size_t filled = 0;

void *filled_malloc(size_t n) {
  if (n == 0) {
    n = 1;
  }
  void *p = std::malloc(n);
  if (p != nullptr) {
    std::memset(p, 0xAA, n);
  }
  return p;
}
} // namespace

void *operator new[](size_t n, const std::nothrow_t &) noexcept {
  filled++;
  return filled_malloc(n);
}
void *operator new[](size_t n) {
  void *p = filled_malloc(n);
  if (p == nullptr) {
#if __cpp_exceptions
    throw std::bad_alloc();
#else
    std::abort();
#endif
  }
  return p;
}
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }

using namespace simdjson;

namespace padded_string_builder_padding_tests {

bool padding_is_zero(const padded_string &s) {
  for (size_t i = s.size(); i < s.size() + SIMDJSON_PADDING; i++) {
    if (s.data()[i] != 0) {
      std::cerr << "  non-zero padding byte at offset " << i << std::endl;
      return false;
    }
  }
  return true;
}

std::string print(const padded_string &s) {
  std::ostringstream out;
  out << s;
  return out.str();
}

bool small_convert() {
  TEST_START();
  size_t before = filled;
  padded_string_builder builder;
  ASSERT_TRUE(builder.append("[1,2]"));
  padded_string s = builder.convert();
  if (filled == before) {
    std::cout << "  allocation did not reach our operator new, skipping" << std::endl;
    TEST_SUCCEED();
  }
  ASSERT_EQUAL(s.size(), 5);
  ASSERT_TRUE(padding_is_zero(s));
  ASSERT_EQUAL(print(s), "[1,2]");
  TEST_SUCCEED();
}

bool grown_convert() {
  TEST_START();
  std::string expected;
  padded_string_builder builder;
  for (size_t i = 0; i < 1000; i++) {
    ASSERT_TRUE(builder.append("12345,"));
    expected.append("12345,");
  }
  padded_string s = builder.convert();
  ASSERT_EQUAL(s.size(), expected.size());
  ASSERT_TRUE(padding_is_zero(s));
  ASSERT_EQUAL(print(s), expected);
  TEST_SUCCEED();
}

bool empty_convert() {
  TEST_START();
  padded_string_builder builder;
  padded_string s = builder.convert();
  ASSERT_EQUAL(s.size(), 0);
  ASSERT_EQUAL(print(s), "");
  padded_string_builder reserved(100);
  padded_string t = reserved.convert();
  ASSERT_EQUAL(t.size(), 0);
  ASSERT_TRUE(padding_is_zero(t));
  ASSERT_EQUAL(print(t), "");
  TEST_SUCCEED();
}

bool print_default() {
  TEST_START();
  padded_string s;
  ASSERT_EQUAL(print(s), "");
  TEST_SUCCEED();
}

bool print_embedded_null() {
  TEST_START();
  std::string input("a\0b", 3);
  padded_string s(input);
  ASSERT_EQUAL(print(s), input);
  TEST_SUCCEED();
}

bool run() {
  return small_convert() &&
         grown_convert() &&
         empty_convert() &&
         print_default() &&
         print_embedded_null();
}

} // namespace padded_string_builder_padding_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, padded_string_builder_padding_tests::run);
}

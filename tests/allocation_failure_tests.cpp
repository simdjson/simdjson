// Checks that a parser survives a failed allocation: allocate() returns
// MEMALLOC, the parser keeps its previous capacity and depth, and it can still
// parse documents. Failures are injected by replacing the array forms of
// operator new and making one allocation of a chosen size return nullptr.
#include "simdjson.h"
#include "test_macros.h"
#include "test_main.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <new>
#include <string>

namespace {
// When non-zero, the next nothrow new[] of exactly this many bytes fails.
size_t fail_size = 0;
// Number of allocations made to fail so far.
size_t injected = 0;
// Number of library-side checks where the injection fired, and where it did not.
size_t fired = 0;
size_t missed = 0;
} // namespace

// If GCC inlines only one of new and delete, it sees malloc without free, or the reverse, and warns. Not
// simdjson_never_inline, which contains the keyword inline: it is not allowed for these functions.
#if defined(__GNUC__)
#define NEVER_INLINE __attribute__((noinline))
#else
#define NEVER_INLINE
#endif

NEVER_INLINE void *operator new[](size_t n, const std::nothrow_t &) noexcept {
  if (fail_size != 0 && n == fail_size) {
    fail_size = 0;
    injected++;
    return nullptr;
  }
  return std::malloc(n == 0 ? 1 : n);
}
NEVER_INLINE void *operator new[](size_t n) {
  void *p = std::malloc(n == 0 ? 1 : n);
  if (p == nullptr) {
#if __cpp_exceptions
    throw std::bad_alloc();
#else
    std::abort();
#endif
  }
  return p;
}
NEVER_INLINE void operator delete[](void *p) noexcept { std::free(p); }
NEVER_INLINE void operator delete[](void *p, size_t) noexcept { std::free(p); }
NEVER_INLINE void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }

#if __cpp_exceptions
namespace {
// When non-zero, the next new of at least this many bytes throws. A
// std::string grows through this form of operator new.
size_t fail_at_least = 0;
} // namespace

NEVER_INLINE void *operator new(size_t n) {
  if (fail_at_least != 0 && n >= fail_at_least) {
    fail_at_least = 0;
    injected++;
    throw std::bad_alloc();
  }
  void *p = std::malloc(n == 0 ? 1 : n);
  if (p == nullptr) { throw std::bad_alloc(); }
  return p;
}
NEVER_INLINE void *operator new(size_t n, const std::nothrow_t &) noexcept {
  return std::malloc(n == 0 ? 1 : n);
}
NEVER_INLINE void operator delete(void *p) noexcept { std::free(p); }
NEVER_INLINE void operator delete(void *p, size_t) noexcept { std::free(p); }
NEVER_INLINE void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
#endif

using namespace simdjson;

namespace allocation_failure_tests {

// Bytes requested for the stage 1 structural index buffer of a given capacity.
size_t structural_bytes(size_t capacity) {
  return (SIMDJSON_ROUNDUP_N(capacity, 64) + 9) * sizeof(uint32_t);
}
// Bytes requested for the On-Demand string buffer of a given capacity.
size_t ondemand_string_bytes(size_t capacity) {
  return SIMDJSON_ROUNDUP_N(5 * (capacity / 3) + SIMDJSON_PADDING, 64);
}

// Arms the injection and runs allocate(); if the allocation never reached our
// operator new (e.g. simdjson is a DLL with its own allocator), tells the
// caller to skip the check.
template <typename P>
bool allocate_with_failure(P &parser, size_t capacity, size_t depth, size_t bytes, error_code &err) {
  size_t before = injected;
  fail_size = bytes;
  err = parser.allocate(capacity, depth);
  fail_size = 0;
  if (injected == before) {
    std::cout << "  injection did not fire, skipping" << std::endl;
    missed++;
    return false;
  }
  fired++;
  return true;
}

bool sum_ondemand(ondemand::parser &parser, int64_t &sum) {
  auto json = "[1,2,3]"_padded;
  ondemand::document doc;
  ASSERT_SUCCESS( parser.iterate(json).get(doc) );
  ondemand::array array;
  ASSERT_SUCCESS( doc.get_array().get(array) );
  sum = 0;
  for (auto value : array) {
    int64_t x;
    ASSERT_SUCCESS( value.get_int64().get(x) );
    sum += x;
  }
  return true;
}

bool sum_dom(dom::parser &parser, int64_t &sum) {
  auto json = "[1,2,3]"_padded;
  dom::array array;
  ASSERT_SUCCESS( parser.parse(json).get_array().get(array) );
  sum = 0;
  for (dom::element val : array) {
    int64_t x;
    ASSERT_SUCCESS( val.get_int64().get(x) );
    sum += x;
  }
  return true;
}

bool ondemand_structural_indexes_failure() {
  TEST_START();
  ondemand::parser parser;
  ASSERT_SUCCESS( parser.allocate(1024, 64) );
  error_code err;
  if (allocate_with_failure(parser, 4096, 64, structural_bytes(4096), err)) {
    ASSERT_ERROR( err, MEMALLOC );
    ASSERT_EQUAL( parser.capacity(), 1024 );
    ASSERT_EQUAL( parser.max_depth(), 64 );
    int64_t sum;
    if (!sum_ondemand(parser, sum)) { return false; }
    ASSERT_EQUAL( sum, 6 );
  }
  ASSERT_SUCCESS( parser.allocate(4096, 64) );
  ASSERT_EQUAL( parser.capacity(), 4096 );
  TEST_SUCCEED();
}

bool ondemand_string_buffer_failure() {
  TEST_START();
  ondemand::parser parser;
  ASSERT_SUCCESS( parser.allocate(1024, 64) );
  // The string buffer is allocated by inline header code, so the injection
  // fires even when simdjson is a DLL.
  size_t before = injected;
  fail_size = ondemand_string_bytes(4096);
  error_code err = parser.allocate(4096, 64);
  fail_size = 0;
  ASSERT_EQUAL( injected, before + 1 );
  ASSERT_ERROR( err, MEMALLOC );
  ASSERT_EQUAL( parser.capacity(), 1024 );
  ASSERT_EQUAL( parser.max_depth(), 64 );
  int64_t sum;
  if (!sum_ondemand(parser, sum)) { return false; }
  ASSERT_EQUAL( sum, 6 );
  TEST_SUCCEED();
}

bool ondemand_fresh_parser_failure() {
  TEST_START();
  ondemand::parser parser;
  error_code err;
  if (allocate_with_failure(parser, 4096, 64, structural_bytes(4096), err)) {
    ASSERT_ERROR( err, MEMALLOC );
    ASSERT_EQUAL( parser.capacity(), 0 );
    int64_t sum;
    if (!sum_ondemand(parser, sum)) { return false; }
    ASSERT_EQUAL( sum, 6 );
  }
  TEST_SUCCEED();
}

bool ondemand_depth_failure() {
  TEST_START();
  ondemand::parser parser;
  ASSERT_SUCCESS( parser.allocate(1024, 64) );
  // 777 bools: the is_array stack is the only allocation of that size.
  error_code err;
  if (allocate_with_failure(parser, 1024, 777, 777 * sizeof(bool), err)) {
    ASSERT_ERROR( err, MEMALLOC );
    ASSERT_EQUAL( parser.capacity(), 1024 );
    ASSERT_EQUAL( parser.max_depth(), 64 );
    int64_t sum;
    if (!sum_ondemand(parser, sum)) { return false; }
    ASSERT_EQUAL( sum, 6 );
  }
  TEST_SUCCEED();
}

bool dom_structural_indexes_failure() {
  TEST_START();
  dom::parser parser;
  ASSERT_SUCCESS( parser.allocate(1024, 64) );
  error_code err;
  if (allocate_with_failure(parser, 4096, 64, structural_bytes(4096), err)) {
    ASSERT_ERROR( err, MEMALLOC );
    ASSERT_EQUAL( parser.capacity(), 1024 );
    ASSERT_EQUAL( parser.max_depth(), 64 );
    int64_t sum;
    if (!sum_dom(parser, sum)) { return false; }
    ASSERT_EQUAL( sum, 6 );
  }
  TEST_SUCCEED();
}

bool dom_depth_failure() {
  TEST_START();
  dom::parser parser;
  ASSERT_SUCCESS( parser.allocate(1024, 64) );
  error_code err;
  if (allocate_with_failure(parser, 1024, 777, 777 * sizeof(bool), err)) {
    ASSERT_ERROR( err, MEMALLOC );
    ASSERT_EQUAL( parser.capacity(), 1024 );
    ASSERT_EQUAL( parser.max_depth(), 64 );
    int64_t sum;
    if (!sum_dom(parser, sum)) { return false; }
    ASSERT_EQUAL( sum, 6 );
  }
  TEST_SUCCEED();
}

// A number that is the whole document, or close to the end of an unpadded one, is parsed from a copy. Only
// long numbers need an allocation for it.
bool dom_number_copy_failure() {
  TEST_START();
  const std::string number(70, '7');
  std::string array = "[";
  array += number;
  array += "]";

  struct test_case {
    std::string json;
    bool unpadded;
  };
  const test_case cases[] = {{number, false}, {number, true}, {array, true}};

  for (const test_case &test : cases) {
    const padded_string json(test.json);
    dom::parser parser;
    parser.number_as_string(true);
    const auto parse = [&]() {
      return test.unpadded ? parser.parse_unpadded(json.data(), json.size()) : parser.parse(json);
    };
    ASSERT_SUCCESS( parse().error() );
    const size_t before = injected;
    fail_size = number.size() + SIMDJSON_PADDING;
    const error_code err = parse().error();
    fail_size = 0;
    if (injected == before) {
      std::cout << "  injection did not fire, skipping" << std::endl;
      missed++;
    } else {
      fired++;
      ASSERT_ERROR( err, MEMALLOC );
    }
    dom::element element;
    ASSERT_SUCCESS( parse().get(element) );
    if (element.is_array()) {
      ASSERT_SUCCESS( element.at(0).get(element) );
    }
    ASSERT_RESULT( element.get_bigint(), std::string_view(number) );
  }
  TEST_SUCCEED();
}

bool write_file(const char *path, const std::string &content) {
  std::FILE *fp = std::fopen(path, "wb");
  if (fp == nullptr) { return false; }
  const bool ok = std::fwrite(content.data(), 1, content.size(), fp) == content.size();
  return std::fclose(fp) == 0 && ok;
}

// A failed load() leaves the parser without a file buffer: the next load()
// must allocate one, even for a file that fit in the previous buffer.
bool dom_load_failure() {
  TEST_START();
  const char *small_path = "allocation_failure_tests_small.json";
  const char *large_path = "allocation_failure_tests_large.json";
  const std::string large = std::string(5000, ' ') + "[1,2,3]";
  ASSERT_TRUE( write_file(small_path, "[1,2,3]") );
  ASSERT_TRUE( write_file(large_path, large) );
  dom::parser parser;
  dom::array array;
  ASSERT_SUCCESS( parser.load(small_path).get_array().get(array) );
  // The file buffer is allocated by inline header code, so the injection
  // fires even when simdjson is a DLL.
  const size_t before = injected;
  fail_size = large.size() + SIMDJSON_PADDING;
  const error_code err = parser.load(large_path).error();
  fail_size = 0;
  ASSERT_EQUAL( injected, before + 1 );
  ASSERT_ERROR( err, MEMALLOC );
  ASSERT_SUCCESS( parser.load(small_path).get_array().get(array) );
  ASSERT_EQUAL( array.size(), 3 );
  ASSERT_SUCCESS( parser.load(large_path).get_array().get(array) );
  ASSERT_EQUAL( array.size(), 3 );
  std::remove(small_path);
  std::remove(large_path);
  TEST_SUCCEED();
}

#if __cpp_exceptions
// A string with no spare capacity, so that padding it must allocate.
std::string tight_json() {
  std::string json = std::string(500, ' ') + "[1,2,3]";
  json.shrink_to_fit();
  return json;
}

// Padding a std::string in place may fail to allocate: the parser must return
// MEMALLOC instead of terminating, and leave the string usable.
bool ondemand_iterate_std_string_failure() {
  TEST_START();
  ondemand::parser parser;
  std::string json = tight_json();
  const size_t before = injected;
  fail_at_least = json.size() + 1;
  ondemand::document doc;
  auto error = parser.iterate(json).get(doc);
  fail_at_least = 0;
  if (injected == before) {
    std::cout << "  injection did not fire, skipping" << std::endl;
    TEST_SUCCEED();
  }
  ASSERT_ERROR( error, MEMALLOC );
  ASSERT_EQUAL( json.size(), 507 );
  ASSERT_SUCCESS( parser.iterate(json).get(doc) );
  size_t count;
  ASSERT_SUCCESS( doc.count_elements().get(count) );
  ASSERT_EQUAL( count, 3 );
  TEST_SUCCEED();
}

bool ondemand_iterate_many_std_string_failure() {
  TEST_START();
  ondemand::parser parser;
  std::string json = tight_json();
  const size_t before = injected;
  fail_at_least = json.size() + 1;
  ondemand::document_stream stream;
  auto error = parser.iterate_many(json).get(stream);
  fail_at_least = 0;
  if (injected == before) {
    std::cout << "  injection did not fire, skipping" << std::endl;
    TEST_SUCCEED();
  }
  ASSERT_ERROR( error, MEMALLOC );
  ASSERT_SUCCESS( parser.iterate_many(json).get(stream) );
  size_t docs = 0;
  for (auto doc : stream) {
    ASSERT_SUCCESS( doc.error() );
    docs++;
  }
  ASSERT_EQUAL( docs, 1 );
  TEST_SUCCEED();
}

// Moving a successful result into a std::string must report MEMALLOC instead of
// terminating when the string cannot allocate.
bool string_result_get_string_failure() {
  TEST_START();
  std::string out;
  const std::string payload(100, 'a');
  simdjson::simdjson_result<std::string_view> result{std::string_view(payload)};
  const size_t before = injected;
  fail_at_least = 1;
  const error_code err = std::move(result).get(out);
  fail_at_least = 0;
  if (injected == before) {
    std::cout << "  injection did not fire, skipping" << std::endl;
    TEST_SUCCEED();
  }
  ASSERT_ERROR( err, MEMALLOC );
  simdjson::simdjson_result<std::string_view> retry{std::string_view(payload)};
  ASSERT_SUCCESS( std::move(retry).get(out) );
  ASSERT_EQUAL( out, payload );
  TEST_SUCCEED();
}
#endif

bool run() {
  return
#if __cpp_exceptions
         string_result_get_string_failure() &&
         ondemand_iterate_std_string_failure() &&
         ondemand_iterate_many_std_string_failure() &&
#endif
         ondemand_structural_indexes_failure() &&
         ondemand_string_buffer_failure() &&
         ondemand_fresh_parser_failure() &&
         ondemand_depth_failure() &&
         dom_structural_indexes_failure() &&
         dom_depth_failure() &&
         dom_number_copy_failure() &&
         dom_load_failure();
}

} // namespace allocation_failure_tests

int main(int argc, char *argv[]) {
  int result = test_main(argc, argv, allocation_failure_tests::run);
  if (result != EXIT_SUCCESS || missed == 0) { return result; }
  if (fired > 0) {
    std::cerr << missed << " injection(s) did not fire while " << fired
              << " did: an expected allocation size is wrong." << std::endl;
    return EXIT_FAILURE;
  }
  std::cout << "operator new[] is not replaced in the library: library-side checks skipped." << std::endl;
  return 77;
}

#include "simdjson.h"
#include "test_ondemand.h"

using namespace simdjson;

#if SIMDJSON_SUPPORTS_CONCEPTS && SIMDJSON_STATIC_REFLECTION

// Test compile-time accessors without struct type validation
// These tests verify that the compile-time path parsing works even without
// providing a struct type for validation
namespace compile_time_no_validation_tests {

const padded_string TEST_JSON = R"({
  "name": "Alice",
  "age": 30,
  "address": {
    "city": "Boston",
    "zip": 12345
  },
  "scores": [95, 87, 92]
})"_padded;

// ============================================================================
// JSON Pointer without validation
// ============================================================================

bool test_pointer_simple_field() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view name;
  auto result = ondemand::json_path::at_pointer_compiled<"/name">(doc);
  ASSERT_SUCCESS(result.get(name));
  ASSERT_EQUAL(name, "Alice");

  TEST_SUCCEED();
}

bool test_pointer_integer_field() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t age;
  auto result = ondemand::json_path::at_pointer_compiled<"/age">(doc);
  ASSERT_SUCCESS(result.get(age));
  ASSERT_EQUAL(age, 30);

  TEST_SUCCEED();
}

bool test_pointer_nested_field() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view city;
  auto result = ondemand::json_path::at_pointer_compiled<"/address/city">(doc);
  ASSERT_SUCCESS(result.get(city));
  ASSERT_EQUAL(city, "Boston");

  TEST_SUCCEED();
}

bool test_pointer_nested_integer() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t zip;
  auto result = ondemand::json_path::at_pointer_compiled<"/address/zip">(doc);
  ASSERT_SUCCESS(result.get(zip));
  ASSERT_EQUAL(zip, 12345);

  TEST_SUCCEED();
}

bool test_pointer_array_access() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t score;
  auto result = ondemand::json_path::at_pointer_compiled<"/scores/1">(doc);
  ASSERT_SUCCESS(result.get(score));
  ASSERT_EQUAL(score, 87);

  TEST_SUCCEED();
}

// ============================================================================
// JSON Path without validation
// ============================================================================

bool test_path_simple_field() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view name;
  auto result = ondemand::json_path::at_path_compiled<".name">(doc);
  ASSERT_SUCCESS(result.get(name));
  ASSERT_EQUAL(name, "Alice");

  TEST_SUCCEED();
}

bool test_path_nested_dot_notation() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view city;
  auto result = ondemand::json_path::at_path_compiled<".address.city">(doc);
  ASSERT_SUCCESS(result.get(city));
  ASSERT_EQUAL(city, "Boston");

  TEST_SUCCEED();
}

bool test_path_array_access() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t score;
  auto result = ondemand::json_path::at_path_compiled<".scores[1]">(doc);
  ASSERT_SUCCESS(result.get(score));
  ASSERT_EQUAL(score, 87);

  TEST_SUCCEED();
}

bool test_path_bracket_notation() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t age;
  auto result = ondemand::json_path::at_path_compiled<"[\"age\"]">(doc);
  ASSERT_SUCCESS(result.get(age));
  ASSERT_EQUAL(age, 30);

  TEST_SUCCEED();
}

bool test_path_mixed_notation() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  int64_t zip;
  auto result = ondemand::json_path::at_path_compiled<".address[\"zip\"]">(doc);
  ASSERT_SUCCESS(result.get(zip));
  ASSERT_EQUAL(zip, 12345);

  TEST_SUCCEED();
}

bool test_path_all_bracket_notation() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view city;
  auto result = ondemand::json_path::at_path_compiled<"[\"address\"][\"city\"]">(doc);
  ASSERT_SUCCESS(result.get(city));
  ASSERT_EQUAL(city, "Boston");

  TEST_SUCCEED();
}

bool test_path_with_root_prefix() {
  TEST_START();
  ondemand::parser parser;
  auto doc = parser.iterate(TEST_JSON);

  std::string_view name;
  auto result = ondemand::json_path::at_path_compiled<"$.name">(doc);
  ASSERT_SUCCESS(result.get(name));
  ASSERT_EQUAL(name, "Alice");

  TEST_SUCCEED();
}

// A pointer or path that does not match the document must return an error.
template <constevalutil::fixed_string Pointer>
bool pointer_error(error_code expected) {
  ondemand::parser parser;
  ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(TEST_JSON).get(doc));
  ondemand::value value;
  ASSERT_ERROR(ondemand::json_path::at_pointer_compiled<Pointer>(doc).get(value), expected);
  return true;
}

template <constevalutil::fixed_string Path>
bool path_error(error_code expected) {
  ondemand::parser parser;
  ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(TEST_JSON).get(doc));
  ondemand::value value;
  ASSERT_ERROR(ondemand::json_path::at_path_compiled<Path>(doc).get(value), expected);
  return true;
}

bool test_mismatched_document() {
  TEST_START();
  if (!pointer_error<"/missing/0">(NO_SUCH_FIELD)) { return false; }
  if (!pointer_error<"/missing/city">(NO_SUCH_FIELD)) { return false; }
  if (!pointer_error<"/address/0">(NO_SUCH_FIELD)) { return false; } // "0" is a valid key
  if (!pointer_error<"/scores/city">(INCORRECT_TYPE)) { return false; }
  if (!path_error<"$.missing[0]">(NO_SUCH_FIELD)) { return false; }
  if (!path_error<"$.missing.city">(NO_SUCH_FIELD)) { return false; }
  if (!path_error<"$.address[0]">(INCORRECT_TYPE)) { return false; }
  if (!path_error<"$.scores.city">(INCORRECT_TYPE)) { return false; }
  TEST_SUCCEED();
}

const padded_string RFC6901_JSON = R"({
  "foo": ["bar", "baz"], "": 0, "a/b": 1, "c%d": 2, "e^f": 3, "g|h": 4,
  " ": 7, "m~n": 8, "~1": 9, "0": 10, "o": {"": 11, "1": 12, "01": 13}
})"_padded;

// The compile-time and the runtime pointers must give the same value.
template <constevalutil::fixed_string Pointer>
bool same_as_runtime(std::string_view expected) {
  ondemand::parser parser;
  ondemand::document doc;
  std::string_view json;
  ASSERT_SUCCESS(parser.iterate(RFC6901_JSON).get(doc));
  ASSERT_SUCCESS(ondemand::json_path::at_pointer_compiled<Pointer>(doc).raw_json().get(json));
  ASSERT_EQUAL(json, expected);
  ASSERT_SUCCESS(doc.at_pointer(Pointer.view()).raw_json().get(json));
  ASSERT_EQUAL(json, expected);
  return true;
}

bool test_rfc6901() {
  TEST_START();
  if (!same_as_runtime<"">(std::string_view(RFC6901_JSON))) { return false; }
  if (!same_as_runtime<"/foo">(R"(["bar", "baz"])")) { return false; }
  if (!same_as_runtime<"/foo/0">(R"("bar")")) { return false; }
  if (!same_as_runtime<"/">("0")) { return false; }
  if (!same_as_runtime<"/a~1b">("1")) { return false; }
  if (!same_as_runtime<"/c%d">("2")) { return false; }
  if (!same_as_runtime<"/e^f">("3")) { return false; }
  if (!same_as_runtime<"/g|h">("4")) { return false; }
  if (!same_as_runtime<"/ ">("7")) { return false; }
  if (!same_as_runtime<"/m~0n">("8")) { return false; }
  if (!same_as_runtime<"/~01">("9")) { return false; } // ~01 is ~1, not /
  if (!same_as_runtime<"/0">("10")) { return false; }
  if (!same_as_runtime<"/o/">("11")) { return false; }
  if (!same_as_runtime<"/o/1">("12")) { return false; }
  if (!same_as_runtime<"/o/01">("13")) { return false; }
  TEST_SUCCEED();
}

bool test_index_out_of_bounds() {
  TEST_START();
  if (!pointer_error<"/scores/1000">(INDEX_OUT_OF_BOUNDS)) { return false; }
  // 2^64 must not wrap around to the first element.
  if (!pointer_error<"/scores/18446744073709551616">(INDEX_OUT_OF_BOUNDS)) { return false; }
  TEST_SUCCEED();
}

} // namespace compile_time_no_validation_tests

#endif // SIMDJSON_SUPPORTS_CONCEPTS && SIMDJSON_STATIC_REFLECTION

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;
#if SIMDJSON_SUPPORTS_CONCEPTS && SIMDJSON_STATIC_REFLECTION
  std::cout << "Running compile-time accessor tests WITHOUT struct validation" << std::endl;

  // JSON Pointer tests
  if (!compile_time_no_validation_tests::test_pointer_simple_field()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_pointer_integer_field()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_pointer_nested_field()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_pointer_nested_integer()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_pointer_array_access()) { return EXIT_FAILURE; }

  // JSON Path tests
  if (!compile_time_no_validation_tests::test_path_simple_field()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_nested_dot_notation()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_array_access()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_bracket_notation()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_mixed_notation()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_all_bracket_notation()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_path_with_root_prefix()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_mismatched_document()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_rfc6901()) { return EXIT_FAILURE; }
  if (!compile_time_no_validation_tests::test_index_out_of_bounds()) { return EXIT_FAILURE; }

  std::cout << "All compile-time accessor tests WITHOUT validation passed!" << std::endl;
  return EXIT_SUCCESS;
#else
  std::cout << "Compile-time accessor tests require C++26 reflection support" << std::endl;
  return EXIT_SUCCESS;
#endif
}

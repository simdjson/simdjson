#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "simdjson.h"
#include "test_macros.h"

// Helper function to count newlines in a string
static size_t count_newlines(const std::string& s) {
  size_t count = 0;
  for (char c : s) {
    if (c == '\n') count++;
  }
  return count;
}

// Test that fractured_json produces valid JSON that can be re-parsed
bool roundtrip_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"users":[{"id":1,"name":"Alice","active":true},{"id":2,"name":"Bob","active":false}],"count":2})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  // Format with fractured_json
  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Formatted output:\n" << formatted << std::endl;

  // Re-parse the formatted output
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Format again and compare
  auto formatted2 = simdjson::fractured_json(doc);
  if (formatted != formatted2) {
    std::cerr << "Formatted outputs differ!" << std::endl;
    return false;
  }

  std::cout << "Roundtrip test passed." << std::endl;
  return true;
}

// Test inline formatting for simple arrays
bool inline_array_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([1, 2, 3, 4, 5])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_inline_complexity = 2;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted: " << formatted << std::endl;

  // Should be inline (single line, no newlines except possibly at end)
  size_t newline_count = count_newlines(formatted);
  if (newline_count > 1) {
    std::cerr << "Simple array should be inline but has " << newline_count << " newlines" << std::endl;
    return false;
  }

  std::cout << "Inline array test passed." << std::endl;
  return true;
}

// Test inline formatting for simple objects
bool inline_object_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a": 1, "b": 2})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted: " << formatted << std::endl;

  // Should be inline (single line)
  size_t newline_count = count_newlines(formatted);
  if (newline_count > 1) {
    std::cerr << "Simple object should be inline but has " << newline_count << " newlines" << std::endl;
    return false;
  }

  std::cout << "Inline object test passed." << std::endl;
  return true;
}

// Test expanded formatting for complex nested structures
bool expanded_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"level1":{"level2":{"level3":{"value":42}}}})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_inline_complexity = 1; // Force expansion

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // Should have multiple lines (at least 3 newlines for nested structure)
  size_t newline_count = count_newlines(formatted);
  if (newline_count < 3) {
    std::cerr << "Complex nested object should be expanded" << std::endl;
    return false;
  }

  std::cout << "Expanded test passed." << std::endl;
  return true;
}

// Test compact multiline arrays
bool compact_multiline_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Array with many simple elements
  const char* json = R"([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 40; // Force compact multiline
  opts.enable_compact_multiline = true;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Compact multiline test passed." << std::endl;
  return true;
}

// Test table formatting for uniform arrays
bool table_format_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([
    {"id": 1, "name": "Alice", "score": 95},
    {"id": 2, "name": "Bob", "score": 87},
    {"id": 3, "name": "Carol", "score": 92},
    {"id": 4, "name": "Dave", "score": 78}
  ])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.enable_table_format = true;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (table):\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Table format test passed." << std::endl;
  return true;
}

// Test empty containers
bool empty_containers_test() {
  std::cout << "Running " << __func__ << std::endl;

  simdjson::dom::parser parser;
  simdjson::dom::element doc;

  // Empty array
  const char* empty_array = "[]";
  auto error = parser.parse(empty_array, strlen(empty_array)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Empty array: " << formatted << std::endl;

  if (formatted.find("[]") == std::string::npos) {
    std::cerr << "Empty array should format as []" << std::endl;
    return false;
  }

  // Empty object
  const char* empty_object = "{}";
  error = parser.parse(empty_object, strlen(empty_object)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  formatted = simdjson::fractured_json(doc);
  std::cout << "Empty object: " << formatted << std::endl;

  if (formatted.find("{}") == std::string::npos) {
    std::cerr << "Empty object should format as {}" << std::endl;
    return false;
  }

  std::cout << "Empty containers test passed." << std::endl;
  return true;
}

// Test all scalar types
bool scalar_types_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({
    "string": "hello world",
    "int": 42,
    "negative": -123,
    "uint": 18446744073709551615,
    "float": 3.14159,
    "bool_true": true,
    "bool_false": false,
    "null_val": null
  })";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // Re-parse and verify
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Scalar types test passed." << std::endl;
  return true;
}

// Test string escaping
bool string_escaping_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"escaped": "line1\nline2\ttab\"quote\\backslash"})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Formatted: " << formatted << std::endl;

  // Re-parse and verify
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Verify the value is preserved
  std::string_view val;
  error = doc["escaped"].get_string().get(val);
  if (error) {
    std::cerr << "Get string error: " << error << std::endl;
    return false;
  }

  if (val != "line1\nline2\ttab\"quote\\backslash") {
    std::cerr << "String value not preserved!" << std::endl;
    return false;
  }

  std::cout << "String escaping test passed." << std::endl;
  return true;
}

// Test custom options
bool custom_options_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a": [1, 2, 3], "b": {"x": 1}})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  // Test with different indent sizes
  simdjson::fractured_json_options opts;
  opts.indent_spaces = 2;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "With 2-space indent:\n" << formatted << std::endl;

  opts.indent_spaces = 8;
  formatted = simdjson::fractured_json(doc, opts);
  std::cout << "With 8-space indent:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Custom options test passed." << std::endl;
  return true;
}

// Test deeply nested structures
bool deep_nesting_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Build deeply nested JSON
  std::string json = "{";
  for (int i = 0; i < 10; i++) {
    json += "\"level" + std::to_string(i) + "\":{";
  }
  json += "\"value\":42";
  for (int i = 0; i < 10; i++) {
    json += "}";
  }
  json += "}";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Deeply nested (first 500 chars):\n" << formatted.substr(0, 500) << "..." << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Deep nesting test passed." << std::endl;
  return true;
}

// Test mixed array types
bool mixed_array_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([1, "two", true, null, {"nested": "object"}, [1, 2, 3]])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Mixed array:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Mixed array test passed." << std::endl;
  return true;
}

// Test fractured_json_string for formatting JSON strings
bool string_api_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Test with a minified JSON string (simulating output from to_json_string)
  std::string minified = R"({"users":[{"id":1,"name":"Alice"},{"id":2,"name":"Bob"}],"count":2})";

  auto formatted = simdjson::fractured_json_string(minified);
  std::cout << "From string:\n" << formatted << std::endl;

  // Verify it's valid JSON
  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Test with custom options
  simdjson::fractured_json_options opts;
  opts.indent_spaces = 2;
  formatted = simdjson::fractured_json_string(minified, opts);
  std::cout << "With 2-space indent:\n" << formatted << std::endl;

  std::cout << "String API test passed." << std::endl;
  return true;
}

// Test Unicode strings
bool unicode_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({
    "greeting": "Hello, \u4e16\u754c!",
    "emoji": "\ud83c\udf89\ud83d\ude80\u2728",
    "arabic": "\u0645\u0631\u062d\u0628\u0627",
    "russian": "\u041f\u0440\u0438\u0432\u0435\u0442",
    "mixed": "caf\u00e9 r\u00e9sum\u00e9 na\u00efve"
  })";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Unicode formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Unicode test passed." << std::endl;
  return true;
}

// Test boundary number values
bool boundary_numbers_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Using string literals for extreme values to ensure valid JSON
  const char* json = R"({
    "max_int64": 9223372036854775807,
    "min_int64": -9223372036854775808,
    "max_uint64": 18446744073709551615,
    "zero": 0,
    "neg_zero": -0,
    "small_double": 2.2250738585072014e-308,
    "large_double": 1.7976931348623157e+308,
    "pi": 3.141592653589793
  })";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Boundary numbers formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Boundary numbers test passed." << std::endl;
  return true;
}

// Test arrays of arrays (nested arrays)
bool nested_arrays_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([
    [[1, 2], [3, 4]],
    [[5, 6], [7, 8]],
    [[9, 10], [11, 12]]
  ])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Nested arrays formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Nested arrays test passed." << std::endl;
  return true;
}

// Test empty strings
bool empty_string_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"empty": "", "not_empty": "value", "also_empty": ""})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Empty string formatted: " << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Verify empty strings preserved
  std::string_view val;
  error = doc["empty"].get_string().get(val);
  if (error || !val.empty()) {
    std::cerr << "Empty string not preserved!" << std::endl;
    return false;
  }

  std::cout << "Empty string test passed." << std::endl;
  return true;
}

// Test keys with special characters
bool special_key_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({
    "normal": 1,
    "with space": 2,
    "with-dash": 3,
    "with.dot": 4,
    "with:colon": 5,
    "with\"quote": 6,
    "with\\backslash": 7
  })";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Special keys formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Special key test passed." << std::endl;
  return true;
}

// Test non-uniform array (shouldn't trigger table mode since it would be too wide)
bool non_uniform_array_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([
    {"id": 1, "name": "Alice"},
    {"id": 2, "email": "bob@example.com"},
    {"id": 3, "name": "Carol", "age": 30},
    {"different": "structure", "completely": true}
  ])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.enable_table_format = true;
  opts.max_total_line_length = 80;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Non-uniform array formatted:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Non-uniform array test passed." << std::endl;
  return true;
}

// Test very long string
bool long_string_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Create JSON with a long string value
  std::string long_value(500, 'x');
  std::string json = R"({"short": "abc", "long": ")" + long_value + R"("})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Long string formatted (first 200 chars):\n" << formatted.substr(0, 200) << "..." << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Verify long string preserved
  std::string_view val;
  error = doc["long"].get_string().get(val);
  if (error || val.length() != 500) {
    std::cerr << "Long string not preserved! Length: " << val.length() << std::endl;
    return false;
  }

  std::cout << "Long string test passed." << std::endl;
  return true;
}

// Test large array with many elements (triggers compact multiline)
bool large_array_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Create array with 100 elements
  std::string json = "[";
  for (int i = 0; i < 100; i++) {
    if (i > 0) json += ",";
    json += std::to_string(i);
  }
  json += "]";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 80;
  opts.enable_compact_multiline = true;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Large array formatted (first 300 chars):\n" << formatted.substr(0, 300) << "..." << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Verify array length
  simdjson::dom::array arr;
  error = doc.get_array().get(arr);
  if (error) {
    std::cerr << "Get array error: " << error << std::endl;
    return false;
  }

  size_t count = 0;
  for (auto elem : arr) {
    (void)elem;
    count++;
  }

  if (count != 100) {
    std::cerr << "Array count mismatch: " << count << " != 100" << std::endl;
    return false;
  }

  std::cout << "Large array test passed." << std::endl;
  return true;
}

// Test reflection API workflow (simulated)
bool reflection_workflow_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Simulate what to_json_string would produce from a struct
  // struct User { int id; std::string name; bool active; };
  // std::vector<User> users = {{1, "Alice", true}, {2, "Bob", false}};
  std::string minified = R"({"users":[{"id":1,"name":"Alice","active":true},{"id":2,"name":"Bob","active":false}],"total":2})";

  // This is the typical workflow with reflection API:
  // auto minified = simdjson::to_json_string(my_struct);
  // auto formatted = simdjson::fractured_json_string(minified.value());

  auto formatted = simdjson::fractured_json_string(minified);
  std::cout << "Reflection workflow output:\n" << formatted << std::endl;

  // Verify it produces valid, readable JSON
  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Test with custom options
  simdjson::fractured_json_options opts;
  opts.indent_spaces = 2;
  opts.simple_bracket_padding = false;

  formatted = simdjson::fractured_json_string(minified, opts);
  std::cout << "With custom options:\n" << formatted << std::endl;

  std::cout << "Reflection workflow test passed." << std::endl;
  return true;
}

// Test control characters
bool control_characters_test() {
  std::cout << "Running " << __func__ << std::endl;

  // JSON with various control characters (escaped in the source)
  const char* json = R"({"tab": "a\tb", "newline": "a\nb", "cr": "a\rb", "null_char": "a\u0000b"})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Control characters formatted: " << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Control characters test passed." << std::endl;
  return true;
}

// Regression test: table column padding with a string containing a tab
// (control character emitted as \t) inside an array of objects, which
// triggers FracturedJson's table-formatting path.
bool table_format_tab_control_char_test() {
  std::cout << "Running " << __func__ << std::endl;

  // Original bug-report input, but force table mode with a tight line budget.
  const char* json =
      "[{\"a\":\"\\u0000\",\"b\":\"x\"},{\"a\":\"hello\",\"b\":\"y\"}]";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  // First, show default output (inline expected).
  auto formatted_default = simdjson::fractured_json(doc);
  std::cout << "DEFAULT: " << formatted_default << std::endl;

  // Force table mode with a tight max_total_line_length.
  simdjson::fractured_json_options opts;
  opts.enable_table_format = true;
  opts.max_total_line_length = 40;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // The formatter must still emit valid JSON.
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  // Split formatted output into lines.
  std::vector<std::string> lines;
  {
    std::istringstream iss(formatted);
    std::string line;
    while (std::getline(iss, line)) {
      lines.push_back(line);
    }
  }

  // Find the two object rows: lines containing "\"b\"" (the second column).
  // There must be exactly two such lines -- one per row.
  std::vector<std::string> rows;
  for (const auto& line : lines) {
    if (line.find("\"b\"") != std::string::npos &&
        line.find("\"a\"") != std::string::npos) {
      rows.push_back(line);
    }
  }
  if (rows.size() != 2) {
    std::cerr << "Expected 2 table rows, got " << rows.size() << std::endl;
    for (const auto& l : lines) std::cerr << "  [" << l << "]\n";
    return false;
  }

  // Column "b" must start at the same horizontal index in both rows.
  size_t col_b_row1 = rows[0].find("\"b\"");
  size_t col_b_row2 = rows[1].find("\"b\"");
  std::cout << "Row 1: [" << rows[0] << "]  col b at " << col_b_row1 << std::endl;
  std::cout << "Row 2: [" << rows[1] << "]  col b at " << col_b_row2 << std::endl;

  if (col_b_row1 == std::string::npos || col_b_row2 == std::string::npos) {
    std::cerr << "Column \"b\" not found in one of the rows" << std::endl;
    return false;
  }
  if (col_b_row1 != col_b_row2) {
    std::cerr << "Column misalignment: \"b\" at " << col_b_row1
              << " vs " << col_b_row2
              << " (delta " << (col_b_row1 - col_b_row2) << ")" << std::endl;
    return false;
  }

  std::cout << "Table format tab control char test passed." << std::endl;
  return true;
}

// Test single element containers
bool single_element_test() {
  std::cout << "Running " << __func__ << std::endl;

  simdjson::dom::parser parser;
  simdjson::dom::element doc;

  // Single element array
  const char* single_array = "[42]";
  auto error = parser.parse(single_array, strlen(single_array)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  auto formatted = simdjson::fractured_json(doc);
  std::cout << "Single element array: " << formatted << std::endl;

  // Single key object
  const char* single_object = R"({"only_key": "only_value"})";
  error = parser.parse(single_object, strlen(single_object)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  formatted = simdjson::fractured_json(doc);
  std::cout << "Single key object: " << formatted << std::endl;

  std::cout << "Single element test passed." << std::endl;
  return true;
}

// Test option: disable compact multiline
bool disable_compact_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 20;
  opts.enable_compact_multiline = false;  // Force expanded mode

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Compact disabled (expanded):\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Disable compact test passed." << std::endl;
  return true;
}

// Test option: disable table format
bool disable_table_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([
    {"id": 1, "name": "Alice"},
    {"id": 2, "name": "Bob"},
    {"id": 3, "name": "Carol"}
  ])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.enable_table_format = false;  // Disable table mode

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Table disabled:\n" << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Disable table test passed." << std::endl;
  return true;
}

// Test option: no padding
bool no_padding_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a": [1, 2, 3], "b": {"x": 1}})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.simple_bracket_padding = false;
  opts.nested_bracket_padding = false;
  opts.colon_padding = false;
  opts.comma_padding = false;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "No padding: " << formatted << std::endl;

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "No padding test passed." << std::endl;
  return true;
}

// Without comma or colon padding, an inline container takes one column less
// per separator. The analyzer used to count ", " and ": " regardless, so a
// container that fit on a line was expanded, and table cells holding inline
// containers were padded to the wrong width.
bool no_padding_counted_in_length_test() {
  std::cout << "Running " << __func__ << std::endl;
  {
    // 17 columns wide.
    std::string json = "[1,2,3,4,5,6,7,8]";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 17;
    opts.comma_padding = false;
    ASSERT_EQUAL(simdjson::fractured_json_string(json, opts), "[1,2,3,4,5,6,7,8]");
  }
  {
    std::string json = R"({"a":1,"b":2,"c":3})";
    simdjson::fractured_json_options opts;
    // 21 columns wide.
    opts.max_total_line_length = 21;
    opts.colon_padding = false;
    ASSERT_EQUAL(simdjson::fractured_json_string(json, opts), "{\"a\":1, \"b\":2, \"c\":3}");
    // 22 columns wide.
    opts.max_total_line_length = 22;
    opts.colon_padding = true;
    opts.comma_padding = false;
    ASSERT_EQUAL(simdjson::fractured_json_string(json, opts), "{\"a\": 1,\"b\": 2,\"c\": 3}");
  }
  {
    std::string json = R"([{"a":[1,2,3],"b":1},{"a":"xxxxxxx","b":2},{"a":null,"b":3}])";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 30;
    opts.comma_padding = false;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"a\": [1,2,3],  \"b\": 1},\n"
        "    {\"a\": \"xxxxxxx\",\"b\": 2},\n"
        "    {\"a\": null,     \"b\": 3}\n"
        "]");
  }
  {
    std::string json = R"([{"a":{"x":1},"b":1},{"a":"xxxxxxx","b":2},{"a":null,"b":3}])";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 30;
    opts.colon_padding = false;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"a\":{\"x\":1},   \"b\":1},\n"
        "    {\"a\":\"xxxxxxx\", \"b\":2},\n"
        "    {\"a\":null,      \"b\":3}\n"
        "]");
  }
  std::cout << "No padding counted in length test passed." << std::endl;
  return true;
}

bool compact_multiline_oversized_item_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":true,"b":true,"c":true,"d":true}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 10;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "[\n"
      "    {\n"
      "        \"a\": true,\n"
      "        \"b\": true,\n"
      "        \"c\": true,\n"
      "        \"d\": true\n"
      "    }\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Compact multiline oversized item test passed." << std::endl;
  return true;
}

bool compact_multiline_respects_max_total_line_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json =
      R"(["aaaaaaaaaaaaaaaaaaaaaaaaa","bbbbbbbbbbbbbbbbbbbbbbbbb","ccccccccccccccccccccccccc",)"
      R"("ddddddddddddddddddddddddd","eeeeeeeeeeeeeeeeeeeeeeeee","fffffffffffffffffffffffff"])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 50;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  std::string line;
  std::istringstream stream(formatted);
  while (std::getline(stream, line)) {
    if (line.size() > opts.max_total_line_length) {
      std::cerr << "Line exceeds max_total_line_length (" << opts.max_total_line_length
                << "): \"" << line << "\" (" << line.size() << " chars)" << std::endl;
      return false;
    }
  }

  // Re-parse to verify validity
  error = parser.parse(formatted).get(doc);
  if (error) {
    std::cerr << "Re-parse error: " << error << std::endl;
    return false;
  }

  std::cout << "Compact multiline max total line length test passed." << std::endl;
  return true;
}

bool bracket_padding_counted_in_array_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  // unpadded content is 14 chars
  const char* json = R"(["0123456789"])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 15;
  opts.simple_bracket_padding = true;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=15):\n" << formatted << std::endl;

  const char* expected_expanded =
      "[\n"
      "    \"0123456789\"\n"
      "]";
  ASSERT_EQUAL(formatted, expected_expanded);

  opts.max_total_line_length = 14;
  opts.simple_bracket_padding = false;
  formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=14):\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted, "[\"0123456789\"]");

  opts.max_total_line_length = 16;
  opts.simple_bracket_padding = true;
  formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=16):\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted, "[ \"0123456789\" ]");

  std::cout << "Bracket padding counted in length test passed." << std::endl;
  return true;
}

bool bracket_padding_counted_in_object_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  // unpadded content is 19 chars
  const char* json = R"({"x":"0123456789"})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 20;
  opts.simple_bracket_padding = true;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=20):\n" << formatted << std::endl;

  const char* expected_expanded =
      "{\n"
      "    \"x\": \"0123456789\"\n"
      "}";
  ASSERT_EQUAL(formatted, expected_expanded);

  opts.max_total_line_length = 19;
  opts.simple_bracket_padding = false;
  formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=19):\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted, "{\"x\": \"0123456789\"}");

  opts.max_total_line_length = 21;
  opts.simple_bracket_padding = true;
  formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted (limit=21):\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted, "{ \"x\": \"0123456789\" }");

  std::cout << "Bracket padding counted in length test passed." << std::endl;
  return true;
}

bool compact_multiline_breaks_after_expanded_item_test() {
  std::cout << "Running " << __func__ << std::endl;

  std::string big_string(40, '0');
  std::string json = R"([{"a":true,"b":")" + big_string + R"("},{"a":true,"b":"x"}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 44;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  std::string expected =
      "[\n"
      "    {\n"
      "        \"a\": true,\n"
      "        \"b\": \"" + big_string + "\"\n"
      "    },\n"
      "    {\"a\": true, \"b\": \"x\"}\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Compact multiline breaks after expanded item test passed." << std::endl;
  return true;
}

bool nested_object_respects_max_total_line_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a":{"b":{"c":{"d":"hello world"}}}})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 30;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "{\n"
      "    \"a\": {\n"
      "        \"b\": {\n"
      "            \"c\": {\n"
      "                \"d\": \"hello world\"\n"
      "            }\n"
      "        }\n"
      "    }\n"
      "}";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Nested object max total line length test passed." << std::endl;
  return true;
}

bool nested_array_respects_max_total_line_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a":{"b":{"c":["hello world"]}}})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 25;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "{\n"
      "    \"a\": {\n"
      "        \"b\": {\n"
      "            \"c\": [\n"
      "                \"hello world\"\n"
      "            ]\n"
      "        }\n"
      "    }\n"
      "}";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Nested array max total line length test passed." << std::endl;
  return true;
}

// An inline value in an expanded object shares its line with the key, so the
// key, the colon and its padding count toward max_total_line_length.
bool object_key_counted_in_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  std::string json = R"({"a_long_key":[1,2,3],"another_key":{"c":true}})";
  simdjson::fractured_json_options opts;

  // "    "a_long_key": [1, 2, 3]," is exactly 28 wide.
  opts.max_total_line_length = 28;
  auto formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "{\n"
      "    \"a_long_key\": [1, 2, 3],\n"
      "    \"another_key\": {\n"
      "        \"c\": true\n"
      "    }\n"
      "}");

  opts.max_total_line_length = 27;
  formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "{\n"
      "    \"a_long_key\": [\n"
      "        1, 2, 3\n"
      "    ],\n"
      "    \"another_key\": {\n"
      "        \"c\": true\n"
      "    }\n"
      "}");

  // Without colon padding the key takes one character less.
  opts.colon_padding = false;
  formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "{\n"
      "    \"a_long_key\":[1, 2, 3],\n"
      "    \"another_key\":{\n"
      "        \"c\":true\n"
      "    }\n"
      "}");

  std::cout << "Object key counted in length test passed." << std::endl;
  return true;
}

bool compact_multiline_item_respects_max_total_line_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json =
      R"([{"a":true,"b":"ABCDEFGHIJKLMNOPQRST"},{"a":true,"b":"ABCDEFGHIJKLMNOPQRST"}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 42;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "[\n"
      "    {\n"
      "        \"a\": true,\n"
      "        \"b\": \"ABCDEFGHIJKLMNOPQRST\"\n"
      "    },\n"
      "    {\n"
      "        \"a\": true,\n"
      "        \"b\": \"ABCDEFGHIJKLMNOPQRST\"\n"
      "    }\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Compact multiline item max total line length test passed." << std::endl;
  return true;
}

bool trailing_comma_counted_in_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"x":"0123456789"},{"y":"0123456789"}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 23;
  opts.enable_compact_multiline = false;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "[\n"
      "    {\n"
      "        \"x\": \"0123456789\"\n"
      "    },\n"
      "    {\"y\": \"0123456789\"}\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Trailing comma counted in length test passed." << std::endl;
  return true;
}

// A compact multiline row of mixed (non-uniform) items must count the space
// before an item and the comma after it when deciding whether the item still
// fits on the current line.
bool compact_multiline_mixed_row_counts_separators_test() {
  std::cout << "Running " << __func__ << std::endl;

  std::string json = R"([true,"abc",12345,false,"de",null,678])";
  simdjson::fractured_json_options opts;

  // "    true, "abc", 12345," is 23 wide; " false," would make it 30.
  opts.max_total_line_length = 29;
  auto formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "[\n"
      "    true, \"abc\", 12345,\n"
      "    false, \"de\", null, 678\n"
      "]");

  // "    false, "de", null," is 22 wide; " 678" (the last item, so no comma)
  // would make it 26.
  opts.max_total_line_length = 25;
  formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "[\n"
      "    true, \"abc\", 12345,\n"
      "    false, \"de\", null,\n"
      "    678\n"
      "]");

  // Without comma padding only the trailing comma is added:
  // "    true,"abc",12345," is 21 wide; "false," would make it 27.
  opts.comma_padding = false;
  opts.max_total_line_length = 26;
  formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "[\n"
      "    true,\"abc\",12345,\n"
      "    false,\"de\",null,678\n"
      "]");

  std::cout << "Compact multiline mixed row separators test passed." << std::endl;
  return true;
}

bool nested_bracket_padding_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"a":[1,2]})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_inline_complexity = 3;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted, "{ \"a\": [1, 2] }");
  }
  {
    simdjson::fractured_json_options opts;
    opts.max_inline_complexity = 3;
    opts.nested_bracket_padding = false;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted, "{\"a\": [1, 2]}");
  }
  {
    simdjson::fractured_json_options opts;
    opts.max_inline_complexity = 3;
    opts.simple_bracket_padding = false;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted, "{ \"a\": [1, 2] }");
  }

  std::cout << "Nested bracket padding test passed." << std::endl;
  return true;
}

bool always_expand_depth_test() {
  std::cout << "Running " << __func__ << std::endl;

  {
    const char* json = R"({"a":1,"b":2})";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.always_expand_depth = 0;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted, "{\n    \"a\": 1,\n    \"b\": 2\n}");
  }
  {
    // A uniform array at the root is still table-formatted, not exploded
    // into one fully-expanded object per row.
    const char* json = R"([{"id":1,"name":"Alice"},{"id":2,"name":"Bob"},{"id":3,"name":"Carol"}])";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.always_expand_depth = 0;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"id\": 1, \"name\": \"Alice\"},\n"
        "    {\"id\": 2, \"name\": \"Bob\"  },\n"
        "    {\"id\": 3, \"name\": \"Carol\"}\n"
        "]");
  }
  {
    // depth 1 forces the root's direct children to expand too, even
    // though "a"'s value alone would easily fit inline.
    const char* json = R"({"a":{"x":1,"y":2}})";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.always_expand_depth = 1;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"a\": {\n"
        "        \"x\": 1,\n"
        "        \"y\": 2\n"
        "    }\n"
        "}");
  }

  std::cout << "Always expand depth test passed." << std::endl;
  return true;
}

// always_expand_depth applies to the depth a value is rendered at, not to the
// children of a value written inline: those must be written inline too, with
// the usual comma padding and no table padding.
bool always_expand_depth_inline_children_test() {
  std::cout << "Running " << __func__ << std::endl;

  std::string json = R"({"b":[[1,2],[4,555]],"c":{"d":{"e":1,"f":2}}})";
  simdjson::fractured_json_options opts;
  opts.always_expand_depth = 0;
  auto formatted = simdjson::fractured_json_string(json, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;
  ASSERT_EQUAL(formatted,
      "{\n"
      "    \"b\": [ [1, 2], [4, 555] ],\n"
      "    \"c\": { \"d\": {\"e\": 1, \"f\": 2} }\n"
      "}");

  std::cout << "Always expand depth inline children test passed." << std::endl;
  return true;
}

// A table cell is written on the row's line, so a container in a cell must be
// written inline, like the children of an inline value. It used to go
// through decide_layout(), which picks another layout for a container more
// complex than max_inline_complexity: on a single line, that added the
// padding of a compact multiline array or dropped the comma padding, so the
// cell no longer had its measured width and the columns after it were
// misaligned.
bool table_cell_containers_inline_test() {
  std::cout << "Running " << __func__ << std::endl;
  simdjson::fractured_json_options opts;
  opts.max_inline_complexity = 0;
  {
    std::string json = R"([{"a":[1,22,333],"b":1},{"a":"x","b":2}])";
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"a\": [1, 22, 333], \"b\": 1},\n"
        "    {\"a\": \"x\",          \"b\": 2}\n"
        "]");
  }
  {
    std::string json = R"([{"a":{"x":1,"y":2},"b":1},{"a":"x","b":2}])";
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"a\": {\"x\": 1, \"y\": 2}, \"b\": 1},\n"
        "    {\"a\": \"x\",              \"b\": 2}\n"
        "]");
  }
  std::cout << "Table cell containers inline test passed." << std::endl;
  return true;
}


bool table_format_union_columns_with_blank_padding_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"test":[{"test":1,"test3":2,"test2":2},{"test":1,"test2":3,"test4":5}]})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 70; // no single row but fit table

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "{\n"
      "    \"test\": [\n"
      "        {\"test\": 1, \"test3\": 2, \"test2\": 2            },\n"
      "        {\"test\": 1,             \"test2\": 3, \"test4\": 5}\n"
      "    ]\n"
      "}";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Table format union columns with blank padding test passed." << std::endl;
  return true;
}

bool table_format_respects_max_total_line_length_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":1,"b":2,"c":3},{"a":4,"b":5,"c":6},{"a":7,"b":8,"c":9}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 15; // too small for a 3-column table row

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  const char* expected =
      "[\n"
      "    {\n"
      "        \"a\": 1,\n"
      "        \"b\": 2,\n"
      "        \"c\": 3\n"
      "    },\n"
      "    {\n"
      "        \"a\": 4,\n"
      "        \"b\": 5,\n"
      "        \"c\": 6\n"
      "    },\n"
      "    {\n"
      "        \"a\": 7,\n"
      "        \"b\": 8,\n"
      "        \"c\": 9\n"
      "    }\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Table format max total line length test passed." << std::endl;
  return true;
}

bool table_nested_cell_padding_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":{"x":1}},{"a":{"x":22}}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;

  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // "a" is a uniform object column, so its "x" sub-column is aligned recursively
  const char* expected =
      "[\n"
      "    { \"a\": {\"x\": 1 } },\n"
      "    { \"a\": {\"x\": 22} }\n"
      "]";
  ASSERT_EQUAL(formatted, expected);

  std::cout << "Table nested cell padding test passed." << std::endl;
  return true;
}

bool table_row_bracket_padding_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":{"x":1}},{"a":{"x":22}}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    simdjson::fractured_json_options opts;
    opts.simple_bracket_padding = true;
    opts.nested_bracket_padding = false;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"a\": { \"x\": 1  }},\n"
        "    {\"a\": { \"x\": 22 }}\n"
        "]");
  }
  {
    simdjson::fractured_json_options opts;
    opts.simple_bracket_padding = false;
    opts.nested_bracket_padding = true;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    { \"a\": {\"x\": 1 } },\n"
        "    { \"a\": {\"x\": 22} }\n"
        "]");
  }

  std::cout << "Table row bracket padding test passed." << std::endl;
  return true;
}

bool table_row_bracket_padding_consistent_across_ragged_rows_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":{"x":1},"b":1},{"b":2}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  simdjson::fractured_json_options opts;
  opts.simple_bracket_padding = false;
  opts.nested_bracket_padding = true;
  auto formatted = simdjson::fractured_json(doc, opts);
  std::cout << "Formatted:\n" << formatted << std::endl;

  // Row 2 lacks "a" entirely  but it still must use nested_bracket_padding
  ASSERT_EQUAL(formatted,
      "[\n"
      "    { \"a\": {\"x\": 1}, \"b\": 1 },\n"
      "    {                \"b\": 2 }\n"
      "]");

  std::cout << "Table row bracket padding consistent across ragged rows test passed." << std::endl;
  return true;
}

bool table_format_prunes_recursive_columns_to_fit_width_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json =
      R"({"test":[{"test1":{"test1":1},"test2":{"test1":1}},)"
      R"({"test1":{"test2":1},"test2":{"test2":1}}]})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    // Not enough room for recursive alignment so keep inner parts compact
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 70;
    opts.max_table_row_complexity = 10;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"test\": [\n"
        "        { \"test1\": {\"test1\": 1}, \"test2\": {\"test1\": 1} },\n"
        "        { \"test1\": {\"test2\": 1}, \"test2\": {\"test2\": 1} }\n"
        "    ]\n"
        "}");
  }
  {
    // Enough room for full recursive alignment
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 90;
    opts.max_table_row_complexity = 10;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"test\": [\n"
        "        { \"test1\": {\"test1\": 1            }, \"test2\": {\"test1\": 1            } },\n"
        "        { \"test1\": {            \"test2\": 1}, \"test2\": {            \"test2\": 1} }\n"
        "    ]\n"
        "}");
  }

  std::cout << "Table format prunes recursive columns to fit width test passed." << std::endl;
  return true;
}

bool table_format_prunes_deepest_column_only_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json =
      R"([{"a":{"b":{"c":1}},"b":{"c":1}},{"a":{"b":{"d":1}},"b":{"d":1}}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    // Room for full recursive alignment of both "a.b" and "b".
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 66;
    opts.max_table_row_complexity = 10;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    { \"a\": { \"b\": {\"c\": 1        } }, \"b\": {\"c\": 1        } },\n"
        "    { \"a\": { \"b\": {        \"d\": 1} }, \"b\": {        \"d\": 1} }\n"
        "]");
  }
  {
    // Not enough room for both, but enough for one: only "a.b" gets pruned to plain;
    // "b" stays recursively aligned.
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 59;
    opts.max_table_row_complexity = 10;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    { \"a\": { \"b\": {\"c\": 1} }, \"b\": {\"c\": 1        } },\n"
        "    { \"a\": { \"b\": {\"d\": 1} }, \"b\": {        \"d\": 1} }\n"
        "]");
  }
  {
    // Not enough room for either: both columns end up pruned to plain.
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 50;
    opts.max_table_row_complexity = 10;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    { \"a\": { \"b\": {\"c\": 1} }, \"b\": {\"c\": 1} },\n"
        "    { \"a\": { \"b\": {\"d\": 1} }, \"b\": {\"d\": 1} }\n"
        "]");
  }

  std::cout << "Table format prunes deepest column only test passed." << std::endl;
  return true;
}

bool compact_multiline_aligned_packing_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json =
      R"([{"id":1,"name":"Alice"},{"id":2,"name":"Bob"},{"id":3,"name":"Carol"},)"
      R"({"id":4,"name":"Dave"},{"id":5,"name":"Eve"}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    // Not enough room for 3 aligned rows on one line so falls back to table
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 40;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"id\": 1, \"name\": \"Alice\"},\n"
        "    {\"id\": 2, \"name\": \"Bob\"  },\n"
        "    {\"id\": 3, \"name\": \"Carol\"},\n"
        "    {\"id\": 4, \"name\": \"Dave\" },\n"
        "    {\"id\": 5, \"name\": \"Eve\"  }\n"
        "]");
  }
  {
    // Enough room for 3+ aligned rows per line. Packs them, wrapping to a
    // new line only when the next row wouldn't fit
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 110;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    {\"id\": 1, \"name\": \"Alice\"}, {\"id\": 2, \"name\": \"Bob\"  }, {\"id\": 3, \"name\": \"Carol\"},\n"
        "    {\"id\": 4, \"name\": \"Dave\" }, {\"id\": 5, \"name\": \"Eve\"  }\n"
        "]");
  }

  std::cout << "Compact multiline aligned packing test passed." << std::endl;
  return true;
}

bool compact_multiline_scalar_list_alignment_test() {
  std::cout << "Running " << __func__ << std::endl;

  {
    // Numbers (with null tolerated)
    const char* json = R"([1, 10, 4, 10, 10, 10, 10, 10, 10, 1.111, null])";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 40;
    opts.simple_bracket_padding = false;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    1    , 10   , 4    , 10   , 10   ,\n"
        "    10   , 10   , 10   , 10   , 1.111,\n"
        "    null\n"
        "]");
  }
  {
    // Strings (with null tolerated)
    const char* json = R"(["a", "bb", null])";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 15;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    \"a\" ,\n"
        "    \"bb\",\n"
        "    null\n"
        "]");
  }
  {
    // mixed not aligned
    const char* json = R"(["a", 1, "bb", 22])";
    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 15;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    \"a\",\n"
        "    1,\n"
        "    \"bb\",\n"
        "    22\n"
        "]");
  }

  std::cout << "Compact multiline scalar list alignment test passed." << std::endl;
  return true;
}

bool table_format_array_rows_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"({"test":[[1,10],[1,10],[1,10],[10,1],["test",1]]})";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    // Table format: one row per line, columns aligned by position.
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 45;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"test\": [\n"
        "        [1,      10],\n"
        "        [1,      10],\n"
        "        [1,      10],\n"
        "        [10,     1 ],\n"
        "        [\"test\", 1 ]\n"
        "    ]\n"
        "}");
  }
  {
    // Enough room to pack several aligned rows per line.
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 52;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"test\": [\n"
        "        [1,      10], [1,      10], [1,      10],\n"
        "        [10,     1 ], [\"test\", 1 ]\n"
        "    ]\n"
        "}");
  }

  {
    // Enough room to pack all rows in one line
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 73;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"test\": [ [1, 10], [1, 10], [1, 10], [10, 1], [\"test\", 1] ]\n"
        "}");
  }

  std::cout << "Table format array rows test passed." << std::endl;
  return true;
}

bool table_format_array_rows_ragged_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([[1,2,33],[1,2]])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 17;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    [1, 2, 33],\n"
        "    [1, 2    ]\n"
        "]");
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 26;
    auto formatted = simdjson::fractured_json(doc, opts);
    ASSERT_EQUAL(formatted,
        "[ [1, 2, 33], [1, 2] ]");
  }

  std::cout << "Table format array rows ragged test passed." << std::endl;
  return true;
}

bool table_format_respects_max_table_row_complexity_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":{"b":{"x":1}}},{"a":{"b":{"x":2}}},{"a":{"b":{"x":3}}}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_table_row_complexity = 2;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted:\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "    {\n"
        "        \"a\": { \"b\": {\"x\": 1} }\n"
        "    },\n"
        "    {\n"
        "        \"a\": { \"b\": {\"x\": 2} }\n"
        "    },\n"
        "    {\n"
        "        \"a\": { \"b\": {\"x\": 3} }\n"
        "    }\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_table_row_complexity = 3;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted:\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "    { \"a\": { \"b\": {\"x\": 1} } },\n"
        "    { \"a\": { \"b\": {\"x\": 2} } },\n"
        "    { \"a\": { \"b\": {\"x\": 3} } }\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  std::cout << "Table format max table row complexity test passed." << std::endl;
  return true;
}

bool table_comma_placement_test() {
  std::cout << "Running " << __func__ << std::endl;

  const char* json = R"([{"a":1,"b":"x","c":5},{"a":22,"b":"yy","c":5}])";

  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  auto error = parser.parse(json, strlen(json)).get(doc);
  if (error) {
    std::cerr << "Parse error: " << error << std::endl;
    return false;
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 40;
    opts.comma_placement = simdjson::table_comma_placement::before_padding_except_numbers;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted (default):\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "    {\"a\": 1 , \"b\": \"x\",  \"c\": 5},\n"
        "    {\"a\": 22, \"b\": \"yy\", \"c\": 5}\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 40;
    opts.comma_placement = simdjson::table_comma_placement::before_padding;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted (before_padding):\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "    {\"a\": 1,  \"b\": \"x\",  \"c\": 5},\n"
        "    {\"a\": 22, \"b\": \"yy\", \"c\": 5}\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  {
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 40;
    opts.comma_placement = simdjson::table_comma_placement::after_padding;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted (after_padding):\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "    {\"a\": 1 , \"b\": \"x\" , \"c\": 5},\n"
        "    {\"a\": 22, \"b\": \"yy\", \"c\": 5}\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  std::cout << "Table comma placement test passed." << std::endl;
  return true;
}

bool number_alignment_test() {
  std::cout << "Running " << __func__ << std::endl;

  {
    // Object-row table: "a" is a number column, "b" is not.
    const char* json = R"([{"a":1,"b":"x"},{"a":22,"b":"yy"}])";

    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    {
      simdjson::fractured_json_options opts;
      opts.max_total_line_length = 30;
      opts.number_alignment = simdjson::number_list_alignment::left;

      auto formatted = simdjson::fractured_json(doc, opts);
      std::cout << "Formatted (left):\n" << formatted << std::endl;

      const char* expected =
          "[\n"
          "    {\"a\": 1 , \"b\": \"x\" },\n"
          "    {\"a\": 22, \"b\": \"yy\"}\n"
          "]";
      ASSERT_EQUAL(formatted, expected);
    }

    {
      simdjson::fractured_json_options opts;
      opts.max_total_line_length = 30;
      opts.number_alignment = simdjson::number_list_alignment::right;

      auto formatted = simdjson::fractured_json(doc, opts);
      std::cout << "Formatted (right):\n" << formatted << std::endl;

      const char* expected =
          "[\n"
          "    {\"a\":  1, \"b\": \"x\" },\n"
          "    {\"a\": 22, \"b\": \"yy\"}\n"
          "]";
      ASSERT_EQUAL(formatted, expected);
    }
  }

  {
    const char* json = R"([1,22,333])";

    simdjson::dom::parser parser;
    simdjson::dom::element doc;
    auto error = parser.parse(json, strlen(json)).get(doc);
    if (error) {
      std::cerr << "Parse error: " << error << std::endl;
      return false;
    }

    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 10;
    opts.number_alignment = simdjson::number_list_alignment::right;

    auto formatted = simdjson::fractured_json(doc, opts);
    std::cout << "Formatted (scalar array, right):\n" << formatted << std::endl;

    const char* expected =
        "[\n"
        "      1,\n"
        "     22,\n"
        "    333\n"
        "]";
    ASSERT_EQUAL(formatted, expected);
  }

  std::cout << "Number alignment test passed." << std::endl;
  return true;
}

// Formatting must not change the content: re-parsing the output and
// minifying it must give the same JSON as minifying the input. Table rows
// order their keys by first occurrence across rows, so only use this with
// inputs whose rows already have their keys in a consistent order.
static bool same_content(const std::string& input, const std::string& formatted) {
  simdjson::dom::parser p1, p2;
  simdjson::dom::element a, b;
  if (p1.parse(input).get(a)) { return false; }
  if (p2.parse(formatted).get(b)) {
    std::cerr << "Formatted output is not valid JSON:\n" << formatted << std::endl;
    return false;
  }
  return simdjson::minify(a) == simdjson::minify(b);
}

// An empty key is a valid key. Table rows used to drop it, together with the
// colon, which produced invalid JSON such as [ [ {1} ] ].
bool table_format_empty_key_test() {
  std::cout << "Running " << __func__ << std::endl;
  {
    std::string json = R"([[{"":1}]])";
    auto formatted = simdjson::fractured_json_string(json);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    [ {\"\": 1} ]\n"
        "]");
    ASSERT_TRUE(same_content(json, formatted));
  }
  {
    // Table with an empty-key column, including blank padding for a row.
    std::string json = R"({"t":[{"":1,"b":2},{"":10}]})";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 30;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"t\": [\n"
        "        {\"\": 1 , \"b\": 2},\n"
        "        {\"\": 10        }\n"
        "    ]\n"
        "}");
    ASSERT_TRUE(same_content(json, formatted));
  }
  std::cout << "Table format empty key test passed." << std::endl;
  return true;
}

// Duplicate keys are valid JSON (RFC 8259 only says names SHOULD be unique)
// and the DOM keeps them. A table column holds one value per row, so table
// rows used to lose every duplicate after the first one.
bool table_format_duplicate_key_test() {
  std::cout << "Running " << __func__ << std::endl;
  {
    std::string json = R"([[{"a":1,"a":2}]])";
    auto formatted = simdjson::fractured_json_string(json);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    [ {\"a\": 1, \"a\": 2} ]\n"
        "]");
    ASSERT_TRUE(same_content(json, formatted));
  }
  {
    std::string json = R"({"t":[{"a":1,"a":2},{"a":3}]})";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 30;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "{\n"
        "    \"t\": [\n"
        "        {\"a\": 1, \"a\": 2},\n"
        "        {\"a\": 3}\n"
        "    ]\n"
        "}");
    ASSERT_TRUE(same_content(json, formatted));
  }
  {
    // Keys are compared after unescaping: "\u0061" is a duplicate of "a".
    std::string json = R"([[{"a":1,"\u0061":2}]])";
    auto formatted = simdjson::fractured_json_string(json);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    [ {\"a\": 1, \"a\": 2} ]\n"
        "]");
    ASSERT_TRUE(same_content(json, formatted));
  }
  std::cout << "Table format duplicate key test passed." << std::endl;
  return true;
}

// Null is a value, not a missing row or cell. It must survive formatting
// alongside objects or arrays, including recursively aligned columns.
bool table_format_null_container_test() {
  std::cout << "Running " << __func__ << std::endl;
  const std::string inputs[] = {
      R"([{"a":{"x":1}},{"a":null}])",
      R"([{"a":[1]},{"a":null}])",
      R"([[[1]],[null]])",
      R"([[{"x":1}],[null]])",
      R"([null,{"a":1},{"a":22},null])",
      R"([null,[1],[22],null])",
      R"([{"a":{"x":1}},{"a":null},{"a":{"x":2}}])",
      R"([[[{"x":1}],[null]]])",
  };
  simdjson::fractured_json_options options[3];
  // Exercise defaults, table layout, and aligned compact multiline layout.
  options[1].max_inline_complexity = 0;
  options[1].enable_compact_multiline = false;
  options[2].max_inline_complexity = 0;
  options[2].enable_table_format = false;
  options[2].min_compact_array_row_items = 1;
  for (const auto& opts : options) {
    for (const auto& json : inputs) {
      auto formatted = simdjson::fractured_json_string(json, opts);
      ASSERT_TRUE(same_content(json, formatted));
    }
  }
  std::cout << "Table format null container test passed." << std::endl;
  return true;
}

// Regression test: a double column in a table must align like any other.
// estimate_number_length(double) used snprintf("%.17g"), which over-counts
// against the shortest form base_formatter emits with to_chars (0.1 is
// "0.10000000000000001", 19 chars, but serializes as "0.1"). The column width
// came out 19, so one row padded to 19 and the other did not, and the next
// column no longer lined up.
bool table_format_double_column_alignment_test() {
  std::cout << "Running " << __func__ << std::endl;
  std::string json = R"([{"x":0.5,"y":1},{"x":0.1,"y":2}])";
  simdjson::fractured_json_options opts;
  opts.enable_table_format = true;
  opts.max_total_line_length = 40;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_EQUAL(formatted,
      "[\n"
      "    {\"x\": 0.5, \"y\": 1},\n"
      "    {\"x\": 0.1, \"y\": 2}\n"
      "]");
  ASSERT_TRUE(same_content(json, formatted));
  std::cout << "Table format double column alignment test passed." << std::endl;
  return true;
}

// With number_as_string(true), integers that do not fit in 64 bits are kept
// as BIGINT elements. fractured_json used to write nothing for them, which
// produced invalid JSON such as [1, , 2].
bool bigint_test() {
  std::cout << "Running " << __func__ << std::endl;
  simdjson::dom::parser parser;
  parser.number_as_string(true);
  simdjson::dom::element doc;
  {
    std::string json = "[1,123456789012345678901234567890,-98765432109876543210]";
    ASSERT_SUCCESS(parser.parse(json).get(doc));
    ASSERT_EQUAL(simdjson::fractured_json(doc),
        "[1, 123456789012345678901234567890, -98765432109876543210]");
  }
  {
    std::string json = R"({"id":123456789012345678901234567890,"n":1})";
    ASSERT_SUCCESS(parser.parse(json).get(doc));
    ASSERT_EQUAL(simdjson::fractured_json(doc),
        "{\"id\": 123456789012345678901234567890, \"n\": 1}");
  }
  {
    std::string json = "123456789012345678901234567890";
    ASSERT_SUCCESS(parser.parse(json).get(doc));
    ASSERT_EQUAL(simdjson::fractured_json(doc), json);
  }
  {
    // A big integer is a number: it is measured and aligned like one.
    std::string json = R"([{"a":1,"b":"x"},{"a":123456789012345678901234567890,"b":"y"}])";
    ASSERT_SUCCESS(parser.parse(json).get(doc));
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 60;
    opts.number_alignment = simdjson::number_list_alignment::right;
    ASSERT_EQUAL(simdjson::fractured_json(doc, opts),
        "[\n"
        "    {\"a\":                              1, \"b\": \"x\"},\n"
        "    {\"a\": 123456789012345678901234567890, \"b\": \"y\"}\n"
        "]");
  }
  std::cout << "Bigint test passed." << std::endl;
  return true;
}

// The padding that aligns a value in a column must not be left at the end of
// a line. The last value of a uniform scalar array used to be padded to the
// column width, which left trailing white space before the closing bracket.
bool no_trailing_whitespace_test() {
  std::cout << "Running " << __func__ << std::endl;
  {
    // Table of scalars.
    std::string json = "[1,22222222222222,3,4444]";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 20;
    opts.enable_compact_multiline = false;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    1             ,\n"
        "    22222222222222,\n"
        "    3             ,\n"
        "    4444\n"
        "]");
  }
  {
    // Aligned compact multiline array of scalars.
    std::string json = "[1,2222222,3,444444,5]";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 24;
    opts.min_compact_array_row_items = 2;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_EQUAL(formatted,
        "[\n"
        "    1      , 2222222,\n"
        "    3      , 444444 ,\n"
        "    5\n"
        "]");
  }
  std::cout << "No trailing whitespace test passed." << std::endl;
  return true;
}

static bool reparses_valid(const std::string& formatted,
                           const simdjson::fractured_json_options& opts) {
  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  if (parser.parse(formatted).get(doc) != simdjson::SUCCESS) {
    return false;
  }
  return simdjson::fractured_json(doc, opts) == formatted;
}

// Verify SIMD escaped_string_length agrees with write_string_escaped and scalar
// fallback across all block/tail length boundaries (0..129) and escape kinds.
bool simd_escaped_string_length_boundaries_test() {
  std::cout << "Running " << __func__ << std::endl;
  const char specials[] = {'"', '\\', '\b', '\f', '\n', '\r', '\t', '\x00', '\x01', '\x1f'};
  const size_t lengths[] = {0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 23, 24, 31, 32, 33, 47, 48, 63, 64, 65, 129};

  std::vector<char> out_buf(129 * 6 + 16);
  for (size_t len : lengths) {
    // Plain ASCII string (no escapes)
    std::string plain(len, 'x');
    size_t best_len = simdjson::internal::escape_best::escaped_string_length(plain);
    size_t scalar_len = simdjson::internal::escape_scalar::escaped_string_length(plain);
    size_t written = simdjson::internal::escape_best::write_string_escaped(plain, out_buf.data());
    ASSERT_EQUAL(best_len, len);
    ASSERT_EQUAL(best_len, scalar_len);
    ASSERT_EQUAL(best_len, written);

    if (len == 0) {
      continue;
    }

    // Place each escapable byte at critical positions (start, middle, block edges, end)
    size_t positions[10];
    size_t num_positions = 0;
    positions[num_positions++] = 0;
    positions[num_positions++] = len / 2;
    positions[num_positions++] = len - 1;
    if (len > 3) { positions[num_positions++] = 3; }
    if (len > 7) { positions[num_positions++] = 7; }
    if (len > 8) { positions[num_positions++] = 8; }
    if (len > 15) { positions[num_positions++] = 15; }
    if (len > 16) { positions[num_positions++] = 16; }
    if (len > 31) { positions[num_positions++] = 31; }
    if (len > 32) { positions[num_positions++] = 32; }

    for (char sp : specials) {
      for (size_t pi = 0; pi < num_positions; pi++) {
        const size_t pos = positions[pi];
        std::string s(len, 'a');
        s[pos] = sp;
        size_t bl = simdjson::internal::escape_best::escaped_string_length(s);
        size_t sl = simdjson::internal::escape_scalar::escaped_string_length(s);
        size_t wl = simdjson::internal::escape_best::write_string_escaped(s, out_buf.data());
        ASSERT_EQUAL(bl, sl);
        ASSERT_EQUAL(bl, wl);
      }
      // Multiple escapes in the same string
      std::string multi(len, 'a');
      multi[0] = sp;
      multi[len - 1] = sp;
      if (len > 16) {
        multi[15] = '"';
        multi[16] = '\x03';
      }
      size_t bl = simdjson::internal::escape_best::escaped_string_length(multi);
      size_t sl = simdjson::internal::escape_scalar::escaped_string_length(multi);
      size_t wl = simdjson::internal::escape_best::write_string_escaped(multi, out_buf.data());
      ASSERT_EQUAL(bl, sl);
      ASSERT_EQUAL(bl, wl);
    }
  }
  std::cout << "SIMD escaped string length boundaries test passed." << std::endl;
  return true;
}

// Verify division-free integer length estimation across all power-of-10
// boundaries and signed/unsigned 64-bit extremes via table column alignment.
bool integer_digit_count_boundaries_test() {
  std::cout << "Running " << __func__ << std::endl;
  std::string json = "[";
  std::vector<std::string> nums = {
      "0", "1", "9", "10", "99", "100", "999", "1000",
      "99999999", "100000000", "999999999", "1000000000",
      "999999999999999999", "1000000000000000000",
      "9223372036854775807", "9223372036854775808",
      "9999999999999999999", "10000000000000000000",
      "18446744073709551615",
      "-1", "-9", "-10", "-99", "-100",
      "-999999999", "-1000000000",
      "-9223372036854775807", "-9223372036854775808"
  };
  for (size_t i = 0; i < nums.size(); i++) {
    if (i > 0) { json += ","; }
    json += "{\"n\":" + nums[i] + ",\"x\":1}";
  }
  json += "]";

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 80;
  opts.enable_compact_multiline = false;
  auto formatted = simdjson::fractured_json_string(json, opts);

  // Every row must align `"x": 1` at the exact same column (column width of `n` is 20).
  size_t expected_x_col = std::string::npos;
  size_t pos = 0;
  size_t row_count = 0;
  while (pos < formatted.size()) {
    size_t nl = formatted.find('\n', pos);
    std::string line = (nl == std::string::npos)
        ? formatted.substr(pos) : formatted.substr(pos, nl - pos);
    size_t x_pos = line.find("\"x\": 1");
    if (x_pos != std::string::npos) {
      if (expected_x_col == std::string::npos) {
        expected_x_col = x_pos;
      } else {
        ASSERT_EQUAL(x_pos, expected_x_col);
      }
      row_count++;
    }
    if (nl == std::string::npos) { break; }
    pos = nl + 1;
  }
  ASSERT_EQUAL(row_count, nums.size());
  ASSERT_TRUE(reparses_valid(formatted, opts));
  std::cout << "Integer digit count boundaries test passed." << std::endl;
  return true;
}

// Verify wide object tables (>64 columns) exercising both the zero-scratch
// in-order path, the out-of-order hash lookup + rewind path, sparse/missing
// columns, and escaped keys.
bool wide_table_ordered_and_shuffled_test() {
  std::cout << "Running " << __func__ << std::endl;
  const size_t cols = 80;
  std::string json = "[";
  // Row 0: canonical order with all 80 keys (including escaped keys at col 0 and 79)
  json += "{";
  for (size_t c = 0; c < cols; c++) {
    if (c > 0) { json += ","; }
    if (c == 0) {
      json += "\"k\\\"0\":1";
    } else if (c == cols - 1) {
      json += "\"k\\n79\":100";
    } else {
      json += "\"c" + std::to_string(c) + "\":" + std::to_string(c);
    }
  }
  json += "},";
  // Row 1: reversed key order (triggers rewind + flat hash lookup)
  json += "{";
  for (size_t i = 0; i < cols; i++) {
    size_t c = cols - 1 - i;
    if (i > 0) { json += ","; }
    if (c == 0) {
      json += "\"k\\\"0\":22";
    } else if (c == cols - 1) {
      json += "\"k\\n79\":2";
    } else {
      json += "\"c" + std::to_string(c) + "\":" + std::to_string(c * 10);
    }
  }
  json += "},";
  // Row 2: sparse subset missing first, middle, and last columns
  json += "{\"c10\":5,\"c1\":99,\"c50\":7}";
  json += "]";

  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 1200;
  opts.enable_compact_multiline = false;
  opts.always_expand_depth = 0;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));

  // All 3 rows must have identical closing brace column positions (aligned table)
  std::vector<size_t> close_cols;
  size_t pos = 0;
  while (pos < formatted.size()) {
    size_t nl = formatted.find('\n', pos);
    std::string line = (nl == std::string::npos)
        ? formatted.substr(pos) : formatted.substr(pos, nl - pos);
    // Ensure no trailing whitespace on any line
    ASSERT_TRUE(line.empty() || line.back() != ' ');
    size_t brace = line.rfind('}');
    if (brace != std::string::npos) {
      close_cols.push_back(brace);
    }
    if (nl == std::string::npos) { break; }
    pos = nl + 1;
  }
  ASSERT_EQUAL(close_cols.size(), size_t(3));
  ASSERT_EQUAL(close_cols[0], close_cols[1]);
  ASSERT_EQUAL(close_cols[1], close_cols[2]);
  // Verify shuffled long keys sharing a 240-byte prefix align cleanly through
  // the word-at-a-time hash index and prefix-match fallback.
  {
    const std::string prefix(240, 'p');
    const std::string k0 = prefix + "_alpha";
    const std::string k1 = prefix + "_beta";
    const std::string k2 = prefix + "_gamma";
    const std::string long_json =
        "[{\"" + k0 + "\":1,\"" + k1 + "\":2,\"" + k2 + "\":3},"
        "{\"" + k0 + "\":10,\"" + k2 + "\":30,\"" + k1 + "\":20},"
        "{\"" + k2 + "\":300,\"" + k1 + "\":200,\"" + k0 + "\":100}]";
    simdjson::fractured_json_options long_opts;
    long_opts.max_total_line_length = 1200;
    long_opts.enable_compact_multiline = false;
    long_opts.always_expand_depth = 0;
    auto long_formatted = simdjson::fractured_json_string(long_json, long_opts);
    ASSERT_TRUE(reparses_valid(long_formatted, long_opts));
    ASSERT_EQUAL(count_newlines(long_formatted), size_t(4));
  }
  std::cout << "Wide table ordered and shuffled test passed." << std::endl;
  return true;
}

// Verify skewed uniform arrays (many tiny rows + one oversized row) do not
// falsely fall back to non-uniform compact multiline, while duplicate-key rows
// still disable table/aligned-compact layout.
bool table_oversized_skewed_row_test() {
  std::cout << "Running " << __func__ << std::endl;
  {
    // 9 short array rows + 1 oversized array row: must expand, not compact-pack.
    std::string json = "[[1],[1],[1],[1],[1],[1],[1],[1],[1],[";
    for (int i = 0; i < 40; i++) {
      if (i > 0) { json += ","; }
      json += std::to_string(100 + i);
    }
    json += "]]";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 80;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_TRUE(reparses_valid(formatted, opts));
    // Expanded mode puts each [1] on its own line rather than "[1], [1], [1]"
    ASSERT_EQUAL(formatted.find("[1], [1]"), std::string::npos);
  }
  {
    // 9 short object rows + 1 oversized object row with duplicate key:
    // duplicate key disables uniformity, allowing non-uniform compact multiline.
    std::string json = "[{\"a\":1},{\"a\":1},{\"a\":1},{\"a\":1},{\"a\":1},{\"a\":1},"
                       "{\"a\":1},{\"a\":1},{\"a\":1},{\"a\":1,\"a\":\"" +
                       std::string(90, 'z') + "\"}]";
    simdjson::fractured_json_options opts;
    opts.max_total_line_length = 80;
    auto formatted = simdjson::fractured_json_string(json, opts);
    ASSERT_TRUE(formatted.find("{\"a\": 1}, {\"a\": 1}") != std::string::npos);
  }
  std::cout << "Table oversized skewed row test passed." << std::endl;
  return true;
}

// Verify recursive nested tables (sub-objects and sub-arrays) with shuffled keys
// produce aligned output and exercise re-entrant scratch stacks.
bool table_nested_subobject_shuffled_test() {
  std::cout << "Running " << __func__ << std::endl;
  std::string json = "["
      "{\"id\":1,\"meta\":{\"x\":1,\"y\":\"a\"},\"pts\":[1,2]},"
      "{\"pts\":[100,200],\"meta\":{\"y\":\"long\",\"x\":22},\"id\":2},"
      "{\"id\":3,\"meta\":{\"x\":3},\"pts\":[5]}"
      "]";
  simdjson::fractured_json_options opts;
  opts.max_total_line_length = 120;
  opts.enable_compact_multiline = false;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_EQUAL(formatted,
      "[\n"
      "    { \"id\": 1, \"meta\": {\"x\": 1 , \"y\": \"a\"   }, \"pts\": [1  , 2  ] },\n"
      "    { \"id\": 2, \"meta\": {\"x\": 22, \"y\": \"long\"}, \"pts\": [100, 200] },\n"
      "    { \"id\": 3, \"meta\": {\"x\": 3              }, \"pts\": [5       ] }\n"
      "]");
  ASSERT_TRUE(reparses_valid(formatted, opts));
  std::cout << "Table nested subobject shuffled test passed." << std::endl;
  return true;
}

// Regression test for init_object_column buffer sizing: escape_json_char writes
// 6 bytes for any control character (even 2-byte escapes such as \n). With
// colon_padding = false and a long key ending in \n, an exact-sized buffer
// would overflow under AddressSanitizer.
bool table_format_escaped_key_no_colon_padding_test() {
  std::cout << "Running " << __func__ << std::endl;
  const std::string key_body(40, 'k');
  const std::string json =
      "[{\"" + key_body + "\\n\":1,\"\\t\":2,\"a\\u0001\":3},"
      "{\"" + key_body + "\\n\":22,\"\\t\":44,\"a\\u0001\":55}]";

  simdjson::fractured_json_options opts;
  opts.colon_padding = false;
  opts.max_total_line_length = 200;
  opts.enable_compact_multiline = false;
  opts.always_expand_depth = 0;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));
  ASSERT_TRUE(formatted.find("\"" + key_body + "\\n\":1 ,") != std::string::npos);
  ASSERT_TRUE(formatted.find("\"" + key_body + "\\n\":22,") != std::string::npos);
  // Verify a long (>256 byte) key ending in \n with colon_padding = false also
  // stays within the exact escaped buffer margin under AddressSanitizer.
  {
    const std::string long_key(300, 'u');
    const std::string long_json =
        "[{\"" + long_key + "\\n\":1,\"z\":2},"
        "{\"" + long_key + "\\n\":22,\"z\":3}]";
    simdjson::fractured_json_options long_opts;
    long_opts.colon_padding = false;
    long_opts.max_total_line_length = 400;
    long_opts.enable_compact_multiline = false;
    long_opts.always_expand_depth = 0;
    auto long_formatted = simdjson::fractured_json_string(long_json, long_opts);
    ASSERT_TRUE(reparses_valid(long_formatted, long_opts));
    ASSERT_TRUE(long_formatted.find("\"" + long_key + "\\n\":1 ,") != std::string::npos);
  }
  std::cout << "Table format escaped key no colon padding test passed." << std::endl;
  return true;
}

// Regression test: an inline row with nested_bracket_padding = true can be wider
// than its table row by 2 characters per nested cell (when subcolumns become
// mixed and drop nested bracket padding). Table formatting must still be chosen.
bool table_format_nested_mixed_bracket_padding_test() {
  std::cout << "Running " << __func__ << std::endl;
  std::string json = "[";
  for (int i = 0; i < 6; i++) {
    if (i > 0) { json += ","; }
    if ((i & 1) == 0) {
      json += "{\"a\":[1],\"b\":[1],\"c\":[1],\"d\":[1]}";
    } else {
      json += "{\"a\":[[1]],\"b\":[[1]],\"c\":[[1]],\"d\":[[1]]}";
    }
  }
  json += "]";

  simdjson::fractured_json_options opts;
  opts.max_table_row_complexity = 3;
  opts.max_total_line_length = 55;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));
  // Must format as a 7-line table (opening [, 6 rows, closing ]), not expanded.
  ASSERT_EQUAL(count_newlines(formatted), size_t(7));
  std::cout << "Table format nested mixed bracket padding test passed." << std::endl;
  return true;
}

// Regression test: deeply nested tables with an out-of-order key placed after
// the nested object at every level must run in linear time without exponential
// re-formatting.
bool table_format_deep_nested_out_of_order_keys_test() {
  std::cout << "Running " << __func__ << std::endl;
  const int depth = 20;
  // Build two rows nested 20 levels deep. Row 0 uses ("n", "a", "b") at every
  // level; Row 1 uses ("n", "b", "a") at every level (late swap after "n").
  std::string row0 = "{\"a\":1,\"b\":2}";
  std::string row1 = "{\"b\":22,\"a\":11}";
  for (int d = 0; d < depth; d++) {
    row0 = "{\"n\":" + row0 + ",\"a\":1,\"b\":2}";
    row1 = "{\"n\":" + row1 + ",\"b\":22,\"a\":11}";
  }
  const std::string json = "[" + row0 + "," + row1 + "]";

  simdjson::fractured_json_options opts;
  opts.max_table_row_complexity = 64;
  opts.max_total_line_length = 4096;
  opts.enable_compact_multiline = false;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));
  // Must lay out as a 2-row table (3 newlines: [, row0, row1, ]).
  ASSERT_EQUAL(count_newlines(formatted), size_t(3));
  std::cout << "Table format deep nested out-of-order keys test passed." << std::endl;
  return true;
}

// Verify sparse nested tables (many distinct nested keys across rows) format
// cleanly without quadratic memory reservation.
bool table_format_sparse_nested_columns_test() {
  std::cout << "Running " << __func__ << std::endl;
  std::string json = "[";
  for (int i = 0; i < 200; i++) {
    if (i > 0) { json += ","; }
    json += "{\"k" + std::to_string(i) + "\":[1]}";
  }
  json += "]";

  simdjson::fractured_json_options opts;
  auto formatted = simdjson::fractured_json_string(json, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));
  std::cout << "Table format sparse nested columns test passed." << std::endl;
  return true;
}

// Verify scalar roots (no arena path) and small/large floating-point documents
// exercising both the inline double cache and its heap spill path.
bool scalar_root_and_double_cache_spill_test() {
  std::cout << "Running " << __func__ << std::endl;
  simdjson::fractured_json_options opts;
  ASSERT_EQUAL(simdjson::fractured_json_string("1", opts), "1");
  ASSERT_EQUAL(simdjson::fractured_json_string("-42", opts), "-42");
  ASSERT_EQUAL(simdjson::fractured_json_string("3.14", opts), "3.14");
  ASSERT_EQUAL(simdjson::fractured_json_string("\"hello\\n\"", opts), "\"hello\\n\"");
  ASSERT_EQUAL(simdjson::fractured_json_string("true", opts), "true");
  ASSERT_EQUAL(simdjson::fractured_json_string("null", opts), "null");

  // Small coordinate object (fits in inline double cache)
  const std::string coords = "{\"x\":1.25,\"y\":-2.5}";
  ASSERT_EQUAL(simdjson::fractured_json_string(coords, opts), "{\"x\": 1.25, \"y\": -2.5}");

  // Array of 40 doubles (spills from 128-byte inline cache to heap buffer)
  std::string many_doubles = "[";
  for (int i = 0; i < 40; i++) {
    if (i > 0) { many_doubles += ","; }
    many_doubles += std::to_string(i) + ".123456789";
  }
  many_doubles += "]";
  auto formatted = simdjson::fractured_json_string(many_doubles, opts);
  ASSERT_TRUE(reparses_valid(formatted, opts));
  std::cout << "Scalar root and double cache spill test passed." << std::endl;
  return true;
}

int main() {
  bool success = true;

  // Original tests
  success = roundtrip_test() && success;
  success = inline_array_test() && success;
  success = inline_object_test() && success;
  success = expanded_test() && success;
  success = compact_multiline_test() && success;
  success = table_format_test() && success;
  success = empty_containers_test() && success;
  success = scalar_types_test() && success;
  success = string_escaping_test() && success;
  success = custom_options_test() && success;
  success = deep_nesting_test() && success;
  success = mixed_array_test() && success;
  success = string_api_test() && success;

  // Edge case tests
  success = unicode_test() && success;
  success = boundary_numbers_test() && success;
  success = nested_arrays_test() && success;
  success = empty_string_test() && success;
  success = special_key_test() && success;
  success = non_uniform_array_test() && success;
  success = long_string_test() && success;
  success = large_array_test() && success;
  success = reflection_workflow_test() && success;
  success = control_characters_test() && success;
  success = table_format_tab_control_char_test() && success;
  success = single_element_test() && success;

  // Option tests
  success = disable_compact_test() && success;
  success = disable_table_test() && success;
  success = no_padding_test() && success;
  success = no_padding_counted_in_length_test() && success;

  // Layout tests
  success = compact_multiline_oversized_item_test() && success;
  success = compact_multiline_respects_max_total_line_length_test() && success;
  success = bracket_padding_counted_in_object_length_test() && success;
  success = bracket_padding_counted_in_array_length_test() && success;
  success = compact_multiline_breaks_after_expanded_item_test() && success;
  success = nested_object_respects_max_total_line_length_test() && success;
  success = nested_array_respects_max_total_line_length_test() && success;
  success = object_key_counted_in_length_test() && success;
  success = compact_multiline_item_respects_max_total_line_length_test() && success;
  success = trailing_comma_counted_in_length_test() && success;
  success = compact_multiline_mixed_row_counts_separators_test() && success;
  success = nested_bracket_padding_test() && success;
  success = always_expand_depth_test() && success;
  success = always_expand_depth_inline_children_test() && success;
  success = table_cell_containers_inline_test() && success;
  success = table_format_union_columns_with_blank_padding_test() && success;
  success = table_format_respects_max_total_line_length_test() && success;
  success = table_nested_cell_padding_test() && success;
  success = table_row_bracket_padding_test() && success;
  success = table_row_bracket_padding_consistent_across_ragged_rows_test() && success;
  success = table_format_prunes_recursive_columns_to_fit_width_test() && success;
  success = table_format_prunes_deepest_column_only_test() && success;
  success = table_format_array_rows_test() && success;
  success = table_format_array_rows_ragged_test() && success;
  success = compact_multiline_aligned_packing_test() && success;
  success = compact_multiline_scalar_list_alignment_test() && success;
  success = table_format_respects_max_table_row_complexity_test() && success;
  success = table_comma_placement_test() && success;
  success = number_alignment_test() && success;
  success = table_format_empty_key_test() && success;
  success = table_format_duplicate_key_test() && success;
  success = table_format_null_container_test() && success;
  success = table_format_double_column_alignment_test() && success;
  success = bigint_test() && success;
  success = no_trailing_whitespace_test() && success;
  success = simd_escaped_string_length_boundaries_test() && success;
  success = integer_digit_count_boundaries_test() && success;
  success = wide_table_ordered_and_shuffled_test() && success;
  success = table_oversized_skewed_row_test() && success;
  success = table_nested_subobject_shuffled_test() && success;
  success = table_format_escaped_key_no_colon_padding_test() && success;
  success = table_format_nested_mixed_bracket_padding_test() && success;
  success = table_format_deep_nested_out_of_order_keys_test() && success;
  success = table_format_sparse_nested_columns_test() && success;
  success = scalar_root_and_double_cache_spill_test() && success;

  if (success) {
    std::cout << "\nAll fractured_json tests passed! (" << 65 << " tests)" << std::endl;
    return EXIT_SUCCESS;
  } else {
    std::cerr << "\nSome tests failed!" << std::endl;
    return EXIT_FAILURE;
  }
}

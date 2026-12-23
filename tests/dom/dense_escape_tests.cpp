#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "simdjson.h"
#include "test_macros.h"

// Strings where escapes follow one another closely: several escapes in one
// block of the string parser (32 or 64 bytes), at every offset, with runs of
// backslashes and \u escapes among them. Each string is checked against the
// text it encodes, with every implementation that the processor supports.
namespace dense_escape_tests {

struct piece {
  const char *json;
  const char *text;
};

// Pieces of a JSON string and the text they encode (UTF-8).
const piece PIECES[] = {
    {"\\\"", "\""},
    {"\\\\", "\\"},
    {"\\/", "/"},
    {"\\b", "\b"},
    {"\\f", "\f"},
    {"\\n", "\n"},
    {"\\r", "\r"},
    {"\\t", "\t"},
    {"\\u0041", "A"},
    {"\\u00e9", "\xc3\xa9"},
    {"\\ud83d\\ude00", "\xf0\x9f\x98\x80"},
    {"\\\\\\\\\\\\", "\\\\\\"},
    {"\\\\\\\"", "\\\""},
    {"y", "y"},
    {"\xc3\xa9", "\xc3\xa9"},
};

// A string of JSON (without its quotes) and the text it encodes.
void random_string(std::mt19937 &gen, std::string &json, std::string &text) {
  json.assign(gen() % 70, 'x'); // puts the escapes at every offset of a block
  text = json;
  size_t count = 1 + gen() % 40;
  for (size_t i = 0; i < count; i++) {
    const piece &p = PIECES[gen() % (sizeof(PIECES) / sizeof(PIECES[0]))];
    json += p.json;
    text += p.text;
  }
}

bool dom_strings() {
  TEST_START();
  std::mt19937 gen(1234);
  simdjson::dom::parser parser;
  std::string json, text;
  for (size_t i = 0; i < 20000; i++) {
    random_string(gen, json, text);
    simdjson::padded_string doc("[\"" + json + "\",{\"" + json + "\":\"" + json + "\"}]");
    simdjson::dom::element root;
    ASSERT_SUCCESS(parser.parse(doc).get(root));
    std::string_view value;
    ASSERT_SUCCESS(root.at(0).get_string().get(value));
    ASSERT_EQUAL(value, text);
    simdjson::dom::object object;
    ASSERT_SUCCESS(root.at(1).get_object().get(object));
    for (auto field : object) {
      ASSERT_EQUAL(field.key, text);
      ASSERT_SUCCESS(field.value.get_string().get(value));
      ASSERT_EQUAL(value, text);
    }
    // An invalid escape after the valid ones.
    simdjson::padded_string bad("[\"" + json + "\\q\"]");
    ASSERT_ERROR(parser.parse(bad).error(), simdjson::STRING_ERROR);
  }
  TEST_SUCCEED();
}

bool ondemand_strings() {
  TEST_START();
  std::mt19937 gen(5678);
  simdjson::ondemand::parser parser;
  std::string json, text;
  for (size_t i = 0; i < 20000; i++) {
    random_string(gen, json, text);
    simdjson::padded_string doc("[\"" + json + "\",\"" + json + "\"]");
    simdjson::ondemand::document document;
    ASSERT_SUCCESS(parser.iterate(doc).get(document));
    simdjson::ondemand::array array;
    ASSERT_SUCCESS(document.get_array().get(array));
    size_t index = 0;
    for (auto element : array) {
      simdjson::ondemand::value value;
      ASSERT_SUCCESS(element.get(value));
      std::string_view str;
      if (index++ == 0) {
        ASSERT_SUCCESS(value.get_string().get(str));
      } else {
        ASSERT_SUCCESS(value.get_wobbly_string().get(str));
      }
      ASSERT_EQUAL(str, text);
    }
    ASSERT_EQUAL(index, 2);
  }
  TEST_SUCCEED();
}

bool run() {
  bool ok = true;
  for (auto impl : simdjson::get_available_implementations()) {
    if (!impl->supported_by_runtime_system()) {
      continue;
    }
    std::cout << "Implementation: " << impl->name() << std::endl;
    simdjson::get_active_implementation() = impl;
    ok = dom_strings() && ondemand_strings() && ok;
  }
  return ok;
}

} // namespace dense_escape_tests

int main() {
  if (dense_escape_tests::run()) {
    std::cout << "dense escape tests are ok." << std::endl;
    return EXIT_SUCCESS;
  }
  return EXIT_FAILURE;
}

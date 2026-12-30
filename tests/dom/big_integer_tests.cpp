#include "simdjson.h"
#include "test_macros.h"
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace simdjson;

namespace big_integer_tests {

  bool option_off_by_default() {
    TEST_START();
    dom::parser parser;
    ASSERT_EQUAL(parser.number_as_string(), false);
    TEST_SUCCEED();
  }

  bool default_returns_bigint_error() {
    TEST_START();
    dom::parser parser;
    auto result = parser.parse(R"({"val":123456789012345678901})"_padded);
    ASSERT_EQUAL(result.error(), BIGINT_ERROR);
    TEST_SUCCEED();
  }

  bool default_returns_bigint_error_20_digits() {
    TEST_START();
    dom::parser parser;
    auto result = parser.parse(R"({"val":18446744073709551616})"_padded);
    ASSERT_EQUAL(result.error(), BIGINT_ERROR);
    TEST_SUCCEED();
  }

  bool opt_in_parses_big_integer() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"val":123456789012345678901})"_padded).get(doc));
    dom::element val;
    ASSERT_SUCCESS(doc["val"].get(val));
    ASSERT_EQUAL(val.type(), dom::element_type::BIGINT);
    ASSERT_TRUE(val.is_bigint());
    std::string_view digits;
    ASSERT_SUCCESS(val.get_bigint().get(digits));
    ASSERT_EQUAL(digits, "123456789012345678901");
    // Verify streaming works (same pattern as readme_examples)
    std::ostringstream os;
    os << val.get_bigint().value_unsafe();
    ASSERT_EQUAL(os.str(), "123456789012345678901");
    TEST_SUCCEED();
  }

  bool negative_big_integer() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"val":-12345678901234567890})"_padded).get(doc));
    dom::element val;
    ASSERT_SUCCESS(doc["val"].get(val));
    ASSERT_EQUAL(val.type(), dom::element_type::BIGINT);
    std::string_view digits;
    ASSERT_SUCCESS(val.get_bigint().get(digits));
    ASSERT_EQUAL(digits, "-12345678901234567890");
    TEST_SUCCEED();
  }

  bool one_below_int64_min() {
    TEST_START();
    dom::parser parser;
    ASSERT_ERROR(parser.parse("-9223372036854775809"_padded), BIGINT_ERROR);
    parser.number_as_string(true);
    ASSERT_RESULT(parser.parse("-9223372036854775809"_padded).get_bigint(), std::string_view("-9223372036854775809"));
    ASSERT_RESULT(parser.parse("[-9223372036854775809]"_padded).at(0).get_bigint(), std::string_view("-9223372036854775809"));
    TEST_SUCCEED();
  }

  bool positive_20_digit_overflow() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    // Every 20 digit integer in [2^64, 10^20) is too large for uint64_t. Some of them exceed
    // INT64_MAX again after the overflow, such as 30000000000000000000.
    for (auto digits : {"18446744073709551616", "19999999999999999999", "20000000000000000000",
                        "27670116110564327423", "27670116110564327424", "30000000000000000000", "99999999999999999999"}) {
      dom::element doc;
      std::string json = std::string(R"({"val":)") + digits + "}";
      ASSERT_SUCCESS(parser.parse(padded_string(json)).get(doc));
      dom::element val;
      ASSERT_SUCCESS(doc["val"].get(val));
      ASSERT_EQUAL(val.type(), dom::element_type::BIGINT);
      std::string_view parsed;
      ASSERT_SUCCESS(val.get_bigint().get(parsed));
      ASSERT_EQUAL(parsed, digits);
      dom::parser default_parser;
      ASSERT_ERROR(default_parser.parse(padded_string(json)), BIGINT_ERROR);
    }
    TEST_SUCCEED();
  }

  bool big_integer_in_array() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"([1, 123456789012345678901, 3])"_padded).get(doc));
    dom::array arr;
    ASSERT_SUCCESS(doc.get_array().get(arr));
    size_t count = 0;
    for (auto elem : arr) { (void)elem; count++; }
    ASSERT_EQUAL(count, 3);
    TEST_SUCCEED();
  }

  bool unpadded_big_integer_as_document() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    const std::string expected = "-12345678901234567890123";
    // A vector of the exact size, so that the sanitizers find a read past the end.
    const std::vector<uint8_t> json(expected.begin(), expected.end());
    ASSERT_RESULT(parser.parse_unpadded(json.data(), json.size()).get_bigint(), expected);
    TEST_SUCCEED();
  }

  // Close to the end of an unpadded document, numbers are parsed from a copy. The strings behind them show whether the
  // position in the string buffer came back.
  bool unpadded_big_integers_before_strings() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    const std::string text = R"(["first",12345678901234567890123,"second",7,-98765432109876543210,1.5,"third"])";
    for (size_t spaces = 0; spaces <= 2 * SIMDJSON_PADDING; ++spaces) {
      const std::string json = text + std::string(spaces, ' ');
      const std::vector<uint8_t> unpadded(json.begin(), json.end());
      dom::element doc;
      ASSERT_SUCCESS(parser.parse_unpadded(unpadded.data(), unpadded.size()).get(doc));
      ASSERT_RESULT(doc.at(0).get_string(), std::string_view("first"));
      ASSERT_RESULT(doc.at(1).get_bigint(), std::string_view("12345678901234567890123"));
      ASSERT_RESULT(doc.at(2).get_string(), std::string_view("second"));
      ASSERT_RESULT(doc.at(3).get_int64(), int64_t(7));
      ASSERT_RESULT(doc.at(4).get_bigint(), std::string_view("-98765432109876543210"));
      ASSERT_RESULT(doc.at(5).get_double(), 1.5);
      ASSERT_RESULT(doc.at(6).get_string(), std::string_view("third"));
    }
    TEST_SUCCEED();
  }

  // A number that is the whole document is parsed from a copy, with a tape position of its own. The last element of
  // the tape and the index of its end in the first one show whether the position came back.
  bool tape_ends_after_root_number() {
    TEST_START();
    struct { const char *json; size_t last; } cases[] = {
      {"42", 3}, {"-1.25", 3}, {"18446744073709551615", 3}, {"18446744073709551616", 2}
    };
    const uint64_t root_tag = uint64_t('r') << 56;
    dom::parser parser;
    parser.number_as_string(true);
    dom::document doc;
    for (const auto &c : cases) {
      const std::string json(c.json);
      ASSERT_SUCCESS(parser.parse_into_document(doc, padded_string(json)));
      ASSERT_EQUAL(doc.tape[0], root_tag | (c.last + 1));
      ASSERT_EQUAL(doc.tape[c.last], root_tag);
      // A vector of the exact size, so that the sanitizers find a read past the end.
      const std::vector<uint8_t> unpadded(json.begin(), json.end());
      ASSERT_SUCCESS(parser.parse_into_document_unpadded(doc, unpadded.data(), unpadded.size()));
      ASSERT_EQUAL(doc.tape[0], root_tag | (c.last + 1));
      ASSERT_EQUAL(doc.tape[c.last], root_tag);
    }
    TEST_SUCCEED();
  }

  bool serialization_preserves_digits() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"val":123456789012345678901})"_padded).get(doc));
    std::string output = simdjson::to_string(doc);
    // Raw digits should appear
    ASSERT_TRUE(output.find("123456789012345678901") != std::string::npos);
    // Must not be quoted - it's a number, not a string
    ASSERT_EQUAL(output.find("\"123456789012345678901\""), std::string::npos);
    TEST_SUCCEED();
  }

  bool normal_numbers_unaffected() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"a":42,"b":-1,"c":3.14,"d":18446744073709551615})"_padded).get(doc));
    int64_t a;
    ASSERT_SUCCESS(doc["a"].get_int64().get(a));
    ASSERT_EQUAL(a, 42);
    uint64_t d;
    ASSERT_SUCCESS(doc["d"].get_uint64().get(d));
    ASSERT_EQUAL(d, 18446744073709551615ULL);
    TEST_SUCCEED();
  }

  bool type_checks() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    dom::element doc;
    ASSERT_SUCCESS(parser.parse(R"({"val":123456789012345678901})"_padded).get(doc));
    dom::element val;
    ASSERT_SUCCESS(doc["val"].get(val));
    // is_bigint should be true
    ASSERT_TRUE(val.is_bigint());
    // other type checks should be false
    ASSERT_FALSE(val.is_int64());
    ASSERT_FALSE(val.is_uint64());
    ASSERT_FALSE(val.is_double());
    ASSERT_FALSE(val.is_string());
    ASSERT_FALSE(val.is_bool());
    ASSERT_FALSE(val.is_null());
    // get_int64/uint64/double should return INCORRECT_TYPE
    ASSERT_ERROR(val.get_int64(), INCORRECT_TYPE);
    ASSERT_ERROR(val.get_uint64(), INCORRECT_TYPE);
    ASSERT_ERROR(val.get_double(), INCORRECT_TYPE);
    ASSERT_ERROR(val.get_string(), INCORRECT_TYPE);
    TEST_SUCCEED();
  }

  bool element_type_output() {
    TEST_START();
    std::ostringstream os;
    os << dom::element_type::BIGINT;
    ASSERT_EQUAL(os.str(), "bigint");
    TEST_SUCCEED();
  }

  bool rejects_trailing_garbage() {
    TEST_START();
    dom::parser parser;
    parser.number_as_string(true);
    // A big integer whose digit run is followed by a non-structural, non-whitespace character is
    // a malformed token and must be rejected, just as it is for numbers that fit in 64 bits.
    ASSERT_ERROR(parser.parse(R"({"val":123456789012345678901x})"_padded), NUMBER_ERROR);
    ASSERT_ERROR(parser.parse(R"({"val":-123456789012345678901x})"_padded), NUMBER_ERROR);
    // Same at the top level of a document.
    ASSERT_ERROR(parser.parse("123456789012345678901x"_padded), NUMBER_ERROR);
    // A well-formed big integer terminated by a structural character is still accepted.
    ASSERT_SUCCESS(parser.parse(R"({"val":123456789012345678901})"_padded));
    TEST_SUCCEED();
  }

  bool rejects_trailing_garbage_at_64bit_limits() {
    TEST_START();
    // By default, the error depends on whether the digits fit in 64 bits.
    const std::pair<const char *, error_code> cases[] = {
      {"9223372036854775808x", NUMBER_ERROR},
      {"9999999999999999999x", NUMBER_ERROR},
      {"18446744073709551615x", NUMBER_ERROR},
      {"-9223372036854775808x", NUMBER_ERROR},
      {"-0x", NUMBER_ERROR},
      {"10000000000000000000x", NUMBER_ERROR},
      {"19999999999999999999x", BIGINT_ERROR},
      {"20000000000000000000x", BIGINT_ERROR},
      {"18446744073709551616x", BIGINT_ERROR},
      {"100000000000000000000x", BIGINT_ERROR},
      {"-9223372036854775809x", BIGINT_ERROR},
      {"-10000000000000000000x", BIGINT_ERROR},
      // Not integers, so that the number of digits does not matter.
      {"18446744073709551616.", NUMBER_ERROR},
      {"18446744073709551616e", NUMBER_ERROR},
      {"18446744073709551616E+", NUMBER_ERROR},
      {"18446744073709551616e0x", NUMBER_ERROR},
      {"1.5x", NUMBER_ERROR},
      {"1e5x", NUMBER_ERROR},
      {"1.5e3x", NUMBER_ERROR}
    };
    dom::parser default_parser;
    dom::parser parser;
    parser.number_as_string(true);
    for (const auto &test_case : cases) {
      const std::string number(test_case.first);
      for (const std::string &json : {number, "[" + number + "]", "{\"k\":" + number + "}"}) {
        // A vector of the exact size, so that the sanitizers find a read past the end.
        const std::vector<uint8_t> unpadded(json.begin(), json.end());
        ASSERT_ERROR(default_parser.parse(padded_string(json)), test_case.second);
        ASSERT_ERROR(default_parser.parse_unpadded(unpadded.data(), unpadded.size()), test_case.second);
        ASSERT_ERROR(parser.parse(padded_string(json)), NUMBER_ERROR);
        ASSERT_ERROR(parser.parse_unpadded(unpadded.data(), unpadded.size()), NUMBER_ERROR);
      }
    }
    TEST_SUCCEED();
  }

  bool twenty_digits_that_fit() {
    TEST_START();
    dom::parser parser;
    ASSERT_RESULT(parser.parse("10000000000000000000"_padded).get_uint64(), uint64_t(10000000000000000000ULL));
    ASSERT_RESULT(parser.parse("[10000000000000000000]"_padded).at(0).get_uint64(), uint64_t(10000000000000000000ULL));
    TEST_SUCCEED();
  }

  bool run() {
    return option_off_by_default() &&
           default_returns_bigint_error() &&
           default_returns_bigint_error_20_digits() &&
           opt_in_parses_big_integer() &&
           negative_big_integer() &&
           one_below_int64_min() &&
           positive_20_digit_overflow() &&
           big_integer_in_array() &&
           unpadded_big_integer_as_document() &&
           unpadded_big_integers_before_strings() &&
           tape_ends_after_root_number() &&
           serialization_preserves_digits() &&
           normal_numbers_unaffected() &&
           type_checks() &&
           element_type_output() &&
           rejects_trailing_garbage() &&
           rejects_trailing_garbage_at_64bit_limits() &&
           twenty_digits_that_fit();
  }

} // namespace big_integer_tests

int main() {
  return big_integer_tests::run() ? 0 : 1;
}

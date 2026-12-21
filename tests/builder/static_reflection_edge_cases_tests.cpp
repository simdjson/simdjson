#include "simdjson.h"
#include "test_builder.h"
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <limits>
#include <map>

using namespace simdjson;

namespace builder_tests {

  bool test_empty_values() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct EmptyValues {
      std::string empty_string{};
      std::vector<int> empty_vector{};
      std::optional<int> null_optional{};
      std::unique_ptr<int> null_unique_ptr{};
      std::shared_ptr<std::string> null_shared_ptr{};
    };

    EmptyValues test;
    test.empty_string = "";
    // empty_vector is already empty by default
    test.null_optional = std::nullopt;
    test.null_unique_ptr = nullptr;
    test.null_shared_ptr = nullptr;

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    ASSERT_TRUE(json.find("\"empty_string\":\"\"") != std::string::npos);
    ASSERT_TRUE(json.find("\"empty_vector\":[]") != std::string::npos);
    ASSERT_TRUE(json.find("\"null_optional\":null") != std::string::npos);
    ASSERT_TRUE(json.find("\"null_unique_ptr\":null") != std::string::npos);
    ASSERT_TRUE(json.find("\"null_shared_ptr\":null") != std::string::npos);

    // Test round-trip
    ondemand::parser parser;
    auto doc_result = parser.iterate(pad(json));
    ASSERT_SUCCESS(doc_result);

    EmptyValues deserialized;
    ASSERT_SUCCESS(doc_result.get<EmptyValues>().get(deserialized));
    ASSERT_EQUAL(deserialized.empty_string, "");
    ASSERT_EQUAL(deserialized.empty_vector.size(), 0);
    ASSERT_FALSE(deserialized.null_optional.has_value());
    ASSERT_TRUE(deserialized.null_unique_ptr == nullptr);
    ASSERT_TRUE(deserialized.null_shared_ptr == nullptr);
#endif
    TEST_SUCCEED();
  }

  bool test_special_characters() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct SpecialChars {
      std::string quotes{};
      std::string backslashes{};
      std::string newlines{};
      std::string unicode{};
      char null_char{};
    };

    SpecialChars test;
    test.quotes = "He said \"Hello\"";
    test.backslashes = "Path\\to\\file";
    test.newlines = "Line1\nLine2\tTabbed";
    test.unicode = "Caf\xc3\xa9 r\xc3\xa9sum\xc3\xa9";
    test.null_char = '\0';

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    // Test that quotes are properly escaped
    ASSERT_TRUE(json.find("\\\"Hello\\\"") != std::string::npos);
    // Test that backslashes are properly escaped
    ASSERT_TRUE(json.find("\\\\to\\\\") != std::string::npos);
    // Test that newlines are properly escaped
    ASSERT_TRUE(json.find("\\n") != std::string::npos);
    ASSERT_TRUE(json.find("\\t") != std::string::npos);

    // Test round-trip (excluding null char which has special handling)
    struct SpecialCharsNoNull {
      std::string quotes{};
      std::string backslashes{};
      std::string newlines{};
      std::string unicode{};
    };

    SpecialCharsNoNull test_no_null;
    test_no_null.quotes = test.quotes;
    test_no_null.backslashes = test.backslashes;
    test_no_null.newlines = test.newlines;
    test_no_null.unicode = test.unicode;

    std::string result_no_null;
    ASSERT_SUCCESS(builder::to_json_string(test_no_null).get(result_no_null));

    ondemand::parser parser;
    ondemand::document doc_result;

    ASSERT_SUCCESS(parser.iterate(pad(result_no_null)).get(doc_result));

    SpecialCharsNoNull deserialized;
    ASSERT_SUCCESS(doc_result.get<SpecialCharsNoNull>().get(deserialized));

    ASSERT_EQUAL(deserialized.quotes, test.quotes);
    ASSERT_EQUAL(deserialized.backslashes, test.backslashes);
    ASSERT_EQUAL(deserialized.newlines, test.newlines);
    ASSERT_EQUAL(deserialized.unicode, test.unicode);
#endif
    TEST_SUCCEED();
  }

  bool test_numeric_limits() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct NumericLimits {
      int max_int;
      int min_int;
      double max_double;
      double min_double;
      bool true_val;
      bool false_val;
    };

    NumericLimits test;
    test.max_int = std::numeric_limits<int>::max();
    test.min_int = std::numeric_limits<int>::min();
    test.max_double = 1e100;  // Large but safe double value
    test.min_double = -1e100; // Large negative but safe double value
    test.true_val = true;
    test.false_val = false;

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    ASSERT_TRUE(json.find("\"true_val\":true") != std::string::npos);
    ASSERT_TRUE(json.find("\"false_val\":false") != std::string::npos);

    // Test round-trip
    ondemand::parser parser;
    ondemand::document doc_result;

    ASSERT_SUCCESS(parser.iterate(pad(json)).get(doc_result));
    NumericLimits deserialized;
    ASSERT_SUCCESS(doc_result.get<NumericLimits>().get(deserialized));
    ASSERT_EQUAL(deserialized.max_int, test.max_int);
    ASSERT_EQUAL(deserialized.min_int, test.min_int);
    ASSERT_EQUAL(deserialized.true_val, true);
    ASSERT_EQUAL(deserialized.false_val, false);
#endif
    TEST_SUCCEED();
  }

  bool test_nested_structures() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct Inner {
      int value{};
      std::string name{};
    };

    struct Outer {
      Inner inner_obj{};
      std::vector<Inner> inner_vector{};
      std::optional<Inner> optional_inner{};
      std::unique_ptr<Inner> unique_inner{};
    };

    Outer test;
    test.inner_obj = {42, "inner"};
    test.inner_vector = {{1, "first"}, {2, "second"}};
    test.optional_inner = Inner{99, "optional"};
    test.unique_inner = std::make_unique<Inner>(Inner{123, "unique"});

    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(test).get(json));
    ASSERT_TRUE(json.find("\"inner_obj\":{") != std::string::npos);
    ASSERT_TRUE(json.find("\"inner_vector\":[") != std::string::npos);
    ASSERT_TRUE(json.find("\"optional_inner\":{") != std::string::npos);
    ASSERT_TRUE(json.find("\"unique_inner\":{") != std::string::npos);

    // Test round-trip
    ondemand::parser parser;
    auto doc_result = parser.iterate(pad(json));
    ASSERT_SUCCESS(doc_result);

    Outer deserialized;
    ASSERT_SUCCESS(doc_result.get<Outer>().get(deserialized));
    ASSERT_EQUAL(deserialized.inner_obj.value, 42);
    ASSERT_EQUAL(deserialized.inner_obj.name, "inner");
    ASSERT_EQUAL(deserialized.inner_vector.size(), 2);
    ASSERT_EQUAL(deserialized.inner_vector[0].value, 1);
    ASSERT_EQUAL(deserialized.inner_vector[1].name, "second");
    ASSERT_TRUE(deserialized.optional_inner.has_value());
    ASSERT_EQUAL(deserialized.optional_inner->value, 99);
    ASSERT_TRUE(deserialized.unique_inner != nullptr);
    ASSERT_EQUAL(deserialized.unique_inner->value, 123);
#endif
    TEST_SUCCEED();
  }


  // https://github.com/simdjson/simdjson/issues/2827
  // Since C++26, std::optional is a range, so it used to match both the
  // container and the optional serialization overloads.
  bool test_issue2827_optional() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct Foo {
      std::optional<std::string> maybe{};
    };

    Foo foo{"bar"};
    std::string json;
    ASSERT_SUCCESS(simdjson::to_json(foo).get(json));
    ASSERT_EQUAL(json, "{\"maybe\":\"bar\"}");

    Foo empty;
    ASSERT_SUCCESS(simdjson::to_json(empty).get(json));
    ASSERT_EQUAL(json, "{\"maybe\":null}");

    // Optionals used directly, not as a struct member.
    std::optional<std::string> optional_string = "bar";
    ASSERT_SUCCESS(simdjson::to_json(optional_string).get(json));
    ASSERT_EQUAL(json, "\"bar\"");

    std::optional<std::string> empty_string = std::nullopt;
    ASSERT_SUCCESS(simdjson::to_json(empty_string).get(json));
    ASSERT_EQUAL(json, "null");

    std::optional<Foo> optional_struct = Foo{"x"};
    ASSERT_SUCCESS(simdjson::to_json(optional_struct).get(json));
    ASSERT_EQUAL(json, "{\"maybe\":\"x\"}");

    std::vector<std::optional<int>> vector_of_optionals = {1, std::nullopt, 3};
    ASSERT_SUCCESS(simdjson::to_json(vector_of_optionals).get(json));
    ASSERT_EQUAL(json, "[1,null,3]");

    std::optional<std::vector<int>> optional_vector = std::vector<int>{1, 2};
    ASSERT_SUCCESS(simdjson::to_json(optional_vector).get(json));
    ASSERT_EQUAL(json, "[1,2]");

    // Round-trip the struct.
    ondemand::parser parser;
    std::string document = "{\"maybe\":\"bar\"}";
    auto doc_result = parser.iterate(pad(document));
    ASSERT_SUCCESS(doc_result);
    Foo deserialized;
    ASSERT_SUCCESS(doc_result.get<Foo>().get(deserialized));
    ASSERT_TRUE(deserialized.maybe.has_value());
    ASSERT_EQUAL(*deserialized.maybe, "bar");
#endif
    TEST_SUCCEED();
  }

  // Structures are written through an unchecked writer after reserving an
  // upper bound on their size. Exercise the cases where the output reaches
  // that bound (every string byte escaped as \u00XX, widest numbers).
  bool test_size_bound() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct Worst {
      std::string controls{};
      std::map<std::string, int64_t> by_key{};
      std::vector<uint64_t> big{};
      std::vector<double> doubles{};
      std::optional<std::string> maybe{};
    };
    std::string controls;
    std::string escaped_controls;
    for (size_t i = 0; i < 100; i++) {
      controls += char(1 + i % 7);
      escaped_controls += "\\u000" + std::to_string(1 + i % 7);
    }
    std::string escaped_quotes;
    for (size_t i = 0; i < 33; i++) {
      escaped_quotes += "\\\"";
    }
    Worst worst;
    worst.controls = controls;
    worst.by_key[controls] = (std::numeric_limits<int64_t>::min)();
    worst.big = {(std::numeric_limits<uint64_t>::max)(), 0, 10000000000000000000ULL};
    worst.doubles = {-1.7976931348623157e308, 2.2250738585072014e-308};
    worst.maybe = std::string(33, '"');
    const std::string expected = "{\"controls\":\"" + escaped_controls + "\",\"by_key\":{\"" +
        escaped_controls + "\":-9223372036854775808},\"big\":[18446744073709551615,0,10000000000000000000]," +
        "\"doubles\":[-1.7976931348623157e+308,2.2250738585072014e-308],\"maybe\":\"" +
        escaped_quotes + "\"}";

    std::string json = "previous content that must go away";
    ASSERT_SUCCESS(builder::to_json(worst, json));
    ASSERT_EQUAL(json, expected);
    ASSERT_SUCCESS(builder::to_json_string(worst).get(json));
    ASSERT_EQUAL(json, expected);

    // Appending to a builder that already holds data, with little capacity.
    builder::string_builder sb(1);
    sb.append_raw("[");
    builder::append(sb, worst);
    sb.append_raw(",");
    builder::append(sb, worst);
    sb.append_raw("]");
    std::string_view view;
    ASSERT_SUCCESS(sb.view().get(view));
    ASSERT_EQUAL(view, "[" + expected + "," + expected + "]");

    // Exercise every unchecked_writer helper (put, put_bytes, cursor, advance,
    // set_cursor) on empty containers, booleans, signed/unsigned ints, enums,
    // and null optionals, both via to_json and append at a non-zero offset.
    enum class Color { Red, Blue };
    struct AllHelpers {
      bool t{true};
      bool f{false};
      int64_t neg{-42};
      uint64_t u{7};
      double d{1.5};
      Color color{Color::Blue};
      std::optional<int> none{};
      std::vector<int> empty_vec{};
      std::map<std::string, int> empty_map{};
      std::string text{"hi\"there"};
    };
    const AllHelpers ah{};
    const std::string ah_expected =
        R"({"t":true,"f":false,"neg":-42,"u":7,"d":1.5,"color":"Blue","none":null,"empty_vec":[],"empty_map":{},"text":"hi\"there"})";
    ASSERT_SUCCESS(builder::to_json(ah, json));
    ASSERT_EQUAL(json, ah_expected);
    builder::string_builder sb2;
    sb2.append_raw("{\"item\":");
    builder::append(sb2, ah);
    sb2.append_raw("}");
    ASSERT_SUCCESS(sb2.view().get(view));
    std::string wrapped("{\"item\":");
    wrapped.append(ah_expected);
    wrapped.append("}");
    ASSERT_EQUAL(view, wrapped);

#endif
    TEST_SUCCEED();
  }

  // https://github.com/simdjson/simdjson/issues/2935
  // A structure that contains itself (through a smart pointer or a container)
  // used to exceed the constexpr evaluation depth.
#if SIMDJSON_STATIC_REFLECTION
  enum class LogicOperation { And, Or };
  struct Rule {
    LogicOperation operation{};
    std::vector<std::string> keywords{};
    std::unique_ptr<Rule> subrule{};
  };
  struct Tree {
    int value{};
    std::vector<Tree> children{};
    std::shared_ptr<Tree> parent_copy{};
  };
  struct Odd;
  struct Even {
    int n{};
    std::unique_ptr<Odd> next{};
  };
  struct Odd {
    int n{};
    std::unique_ptr<Even> next{};
  };
#endif

  bool test_issue2935_recursive_types() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    Rule rule{.operation = LogicOperation::And, .keywords = {"foo", "bar"}};
    rule.subrule = std::make_unique<Rule>(Rule{.operation = LogicOperation::Or, .keywords = {"x"}});
    std::string json;
    ASSERT_SUCCESS(simdjson::to_json(rule).get(json));
    ASSERT_EQUAL(json, R"({"operation":"And","keywords":["foo","bar"],"subrule":{"operation":"Or","keywords":["x"],"subrule":null}})");
    ASSERT_SUCCESS(builder::to_json_string(rule).get(json));
    ASSERT_EQUAL(json, R"({"operation":"And","keywords":["foo","bar"],"subrule":{"operation":"Or","keywords":["x"],"subrule":null}})");
    {
      ondemand::parser parser;
      auto padded = pad(json);
      auto doc_result = parser.iterate(padded);
      ASSERT_SUCCESS(doc_result);
      Rule back;
      ASSERT_SUCCESS(doc_result.get<Rule>().get(back));
      ASSERT_TRUE(back.operation == LogicOperation::And);
      ASSERT_EQUAL(back.keywords.size(), 2);
      ASSERT_TRUE(back.subrule != nullptr);
      ASSERT_TRUE(back.subrule->operation == LogicOperation::Or);
      ASSERT_EQUAL(back.subrule->keywords[0], "x");
      ASSERT_TRUE(back.subrule->subrule == nullptr);
    }

    Tree tree{.value = 1};
    tree.children.push_back(Tree{.value = 2});
    tree.children.push_back(Tree{.value = 3, .children = {Tree{.value = 4}}});
    tree.parent_copy = std::make_shared<Tree>(Tree{.value = 5});
    ASSERT_SUCCESS(simdjson::to_json(tree).get(json));
    ASSERT_EQUAL(json, R"({"value":1,"children":[{"value":2,"children":[],"parent_copy":null},{"value":3,"children":[{"value":4,"children":[],"parent_copy":null}],"parent_copy":null}],"parent_copy":{"value":5,"children":[],"parent_copy":null}})");
    {
      ondemand::parser parser;
      auto padded = pad(json);
      auto doc_result = parser.iterate(padded);
      ASSERT_SUCCESS(doc_result);
      Tree back;
      ASSERT_SUCCESS(doc_result.get<Tree>().get(back));
      ASSERT_EQUAL(back.children.size(), 2);
      ASSERT_EQUAL(back.children[1].children[0].value, 4);
      ASSERT_TRUE(back.children[0].parent_copy == nullptr);
      ASSERT_TRUE(back.parent_copy != nullptr);
      ASSERT_EQUAL(back.parent_copy->value, 5);
    }

    Even even{.n = 0};
    even.next = std::make_unique<Odd>(Odd{.n = 1});
    even.next->next = std::make_unique<Even>(Even{.n = 2});
    ASSERT_SUCCESS(simdjson::to_json(even).get(json));
    ASSERT_EQUAL(json, R"({"n":0,"next":{"n":1,"next":{"n":2,"next":null}}})");
    {
      ondemand::parser parser;
      auto padded = pad(json);
      auto doc_result = parser.iterate(padded);
      ASSERT_SUCCESS(doc_result);
      Even back;
      ASSERT_SUCCESS(doc_result.get<Even>().get(back));
      ASSERT_TRUE(back.next != nullptr && back.next->next != nullptr);
      ASSERT_EQUAL(back.next->next->n, 2);
      ASSERT_TRUE(back.next->next->next == nullptr);
    }
#endif
    TEST_SUCCEED();
  }

  inline bool volatile_int_is_zero(int v) { return v == 0; }

  bool test_volatile_member() {
    TEST_START();
#if SIMDJSON_STATIC_REFLECTION
    struct VolatileMember {
      volatile int value;
      volatile char c;
      volatile bool flag;
      [[= simdjson::skip_serializing_if<volatile_int_is_zero>]] volatile int skipped_zero;
      int other;
    };
    VolatileMember v{};
    v.value = 5;
    v.c = 'A';
    v.flag = true;
    v.skipped_zero = 0;
    v.other = 7;
    std::string json;
    ASSERT_SUCCESS(builder::to_json_string(v).get(json));
    ASSERT_EQUAL(json, R"({"value":5,"c":"A","flag":true,"other":7})");
    v.flag = false;
    v.skipped_zero = 1;
    ASSERT_SUCCESS(builder::to_json_string(v).get(json));
    ASSERT_EQUAL(json, R"({"value":5,"c":"A","flag":false,"skipped_zero":1,"other":7})");
    ASSERT_SUCCESS((simdjson::extract_from<"value", "c">(v).get(json)));
    ASSERT_EQUAL(json, R"({"value":5,"c":"A"})");
#endif
    TEST_SUCCEED();
  }

  bool run() {
    return test_empty_values() &&
           test_special_characters() &&
           test_numeric_limits() &&
           test_nested_structures() &&
           test_issue2827_optional() &&
           test_size_bound() &&
           test_issue2935_recursive_types() &&
           test_volatile_member();
  }

} // namespace builder_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, builder_tests::run);
}

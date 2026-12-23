#include "simdjson.h"
#include "test_ondemand.h"

using namespace simdjson;

namespace object_error_tests {
  using namespace std;

  template<typename V, typename T>
  bool assert_iterate_object(T &&object, const char **expected_key, V *expected, size_t N, simdjson::error_code *expected_error, size_t N2) {
    size_t count = 0;
    for (auto field : object) {
      V actual{};
      auto actual_error = field.value().get(actual);
      if (count >= N) {
        ASSERT((count - N) < N2, "Extra error reported");
        ASSERT_ERROR(actual_error, expected_error[count - N]);
      } else {
        ASSERT_SUCCESS(actual_error);
        ASSERT_EQUAL(field.key().value_unsafe(), expected_key[count]);
        ASSERT_EQUAL(actual, expected[count]);
      }
      count++;
    }
    ASSERT_EQUAL(count, N+N2);
    return true;
  }

  template<typename V, size_t N, size_t N2, typename T>
  bool assert_iterate_object(T &&object, const char *(&&expected_key)[N], V (&&expected)[N], simdjson::error_code (&&expected_error)[N2]) {
    return assert_iterate_object<V, T>(std::forward<T>(object), expected_key, expected, N, expected_error, N2);
  }

  template<size_t N2, typename T>
  bool assert_iterate_object(T &&object, simdjson::error_code (&&expected_error)[N2]) {
    return assert_iterate_object<int64_t, T>(std::forward<T>(object), nullptr, nullptr, 0, expected_error, N2);
  }

  template<typename V, size_t N, typename T>
  bool assert_iterate_object(T &&object, const char *(&&expected_key)[N], V (&&expected)[N]) {
    return assert_iterate_object<V, T>(std::forward<T>(object), expected_key, expected, N, nullptr, 0);
  }

  bool object_iterate_error() {
    TEST_START();
    ONDEMAND_SUBTEST("missing colon", R"({ "a"  1, "b": 2 })",    assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("missing key  ", R"({    : 1, "b": 2 })",    assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("missing value", R"({ "a":  , "b": 2 })",    assert_iterate_object(doc.get_object(),                          { INCORRECT_TYPE, TAPE_ERROR }));
    ONDEMAND_SUBTEST("missing comma", R"({ "a": 1  "b": 2 })",    assert_iterate_object(doc.get_object(), { "a" }, { int64_t(1) }, { TAPE_ERROR }));
    TEST_SUCCEED();
  }
  bool object_iterate_wrong_key_type_error() {
    TEST_START();
    ONDEMAND_SUBTEST("wrong key type", R"({ 1:   1, "b": 2 })",    assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("wrong key type", R"({ true: 1, "b": 2 })",   assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("wrong key type", R"({ false: 1, "b": 2 })",  assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("wrong key type", R"({ null: 1, "b": 2 })",   assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("wrong key type", R"({ []:  1, "b": 2 })",    assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    ONDEMAND_SUBTEST("wrong key type", R"({ {}:  1, "b": 2 })",    assert_iterate_object(doc.get_object(),                          { TAPE_ERROR }));
    TEST_SUCCEED();
  }
  bool object_iterate_unclosed_error() {
    TEST_START();
    ONDEMAND_SUBTEST("unclosed", R"({ "a": 1,         )",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "a": 1          )",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "a":            )",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "a"             )",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({                 )",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    TEST_SUCCEED();
  }
  bool object_iterate_incomplete_error() {
    TEST_START();
    ONDEMAND_SUBTEST("unclosed", R"({ "x": { "a": 1, })",    assert_iterate_object(doc.get_object(), { "a" }, { int64_t(1) }, { TAPE_ERROR }));
    ONDEMAND_SUBTEST("unclosed", R"({ "x": { "a": 1  })",    assert_iterate_object(doc.get_object(), { "a" }, { int64_t(1) }, { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "x": { "a":    })",    assert_iterate_object(doc.get_object(), { INCORRECT_TYPE, INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "x": { "a"     })",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    ONDEMAND_SUBTEST("unclosed", R"({ "x": {         })",    assert_iterate_object(doc.get_object(), { INCOMPLETE_ARRAY_OR_OBJECT }));
    TEST_SUCCEED();
  }

  bool object_lookup_error() {
    TEST_START();
    ONDEMAND_SUBTEST("missing colon", R"({ "a"  1, "b": 2 })",    assert_error(doc["a"], TAPE_ERROR));
    ONDEMAND_SUBTEST("missing key  ", R"({    : 1, "b": 2 })",    assert_error(doc["a"], TAPE_ERROR));
    ONDEMAND_SUBTEST("missing value", R"({ "a":  , "b": 2 })",    assert_success(doc["a"]));
    ONDEMAND_SUBTEST("missing comma", R"({ "a": 1  "b": 2 })",    assert_success(doc["a"]));
    TEST_SUCCEED();
  }
  bool object_lookup_unclosed_error() {
    TEST_START();
  #if SIMDJSON_CHECK_EOF
    ONDEMAND_SUBTEST("unclosed", R"({ "a":            )",    assert_error(doc["a"], INCOMPLETE_ARRAY_OR_OBJECT));
  #else
    ONDEMAND_SUBTEST("unclosed", R"({ "a":            )",    assert_error(doc["a"], INCOMPLETE_ARRAY_OR_OBJECT));
  #endif
    ONDEMAND_SUBTEST("unclosed", R"({ "a"             )",    assert_error(doc["a"], INCOMPLETE_ARRAY_OR_OBJECT));
    ONDEMAND_SUBTEST("unclosed", R"({                 )",    assert_error(doc["a"], INCOMPLETE_ARRAY_OR_OBJECT));
    TEST_SUCCEED();
  }

  bool object_lookup_miss_error() {
    TEST_START();
    ONDEMAND_SUBTEST("missing colon", R"({ "a"  1, "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("missing key  ", R"({    : 1, "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("missing value", R"({ "a":  , "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("missing comma", R"({ "a": 1  "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    TEST_SUCCEED();
  }
  bool object_lookup_miss_wrong_key_type_error() {
    TEST_START();
    ONDEMAND_SUBTEST("wrong key type", R"({ 1:   1, "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("wrong key type", R"({ true: 1, "b": 2 })",   assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("wrong key type", R"({ false: 1, "b": 2 })",  assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("wrong key type", R"({ null: 1, "b": 2 })",   assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("wrong key type", R"({ []:  1, "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    ONDEMAND_SUBTEST("wrong key type", R"({ {}:  1, "b": 2 })",    assert_error(doc["b"], TAPE_ERROR));
    TEST_SUCCEED();
  }
  bool object_lookup_miss_unclosed_error() {
    TEST_START();
    ONDEMAND_SUBTEST("unclosed", R"({ "a": 1,         )",    assert_error(doc["b"], INCOMPLETE_ARRAY_OR_OBJECT));
    // TODO These next two pass the user a value that may run past the end of the buffer if they are not careful.
    // In particular, if the padding is decorated with the wrong values, we could cause overrun!
    ONDEMAND_SUBTEST("unclosed", R"({ "a": 1          )",    assert_error(doc["b"], INCOMPLETE_ARRAY_OR_OBJECT));
    ONDEMAND_SUBTEST("unclosed", R"({ "a":            )",    assert_error(doc["b"], INCOMPLETE_ARRAY_OR_OBJECT));
    ONDEMAND_SUBTEST("unclosed", R"({ "a"             )",    assert_error(doc["b"], INCOMPLETE_ARRAY_OR_OBJECT));
    ONDEMAND_SUBTEST("unclosed", R"({                 )",    assert_error(doc["b"], INCOMPLETE_ARRAY_OR_OBJECT));
    TEST_SUCCEED();
  }
  bool object_lookup_miss_next_error() {
    TEST_START();
    ONDEMAND_SUBTEST("missing comma", R"({ "a": 1  "b": 2 })", ([&]() {
      auto obj = doc.get_object();
      return assert_result(obj["a"], int64_t(1)) && assert_error(obj["b"], TAPE_ERROR);
    })());
    TEST_SUCCEED();
  }
  bool object_not_starting_with_key_error() {
    TEST_START();
    for (const char *first : { "4", "true", "null", "\"x\"", "[1]", "{}" }) {
      const bool is_string = first[0] == '"';
      padded_string json(std::string(R"({"a":{)") + first + R"(,"b":"inner"},"b":"outer"})");
      SUBTEST(std::string_view(json), test_ondemand_doc(json, [&](auto doc) {
        ondemand::object a;
        if (is_string) {
          // A string is taken for the first key; its missing colon is found on the next access.
          ASSERT_SUCCESS( doc["a"].get_object().get(a) );
          ASSERT_ERROR( a["b"], TAPE_ERROR );
        } else {
          ASSERT_ERROR( doc["a"].get_object().get(a), TAPE_ERROR );
        }
        std::string_view b;
        ASSERT_ERROR( doc["b"].get_string().get(b), TAPE_ERROR );
        return true;
      }));
      padded_string nested(std::string(R"({"p":{"a":{)") + first + R"(,"b":"inner"},"b":"middle"},"b":"outer"})");
      SUBTEST(std::string_view(nested), test_ondemand_doc(nested, [&](auto doc) {
        ondemand::object a;
        auto error = doc["p"]["a"].get_object().get(a);
        if (!is_string) { ASSERT_ERROR( error, TAPE_ERROR ); }
        std::string_view b;
        ASSERT_ERROR( doc["b"].get_string().get(b), TAPE_ERROR );
        return true;
      }));
      SUBTEST(std::string_view(json), test_ondemand_doc(json, [&](auto doc) {
        std::string_view a;
        ASSERT_ERROR( doc["a"].raw_json().get(a), TAPE_ERROR );
        std::string_view b;
        ASSERT_ERROR( doc["b"].get_string().get(b), TAPE_ERROR );
        return true;
      }));
    }
    TEST_SUCCEED();
  }
  bool skip_value_followed_by_colon_error() {
    TEST_START();
    ondemand::parser parser;
    for (const char *key : { "b", "zz" }) {
      std::string_view value;
      {
        auto json = R"({"p":{"k":"v":1},"b":"WRONG"})"_padded;
        ondemand::document doc;
        ondemand::object p;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        ASSERT_SUCCESS( p["k"] );
        ASSERT_TRUE( p[key].get_string().get(value) != SUCCESS );
      }
      {
        auto json = R"({"p":{"a":{"x":"v":1}},"b":"WRONG"})"_padded;
        ondemand::document doc;
        ondemand::object p, a;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        ASSERT_SUCCESS( p["a"].get_object().get(a) );
        ASSERT_SUCCESS( a["x"] );
        ASSERT_TRUE( p[key].get_string().get(value) != SUCCESS );
      }
      {
        auto json = R"({"p":{"a":["v":1]},"b":"WRONG"})"_padded;
        ondemand::document doc;
        ondemand::object p;
        ondemand::array a;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        ASSERT_SUCCESS( p["a"].get_array().get(a) );
        ASSERT_TRUE( p[key].get_string().get(value) != SUCCESS );
      }
      {
        auto json = R"({"p":{"a":[1,"v":1]},"b":"WRONG"})"_padded;
        ondemand::document doc;
        ondemand::object p;
        ondemand::array a;
        int64_t one;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        ASSERT_SUCCESS( p["a"].get_array().get(a) );
        auto it = a.begin();
        ASSERT_SUCCESS( (*it).get_int64().get(one) );
        ++it;
        ASSERT_SUCCESS( *it );
        ASSERT_TRUE( p[key].get_string().get(value) != SUCCESS );
      }
    }
    TEST_SUCCEED();
  }
  bool skip_missing_value_error() {
    TEST_START();
    ondemand::parser parser;
    for (const char *json_text : { R"({"p":{"a":,"x":1},"b":"WRONG"})", R"({"p":{"a"::{"x":1}},"b":"WRONG"})",
                                   R"({"p":{"a":},"b":"WRONG"})", R"({"p":{"a":[1,,2]},"b":"WRONG"})" }) {
      for (const char *key : { "b", "zz" }) {
        padded_string json{std::string(json_text)};
        ondemand::document doc;
        ondemand::object p;
        std::string_view value;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        auto a = p["a"];
        ondemand::array arr;
        if (!a.get_array().get(arr)) {
          auto it = arr.begin();
          int64_t one;
          ASSERT_SUCCESS( (*it).get_int64().get(one) );
          ++it;
        }
        ASSERT_TRUE( p[key].get_string().get(value) != SUCCESS );
      }
    }
    TEST_SUCCEED();
  }
  bool lookup_after_missing_value_error() {
    TEST_START();
    ondemand::parser parser;
    auto json = R"({"o":{"p":{"c":,"x":1}},"b":"WRONG"})"_padded;
    ondemand::document doc;
    ondemand::object o, p;
    std::string_view value;
    ASSERT_SUCCESS( parser.iterate(json).get(doc) );
    ASSERT_SUCCESS( doc["o"].get_object().get(o) );
    ASSERT_SUCCESS( o["p"].get_object().get(p) );
    ASSERT_ERROR( p["zz"].get_string().get(value), TAPE_ERROR );
    ASSERT_TRUE( o["b"].get_string().get(value) != SUCCESS );
    ASSERT_TRUE( doc["b"].get_string().get(value) != SUCCESS );
    TEST_SUCCEED();
  }
  bool skip_after_missing_comma_error() {
    TEST_START();
    ondemand::parser parser;
    for (const char *json_text : { R"({"p":{"a":"x" 1,"c":"WRONG"},"c":"right"})", R"({"p":{"a":"x" "y","c":"WRONG"},"c":"right"})",
                                   R"({"p":{"a":"x" {"q":1},"c":"WRONG"},"c":"right"})", R"({"p":{"a":"x" [1],"c":"WRONG"},"c":"right"})",
                                   R"({"p":{"a":"x" true},"c":"right"})" }) {
      for (const char *key : { "c", "zz" }) {
        padded_string json{std::string(json_text)};
        ondemand::document doc;
        ondemand::object p;
        std::string_view value;
        ASSERT_SUCCESS( parser.iterate(json).get(doc) );
        ASSERT_SUCCESS( doc["p"].get_object().get(p) );
        ASSERT_SUCCESS( p["a"].get_string().get(value) );
        ASSERT_ERROR( doc[key].get_string().get(value), TAPE_ERROR );
      }
    }
    TEST_SUCCEED();
  }
  bool skip_object_after_comma() {
    TEST_START();
    ondemand::parser parser;
    auto json = R"({"p":{"a":{"x":1,"y":[2],"z":"s"},"b":"right"},"b":"WRONG"})"_padded;
    for (int stop = 1; stop <= 3; stop++) {
      ondemand::document doc;
      ondemand::object p, a;
      std::string_view value;
      ASSERT_SUCCESS( parser.iterate(json).get(doc) );
      ASSERT_SUCCESS( doc["p"].get_object().get(p) );
      ASSERT_SUCCESS( p["a"].get_object().get(a) );
      auto it = a.begin();
      for (int i = 0; i < stop; i++) {
        ondemand::field field;
        ASSERT_SUCCESS( (*it).get(field) );
        ASSERT_SUCCESS( field.value().raw_json().error() );
        ++it;
      }
      ASSERT_SUCCESS( p["b"].get_string().get(value) );
      ASSERT_EQUAL( value, "right" );
    }
    TEST_SUCCEED();
  }

#ifdef SIMDJSON_DEVELOPMENT_CHECKS
  bool issue2084() {
    TEST_START();
    auto json = R"( {"foo": "bar"} )"_padded;
    SUBTEST("document->value after access", test_ondemand_doc(json, [&](auto doc) {
      std::string_view foo;
      ASSERT_SUCCESS(doc["foo"].get(foo));
      ondemand::value value;
      ASSERT_ERROR(doc.get_value().get(value), OUT_OF_ORDER_ITERATION);
      return true;
    }));
    SUBTEST("document->value after access and rewind", test_ondemand_doc(json, [&](auto doc) {
      std::string_view foo;
      ASSERT_SUCCESS(doc["foo"].get(foo));
      doc.rewind();
      ondemand::value value;
      ASSERT_SUCCESS(doc.get_value().get(value));
      return true;
    }));
    TEST_SUCCEED();
  }

  bool string_value_consumed_twice_error() {
    TEST_START();
    padded_string json = "{\"long\": \"" + std::string(5000, 'z') + "\"}";
    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value value;
      ASSERT_SUCCESS( doc["long"].get(value) );
      std::string_view first;
      ASSERT_SUCCESS( value.get_string().get(first) );
      ASSERT_EQUAL( first.size(), 5000 );
      std::string_view second;
      ASSERT_ERROR( value.get_string().get(second), OUT_OF_ORDER_ITERATION );
      ASSERT_ERROR( value.get_wobbly_string().get(second), OUT_OF_ORDER_ITERATION );
      std::string copy;
      ASSERT_ERROR( value.get_string(copy), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    padded_string root_json = "\"" + std::string(5000, 'z') + "\"";
    SUBTEST("document", test_ondemand_doc(root_json, [&](auto doc_result) {
      ondemand::document doc;
      ASSERT_SUCCESS( std::move(doc_result).get(doc) );
      std::string_view first;
      ASSERT_SUCCESS( doc.get_string().get(first) );
      ASSERT_EQUAL( first.size(), 5000 );
      std::string_view second;
      ASSERT_ERROR( doc.get_string().get(second), OUT_OF_ORDER_ITERATION );
      ASSERT_ERROR( doc.get_wobbly_string().get(second), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    TEST_SUCCEED();
  }

  // Keeping string values and reading each of them once, later, is allowed.
  bool deferred_string_read() {
    TEST_START();
    auto json = R"({ "list": [ { "text": "first", "user": { "name": "a" }, "count": 1 }, { "text": "second", "user": { "name": "b" }, "count": 2 } ] })"_padded;
    ondemand::parser parser;
    ondemand::document doc;
    ASSERT_SUCCESS( parser.iterate(json).get(doc) );
    // The second pass checks that rewind() allows the strings to be read again.
    for (int pass = 0; pass < 2; pass++) {
      ondemand::value text, name;
      ondemand::array list;
      ASSERT_SUCCESS( doc["list"].get_array().get(list) );
      for (auto item_result : list) {
        ondemand::object item;
        ASSERT_SUCCESS( item_result.get_object().get(item) );
        ASSERT_SUCCESS( item["text"].get(text) );
        ASSERT_SUCCESS( item["user"]["name"].get(name) );
        int64_t count;
        ASSERT_SUCCESS( item["count"].get_int64().get(count) );
      }
      std::string_view view;
      ASSERT_SUCCESS( name.get_string().get(view) );
      ASSERT_EQUAL( view, "b" );
      std::string copy;
      ASSERT_SUCCESS( text.get_string(copy) );
      ASSERT_EQUAL( copy, "second" );
      // Each deferred string can still be read only once.
      ASSERT_ERROR( name.get_string().get(view), OUT_OF_ORDER_ITERATION );
      ASSERT_ERROR( text.get_wobbly_string().get(view), OUT_OF_ORDER_ITERATION );
      doc.rewind();
    }
    TEST_SUCCEED();
  }

  // The same parser state serves all the documents of a stream.
  bool deferred_string_read_stream() {
    TEST_START();
    std::string input;
    for (int i = 0; i < 100; i++) { input += "{\"s\":\"text\",\"n\":1}\n"; }
    padded_string json(input);
    ondemand::parser parser;
    ondemand::document_stream stream;
    ASSERT_SUCCESS( parser.iterate_many(json, 64).get(stream) );
    size_t documents = 0;
    for (auto doc : stream) {
      ondemand::value s;
      ASSERT_SUCCESS( doc["s"].get(s) );
      int64_t n;
      ASSERT_SUCCESS( doc["n"].get_int64().get(n) );
      std::string_view view;
      ASSERT_SUCCESS( s.get_string().get(view) );
      ASSERT_EQUAL( view, "text" );
      ASSERT_ERROR( s.get_string().get(view), OUT_OF_ORDER_ITERATION );
      documents++;
    }
    ASSERT_EQUAL( documents, 100 );
    TEST_SUCCEED();
  }

  bool out_of_order_object_iteration_error() {
    TEST_START();
    auto json = R"([ { "x": 1, "y": 2 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      for (auto element : doc) {
        auto obj = element.get_object();
        for (auto field : obj) { ASSERT_SUCCESS(field); }
        ASSERT_ITERATE_ERROR( obj, OUT_OF_ORDER_ITERATION );
      }
      return true;
    }));
    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      for (auto element : doc) {
        ondemand::object obj;
        ASSERT_SUCCESS( element.get(obj) );
        for (auto field : obj) { ASSERT_SUCCESS(field); }
        ASSERT_ITERATE_ERROR( obj, OUT_OF_ORDER_ITERATION );
      }
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_top_level_object_iteration_error() {
    TEST_START();
    auto json = R"({ "x": 1, "y": 2 })"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      auto obj = doc.get_object();
      for (auto field : obj) { ASSERT_SUCCESS(field); }
      ASSERT_ITERATE_ERROR( obj, OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc.get(obj) );
      for (auto field : obj) { ASSERT_SUCCESS(field); }
      ASSERT_ITERATE_ERROR( obj, OUT_OF_ORDER_ITERATION );
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_index_child_error() {
    TEST_START();
    auto json = R"([ { "x": 1, "y": 2 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> obj;
      for (auto element : doc) {
        obj = element.get_object();
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> obj;
      for (auto element : doc) {
        obj = element;
        ASSERT_SUCCESS( obj["x"] );
      }
      ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        ASSERT_SUCCESS( obj["x"] );
      }
      ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_index_sibling_error() {
    TEST_START();
    auto json = R"([ { "x": 0, "y": 2 }, { "x": 1, "y": 4 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element.get_object();
        uint64_t x;
        ASSERT_SUCCESS(obj["x"].get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj["x"].get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::object obj;
        ASSERT_SUCCESS( element.get_object().get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj["x"].get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj["x"].get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element;
        uint64_t x;
        ASSERT_SUCCESS(obj["x"].get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj["x"].get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::value obj;
        ASSERT_SUCCESS( element.get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj["x"].get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj["x"].get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_find_field_child_error() {
    TEST_START();
    auto json = R"([ { "x": 1, "y": 2 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> obj;
      for (auto element : doc) {
        obj = element.get_object();
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj.find_field("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj.find_field("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> obj;
      for (auto element : doc) {
        obj = element;
        ASSERT_SUCCESS( obj.find_field("x") );
      }
      ASSERT_ERROR( obj.find_field("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        ASSERT_SUCCESS( obj.find_field("x") );
      }
      ASSERT_ERROR( obj.find_field("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_find_field_sibling_error() {
    TEST_START();
    auto json = R"([ { "x": 0, "y": 2 }, { "x": 1, "y": 4 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element.get_object();
        uint64_t x;
        ASSERT_SUCCESS(obj.find_field("x").get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::object obj;
        ASSERT_SUCCESS( element.get_object().get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj.find_field("x").get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element;
        uint64_t x;
        ASSERT_SUCCESS(obj.find_field("x").get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::value obj;
        ASSERT_SUCCESS( element.get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj.find_field("x").get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_find_field_unordered_child_error() {
    TEST_START();
    auto json = R"([ { "x": 1, "y": 2 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> obj;
      for (auto element : doc) {
        obj = element.get_object();
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj.find_field_unordered("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        for (auto field : obj) { ASSERT_SUCCESS(field); }
      }
      ASSERT_ERROR( obj.find_field_unordered("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> obj;
      for (auto element : doc) {
        obj = element;
        ASSERT_SUCCESS( obj.find_field_unordered("x") );
      }
      ASSERT_ERROR( obj.find_field_unordered("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value obj;
      for (auto element : doc) {
        ASSERT_SUCCESS( element.get(obj) );
        ASSERT_SUCCESS( obj.find_field_unordered("x") );
      }
      ASSERT_ERROR( obj.find_field_unordered("x"), OUT_OF_ORDER_ITERATION );
      return true;
    }));
    TEST_SUCCEED();
  }

  bool out_of_order_object_find_field_unordered_sibling_error() {
    TEST_START();
    auto json = R"([ { "x": 0, "y": 2 }, { "x": 1, "y": 4 } ])"_padded;
    SUBTEST("simdjson_result<object>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::object> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element.get_object();
        uint64_t x;
        ASSERT_SUCCESS(obj.find_field_unordered("x").get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field_unordered("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("object", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::object obj;
        ASSERT_SUCCESS( element.get_object().get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj.find_field_unordered("x").get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field_unordered("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("simdjson_result<value>", test_ondemand_doc(json, [&](auto doc) {
      simdjson_result<ondemand::value> last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        auto obj = element;
        uint64_t x;
        ASSERT_SUCCESS(obj.find_field_unordered("x").get(x));
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field_unordered("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));

    SUBTEST("value", test_ondemand_doc(json, [&](auto doc) {
      ondemand::value last_obj;
      uint64_t i = 0;
      for (auto element : doc) {
        ondemand::value obj;
        ASSERT_SUCCESS( element.get(obj) );
        uint64_t x;
        ASSERT_SUCCESS( obj.find_field_unordered("x").get(x) );
        ASSERT_EQUAL(x, i);
        if (i > 0) {
          ASSERT_ERROR(last_obj.find_field_unordered("x").get(x), OUT_OF_ORDER_ITERATION);
          break;
        }
        last_obj = obj;
        i++;
      }
      return true;
    }));
    TEST_SUCCEED();
  }

  bool reentrant_object_access_during_iteration_error() {
    TEST_START();
    auto json = R"({ "x": 1, "y": 2 })"_padded;
    SUBTEST("operator[] mid-loop", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc.get(obj) );
      for (auto field : obj) {
        ASSERT_SUCCESS(field);
        ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
        break;
      }
      return true;
    }));
    SUBTEST("find_field mid-loop", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc.get(obj) );
      for (auto field : obj) {
        ASSERT_SUCCESS(field);
        ASSERT_ERROR( obj.find_field("y"), OUT_OF_ORDER_ITERATION );
        break;
      }
      return true;
    }));
    SUBTEST("reset mid-loop", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc.get(obj) );
      for (auto field : obj) {
        ASSERT_SUCCESS(field);
        ASSERT_ERROR( obj.reset(), OUT_OF_ORDER_ITERATION );
        break;
      }
      return true;
    }));
    SUBTEST("revert_position mid-loop", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc.get(obj) );
      auto position = obj.get_current_position();
      for (auto field : obj) {
        ASSERT_SUCCESS(field);
        ASSERT_ERROR( obj.revert_position(position), OUT_OF_ORDER_ITERATION );
        break;
      }
      return true;
    }));
    TEST_SUCCEED();
  }

  // An iterator taken from a temporary object must not lock it: the temporary is
  // gone by the time the iterator is destroyed (ASan: stack-use-after-scope).
  bool iterator_from_temporary_object() {
    TEST_START();
    auto json = R"({ "a": { "x": 1, "y": 2 } })"_padded;
    SUBTEST("simdjson_result<object> temporary", test_ondemand_doc(json, [&](auto doc) {
      auto it = doc["a"].get_object().begin();
      ASSERT_SUCCESS( it );
      ondemand::field field;
      ASSERT_SUCCESS( (*it).get(field) );
      std::string_view key;
      ASSERT_SUCCESS( field.unescaped_key().get(key) );
      ASSERT_EQUAL( key, "x" );
      return true;
    }));
    SUBTEST("object temporary", test_ondemand_doc(json, [&](auto doc) {
      ondemand::object obj;
      ASSERT_SUCCESS( doc["a"].get(obj) );
      auto it = ondemand::object(obj).begin();
      ASSERT_SUCCESS( it );
      ondemand::field field;
      ASSERT_SUCCESS( (*it).get(field) );
      std::string_view key;
      ASSERT_SUCCESS( field.unescaped_key().get(key) );
      ASSERT_EQUAL( key, "x" );
      return true;
    }));
    SUBTEST("named simdjson_result<object> still locks", test_ondemand_doc(json, [&](auto doc) {
      auto obj = doc["a"].get_object();
      for (auto field : obj) {
        ASSERT_SUCCESS(field);
        ASSERT_ERROR( obj["x"], OUT_OF_ORDER_ITERATION );
        break;
      }
      return true;
    }));
    TEST_SUCCEED();
  }
#endif

  bool run() {
    return
           object_iterate_error() &&
           object_iterate_wrong_key_type_error() &&
           object_iterate_unclosed_error() &&
           object_lookup_error() &&
           object_lookup_unclosed_error() &&
           object_lookup_miss_error() &&
           object_lookup_miss_unclosed_error() &&
           object_lookup_miss_wrong_key_type_error() &&
           object_lookup_miss_next_error() &&
           object_not_starting_with_key_error() &&
           skip_value_followed_by_colon_error() &&
           skip_missing_value_error() &&
           lookup_after_missing_value_error() &&
           skip_after_missing_comma_error() &&
           skip_object_after_comma() &&
#ifdef SIMDJSON_DEVELOPMENT_CHECKS
           issue2084() &&
           out_of_order_object_iteration_error() &&
           out_of_order_top_level_object_iteration_error() &&
           out_of_order_object_index_child_error() &&
           out_of_order_object_index_sibling_error() &&
           out_of_order_object_find_field_child_error() &&
           out_of_order_object_find_field_sibling_error() &&
           out_of_order_object_find_field_unordered_child_error() &&
           out_of_order_object_find_field_unordered_sibling_error() &&
           reentrant_object_access_during_iteration_error() &&
           iterator_from_temporary_object() &&
           string_value_consumed_twice_error() &&
           deferred_string_read() &&
           deferred_string_read_stream() &&
#endif
           true;
  }
} // namespace object_error_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, object_error_tests::run);
}

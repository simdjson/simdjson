#include "simdjson.h"
#include "test_builder.h"
#include <memory>
#include <string>
#include <optional>
#include <vector>

using namespace simdjson;

#if SIMDJSON_STATIC_REFLECTION

struct RenamedFields {
  [[= simdjson::rename<"first_name">]] std::string firstName = "";
  [[= simdjson::rename<"last_name">]]  std::string lastName = "";
  int age = 0;
};

struct SkippedField {
  std::string name = "";
  [[= simdjson::skip]] int internalCache = 0;
};

struct MixedAnnotations {
  [[= simdjson::rename<"user_name">]] std::string userName = "";
  [[= simdjson::skip]] int sessionToken = 0;
  int age = 0;
};

struct AliasedFields {
  [[= simdjson::alias<"userName", "login">]] std::string user_name = "";
  int age = 0;
};

struct OneWaySkips {
  std::string name = "";
  [[= simdjson::skip_serializing]] std::string password = "";
  [[= simdjson::skip_deserializing]] int computed = 7;
};

inline constexpr auto is_zero = [](int v) { return v == 0; };

struct ConditionalSkips {
  [[= simdjson::skip_serializing_if<simdjson::is_none>]] std::optional<int> maybe{};
  [[= simdjson::skip_serializing_if<simdjson::is_empty>]] std::vector<int> values{};
  [[= simdjson::skip_serializing_if<simdjson::is_empty>]] std::string note = "";
  [[= simdjson::skip_serializing_if<is_zero>]] int count = 0;
  int always = 0;
};

struct FlattenPredicateInner {
  int a = 0;
  int b = 0;
};
inline int flatten_predicate_calls = 0;
inline bool flatten_predicate_result = false;
inline bool flatten_member_skip(const FlattenPredicateInner &) {
  ++flatten_predicate_calls;
  return flatten_predicate_result;
}
struct FlattenPredicateOuter {
  [[= simdjson::flatten, = simdjson::skip_serializing_if<flatten_member_skip>]] FlattenPredicateInner inner{};
  int tail = 0;
};

struct FlattenPredicateInnerA {
  int a1 = 0;
  int a2 = 0;
};
inline int flatten_predicate_calls_a = 0;
inline bool flatten_predicate_result_a = false;
inline bool flatten_member_skip_a(const FlattenPredicateInnerA &) {
  ++flatten_predicate_calls_a;
  return flatten_predicate_result_a;
}
struct FlattenPredicateInnerB {
  int b1 = 0;
};
inline int flatten_predicate_calls_b = 0;
inline bool flatten_predicate_result_b = false;
inline bool flatten_member_skip_b(const FlattenPredicateInnerB &) {
  ++flatten_predicate_calls_b;
  return flatten_predicate_result_b;
}
struct TwoFlattenGroups {
  [[= simdjson::flatten, = simdjson::skip_serializing_if<flatten_member_skip_a>]] FlattenPredicateInnerA first{};
  [[= simdjson::flatten, = simdjson::skip_serializing_if<flatten_member_skip_b>]] FlattenPredicateInnerB second{};
  int tail = 0;
};

struct NestedFlattenLeaf {
  int value = 0;
  [[= simdjson::skip_serializing_if<is_zero>]] int zero = 0;
};
inline int nested_flatten_inner_calls = 0;
inline bool nested_flatten_inner_result = false;
inline bool nested_flatten_inner_skip(const NestedFlattenLeaf &) {
  ++nested_flatten_inner_calls;
  return nested_flatten_inner_result;
}
struct NestedFlattenMid {
  [[= simdjson::flatten, = simdjson::skip_serializing_if<nested_flatten_inner_skip>]] NestedFlattenLeaf leaf{};
  int mid_value = 0;
};
inline int nested_flatten_outer_calls = 0;
inline bool nested_flatten_outer_result = false;
inline bool nested_flatten_outer_skip(const NestedFlattenMid &) {
  ++nested_flatten_outer_calls;
  return nested_flatten_outer_result;
}
struct NestedFlattenOuter {
  [[= simdjson::flatten, = simdjson::skip_serializing_if<nested_flatten_outer_skip>]] NestedFlattenMid mid{};
  int top_value = 0;
};

struct EmptyFlattenLeaf {};
inline int empty_flatten_calls = 0;
inline bool empty_flatten_skip(const EmptyFlattenLeaf &) {
  ++empty_flatten_calls;
  return false;
}
struct EmptyFlattenOuter {
  [[= simdjson::flatten, = simdjson::skip_serializing_if<empty_flatten_skip>]] EmptyFlattenLeaf inner{};
  int tail = 0;
};

struct FlattenWithOptionalInner {
  std::optional<int> maybe{};
  int required{};
};
struct FlattenWithOptionalOuter {
  [[= simdjson::flatten]] FlattenWithOptionalInner inner{};
};

struct Settings {
  std::string host = "";
  [[= simdjson::default_value]] int port = 8080;
  [[= simdjson::default_value]] std::vector<std::string> tags{"default"};
};

struct [[= simdjson::default_value]] AllDefaults {
  std::string host = "localhost";
  int port = 80;
  bool secure = false;
};

int make_timeout() noexcept { return 30; }

struct DefaultFrom {
  std::string name = "";
  [[= simdjson::default_from<make_timeout>]] int timeout = 0;
  [[= simdjson::default_from<[] { return std::string("guest"); }>]] std::string role{};
};

// Serializes a bool as "yes"/"no".
struct yes_no {
  static void serialize(simdjson::builder::string_builder &b, const bool &v) {
    b.append_raw(v ? "\"yes\"" : "\"no\"");
  }
  static simdjson::error_code deserialize(simdjson::ondemand::value &v, bool &out) noexcept {
    std::string_view s;
    SIMDJSON_TRY(v.get_string().get(s));
    if (s == "yes") { out = true; return simdjson::SUCCESS; }
    if (s == "no") { out = false; return simdjson::SUCCESS; }
    return simdjson::INCORRECT_TYPE;
  }
};

// Only customizes serialization: an int written as a string.
struct int_as_string {
  static void serialize(auto &b, const int &v) {
    std::string s = std::to_string(v);
    b.escape_and_append_with_quotes(s);
  }
};

struct WithAdapters {
  [[= simdjson::with<yes_no>]] bool enabled = false;
  [[= simdjson::with<int_as_string>]] int id = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::camel_case>]] CamelCase {
  std::string first_name = "";
  int user_id = 0;
  [[= simdjson::rename<"KEEP">]] int explicit_name = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::snake_case>]] SnakeCase {
  std::string firstName = "";
  int HTTPStatus = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::screaming_kebab_case>]] ScreamingKebab {
  int max_retry_count = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::pascal_case>]] PascalCase {
  int user_id = 0;
};

struct [[= simdjson::deny_unknown_fields]] Strict {
  std::string name = "";
  [[= simdjson::alias<"years">]] int age = 0;
  [[= simdjson::default_value]] int level = 1;
  [[= simdjson::skip]] int secret = 0;
};

struct [[= simdjson::transparent]] UserId {
  int64_t value = 0;
};

struct [[= simdjson::transparent]] Tags {
  std::vector<std::string> items{};
};

struct Account {
  UserId id{};
  Tags tags{};
  std::vector<UserId> friends{};
};

enum class [[= simdjson::rename_all<simdjson::case_style::screaming_snake_case>]] Status {
  not_started,
  inProgress,
  done [[= simdjson::rename<"finished">, = simdjson::alias<"complete", "DONE">]]
};

struct Task {
  Status status = Status::not_started;
};

struct Pagination {
  int limit = 0;
  int offset = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::camel_case>]] RequestMeta {
  std::string request_id = "";
  [[= simdjson::default_value]] int retry_count = 0;
};

struct Trace {
  [[= simdjson::flatten]] RequestMeta meta{};
  [[= simdjson::alias<"span">]] std::string span_id = "";
};

struct UserPage {
  int64_t id = 0;
  [[= simdjson::flatten]] Pagination page{};
  [[= simdjson::flatten]] Trace trace{};
};

struct CollidingFlattenInner {
  int inner = 0;
  int other = 0;
};
struct CollidingFlattenOuter {
  [[= simdjson::flatten]] CollidingFlattenInner inner{};
};

struct AliasSameAsPrimary {
  [[= simdjson::alias<"x">]] int x = 0;
};

struct [[= simdjson::deny_unknown_fields]] StrictPage {
  int id = 0;
  [[= simdjson::flatten]] Pagination page{};
};

// A key longer than 63 characters does not fit a key_selector, which forces the
// scan fallback in the default build.
struct LongKeys {
  [[= simdjson::rename<"a_very_long_key_name_that_exceeds_the_key_selector_limit_of_63_chars">]] int value = 0;
  [[= simdjson::alias<"alt">]] int other = 0;
  [[= simdjson::default_from<make_timeout>]] int timeout = 0;
};

// Keys written with escape sequences in JSON: they cannot be compared raw, so
// deserialization scans the object comparing unescaped keys, in both builds.
struct EscapedKeys {
  [[= simdjson::rename<"say \"hi\"">]] int quoted = 0;
  [[= simdjson::rename<"back\\slash">]] int backslash = 0;
  [[= simdjson::rename<"tab\there">]] int tab = 0;
};

// Serialized, but not deserialized: const and private members. With
// deny_unknown_fields, their keys must not be unknown.
struct [[= simdjson::deny_unknown_fields]] StrictVersioned {
  const int version = 2;
  std::string name = "";
  int hidden_value() const { return hidden; }
private:
  int hidden = 7;
};

// An adapter taking an ondemand::value, on a transparent structure.
struct count_elements {
  static simdjson::error_code deserialize(simdjson::ondemand::value &v, uint64_t &out) {
    simdjson::ondemand::array a;
    SIMDJSON_TRY(v.get_array().get(a));
    size_t count;
    SIMDJSON_TRY(a.count_elements().get(count));
    out = count;
    return simdjson::SUCCESS;
  }
};

struct [[= simdjson::transparent]] ElementCount {
  [[= simdjson::with<count_elements>]] uint64_t count = 0;
};

struct [[= simdjson::transparent]] YesNo {
  [[= simdjson::with<yes_no>]] bool value = false;
};

struct [[= simdjson::transparent]] TransparentNode {
  std::unique_ptr<TransparentNode> next{};
};

#if SIMDJSON_EXCEPTIONS
struct throwing_adapter {
  static void serialize(simdjson::builder::string_builder &, const int &) {
    throw std::runtime_error("adapter failure");
  }
};

struct WithThrowingAdapter {
  [[= simdjson::with<throwing_adapter>]] int value = 0;
};

bool explode_if_one(int v) {
  if (v == 1) { throw std::runtime_error("predicate failure"); }
  return false;
}

// The with<yes_no> member puts the type on the checked string_builder path:
// an exception from the skip_serializing_if predicate must reach the caller.
struct WithThrowingPredicate {
  [[= simdjson::with<yes_no>]] bool enabled = false;
  [[= simdjson::skip_serializing_if<explode_if_one>]] int value = 1;
};

struct BoundedThrowingPredicate {
  [[= simdjson::skip_serializing_if<explode_if_one>]] int value = 1;
};
#endif // SIMDJSON_EXCEPTIONS

#endif // SIMDJSON_STATIC_REFLECTION

#if SIMDJSON_STATIC_REFLECTION
template <typename T>
simdjson::error_code parse_as(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string padded(json);
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  return doc.get<T>().get(out);
}

// extract_into through a document into a fresh T, then through an object into
// `out`: when `out` is fresh too, both must agree.
template <simdjson::constevalutil::fixed_string... Names, typename T>
simdjson::error_code extract_as(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string padded(json);
  T from_document{};
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  simdjson::error_code document_error = doc.extract_into<Names...>(from_document);
  simdjson::ondemand::object obj;
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  SIMDJSON_TRY(doc.get_object().get(obj));
  simdjson::error_code object_error = obj.extract_into<Names...>(out);
  if (document_error != object_error) { return simdjson::UNEXPECTED_ERROR; }
  if (!object_error) {
    std::string a, b;
    SIMDJSON_TRY(simdjson::to_json(from_document).get(a));
    SIMDJSON_TRY(simdjson::to_json(out).get(b));
    if (a != b) { return simdjson::UNEXPECTED_ERROR; }
  }
  return object_error;
}
#endif // SIMDJSON_STATIC_REFLECTION

namespace annotation_tests {

bool rename_serialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RenamedFields r{"Alice", "Smith", 30};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(r).get(out));
  ASSERT_EQUAL(out, "{\"first_name\":\"Alice\",\"last_name\":\"Smith\",\"age\":30}");
#endif
  TEST_SUCCEED();
}

bool rename_deserialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string json = R"({"first_name":"Bob","last_name":"Jones","age":25})";
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(simdjson::pad(json)).get(doc));
  RenamedFields r;
  ASSERT_SUCCESS(doc.get<RenamedFields>().get(r));
  ASSERT_EQUAL(r.firstName, "Bob");
  ASSERT_EQUAL(r.lastName, "Jones");
  ASSERT_EQUAL(r.age, 25);
#endif
  TEST_SUCCEED();
}

bool rename_roundtrip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RenamedFields original{"Carol", "White", 40};
  std::string json;
  ASSERT_SUCCESS(simdjson::to_json(original).get(json));
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(simdjson::pad(json)).get(doc));
  RenamedFields result;
  ASSERT_SUCCESS(doc.get<RenamedFields>().get(result));
  ASSERT_EQUAL(result.firstName, original.firstName);
  ASSERT_EQUAL(result.lastName, original.lastName);
  ASSERT_EQUAL(result.age, original.age);
#endif
  TEST_SUCCEED();
}

bool skip_serialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  SkippedField s{"Alice", 999};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(s).get(out));
  ASSERT_EQUAL(out, "{\"name\":\"Alice\"}");
#endif
  TEST_SUCCEED();
}

bool skip_deserialize_ignores_field_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // The key "internalCache" is present in JSON but the field is annotated skip -
  // it should be ignored and the field should keep its default value.
  std::string json = R"({"name":"Carol","internalCache":999})";
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(simdjson::pad(json)).get(doc));
  SkippedField s;
  ASSERT_SUCCESS(doc.get<SkippedField>().get(s));
  ASSERT_EQUAL(s.name, "Carol");
  ASSERT_EQUAL(s.internalCache, 0);
#endif
  TEST_SUCCEED();
}

bool mixed_annotations_serialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  MixedAnnotations m{"dave", 12345, 28};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(m).get(out));
  // sessionToken must not appear; userName must appear as "user_name"
  ASSERT_EQUAL(out, "{\"user_name\":\"dave\",\"age\":28}");
#endif
  TEST_SUCCEED();
}

bool mixed_annotations_deserialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string json = R"({"user_name":"eve","age":35})";
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(simdjson::pad(json)).get(doc));
  MixedAnnotations m;
  ASSERT_SUCCESS(doc.get<MixedAnnotations>().get(m));
  ASSERT_EQUAL(m.userName, "eve");
  ASSERT_EQUAL(m.age, 35);
  ASSERT_EQUAL(m.sessionToken, 0);
#endif
  TEST_SUCCEED();
}

bool alias_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  AliasedFields a;
  ASSERT_SUCCESS(parse_as(R"({"user_name":"ann","age":1})", a));
  ASSERT_EQUAL(a.user_name, "ann");
  ASSERT_SUCCESS(parse_as(R"({"userName":"bob","age":2})", a));
  ASSERT_EQUAL(a.user_name, "bob");
  ASSERT_SUCCESS(parse_as(R"({"age":3,"login":"cat"})", a));
  ASSERT_EQUAL(a.user_name, "cat");
  ASSERT_EQUAL(a.age, 3);
  // When several names of a member are present, one of them is used.
  ASSERT_SUCCESS(parse_as(R"({"login":"first","user_name":"second","age":4})", a));
  ASSERT_TRUE(a.user_name == "first" || a.user_name == "second");
  // Missing (under every name) is still an error.
  ASSERT_ERROR(parse_as(R"({"age":5})", a), simdjson::NO_SUCH_FIELD);
  // Serialization uses the regular key.
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(AliasedFields{"dan", 6}).get(out));
  ASSERT_EQUAL(out, R"({"user_name":"dan","age":6})");
#endif
  TEST_SUCCEED();
}

bool one_way_skip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  OneWaySkips s{"eve", "hunter2", 42};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(s).get(out));
  ASSERT_EQUAL(out, R"({"name":"eve","computed":42})");
  OneWaySkips r;
  ASSERT_SUCCESS(parse_as(R"({"name":"fay","password":"pw","computed":99})", r));
  ASSERT_EQUAL(r.name, "fay");
  ASSERT_EQUAL(r.password, "pw");
  ASSERT_EQUAL(r.computed, 7); // not deserialized
  // A skip_deserializing member is not required.
  ASSERT_SUCCESS(parse_as(R"({"name":"gus","password":"pw"})", r));
#endif
  TEST_SUCCEED();
}

bool skip_serializing_if_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string out;
  ConditionalSkips empty;
  ASSERT_SUCCESS(simdjson::to_json(empty).get(out));
  ASSERT_EQUAL(out, R"({"always":0})");
  ConditionalSkips full;
  full.maybe = 1;
  full.values = {2, 3};
  full.note = "hi";
  full.count = 4;
  full.always = 5;
  ASSERT_SUCCESS(simdjson::to_json(full).get(out));
  ASSERT_EQUAL(out, R"({"maybe":1,"values":[2,3],"note":"hi","count":4,"always":5})");
  // The first serialized key may come after a skipped one: no stray comma.
  ConditionalSkips partial;
  partial.count = 9;
  ASSERT_SUCCESS(simdjson::to_json(partial).get(out));
  ASSERT_EQUAL(out, R"({"count":9,"always":0})");
  // extract_from applies the same predicates to the requested members.
  ASSERT_SUCCESS((simdjson::extract_from<"maybe", "values", "count", "always">(empty).get(out)));
  ASSERT_EQUAL(out, R"({"always":0})");
  ASSERT_SUCCESS((simdjson::extract_from<"maybe", "note", "count">(empty).get(out)));
  ASSERT_EQUAL(out, R"({})");
  ASSERT_SUCCESS((simdjson::extract_from<"maybe", "count", "always">(partial).get(out)));
  ASSERT_EQUAL(out, R"({"count":9,"always":0})");
  ASSERT_SUCCESS((simdjson::extract_from<"maybe", "values", "note">(full).get(out)));
  ASSERT_EQUAL(out, R"({"maybe":1,"values":[2,3],"note":"hi"})");
#endif
  TEST_SUCCEED();
}

bool default_value_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  Settings s;
  ASSERT_SUCCESS(parse_as(R"({"host":"example.com"})", s));
  ASSERT_EQUAL(s.host, "example.com");
  ASSERT_EQUAL(s.port, 8080);
  ASSERT_EQUAL(s.tags.size(), 1);
  ASSERT_EQUAL(s.tags[0], "default");
  ASSERT_SUCCESS(parse_as(R"({"port":1,"host":"h","tags":[]})", s));
  ASSERT_EQUAL(s.port, 1);
  ASSERT_EQUAL(s.tags.size(), 0);
  // Members without default_value remain required.
  ASSERT_ERROR(parse_as(R"({"port":1})", s), simdjson::NO_SUCH_FIELD);
  // A present but invalid value is still an error.
  ASSERT_ERROR(parse_as(R"({"host":"h","port":"x"})", s), simdjson::INCORRECT_TYPE);
#endif
  TEST_SUCCEED();
}

bool struct_default_value_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  AllDefaults d;
  ASSERT_SUCCESS(parse_as(R"({})", d));
  ASSERT_EQUAL(d.host, "localhost");
  ASSERT_EQUAL(d.port, 80);
  ASSERT_EQUAL(d.secure, false);
  ASSERT_SUCCESS(parse_as(R"({"secure":true})", d));
  ASSERT_EQUAL(d.host, "localhost");
  ASSERT_EQUAL(d.secure, true);
#endif
  TEST_SUCCEED();
}

bool default_from_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  DefaultFrom d;
  ASSERT_SUCCESS(parse_as(R"({"name":"x"})", d));
  ASSERT_EQUAL(d.timeout, 30);
  ASSERT_EQUAL(d.role, "guest");
  ASSERT_SUCCESS(parse_as(R"({"name":"x","timeout":5,"role":"admin"})", d));
  ASSERT_EQUAL(d.timeout, 5);
  ASSERT_EQUAL(d.role, "admin");
#endif
  TEST_SUCCEED();
}

bool with_adapter_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(WithAdapters{true, 12}).get(out));
  ASSERT_EQUAL(out, R"({"enabled":"yes","id":"12"})");
  ASSERT_SUCCESS((simdjson::extract_from<"id", "enabled">(WithAdapters{true, 12}).get(out)));
  ASSERT_EQUAL(out, R"({"enabled":"yes","id":"12"})");
  WithAdapters w;
  // int_as_string has no deserialize: the default (a JSON number) applies.
  ASSERT_SUCCESS(parse_as(R"({"enabled":"no","id":3})", w));
  ASSERT_EQUAL(w.enabled, false);
  ASSERT_EQUAL(w.id, 3);
  ASSERT_SUCCESS(parse_as(R"({"enabled":"yes","id":4})", w));
  ASSERT_EQUAL(w.enabled, true);
  ASSERT_ERROR(parse_as(R"({"enabled":true,"id":4})", w), simdjson::INCORRECT_TYPE);
  ASSERT_ERROR(parse_as(R"({"enabled":"maybe","id":4})", w), simdjson::INCORRECT_TYPE);
#endif
  TEST_SUCCEED();
}

bool rename_all_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(CamelCase{"Ann", 7, 8}).get(out));
  ASSERT_EQUAL(out, R"({"firstName":"Ann","userId":7,"KEEP":8})");
  CamelCase c;
  ASSERT_SUCCESS(parse_as(out, c));
  ASSERT_EQUAL(c.first_name, "Ann");
  ASSERT_EQUAL(c.user_id, 7);
  ASSERT_EQUAL(c.explicit_name, 8);
  ASSERT_ERROR(parse_as(R"({"first_name":"Ann","userId":7,"KEEP":8})", c), simdjson::NO_SUCH_FIELD);

  ASSERT_SUCCESS(simdjson::to_json(SnakeCase{"Bo", 404}).get(out));
  ASSERT_EQUAL(out, R"({"first_name":"Bo","http_status":404})");
  SnakeCase sc;
  ASSERT_SUCCESS(parse_as(out, sc));
  ASSERT_EQUAL(sc.HTTPStatus, 404);

  ASSERT_SUCCESS(simdjson::to_json(ScreamingKebab{3}).get(out));
  ASSERT_EQUAL(out, R"({"MAX-RETRY-COUNT":3})");
  ASSERT_SUCCESS(simdjson::to_json(PascalCase{4}).get(out));
  ASSERT_EQUAL(out, R"({"UserId":4})");
#endif
  TEST_SUCCEED();
}

bool deny_unknown_fields_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  Strict s;
  ASSERT_SUCCESS(parse_as(R"({"name":"a","age":1})", s));
  ASSERT_EQUAL(s.name, "a");
  ASSERT_EQUAL(s.age, 1);
  ASSERT_EQUAL(s.level, 1);
  ASSERT_SUCCESS(parse_as(R"({"years":2,"level":3,"name":"b"})", s));
  ASSERT_EQUAL(s.age, 2);
  ASSERT_EQUAL(s.level, 3);
  ASSERT_ERROR(parse_as(R"({"name":"a","age":1,"extra":true})", s), simdjson::UNKNOWN_FIELD);
  // The key of a skipped member is unknown.
  ASSERT_ERROR(parse_as(R"({"name":"a","age":1,"secret":1})", s), simdjson::UNKNOWN_FIELD);
  ASSERT_ERROR(parse_as(R"({"name":"a"})", s), simdjson::NO_SUCH_FIELD);
  ASSERT_ERROR(parse_as(R"({"name":"a","age":"x"})", s), simdjson::INCORRECT_TYPE);
  ASSERT_ERROR(parse_as(R"([1])", s), simdjson::INCORRECT_TYPE);
  // Escaped keys are compared after unescaping.
  ASSERT_SUCCESS(parse_as(R"({"n\u0061me":"c","age":4})", s));
  ASSERT_EQUAL(s.name, "c");
  std::string message = simdjson::error_message(simdjson::UNKNOWN_FIELD);
  ASSERT_TRUE(message.find("UNKNOWN_FIELD") != std::string::npos);
#endif
  TEST_SUCCEED();
}

bool transparent_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  Account a;
  a.id.value = 42;
  a.tags.items = {"x", "y"};
  a.friends = {UserId{1}, UserId{2}};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(a).get(out));
  ASSERT_EQUAL(out, R"({"id":42,"tags":["x","y"],"friends":[1,2]})");
  Account b;
  ASSERT_SUCCESS(parse_as(out, b));
  ASSERT_EQUAL(b.id.value, 42);
  ASSERT_EQUAL(b.tags.items.size(), 2);
  ASSERT_EQUAL(b.friends.size(), 2);
  ASSERT_EQUAL(b.friends[1].value, 2);
  UserId top;
  ASSERT_SUCCESS(parse_as("17", top));
  ASSERT_EQUAL(top.value, 17);
  ASSERT_SUCCESS(simdjson::to_json(top).get(out));
  ASSERT_EQUAL(out, "17");
#endif
  TEST_SUCCEED();
}

bool enum_annotations_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(Task{Status::not_started}).get(out));
  ASSERT_EQUAL(out, R"({"status":"NOT_STARTED"})");
  ASSERT_SUCCESS(simdjson::to_json(Task{Status::inProgress}).get(out));
  ASSERT_EQUAL(out, R"({"status":"IN_PROGRESS"})");
  ASSERT_SUCCESS(simdjson::to_json(Task{Status::done}).get(out));
  ASSERT_EQUAL(out, R"({"status":"finished"})");
  Task t;
  ASSERT_SUCCESS(parse_as(R"({"status":"IN_PROGRESS"})", t));
  ASSERT_TRUE(t.status == Status::inProgress);
  ASSERT_SUCCESS(parse_as(R"({"status":"finished"})", t));
  ASSERT_TRUE(t.status == Status::done);
  ASSERT_SUCCESS(parse_as(R"({"status":"complete"})", t));
  ASSERT_TRUE(t.status == Status::done);
  ASSERT_SUCCESS(parse_as(R"({"status":"DONE"})", t));
  ASSERT_TRUE(t.status == Status::done);
  ASSERT_ERROR(parse_as(R"({"status":"inProgress"})", t), simdjson::INCORRECT_TYPE);
#endif
  TEST_SUCCEED();
}

bool long_keys_fallback_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  LongKeys k;
  ASSERT_SUCCESS(parse_as(R"({"alt":2,"a_very_long_key_name_that_exceeds_the_key_selector_limit_of_63_chars":1})", k));
  ASSERT_EQUAL(k.value, 1);
  ASSERT_EQUAL(k.other, 2);
  ASSERT_EQUAL(k.timeout, 30);
  ASSERT_SUCCESS(parse_as(R"({"other":3,"a_very_long_key_name_that_exceeds_the_key_selector_limit_of_63_chars":1,"timeout":4})", k));
  ASSERT_EQUAL(k.other, 3);
  ASSERT_EQUAL(k.timeout, 4);
  ASSERT_ERROR(parse_as(R"({"other":3})", k), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

#if SIMDJSON_STATIC_REFLECTION
UserPage make_user_page() {
  UserPage p{};
  p.id = 1;
  p.page = {10, 20};
  p.trace.meta.request_id = "r1";
  p.trace.meta.retry_count = 2;
  p.trace.span_id = "s1";
  return p;
}
#endif

bool flatten_serialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(make_user_page()).get(out));
  ASSERT_EQUAL(out, R"({"id":1,"limit":10,"offset":20,"requestId":"r1","retryCount":2,"span_id":"s1"})");
#endif
  TEST_SUCCEED();
}

bool flatten_roundtrip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // The output of flatten_serialize_test.
  UserPage q{};
  ASSERT_SUCCESS(parse_as(R"({"id":1,"limit":10,"offset":20,"requestId":"r1","retryCount":2,"span_id":"s1"})", q));
  ASSERT_EQUAL(q.id, 1);
  ASSERT_EQUAL(q.page.limit, 10);
  ASSERT_EQUAL(q.page.offset, 20);
  ASSERT_EQUAL(q.trace.meta.request_id, "r1");
  ASSERT_EQUAL(q.trace.meta.retry_count, 2);
  ASSERT_EQUAL(q.trace.span_id, "s1");
#endif
  TEST_SUCCEED();
}

bool flatten_deserialize_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  UserPage q{};
  // Any order; the default_value of a flattened member applies; aliases apply.
  ASSERT_SUCCESS(parse_as(R"({"span":"s2","offset":5,"requestId":"r2","id":3,"limit":4})", q));
  ASSERT_EQUAL(q.id, 3);
  ASSERT_EQUAL(q.page.limit, 4);
  ASSERT_EQUAL(q.page.offset, 5);
  ASSERT_EQUAL(q.trace.meta.retry_count, 0);
  ASSERT_EQUAL(q.trace.span_id, "s2");
  // A missing required member of a flattened structure is an error.
  ASSERT_ERROR(parse_as(R"({"id":3,"offset":5,"requestId":"r","span_id":"s"})", q), simdjson::NO_SUCH_FIELD);
  // The flattened structure is not expected as a nested object.
  ASSERT_ERROR(parse_as(R"({"id":3,"page":{"limit":1,"offset":2},"requestId":"r","span_id":"s"})", q), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool flatten_deny_unknown_fields_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  StrictPage sp;
  ASSERT_SUCCESS(parse_as(R"({"offset":2,"id":1,"limit":3})", sp));
  ASSERT_EQUAL(sp.page.limit, 3);
  ASSERT_ERROR(parse_as(R"({"offset":2,"id":1,"limit":3,"page":{}})", sp), simdjson::UNKNOWN_FIELD);
#endif
  TEST_SUCCEED();
}

bool extract_annotations_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // with<Adapter> applies to the requested members.
  WithAdapters w;
  ASSERT_SUCCESS((extract_as<"enabled", "id">(R"({"enabled":"yes","id":4})", w)));
  ASSERT_EQUAL(w.enabled, true);
  ASSERT_EQUAL(w.id, 4);
  ASSERT_ERROR((extract_as<"enabled">(R"({"enabled":true})", w)), simdjson::INCORRECT_TYPE);
  // A member with a default may be absent; a present key replaces the default.
  Settings s;
  ASSERT_SUCCESS((extract_as<"host", "port", "tags">(R"({"host":"h"})", s)));
  ASSERT_EQUAL(s.port, 8080);
  ASSERT_EQUAL(s.tags.size(), 1);
  ASSERT_SUCCESS((extract_as<"host", "tags">(R"({"host":"h","tags":["a","b"]})", s)));
  ASSERT_EQUAL(s.tags.size(), 2);
  ASSERT_EQUAL(s.tags[0], "a");
  ASSERT_ERROR((extract_as<"host", "port">(R"({"port":1})", s)), simdjson::NO_SUCH_FIELD);
  DefaultFrom d;
  ASSERT_SUCCESS((extract_as<"name", "timeout">(R"({"name":"x"})", d)));
  ASSERT_EQUAL(d.timeout, 30);
  ASSERT_EQUAL(d.role, ""); // not requested
#endif
  TEST_SUCCEED();
}

struct AliasedDefault {
  [[= simdjson::default_value]] [[= simdjson::alias<"p">]] int port = 8080;
  [[= simdjson::alias<"h">]] std::string host{};
  [[= simdjson::alias<"n">]] std::optional<int> note{};
};

bool extract_alias_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // A requested member is looked up under all of its keys, as get() does.
  AliasedDefault a;
  ASSERT_SUCCESS((extract_as<"port", "host", "note">(R"({"p":1,"h":"x","n":2})", a)));
  ASSERT_EQUAL(a.port, 1);
  ASSERT_EQUAL(a.host, "x");
  ASSERT_EQUAL(*a.note, 2);
  // Requested by an alias, present under the JSON key.
  AliasedDefault b;
  ASSERT_SUCCESS((extract_as<"p", "h">(R"({"port":3,"host":"y"})", b)));
  ASSERT_EQUAL(b.port, 3);
  ASSERT_EQUAL(b.host, "y");
  // Two names of the same member.
  AliasedDefault c;
  ASSERT_SUCCESS((extract_as<"port", "p", "host", "h">(R"({"p":4,"h":"z"})", c)));
  ASSERT_EQUAL(c.port, 4);
  ASSERT_EQUAL(c.host, "z");
  // No key is present.
  AliasedDefault d;
  ASSERT_SUCCESS((extract_as<"port">(R"({})", d)));
  ASSERT_EQUAL(d.port, 8080);
  ASSERT_ERROR((extract_as<"host">(R"({"p":1})", d)), simdjson::NO_SUCH_FIELD);
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string empty(std::string_view("{}"));
  ASSERT_SUCCESS(parser.iterate(empty).get(doc));
  d.note = 5;
  ASSERT_SUCCESS(doc.extract_into<"note">(d));
  ASSERT_FALSE(d.note.has_value());
#endif
  TEST_SUCCEED();
}

bool extract_flatten_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // Requesting a flattened member requests all of its members, read from the
  // enclosing object as get() reads them.
  const std::string page_json = R"({"id":1,"limit":10,"offset":20,"requestId":"r1","span":"s1"})";
  UserPage q{};
  ASSERT_SUCCESS((extract_as<"id", "page">(page_json, q)));
  ASSERT_EQUAL(q.id, 1);
  ASSERT_EQUAL(q.page.limit, 10);
  ASSERT_EQUAL(q.page.offset, 20);
  ASSERT_EQUAL(q.trace.span_id, ""); // not requested
  UserPage t{};
  ASSERT_SUCCESS((extract_as<"trace">(page_json, t)));
  ASSERT_EQUAL(t.trace.meta.request_id, "r1");
  ASSERT_EQUAL(t.trace.meta.retry_count, 0);
  ASSERT_EQUAL(t.trace.span_id, "s1");
  ASSERT_EQUAL(t.page.limit, 0); // not requested
  ASSERT_ERROR((extract_as<"page">(R"({"limit":10})", t)), simdjson::NO_SUCH_FIELD);
  FlattenWithOptionalOuter optional{};
  optional.inner.maybe = 5;
  ASSERT_SUCCESS((extract_as<"inner">(R"({"required":3})", optional)));
  ASSERT_EQUAL(optional.inner.required, 3);
  ASSERT_FALSE(optional.inner.maybe.has_value());
#endif
  TEST_SUCCEED();
}

bool extract_flatten_member_key_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // A member of a flattened member can also be requested by its own key.
  UserPage o{};
  ASSERT_SUCCESS((extract_as<"offset", "requestId">(R"({"id":1,"limit":10,"offset":20,"requestId":"r1","span":"s1"})", o)));
  ASSERT_EQUAL(o.page.offset, 20);
  ASSERT_EQUAL(o.page.limit, 0);
  ASSERT_EQUAL(o.trace.meta.request_id, "r1");
  // extract_from writes a requested flattened member inline, as to_json does.
  std::string out;
  ASSERT_SUCCESS((simdjson::extract_from<"id", "page">(make_user_page()).get(out)));
  ASSERT_EQUAL(out, R"({"id":1,"limit":10,"offset":20})");
  ASSERT_SUCCESS((simdjson::extract_from<"trace">(make_user_page()).get(out)));
  ASSERT_EQUAL(out, R"({"requestId":"r1","retryCount":2,"span_id":"s1"})");
  ASSERT_SUCCESS((simdjson::extract_from<"offset", "span_id">(make_user_page()).get(out)));
  ASSERT_EQUAL(out, R"({"offset":20,"span_id":"s1"})");
#endif
  TEST_SUCCEED();
}

bool default_replaces_container_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  Settings s;
  ASSERT_SUCCESS(parse_as(R"({"host":"h","tags":["a","b"]})", s));
  ASSERT_EQUAL(s.tags.size(), 2);
  ASSERT_EQUAL(s.tags[0], "a");
#endif
  TEST_SUCCEED();
}

bool escaped_keys_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  EscapedKeys e;
  e.quoted = 1;
  e.backslash = 2;
  e.tab = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(e).get(out));
  ASSERT_EQUAL(out, R"({"say \"hi\"":1,"back\\slash":2,"tab\there":3})");
  EscapedKeys f;
  ASSERT_SUCCESS(parse_as(out, f));
  ASSERT_EQUAL(f.quoted, 1);
  ASSERT_EQUAL(f.backslash, 2);
  ASSERT_EQUAL(f.tab, 3);
  // The first occurrence of a key wins.
  ASSERT_SUCCESS(parse_as(R"({"say \"hi\"":4,"back\\slash":5,"tab\u0009here":6,"say \"hi\"":7})", f));
  ASSERT_EQUAL(f.quoted, 4);
  ASSERT_EQUAL(f.tab, 6);
  ASSERT_ERROR(parse_as(R"({"say \"hi\"":4,"back\\slash":5})", f), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool deny_unknown_fields_roundtrip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  StrictVersioned v;
  v.name = "n";
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(v).get(out));
  ASSERT_EQUAL(out, R"({"version":2,"name":"n","hidden":7})");
  simdjson::ondemand::parser parser;
  simdjson::padded_string padded(out);
  simdjson::ondemand::document doc;
  ASSERT_SUCCESS(parser.iterate(padded).get(doc));
  StrictVersioned w;
  ASSERT_SUCCESS(doc.get(w));
  ASSERT_EQUAL(w.name, "n");
  simdjson::padded_string unknown(std::string(R"({"version":2,"name":"n","extra":1})"));
  ASSERT_SUCCESS(parser.iterate(unknown).get(doc));
  ASSERT_ERROR(doc.get(w), simdjson::UNKNOWN_FIELD);
#endif
  TEST_SUCCEED();
}

bool transparent_adapter_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // Read directly from a document: the adapter must still be called.
  ElementCount c;
  ASSERT_SUCCESS(parse_as("[1,2,3]", c));
  ASSERT_EQUAL(c.count, 3);
  // A scalar document cannot be passed as an ondemand::value.
  YesNo y;
  ASSERT_ERROR(parse_as(R"("yes")", y), simdjson::SCALAR_DOCUMENT_AS_VALUE);
  // As an array element, it is a value.
  std::vector<YesNo> flags;
  ASSERT_SUCCESS(parse_as(R"(["yes","no"])", flags));
  ASSERT_EQUAL(flags.size(), 2);
  ASSERT_TRUE(flags[0].value);
  ASSERT_FALSE(flags[1].value);
#endif
  TEST_SUCCEED();
}

bool throwing_adapter_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION && SIMDJSON_EXCEPTIONS
  WithThrowingAdapter t;
  bool caught = false;
  try {
    std::string out;
    simdjson::error_code error = simdjson::to_json(t).get(out);
    (void)error;
  } catch (const std::runtime_error &) {
    caught = true;
  }
  ASSERT_TRUE(caught);
#endif
  TEST_SUCCEED();
}

bool throwing_skip_serializing_if_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION && SIMDJSON_EXCEPTIONS
  static_assert(!simdjson::builder::bound_detail::is_bounded_v<WithThrowingPredicate>,
                "the checked string_builder path must be used");
  static_assert(simdjson::builder::bound_detail::is_bounded_v<BoundedThrowingPredicate>,
                "the bounded path must be used");
  auto catches_runtime_error = [](const auto &value) {
    bool caught = false;
    try {
      std::string out;
      simdjson::error_code error = simdjson::to_json(value).get(out);
      (void)error;
    } catch (const std::runtime_error &) {
      caught = true;
    }
    return caught;
  };
  WithThrowingPredicate checked;
  ASSERT_TRUE(catches_runtime_error(checked));
  BoundedThrowingPredicate bounded;
  ASSERT_TRUE(catches_runtime_error(bounded));
#endif
  TEST_SUCCEED();
}

bool transparent_recursive_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  TransparentNode node{};
  node.next = std::make_unique<TransparentNode>();
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(node).get(out));
  ASSERT_EQUAL(out, "null");
  TransparentNode parsed{};
  ASSERT_SUCCESS(parse_as("null", parsed));
  ASSERT_TRUE(parsed.next == nullptr);
#endif
  TEST_SUCCEED();
}

bool flatten_member_name_collision_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  CollidingFlattenOuter original;
  original.inner.inner = 1;
  original.inner.other = 2;
  std::string out;
  ASSERT_SUCCESS((simdjson::extract_from<"inner">(original).get(out)));
  ASSERT_EQUAL(out, R"({"inner":1,"other":2})");
  CollidingFlattenOuter parsed{};
  ASSERT_SUCCESS((extract_as<"inner">(R"({"inner":1,"other":2})", parsed)));
  ASSERT_EQUAL(parsed.inner.inner, 1);
  ASSERT_EQUAL(parsed.inner.other, 2);

  AliasSameAsPrimary alias_same{};
  alias_same.x = 3;
  ASSERT_SUCCESS((simdjson::extract_from<"x">(alias_same).get(out)));
  ASSERT_EQUAL(out, R"({"x":3})");
  AliasSameAsPrimary alias_parsed{};
  ASSERT_SUCCESS((extract_as<"x">(R"({"x":3})", alias_parsed)));
  ASSERT_EQUAL(alias_parsed.x, 3);
#endif
  TEST_SUCCEED();
}

bool flatten_predicate_group_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  FlattenPredicateOuter outer;
  outer.inner.a = 1;
  outer.inner.b = 2;
  outer.tail = 3;
  flatten_predicate_result = false;
  flatten_predicate_calls = 0;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(outer).get(out));
  ASSERT_EQUAL(flatten_predicate_calls, 1);
  ASSERT_EQUAL(out, R"({"a":1,"b":2,"tail":3})");
  flatten_predicate_result = true;
  flatten_predicate_calls = 0;
  ASSERT_SUCCESS(simdjson::to_json(outer).get(out));
  ASSERT_EQUAL(flatten_predicate_calls, 1);
  ASSERT_EQUAL(out, R"({"tail":3})");
  flatten_predicate_result = false;
  flatten_predicate_calls = 0;
  ASSERT_SUCCESS((simdjson::extract_from<"inner">(outer).get(out)));
  ASSERT_EQUAL(flatten_predicate_calls, 1);
  ASSERT_EQUAL(out, R"({"a":1,"b":2})");
  flatten_predicate_result = true;
  flatten_predicate_calls = 0;
  ASSERT_SUCCESS((simdjson::extract_from<"inner">(outer).get(out)));
  ASSERT_EQUAL(flatten_predicate_calls, 1);
  ASSERT_EQUAL(out, R"({})");

  TwoFlattenGroups groups;
  groups.first.a1 = 11;
  groups.first.a2 = 12;
  groups.second.b1 = 21;
  groups.tail = 31;
  flatten_predicate_result_a = false;
  flatten_predicate_result_b = false;
  flatten_predicate_calls_a = 0;
  flatten_predicate_calls_b = 0;
  ASSERT_SUCCESS(simdjson::to_json(groups).get(out));
  ASSERT_EQUAL(out, R"({"a1":11,"a2":12,"b1":21,"tail":31})");
  ASSERT_EQUAL(flatten_predicate_calls_a, 1);
  ASSERT_EQUAL(flatten_predicate_calls_b, 1);
  flatten_predicate_result_a = true;
  flatten_predicate_calls_a = 0;
  flatten_predicate_calls_b = 0;
  ASSERT_SUCCESS(simdjson::to_json(groups).get(out));
  ASSERT_EQUAL(out, R"({"b1":21,"tail":31})");
  ASSERT_EQUAL(flatten_predicate_calls_a, 1);
  ASSERT_EQUAL(flatten_predicate_calls_b, 1);
  flatten_predicate_result_a = false;
  flatten_predicate_result_b = true;
  flatten_predicate_calls_a = 0;
  flatten_predicate_calls_b = 0;
  ASSERT_SUCCESS(simdjson::to_json(groups).get(out));
  ASSERT_EQUAL(out, R"({"a1":11,"a2":12,"tail":31})");
  ASSERT_EQUAL(flatten_predicate_calls_a, 1);
  ASSERT_EQUAL(flatten_predicate_calls_b, 1);
  flatten_predicate_result_b = false;
  flatten_predicate_calls_a = 0;
  flatten_predicate_calls_b = 0;
  ASSERT_SUCCESS((simdjson::extract_from<"tail">(groups).get(out)));
  ASSERT_EQUAL(out, R"({"tail":31})");
  ASSERT_EQUAL(flatten_predicate_calls_a, 1);
  ASSERT_EQUAL(flatten_predicate_calls_b, 1);

  NestedFlattenOuter nested;
  nested.mid.leaf.value = 5;
  nested.mid.leaf.zero = 0;
  nested.mid.mid_value = 6;
  nested.top_value = 7;
  nested_flatten_outer_result = false;
  nested_flatten_inner_result = false;
  nested_flatten_outer_calls = 0;
  nested_flatten_inner_calls = 0;
  ASSERT_SUCCESS(simdjson::to_json(nested).get(out));
  ASSERT_EQUAL(out, R"({"value":5,"mid_value":6,"top_value":7})");
  ASSERT_EQUAL(nested_flatten_outer_calls, 1);
  ASSERT_EQUAL(nested_flatten_inner_calls, 1);
  nested_flatten_inner_result = true;
  nested_flatten_outer_calls = 0;
  nested_flatten_inner_calls = 0;
  ASSERT_SUCCESS(simdjson::to_json(nested).get(out));
  ASSERT_EQUAL(out, R"({"mid_value":6,"top_value":7})");
  ASSERT_EQUAL(nested_flatten_outer_calls, 1);
  ASSERT_EQUAL(nested_flatten_inner_calls, 1);
  nested_flatten_inner_result = false;
  nested_flatten_outer_result = true;
  nested_flatten_outer_calls = 0;
  nested_flatten_inner_calls = 0;
  ASSERT_SUCCESS(simdjson::to_json(nested).get(out));
  ASSERT_EQUAL(out, R"({"top_value":7})");
  ASSERT_EQUAL(nested_flatten_outer_calls, 1);
  ASSERT_EQUAL(nested_flatten_inner_calls, 0);

  EmptyFlattenOuter empty;
  empty.tail = 9;
  empty_flatten_calls = 0;
  ASSERT_SUCCESS(simdjson::to_json(empty).get(out));
  ASSERT_EQUAL(out, R"({"tail":9})");
  ASSERT_EQUAL(empty_flatten_calls, 1);
  empty_flatten_calls = 0;
  ASSERT_SUCCESS((simdjson::extract_from<"tail">(empty).get(out)));
  ASSERT_EQUAL(out, R"({"tail":9})");
  ASSERT_EQUAL(empty_flatten_calls, 1);
  empty_flatten_calls = 0;
  ASSERT_SUCCESS((simdjson::extract_from<"inner">(empty).get(out)));
  ASSERT_EQUAL(out, R"({})");
  ASSERT_EQUAL(empty_flatten_calls, 1);
#endif
  TEST_SUCCEED();
}

bool run_all() {
  return rename_serialize_test()
      && rename_deserialize_test()
      && rename_roundtrip_test()
      && skip_serialize_test()
      && skip_deserialize_ignores_field_test()
      && mixed_annotations_serialize_test()
      && mixed_annotations_deserialize_test()
      && alias_test()
      && one_way_skip_test()
      && skip_serializing_if_test()
      && default_value_test()
      && struct_default_value_test()
      && default_from_test()
      && with_adapter_test()
      && rename_all_test()
      && deny_unknown_fields_test()
      && transparent_test()
      && enum_annotations_test()
      && long_keys_fallback_test()
      && flatten_serialize_test()
      && flatten_roundtrip_test()
      && flatten_deserialize_test()
      && flatten_deny_unknown_fields_test()
      && extract_annotations_test()
      && extract_alias_test()
      && extract_flatten_test()
      && extract_flatten_member_key_test()
      && default_replaces_container_test()
      && escaped_keys_test()
      && deny_unknown_fields_roundtrip_test()
      && transparent_adapter_test()
      && throwing_adapter_test()
      && throwing_skip_serializing_if_test()
      && transparent_recursive_test()
      && flatten_member_name_collision_test()
      && flatten_predicate_group_test();
}

} // namespace annotation_tests

int main() {
  return annotation_tests::run_all() ? EXIT_SUCCESS : EXIT_FAILURE;
}

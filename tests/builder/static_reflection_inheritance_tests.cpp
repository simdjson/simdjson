#include "simdjson.h"
#include "test_builder.h"
#include <memory>
#include <optional>
#include <string>

using namespace simdjson;

#if SIMDJSON_STATIC_REFLECTION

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

int make_timeout() noexcept { return 30; }

struct SingleBase {
  int id = 0;
  std::string name{};
};
struct SingleDerived : SingleBase {
  bool active = false;
};

struct LevelOne {
  int a = 0;
};
struct LevelTwo : LevelOne {
  int b = 0;
};
struct LevelThree : LevelTwo {
  int c = 0;
};

struct LeftBase {
  int left = 0;
};
struct RightBase {
  std::string right{};
};
struct TwoBases : LeftBase, RightBase {
  int own = 0;
};

struct RenamedBase {
  [[= simdjson::rename<"base_id">]] int id = 0;
  [[= simdjson::alias<"label">]] std::string name{};
  [[= simdjson::skip]] int cache = 0;
};
struct RenamedDerived : RenamedBase {
  [[= simdjson::rename<"derived_id">]] int other = 0;
};

struct [[= simdjson::rename_all<simdjson::case_style::camel_case>]] CamelBase {
  std::string first_name{};
  int user_id = 0;
};
struct CamelDerived : CamelBase {
  int extra_field = 0;
};

struct FlatPart {
  int limit = 0;
  int offset = 0;
};
struct FlattenBase {
  int id = 0;
  [[= simdjson::flatten]] FlatPart page{};
};
struct FlattenDerived : FlattenBase {
  std::string name{};
};

struct AdapterBase {
  [[= simdjson::with<yes_no>]] bool enabled = false;
  int count = 0;
};
struct AdapterDerived : AdapterBase {
  int extra = 0;
};

struct DefaultsBase {
  [[= simdjson::default_value]] int port = 8080;
  [[= simdjson::default_from<make_timeout>]] int timeout = 0;
  std::optional<std::string> note{};
  std::string host{};
};
struct DefaultsDerived : DefaultsBase {
  int level = 0;
};

struct StrictBase {
  int base_id = 0;
  const int version = 2;
  int hidden_value() const { return hidden; }
private:
  int hidden = 7;
};
struct [[= simdjson::deny_unknown_fields]] StrictDerived : StrictBase {
  int extra = 0;
};

struct PrivateBase {
  int base_value = 7;
};
struct PrivateDerived : private PrivateBase {
  int own = 0;
  int value() const { return base_value; }
  void set_value(int v) { base_value = v; }
};

struct PrivateCollisionBase {
private:
  int x = 1;
};
struct PrivateCollisionDerived : PrivateCollisionBase {
  int x = 2;
};

struct RecursiveHolder;
struct RecursiveBase {
  std::unique_ptr<RecursiveHolder> child;
};
struct RecursiveHolder : RecursiveBase {
  int leaf = 0;
};

static_assert(!simdjson::builder::bound_detail::is_bounded_v<AdapterDerived>,
              "a with<Adapter> serializer in a base has an unknown output size");
static_assert(simdjson::builder::annotation_detail::is_recursive_v<RecursiveHolder>,
              "a member pointing to the derived type through a base is recursive");

template <typename T>
simdjson::error_code parse_as(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string padded(json);
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  return doc.get<T>().get(out);
}

template <typename T>
simdjson::error_code parse_into(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string padded(json);
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  return doc.get(out);
}

template <simdjson::constevalutil::fixed_string... Names, typename T>
simdjson::error_code extract_into_as(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::padded_string padded(json);
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  return doc.extract_into<Names...>(out);
}

template <simdjson::constevalutil::fixed_string... Names, typename T>
simdjson::error_code extract_into_object_as(const std::string &json, T &out) {
  simdjson::ondemand::parser parser;
  simdjson::ondemand::document doc;
  simdjson::ondemand::object obj;
  simdjson::padded_string padded(json);
  SIMDJSON_TRY(parser.iterate(padded).get(doc));
  SIMDJSON_TRY(doc.get_object().get(obj));
  return obj.extract_into<Names...>(out);
}

#endif // SIMDJSON_STATIC_REFLECTION

namespace inheritance_tests {

bool single_inheritance_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  SingleDerived original;
  original.id = 7;
  original.name = "Ada";
  original.active = true;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"id":7,"name":"Ada","active":true})");
  SingleDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"active":true,"name":"Ada","id":7})", parsed));
  ASSERT_EQUAL(parsed.id, 7);
  ASSERT_EQUAL(parsed.name, "Ada");
  ASSERT_TRUE(parsed.active);
  ASSERT_ERROR(parse_as(R"({"active":true,"name":"Ada"})", parsed), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool multi_level_and_multiple_bases_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  LevelThree levels;
  levels.a = 1;
  levels.b = 2;
  levels.c = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(levels).get(out));
  ASSERT_EQUAL(out, R"({"a":1,"b":2,"c":3})");
  LevelThree parsed_levels;
  ASSERT_SUCCESS(parse_as(R"({"c":30,"a":10,"b":20})", parsed_levels));
  ASSERT_EQUAL(parsed_levels.a, 10);
  ASSERT_EQUAL(parsed_levels.b, 20);
  ASSERT_EQUAL(parsed_levels.c, 30);

  TwoBases bases;
  bases.left = 4;
  bases.right = "r";
  bases.own = 5;
  ASSERT_SUCCESS(simdjson::to_json(bases).get(out));
  ASSERT_EQUAL(out, R"({"left":4,"right":"r","own":5})");
  TwoBases parsed_bases;
  ASSERT_SUCCESS(parse_as(R"({"own":6,"right":"q","left":7})", parsed_bases));
  ASSERT_EQUAL(parsed_bases.left, 7);
  ASSERT_EQUAL(parsed_bases.right, "q");
  ASSERT_EQUAL(parsed_bases.own, 6);
#endif
  TEST_SUCCEED();
}

bool inherited_annotations_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RenamedDerived renamed;
  renamed.id = 1;
  renamed.name = "n";
  renamed.cache = 99;
  renamed.other = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(renamed).get(out));
  ASSERT_EQUAL(out, R"({"base_id":1,"name":"n","derived_id":2})");
  RenamedDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"derived_id":2,"label":"l","base_id":1,"cache":123})", parsed));
  ASSERT_EQUAL(parsed.id, 1);
  ASSERT_EQUAL(parsed.name, "l");
  ASSERT_EQUAL(parsed.cache, 0);
  ASSERT_EQUAL(parsed.other, 2);

  CamelDerived camel;
  camel.first_name = "Ann";
  camel.user_id = 7;
  camel.extra_field = 8;
  ASSERT_SUCCESS(simdjson::to_json(camel).get(out));
  ASSERT_EQUAL(out, R"({"firstName":"Ann","userId":7,"extra_field":8})");
  CamelDerived parsed_camel;
  ASSERT_SUCCESS(parse_as(out, parsed_camel));
  ASSERT_EQUAL(parsed_camel.first_name, "Ann");
  ASSERT_EQUAL(parsed_camel.user_id, 7);
  ASSERT_EQUAL(parsed_camel.extra_field, 8);

  AdapterDerived adapted;
  adapted.enabled = true;
  adapted.count = 2;
  adapted.extra = 3;
  ASSERT_SUCCESS(simdjson::to_json(adapted).get(out));
  ASSERT_EQUAL(out, R"({"enabled":"yes","count":2,"extra":3})");
  AdapterDerived parsed_adapter;
  ASSERT_SUCCESS(parse_as(R"({"extra":3,"count":2,"enabled":"no"})", parsed_adapter));
  ASSERT_FALSE(parsed_adapter.enabled);
  ASSERT_EQUAL(parsed_adapter.count, 2);
  ASSERT_EQUAL(parsed_adapter.extra, 3);

  DefaultsDerived defaults;
  ASSERT_SUCCESS(parse_as(R"({"host":"example.com","level":2})", defaults));
  ASSERT_EQUAL(defaults.host, "example.com");
  ASSERT_EQUAL(defaults.port, 8080);
  ASSERT_EQUAL(defaults.timeout, 30);
  ASSERT_FALSE(defaults.note.has_value());
  ASSERT_EQUAL(defaults.level, 2);
  ASSERT_ERROR(parse_as(R"({"level":2})", defaults), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool flatten_inheritance_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  FlattenDerived original;
  original.id = 1;
  original.page.limit = 10;
  original.page.offset = 20;
  original.name = "n";
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"id":1,"limit":10,"offset":20,"name":"n"})");
  FlattenDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"name":"n","offset":20,"id":1,"limit":10})", parsed));
  ASSERT_EQUAL(parsed.id, 1);
  ASSERT_EQUAL(parsed.page.limit, 10);
  ASSERT_EQUAL(parsed.page.offset, 20);
  ASSERT_EQUAL(parsed.name, "n");
  ASSERT_ERROR(parse_as(R"({"id":1,"limit":10,"name":"n"})", parsed), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool base_access_and_deny_unknown_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  StrictDerived original;
  original.base_id = 1;
  original.extra = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"base_id":1,"version":2,"hidden":7,"extra":2})");
  StrictDerived parsed;
  ASSERT_SUCCESS(parse_into(R"({"base_id":1,"version":9,"hidden":99,"extra":2})", parsed));
  ASSERT_EQUAL(parsed.base_id, 1);
  ASSERT_EQUAL(parsed.version, 2);
  ASSERT_EQUAL(parsed.hidden_value(), 7);
  ASSERT_EQUAL(parsed.extra, 2);
  ASSERT_ERROR(parse_into(R"({"base_id":1,"version":2,"hidden":7,"extra":2,"other":3})", parsed),
               simdjson::UNKNOWN_FIELD);

  PrivateDerived private_derived;
  private_derived.set_value(9);
  private_derived.own = 2;
  ASSERT_SUCCESS(simdjson::to_json(private_derived).get(out));
  ASSERT_EQUAL(out, R"({"own":2})");
  PrivateDerived parsed_private;
  ASSERT_SUCCESS(parse_as(R"({"base_value":99,"own":3})", parsed_private));
  ASSERT_EQUAL(parsed_private.value(), 7);
  ASSERT_EQUAL(parsed_private.own, 3);
#endif
  TEST_SUCCEED();
}

bool inherited_extract_from_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  FlattenDerived flatten;
  flatten.id = 1;
  flatten.page.limit = 10;
  flatten.page.offset = 20;
  flatten.name = "n";
  std::string out;
  ASSERT_SUCCESS((simdjson::extract_from<"id", "offset">(flatten).get(out)));
  ASSERT_EQUAL(out, R"({"id":1,"offset":20})");
  ASSERT_SUCCESS((simdjson::extract_from<"page">(flatten).get(out)));
  ASSERT_EQUAL(out, R"({"limit":10,"offset":20})");

  RenamedDerived renamed;
  renamed.id = 1;
  renamed.name = "n";
  renamed.other = 2;
  ASSERT_SUCCESS((simdjson::extract_from<"base_id", "label", "derived_id">(renamed).get(out)));
  ASSERT_EQUAL(out, R"({"base_id":1,"name":"n","derived_id":2})");

  PrivateCollisionDerived collision;
  ASSERT_SUCCESS((simdjson::extract_from<"x">(collision).get(out)));
  ASSERT_EQUAL(out, R"({"x":2})");
#endif
  TEST_SUCCEED();
}

bool inherited_extract_into_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  const std::string json =
      R"({"name":"n","offset":20,"id":1,"limit":10,"extra":2})";
  FlattenDerived all{};
  ASSERT_SUCCESS((extract_into_as<"id", "limit", "offset", "name">(json, all)));
  ASSERT_EQUAL(all.id, 1);
  ASSERT_EQUAL(all.page.limit, 10);
  ASSERT_EQUAL(all.page.offset, 20);
  ASSERT_EQUAL(all.name, "n");

  FlattenDerived via_object{};
  ASSERT_SUCCESS((extract_into_object_as<"id", "name">(json, via_object)));
  ASSERT_EQUAL(via_object.id, 1);
  ASSERT_EQUAL(via_object.name, "n");
  ASSERT_EQUAL(via_object.page.limit, 0);

  FlattenDerived flattened{};
  ASSERT_SUCCESS((extract_into_as<"page">(json, flattened)));
  ASSERT_EQUAL(flattened.page.limit, 10);
  ASSERT_EQUAL(flattened.page.offset, 20);
  ASSERT_EQUAL(flattened.id, 0);

  FlattenDerived missing{};
  ASSERT_ERROR((extract_into_as<"id", "name">(R"({"id":1})", missing)), simdjson::NO_SUCH_FIELD);

  DefaultsDerived defaults{};
  ASSERT_SUCCESS((extract_into_as<"host", "port", "timeout">(R"({"host":"h"})", defaults)));
  ASSERT_EQUAL(defaults.host, "h");
  ASSERT_EQUAL(defaults.port, 8080);
  ASSERT_EQUAL(defaults.timeout, 30);

  RenamedDerived aliased{};
  ASSERT_SUCCESS((extract_into_as<"label">(R"({"label":"l"})", aliased)));
  ASSERT_EQUAL(aliased.name, "l");
  ASSERT_EQUAL(aliased.id, 0);
#endif
  TEST_SUCCEED();
}

bool run() {
  return single_inheritance_test()
      && multi_level_and_multiple_bases_test()
      && inherited_annotations_test()
      && flatten_inheritance_test()
      && base_access_and_deny_unknown_test()
      && inherited_extract_from_test()
      && inherited_extract_into_test();
}

} // namespace inheritance_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, inheritance_tests::run);
}

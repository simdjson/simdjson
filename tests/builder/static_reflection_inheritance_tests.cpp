#include "simdjson.h"
#include "test_builder.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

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

// Single inheritance.
struct SingleBase {
  int id = 0;
  std::string name{};
};
struct SingleDerived : SingleBase {
  bool active = false;
};

// Multi-level inheritance.
struct LevelOne {
  int a = 0;
};
struct LevelTwo : LevelOne {
  int b = 0;
};
struct LevelThree : LevelTwo {
  int c = 0;
};

// Multiple distinct bases.
struct LeftBase {
  int left = 0;
};
struct RightBase {
  std::string right{};
};
struct TwoBases : LeftBase, RightBase {
  int own = 0;
};

// Virtual diamond: the shared root is one subobject and appears once.
struct VirtualRoot {
  int root_id = 0;
};
struct VirtualLeft : virtual VirtualRoot {
  int left_id = 0;
};
struct VirtualRight : virtual VirtualRoot {
  int right_id = 0;
};
struct VirtualDiamond : VirtualLeft, VirtualRight {
  int leaf_id = 0;
};

// Non-virtual diamond: two distinct root subobjects. Traversal visits the root
// only through the first base path (NonVirtualLeft), so the other one is not
// part of the JSON.
struct NonVirtualRoot {
  int root_value = -1;
};
struct NonVirtualLeft : NonVirtualRoot {
  int left_value = 0;
};
struct NonVirtualRight : NonVirtualRoot {
  int right_value = 0;
};
struct NonVirtualDiamond : NonVirtualLeft, NonVirtualRight {
  int leaf_value = 0;
};

// Mixed-access non-virtual diamond: the first base inherits the root privately
// and the second inherits it publicly. Serialization and deserialization both
// use the first public path, so they agree on MixedPublic::MixedRoot.
struct MixedRoot {
  int root_id = 0;
};
struct MixedPrivate : private MixedRoot {
  int private_id = 0;
};
struct MixedPublic : public MixedRoot {
  int public_id = 0;
};
struct MixedDiamond : public MixedPrivate, public MixedPublic {
  int leaf_id = 0;
};

struct FlatPart {
  int limit = 0;
  int offset = 0;
};

// Inherited member annotations.
struct RenamedBase {
  [[= simdjson::rename<"base_id">]] int id = 0;
  [[= simdjson::alias<"label", "title">]] std::string name{};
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

struct [[= simdjson::default_value]] DefaultBaseType {
  std::string host{};
  int port = 80;
};
struct DefaultBaseTypeDerived : DefaultBaseType {
  int level = 0;
};

// The derived default_value does not apply to the inherited member.
struct RootDefaultBase {
  int base_required = 0;
};
struct [[= simdjson::default_value]] RootDefaultDerived : RootDefaultBase {
  int own = 0;
};

struct ConditionalBase {
  [[= simdjson::skip_serializing_if<simdjson::is_none>]] std::optional<int> maybe{};
  [[= simdjson::skip_serializing_if<simdjson::is_empty>]] std::string note{};
  int always = 0;
};
struct ConditionalDerived : ConditionalBase {
  int extra = 0;
};

struct OneWayBase {
  [[= simdjson::skip_serializing]] std::string password{};
  [[= simdjson::skip_deserializing]] int computed = 7;
  std::string name{};
};
struct OneWayDerived : OneWayBase {
  int extra = 0;
};

struct StrictBase {
  int base_id = 0;
  std::string base_name{};
  [[= simdjson::skip]] int secret = 0;
};
struct [[= simdjson::deny_unknown_fields]] StrictDerived : StrictBase {
  int extra = 0;
};

struct [[= simdjson::deny_unknown_fields]] AnnotatedStrictBase {
  int base_id = 0;
};
struct PlainFromStrictBase : AnnotatedStrictBase {
  int extra = 0;
};

struct PlainCamelBase {
  int base_field = 0;
};
struct [[= simdjson::rename_all<simdjson::case_style::camel_case>]] CamelDerivedOnly : PlainCamelBase {
  int extra_field = 0;
};

struct SharedBaseMembers {
  int base_id = 0;
  const int version = 2;
  int hidden_value() const { return secret; }
private:
  int secret = 7;
};
struct [[= simdjson::deny_unknown_fields]] StrictSharedDerived : SharedBaseMembers {
  int extra = 0;
};

struct ReferenceBase {
  int &ref;
  explicit ReferenceBase(int &r) : ref(r) {}
};
struct ReferenceDerived : ReferenceBase {
  int other = 0;
  explicit ReferenceDerived(int &r) : ReferenceBase(r) {}
};

struct ExtractBase {
  int base_id = 0;
  [[= simdjson::rename<"base_name">]] std::string name{};
  [[= simdjson::flatten]] FlatPart part{};
};
struct ExtractDerived : ExtractBase {
  int extra = 0;
};

// Empty base.
struct EmptyBase {};
struct WithEmptyBase : EmptyBase {
  int value = 0;
};

// A non-public base is neither serialized nor deserialized: it is an
// implementation detail, and only public bases are part of the JSON.
struct PrivateBase {
  int base_value = 7;
};
struct PrivateDerived : private PrivateBase {
  int own_value = 0;
  void set_base_value(int value) { base_value = value; }
  int get_base_value() const { return base_value; }
};
struct [[= simdjson::deny_unknown_fields]] StrictPrivateDerived : private PrivateBase {
  int own_value = 0;
  void set_base_value(int value) { base_value = value; }
  int get_base_value() const { return base_value; }
};

struct ProtectedBase {
  int base_value = 7;
};
struct ProtectedDerived : protected ProtectedBase {
  int own_value = 0;
  void set_base_value(int value) { base_value = value; }
  int get_base_value() const { return base_value; }
};

// A base annotated transparent is still serialized member by member: the
// transparent annotation applies only to the root type.
struct [[= simdjson::transparent]] TransparentBase {
  int value = 0;
};
struct TransparentBaseDerived : TransparentBase {
  int extra = 0;
};

// The base holds a pointer to the derived type: the derived type is recursive.
struct RecursiveHolder;
struct RecursiveBase {
  std::unique_ptr<RecursiveHolder> child{};
};
struct RecursiveHolder : RecursiveBase {
  int leaf = 0;
};

struct LongStringBase {
  std::string text{};
  std::string path{};
};
struct LongStringDerived : LongStringBase {
  int extra = 0;
};

struct BitFieldOwn {
  unsigned flags : 4;
  int value;
};
struct BitFieldBase {
  unsigned bits : 5;
  int base_value;
};
struct BitFieldDerived : BitFieldBase {
  unsigned extra : 3;
};
struct [[= simdjson::deny_unknown_fields]] StrictBitField : BitFieldBase {
  unsigned extra : 3;
};

struct FlattenedPartBase {
  int flat_base = 0;
};
struct FlattenedPart : FlattenedPartBase {
  int flat_own = 0;
};
struct FlattenWithBaseHolder {
  int before = 0;
  [[= simdjson::flatten]] FlattenedPart nested{};
  int after = 0;
};

// A with<Adapter> serializer in a base writes through the string_builder and
// has no compile-time size bound, so the derived type must not take the
// bounded unchecked-writer path.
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

bool single_inheritance_roundtrip_test() {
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
  ASSERT_ERROR(parse_as(R"({"name":"Ada","active":true})", parsed), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool multi_level_inheritance_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  LevelThree original;
  original.a = 1;
  original.b = 2;
  original.c = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"a":1,"b":2,"c":3})");
  LevelThree parsed;
  ASSERT_SUCCESS(parse_as(R"({"c":30,"a":10,"b":20})", parsed));
  ASSERT_EQUAL(parsed.a, 10);
  ASSERT_EQUAL(parsed.b, 20);
  ASSERT_EQUAL(parsed.c, 30);
#endif
  TEST_SUCCEED();
}

bool multiple_bases_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  TwoBases original;
  original.left = 1;
  original.right = "r";
  original.own = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"left":1,"right":"r","own":2})");
  TwoBases parsed;
  ASSERT_SUCCESS(parse_as(R"({"own":5,"right":"q","left":4})", parsed));
  ASSERT_EQUAL(parsed.left, 4);
  ASSERT_EQUAL(parsed.right, "q");
  ASSERT_EQUAL(parsed.own, 5);
#endif
  TEST_SUCCEED();
}

bool virtual_diamond_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  VirtualDiamond original;
  original.root_id = 1;
  original.left_id = 2;
  original.right_id = 3;
  original.leaf_id = 4;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  // root_id is written once, through the first base path.
  ASSERT_EQUAL(out, R"({"root_id":1,"left_id":2,"right_id":3,"leaf_id":4})");
  VirtualDiamond parsed;
  ASSERT_SUCCESS(parse_as(R"({"leaf_id":40,"right_id":30,"left_id":20,"root_id":10})", parsed));
  ASSERT_EQUAL(parsed.root_id, 10);
  ASSERT_EQUAL(parsed.left_id, 20);
  ASSERT_EQUAL(parsed.right_id, 30);
  ASSERT_EQUAL(parsed.leaf_id, 40);
  // The two paths refer to the same shared root subobject.
  ASSERT_EQUAL(static_cast<VirtualLeft &>(parsed).root_id, 10);
  ASSERT_EQUAL(static_cast<VirtualRight &>(parsed).root_id, 10);
#endif
  TEST_SUCCEED();
}

bool non_virtual_diamond_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  NonVirtualDiamond original;
  static_cast<NonVirtualLeft &>(original).root_value = 5;
  static_cast<NonVirtualRight &>(original).root_value = 6;
  static_cast<NonVirtualLeft &>(original).left_value = 2;
  static_cast<NonVirtualRight &>(original).right_value = 3;
  original.leaf_value = 4;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  // The root is emitted once, from the first base path (NonVirtualLeft).
  ASSERT_EQUAL(out, R"({"root_value":5,"left_value":2,"right_value":3,"leaf_value":4})");

  NonVirtualDiamond parsed;
  ASSERT_SUCCESS(parse_as(R"({"root_value":42,"left_value":10,"right_value":20,"leaf_value":30})", parsed));
  ASSERT_EQUAL(static_cast<NonVirtualLeft &>(parsed).root_value, 42);
  // The second root subobject is not part of the JSON and keeps its default.
  ASSERT_EQUAL(static_cast<NonVirtualRight &>(parsed).root_value, -1);
  ASSERT_EQUAL(static_cast<NonVirtualLeft &>(parsed).left_value, 10);
  ASSERT_EQUAL(static_cast<NonVirtualRight &>(parsed).right_value, 20);
  ASSERT_EQUAL(parsed.leaf_value, 30);

  ASSERT_SUCCESS(simdjson::to_json(parsed).get(out));
  ASSERT_EQUAL(out, R"({"root_value":42,"left_value":10,"right_value":20,"leaf_value":30})");
#endif
  TEST_SUCCEED();
}

bool mixed_access_diamond_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  MixedDiamond original;
  original.private_id = 1;
  static_cast<MixedPublic &>(original).root_id = 2;
  original.public_id = 3;
  original.leaf_id = 4;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  // The private inheritance of MixedRoot is skipped; root_id comes from the
  // first public path, through MixedPublic.
  ASSERT_EQUAL(out, R"({"private_id":1,"root_id":2,"public_id":3,"leaf_id":4})");
  MixedDiamond parsed;
  ASSERT_SUCCESS(parse_as(R"({"root_id":20,"private_id":10,"public_id":30,"leaf_id":40})", parsed));
  ASSERT_EQUAL(static_cast<MixedPublic &>(parsed).root_id, 20);
  ASSERT_EQUAL(parsed.private_id, 10);
  ASSERT_EQUAL(parsed.public_id, 30);
  ASSERT_EQUAL(parsed.leaf_id, 40);
#endif
  TEST_SUCCEED();
}

bool inherited_rename_alias_skip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RenamedDerived original;
  original.id = 1;
  original.name = "n";
  original.cache = 99;
  original.other = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"base_id":1,"name":"n","derived_id":2})");

  RenamedDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"derived_id":2,"name":"n","base_id":1})", parsed));
  ASSERT_EQUAL(parsed.id, 1);
  ASSERT_EQUAL(parsed.name, "n");
  ASSERT_EQUAL(parsed.cache, 0);
  ASSERT_EQUAL(parsed.other, 2);
  // Aliases of inherited members are accepted.
  ASSERT_SUCCESS(parse_as(R"({"base_id":3,"label":"l","derived_id":4})", parsed));
  ASSERT_EQUAL(parsed.id, 3);
  ASSERT_EQUAL(parsed.name, "l");
  ASSERT_EQUAL(parsed.other, 4);
  ASSERT_SUCCESS(parse_as(R"({"base_id":5,"title":"t","derived_id":6})", parsed));
  ASSERT_EQUAL(parsed.name, "t");
  // The key of a skipped inherited member is ignored.
  ASSERT_SUCCESS(parse_as(R"({"base_id":5,"name":"n","derived_id":6,"cache":42})", parsed));
  ASSERT_EQUAL(parsed.cache, 0);
  // A missing inherited member is required.
  ASSERT_ERROR(parse_as(R"({"base_id":5,"derived_id":6})", parsed), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool inherited_rename_all_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  CamelDerived original;
  original.first_name = "Ann";
  original.user_id = 7;
  original.extra_field = 8;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  // rename_all on the base renames its members, not the derived members.
  ASSERT_EQUAL(out, R"({"firstName":"Ann","userId":7,"extra_field":8})");
  CamelDerived parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.first_name, "Ann");
  ASSERT_EQUAL(parsed.user_id, 7);
  ASSERT_EQUAL(parsed.extra_field, 8);
  ASSERT_ERROR(parse_as(R"({"first_name":"Ann","user_id":7,"extra_field":8})", parsed),
               simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool inherited_flatten_test() {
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
  ASSERT_ERROR(parse_as(R"({"id":1,"page":{"limit":10,"offset":20},"name":"n"})", parsed),
               simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool inherited_adapter_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  AdapterDerived original;
  original.enabled = true;
  original.count = 2;
  original.extra = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"enabled":"yes","count":2,"extra":3})");
  AdapterDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"extra":3,"count":2,"enabled":"no"})", parsed));
  ASSERT_FALSE(parsed.enabled);
  ASSERT_EQUAL(parsed.count, 2);
  ASSERT_EQUAL(parsed.extra, 3);
  ASSERT_SUCCESS(parse_as(R"({"extra":3,"count":2,"enabled":"yes"})", parsed));
  ASSERT_TRUE(parsed.enabled);
  ASSERT_ERROR(parse_as(R"({"enabled":true,"count":2,"extra":3})", parsed), simdjson::INCORRECT_TYPE);
  ASSERT_ERROR(parse_as(R"({"enabled":"maybe","count":2,"extra":3})", parsed),
               simdjson::INCORRECT_TYPE);
#endif
  TEST_SUCCEED();
}

bool inherited_defaults_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  DefaultsDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"host":"example.com","level":2})", parsed));
  ASSERT_EQUAL(parsed.host, "example.com");
  ASSERT_EQUAL(parsed.port, 8080);
  ASSERT_EQUAL(parsed.timeout, 30);
  ASSERT_FALSE(parsed.note.has_value());
  ASSERT_EQUAL(parsed.level, 2);
  ASSERT_SUCCESS(parse_as(R"({"level":3,"host":"h","port":9,"timeout":5,"note":"n"})", parsed));
  ASSERT_EQUAL(parsed.host, "h");
  ASSERT_EQUAL(parsed.port, 9);
  ASSERT_EQUAL(parsed.timeout, 5);
  ASSERT_TRUE(parsed.note.has_value());
  ASSERT_EQUAL(parsed.note.value(), "n");
  ASSERT_EQUAL(parsed.level, 3);
  // host is required.
  ASSERT_ERROR(parse_as(R"({"port":9,"timeout":5,"level":2})", parsed), simdjson::NO_SUCH_FIELD);

  DefaultBaseTypeDerived base_defaults;
  ASSERT_SUCCESS(parse_as(R"({"level":2})", base_defaults));
  ASSERT_EQUAL(base_defaults.host, "");
  ASSERT_EQUAL(base_defaults.port, 80);
  ASSERT_EQUAL(base_defaults.level, 2);
  ASSERT_SUCCESS(parse_as(R"({"level":2,"host":"h","port":1})", base_defaults));
  ASSERT_EQUAL(base_defaults.host, "h");
  ASSERT_EQUAL(base_defaults.port, 1);
  // default_value on the base applies to its members, not to derived members.
  ASSERT_ERROR(parse_as(R"({})", base_defaults), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool inherited_conditional_and_one_way_skip_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  ConditionalDerived empty;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(empty).get(out));
  ASSERT_EQUAL(out, R"({"always":0,"extra":0})");
  ConditionalDerived full;
  full.maybe = 1;
  full.note = "hi";
  full.always = 2;
  full.extra = 3;
  ASSERT_SUCCESS(simdjson::to_json(full).get(out));
  ASSERT_EQUAL(out, R"({"maybe":1,"note":"hi","always":2,"extra":3})");

  OneWayDerived one_way;
  one_way.password = "secret";
  one_way.name = "n";
  one_way.extra = 2;
  ASSERT_SUCCESS(simdjson::to_json(one_way).get(out));
  ASSERT_EQUAL(out, R"({"computed":7,"name":"n","extra":2})");
  OneWayDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"password":"pw","computed":99,"name":"n","extra":2})", parsed));
  ASSERT_EQUAL(parsed.password, "pw");
  ASSERT_EQUAL(parsed.computed, 7);
  ASSERT_EQUAL(parsed.name, "n");
  ASSERT_EQUAL(parsed.extra, 2);
#endif
  TEST_SUCCEED();
}

bool inherited_deny_unknown_fields_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  StrictDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"base_id":1,"base_name":"b","extra":2})", parsed));
  ASSERT_EQUAL(parsed.base_id, 1);
  ASSERT_EQUAL(parsed.base_name, "b");
  ASSERT_EQUAL(parsed.extra, 2);
  ASSERT_ERROR(parse_as(R"({"base_id":1,"base_name":"b","extra":2,"other":3})", parsed),
               simdjson::UNKNOWN_FIELD);
  // The key of a skipped inherited member is unknown.
  ASSERT_ERROR(parse_as(R"({"base_id":1,"base_name":"b","extra":2,"secret":9})", parsed),
               simdjson::UNKNOWN_FIELD);
  ASSERT_ERROR(parse_as(R"({"extra":2})", parsed), simdjson::NO_SUCH_FIELD);

  StrictDerived original;
  original.base_id = 1;
  original.base_name = "b";
  original.extra = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"base_id":1,"base_name":"b","extra":2})");
  StrictDerived roundtrip;
  ASSERT_SUCCESS(parse_as(out, roundtrip));
  ASSERT_EQUAL(roundtrip.base_id, 1);
  ASSERT_EQUAL(roundtrip.base_name, "b");
  ASSERT_EQUAL(roundtrip.extra, 2);
#endif
  TEST_SUCCEED();
}

bool inherited_extract_from_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  ExtractDerived original;
  original.base_id = 1;
  original.name = "n";
  original.part.limit = 10;
  original.part.offset = 20;
  original.extra = 2;
  std::string out;
  ASSERT_SUCCESS((simdjson::extract_from<"base_id", "extra">(original).get(out)));
  ASSERT_EQUAL(out, R"({"base_id":1,"extra":2})");
  ASSERT_SUCCESS((simdjson::extract_from<"base_name">(original).get(out)));
  ASSERT_EQUAL(out, R"({"base_name":"n"})");
  // Requesting the flattened member by name writes its members inline.
  ASSERT_SUCCESS((simdjson::extract_from<"part", "extra">(original).get(out)));
  ASSERT_EQUAL(out, R"({"limit":10,"offset":20,"extra":2})");
  // The members of a flattened member are also requested by their JSON keys.
  ASSERT_SUCCESS((simdjson::extract_from<"offset", "extra">(original).get(out)));
  ASSERT_EQUAL(out, R"({"offset":20,"extra":2})");

  RenamedDerived renamed;
  renamed.id = 1;
  renamed.name = "n";
  renamed.other = 2;
  // An alias of an inherited member can be requested; the primary key is used.
  ASSERT_SUCCESS((simdjson::extract_from<"label">(renamed).get(out)));
  ASSERT_EQUAL(out, R"({"name":"n"})");

  AdapterDerived adapted;
  adapted.enabled = true;
  adapted.count = 2;
  adapted.extra = 3;
  ASSERT_SUCCESS((simdjson::extract_from<"enabled", "extra">(adapted).get(out)));
  ASSERT_EQUAL(out, R"({"enabled":"yes","extra":3})");

  FlattenWithBaseHolder holder;
  holder.nested.flat_base = 5;
  holder.nested.flat_own = 6;
  ASSERT_SUCCESS((simdjson::extract_from<"flat_base">(holder).get(out)));
  ASSERT_EQUAL(out, R"({"flat_base":5})");
  ASSERT_SUCCESS((simdjson::extract_from<"nested">(holder).get(out)));
  ASSERT_EQUAL(out, R"({"flat_base":5,"flat_own":6})");

  NonVirtualDiamond diamond;
  static_cast<NonVirtualLeft &>(diamond).root_value = 5;
  static_cast<NonVirtualLeft &>(diamond).left_value = 2;
  static_cast<NonVirtualRight &>(diamond).right_value = 3;
  diamond.leaf_value = 4;
  ASSERT_SUCCESS((simdjson::extract_from<"root_value", "leaf_value">(diamond).get(out)));
  ASSERT_EQUAL(out, R"({"root_value":5,"leaf_value":4})");

  MixedDiamond mixed;
  mixed.private_id = 1;
  static_cast<MixedPublic &>(mixed).root_id = 2;
  mixed.public_id = 3;
  mixed.leaf_id = 4;
  ASSERT_SUCCESS((simdjson::extract_from<"root_id", "public_id">(mixed).get(out)));
  ASSERT_EQUAL(out, R"({"root_id":2,"public_id":3})");
#endif
  TEST_SUCCEED();
}

bool base_annotation_scope_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  PlainFromStrictBase plain;
  plain.base_id = 1;
  plain.extra = 2;
  ASSERT_SUCCESS(parse_as(R"({"base_id":1,"extra":2,"other":3})", plain));
  ASSERT_EQUAL(plain.base_id, 1);
  ASSERT_EQUAL(plain.extra, 2);

  CamelDerivedOnly camel;
  camel.base_field = 3;
  camel.extra_field = 4;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(camel).get(out));
  ASSERT_EQUAL(out, R"({"base_field":3,"extraField":4})");
  CamelDerivedOnly parsed;
  ASSERT_SUCCESS(parse_as(R"({"base_field":3,"extraField":4})", parsed));
  ASSERT_EQUAL(parsed.base_field, 3);
  ASSERT_EQUAL(parsed.extra_field, 4);
#endif
  TEST_SUCCEED();
}

bool shared_base_members_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  StrictSharedDerived original;
  original.base_id = 1;
  original.extra = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"base_id":1,"version":2,"secret":7,"extra":3})");
  StrictSharedDerived parsed;
  ASSERT_SUCCESS(parse_into(out, parsed));
  ASSERT_EQUAL(parsed.base_id, 1);
  ASSERT_EQUAL(parsed.extra, 3);
  ASSERT_EQUAL(parsed.version, 2);
  ASSERT_EQUAL(parsed.hidden_value(), 7);
  ASSERT_SUCCESS(parse_into(R"({"base_id":1,"version":9,"secret":99,"extra":3})", parsed));
  ASSERT_EQUAL(parsed.version, 2);
  ASSERT_EQUAL(parsed.hidden_value(), 7);
  ASSERT_ERROR(parse_into(R"({"base_id":1,"version":2,"secret":7,"extra":3,"other":4})", parsed),
               simdjson::UNKNOWN_FIELD);
  std::string extracted;
  ASSERT_SUCCESS((simdjson::extract_from<"version", "extra">(original).get(extracted)));
  ASSERT_EQUAL(extracted, R"({"version":2,"extra":3})");
#endif
  TEST_SUCCEED();
}

bool reference_base_member_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  int value = 5;
  ReferenceDerived original{value};
  original.other = 6;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"ref":5,"other":6})");
  ASSERT_SUCCESS((simdjson::extract_from<"ref">(original).get(out)));
  ASSERT_EQUAL(out, R"({"ref":5})");
#endif
  TEST_SUCCEED();
}

bool inherited_extract_into_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  const std::string json =
      R"({"extra":2,"offset":20,"base_name":"n","base_id":11,"limit":10})";
  ExtractDerived all{};
  ASSERT_SUCCESS((extract_into_as<"base_id", "base_name", "limit", "offset", "extra">(json, all)));
  ASSERT_EQUAL(all.base_id, 11);
  ASSERT_EQUAL(all.name, "n");
  ASSERT_EQUAL(all.part.limit, 10);
  ASSERT_EQUAL(all.part.offset, 20);
  ASSERT_EQUAL(all.extra, 2);

  ExtractDerived via_object{};
  ASSERT_SUCCESS((extract_into_object_as<"base_id", "extra">(json, via_object)));
  ASSERT_EQUAL(via_object.base_id, 11);
  ASSERT_EQUAL(via_object.extra, 2);
  ASSERT_EQUAL(via_object.name, "");
  ASSERT_EQUAL(via_object.part.limit, 0);

  // Requesting the flattened member by name extracts all of its members.
  ExtractDerived flattened{};
  ASSERT_SUCCESS((extract_into_as<"part">(json, flattened)));
  ASSERT_EQUAL(flattened.part.limit, 10);
  ASSERT_EQUAL(flattened.part.offset, 20);
  ASSERT_EQUAL(flattened.base_id, 0);
  ASSERT_EQUAL(flattened.name, "");
  ASSERT_EQUAL(flattened.extra, 0);

  // A subset of inherited and own members, in JSON order different from field order.
  ExtractDerived subset{};
  ASSERT_SUCCESS((extract_into_as<"extra", "base_id">(json, subset)));
  ASSERT_EQUAL(subset.base_id, 11);
  ASSERT_EQUAL(subset.extra, 2);
  ASSERT_EQUAL(subset.name, "");
  ASSERT_EQUAL(subset.part.limit, 0);

  // A missing requested inherited member is an error.
  ExtractDerived missing{};
  ASSERT_ERROR((extract_into_as<"base_id", "base_name">(R"({"base_id":1})", missing)),
               simdjson::NO_SUCH_FIELD);

  // Defaults of inherited members apply when the key is missing.
  DefaultsDerived defaults{};
  ASSERT_SUCCESS((extract_into_as<"host", "port", "timeout", "note">(R"({"host":"h"})", defaults)));
  ASSERT_EQUAL(defaults.host, "h");
  ASSERT_EQUAL(defaults.port, 8080);
  ASSERT_EQUAL(defaults.timeout, 30);
  ASSERT_FALSE(defaults.note.has_value());
  ASSERT_EQUAL(defaults.level, 0);

  // An alias of an inherited member can be requested.
  RenamedDerived aliased{};
  ASSERT_SUCCESS((extract_into_as<"label">(R"({"base_id":1,"label":"l","derived_id":2})", aliased)));
  ASSERT_EQUAL(aliased.id, 0);
  ASSERT_EQUAL(aliased.name, "l");
  ASSERT_EQUAL(aliased.other, 0);

  // The shared base of a virtual diamond is extracted once.
  VirtualDiamond diamond{};
  ASSERT_SUCCESS((extract_into_as<"root_id", "left_id", "right_id", "leaf_id">(
      R"({"leaf_id":4,"right_id":3,"root_id":1,"left_id":2})", diamond)));
  ASSERT_EQUAL(diamond.root_id, 1);
  ASSERT_EQUAL(diamond.left_id, 2);
  ASSERT_EQUAL(diamond.right_id, 3);
  ASSERT_EQUAL(diamond.leaf_id, 4);
  ASSERT_EQUAL(static_cast<VirtualLeft &>(diamond).root_id, 1);
  ASSERT_EQUAL(static_cast<VirtualRight &>(diamond).root_id, 1);

  AdapterDerived adapted{};
  ASSERT_SUCCESS((extract_into_as<"enabled", "extra">(R"({"enabled":"yes","extra":3})", adapted)));
  ASSERT_TRUE(adapted.enabled);
  ASSERT_EQUAL(adapted.extra, 3);
  ASSERT_EQUAL(adapted.count, 0);

  FlattenWithBaseHolder flat{};
  ASSERT_SUCCESS((extract_into_as<"flat_base">(R"({"flat_base":5,"flat_own":6})", flat)));
  ASSERT_EQUAL(static_cast<FlattenedPartBase &>(flat.nested).flat_base, 5);
  ASSERT_EQUAL(flat.nested.flat_own, 0);
  FlattenWithBaseHolder flat_all{};
  ASSERT_SUCCESS((extract_into_as<"nested">(R"({"flat_base":5,"flat_own":6})", flat_all)));
  ASSERT_EQUAL(static_cast<FlattenedPartBase &>(flat_all.nested).flat_base, 5);
  ASSERT_EQUAL(flat_all.nested.flat_own, 6);

  NonVirtualDiamond non_virtual{};
  ASSERT_SUCCESS((extract_into_as<"root_value", "left_value", "right_value", "leaf_value">(
      R"({"root_value":42,"left_value":10,"right_value":20,"leaf_value":30})", non_virtual)));
  ASSERT_EQUAL(static_cast<NonVirtualLeft &>(non_virtual).root_value, 42);
  ASSERT_EQUAL(static_cast<NonVirtualRight &>(non_virtual).root_value, -1);
  ASSERT_EQUAL(static_cast<NonVirtualLeft &>(non_virtual).left_value, 10);
  ASSERT_EQUAL(static_cast<NonVirtualRight &>(non_virtual).right_value, 20);
  ASSERT_EQUAL(non_virtual.leaf_value, 30);

  MixedDiamond mixed{};
  ASSERT_SUCCESS((extract_into_as<"root_id", "private_id", "public_id", "leaf_id">(
      R"({"root_id":20,"private_id":10,"public_id":30,"leaf_id":40})", mixed)));
  ASSERT_EQUAL(static_cast<MixedPublic &>(mixed).root_id, 20);
  ASSERT_EQUAL(mixed.private_id, 10);
  ASSERT_EQUAL(mixed.public_id, 30);
  ASSERT_EQUAL(mixed.leaf_id, 40);
#endif
  TEST_SUCCEED();
}

bool empty_base_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  WithEmptyBase original;
  original.value = 5;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"value":5})");
  WithEmptyBase parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.value, 5);
#endif
  TEST_SUCCEED();
}

bool private_base_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  PrivateDerived original;
  original.set_base_value(9);
  original.own_value = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"own_value":2})");
  PrivateDerived parsed;
  ASSERT_SUCCESS(parse_as(R"({"base_value":99,"own_value":3})", parsed));
  // The private base is neither serialized nor deserialized.
  ASSERT_EQUAL(parsed.get_base_value(), 7);
  ASSERT_EQUAL(parsed.own_value, 3);

  StrictPrivateDerived strict_original;
  strict_original.set_base_value(9);
  strict_original.own_value = 2;
  ASSERT_SUCCESS(simdjson::to_json(strict_original).get(out));
  ASSERT_EQUAL(out, R"({"own_value":2})");
  StrictPrivateDerived strict_parsed;
  ASSERT_SUCCESS(parse_as(out, strict_parsed));
  ASSERT_EQUAL(strict_parsed.get_base_value(), 7);
  ASSERT_EQUAL(strict_parsed.own_value, 2);
  // A non-public base key is not part of the serialized form and is rejected
  // by deny_unknown_fields.
  ASSERT_ERROR(parse_as(R"({"base_value":9,"own_value":2})", strict_parsed), simdjson::UNKNOWN_FIELD);

  ProtectedDerived protected_original;
  protected_original.set_base_value(9);
  protected_original.own_value = 2;
  ASSERT_SUCCESS(simdjson::to_json(protected_original).get(out));
  ASSERT_EQUAL(out, R"({"own_value":2})");
  ProtectedDerived protected_parsed;
  ASSERT_SUCCESS(parse_as(R"({"base_value":99,"own_value":3})", protected_parsed));
  ASSERT_EQUAL(protected_parsed.get_base_value(), 7);
  ASSERT_EQUAL(protected_parsed.own_value, 3);
#endif
  TEST_SUCCEED();
}

bool transparent_base_not_applied_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  TransparentBaseDerived original;
  original.value = 5;
  original.extra = 6;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  // transparent applies only to the root type, not to a base.
  ASSERT_EQUAL(out, R"({"value":5,"extra":6})");
  TransparentBaseDerived parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.value, 5);
  ASSERT_EQUAL(parsed.extra, 6);
#endif
  TEST_SUCCEED();
}

bool base_pointer_to_derived_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RecursiveHolder original;
  original.leaf = 1;
  original.child = std::make_unique<RecursiveHolder>();
  original.child->leaf = 2;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"child":{"child":null,"leaf":2},"leaf":1})");
  ASSERT_SUCCESS(simdjson::builder::to_json_string(original).get(out));
  ASSERT_EQUAL(out, R"({"child":{"child":null,"leaf":2},"leaf":1})");
  RecursiveHolder parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.leaf, 1);
  ASSERT_TRUE(parsed.child != nullptr);
  ASSERT_EQUAL(parsed.child->leaf, 2);
  ASSERT_TRUE(parsed.child->child == nullptr);
#endif
  TEST_SUCCEED();
}

bool adapter_in_base_bound_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  // The static_assert above rejects the bounded path for AdapterDerived. The
  // checked writer must still write the same JSON.
  AdapterDerived original;
  original.enabled = true;
  original.count = 2;
  original.extra = 3;
  std::string out;
  ASSERT_SUCCESS(simdjson::builder::to_json_string(original).get(out));
  ASSERT_EQUAL(out, R"({"enabled":"yes","count":2,"extra":3})");
#endif
  TEST_SUCCEED();
}

bool bounded_fields_include_base_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  static_assert(simdjson::builder::bound_detail::is_bounded_v<LongStringDerived>,
                "the bounded writer path must be used for LongStringDerived");
  LongStringDerived original;
  original.text = std::string(100, 'a');
  original.path = std::string(80, 'b');
  original.extra = 1;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_TRUE(out.size() >= 2);
  // fields_bound covers the base members as well as the derived member; the
  // surrounding braces are not part of it.
  const size_t bound = simdjson::builder::bound_detail::fields_bound(original);
  ASSERT_TRUE(bound >= out.size() - 2);
  // The bound is not arbitrarily inflated: the worst case is six bytes per
  // string byte plus the keys and the integer.
  ASSERT_TRUE(bound <= 6 * (original.text.size() + original.path.size()) + 64);
  LongStringDerived parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.text.size(), 100);
  ASSERT_EQUAL(parsed.path.size(), 80);
  ASSERT_EQUAL(parsed.extra, 1);
#endif
  TEST_SUCCEED();
}

bool bit_field_serialization_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  BitFieldOwn own{9, 3};
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(own).get(out));
  ASSERT_EQUAL(out, R"({"flags":9,"value":3})");

  BitFieldDerived derived{};
  derived.bits = 17;
  derived.base_value = 4;
  derived.extra = 5;
  ASSERT_SUCCESS(simdjson::to_json(derived).get(out));
  ASSERT_EQUAL(out, R"({"bits":17,"base_value":4,"extra":5})");
#endif
  TEST_SUCCEED();
}

bool bit_field_deserialization_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  BitFieldOwn own{0, 0};
  ASSERT_SUCCESS(parse_as(R"({"flags":9,"value":3})", own));
  // Bit-fields are serialized but not deserialized.
  ASSERT_EQUAL(own.flags, 0u);
  ASSERT_EQUAL(own.value, 3);

  std::string out;
  own.flags = 9;
  ASSERT_SUCCESS((simdjson::extract_from<"flags", "value">(own).get(out)));
  ASSERT_EQUAL(out, R"({"flags":9,"value":3})");
  BitFieldOwn extracted{0, 0};
  ASSERT_SUCCESS((extract_into_as<"value">(R"({"flags":9,"value":3})", extracted)));
  ASSERT_EQUAL(extracted.flags, 0u);
  ASSERT_EQUAL(extracted.value, 3);

  BitFieldDerived derived{};
  ASSERT_SUCCESS(parse_as(R"({"bits":17,"base_value":4,"extra":5})", derived));
  ASSERT_EQUAL(derived.bits, 0u);
  ASSERT_EQUAL(derived.base_value, 4);
  ASSERT_EQUAL(derived.extra, 0u);

  StrictBitField strict{};
  ASSERT_SUCCESS(parse_as(R"({"bits":17,"base_value":4,"extra":5})", strict));
  ASSERT_EQUAL(strict.bits, 0u);
  ASSERT_EQUAL(strict.base_value, 4);
  ASSERT_EQUAL(strict.extra, 0u);
  ASSERT_ERROR(parse_as(R"({"base_value":4,"other":1})", strict), simdjson::UNKNOWN_FIELD);
#endif
  TEST_SUCCEED();
}

bool flatten_with_base_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  FlattenWithBaseHolder original;
  original.before = 1;
  original.nested.flat_base = 2;
  original.nested.flat_own = 3;
  original.after = 4;
  std::string out;
  ASSERT_SUCCESS(simdjson::to_json(original).get(out));
  ASSERT_EQUAL(out, R"({"before":1,"flat_base":2,"flat_own":3,"after":4})");
  FlattenWithBaseHolder parsed;
  ASSERT_SUCCESS(parse_as(out, parsed));
  ASSERT_EQUAL(parsed.before, 1);
  ASSERT_EQUAL(static_cast<FlattenedPartBase &>(parsed.nested).flat_base, 2);
  ASSERT_EQUAL(parsed.nested.flat_own, 3);
  ASSERT_EQUAL(parsed.after, 4);
#endif
  TEST_SUCCEED();
}

bool root_default_value_scope_test() {
  TEST_START();
#if SIMDJSON_STATIC_REFLECTION
  RootDefaultDerived parsed;
  // The derived class's default_value makes its own member optional.
  ASSERT_SUCCESS(parse_as(R"({"base_required":4})", parsed));
  ASSERT_EQUAL(parsed.base_required, 4);
  ASSERT_EQUAL(parsed.own, 0);
  // The inherited member is still required.
  ASSERT_ERROR(parse_as(R"({"own":1})", parsed), simdjson::NO_SUCH_FIELD);
  ASSERT_ERROR(parse_as(R"({})", parsed), simdjson::NO_SUCH_FIELD);
#endif
  TEST_SUCCEED();
}

bool run() {
  return single_inheritance_roundtrip_test()
      && multi_level_inheritance_test()
      && multiple_bases_test()
      && virtual_diamond_test()
      && non_virtual_diamond_test()
      && mixed_access_diamond_test()
      && inherited_rename_alias_skip_test()
      && inherited_rename_all_test()
      && inherited_flatten_test()
      && inherited_adapter_test()
      && inherited_defaults_test()
      && root_default_value_scope_test()
      && inherited_conditional_and_one_way_skip_test()
      && inherited_deny_unknown_fields_test()
      && base_annotation_scope_test()
      && shared_base_members_test()
      && reference_base_member_test()
      && inherited_extract_from_test()
      && inherited_extract_into_test()
      && empty_base_test()
      && private_base_test()
      && transparent_base_not_applied_test()
      && base_pointer_to_derived_test()
      && adapter_in_base_bound_test()
      && bounded_fields_include_base_test()
      && bit_field_serialization_test()
      && bit_field_deserialization_test()
      && flatten_with_base_test();
}

} // namespace inheritance_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, inheritance_tests::run);
}

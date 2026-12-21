#if SIMDJSON_SUPPORTS_CONCEPTS

#ifndef SIMDJSON_ONDEMAND_DESERIALIZE_H
#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_ONDEMAND_DESERIALIZE_H
#include "simdjson/generic/ondemand/object.h"
#include "simdjson/generic/ondemand/array.h"
#include "simdjson/generic/ondemand/base.h"
#include "simdjson/annotations.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

#include <concepts>
#include <limits>
#include <type_traits>
#if SIMDJSON_STATIC_REFLECTION
#include <meta>
#include <vector>
// #include <static_reflection> // for std::define_static_string - header not available yet
#endif

namespace simdjson {

//////////////////////////////
// Number deserialization
//////////////////////////////

template <std::unsigned_integral T>
error_code tag_invoke(deserialize_tag, auto &val, T &out) noexcept {
  using limits = std::numeric_limits<T>;

  uint64_t x;
  SIMDJSON_TRY(val.get_uint64().get(x));
  if (x > (limits::max)()) {
    return NUMBER_OUT_OF_RANGE;
  }
  out = static_cast<T>(x);
  return SUCCESS;
}

template <std::floating_point T>
error_code tag_invoke(deserialize_tag, auto &val, T &out) noexcept {
  if constexpr (std::is_same_v<T, float>) {
    // Going through binary64 and then rounding to binary32 would round twice
    // and could produce a value that is not the float nearest to the JSON
    // number, so we parse to binary32 directly.
    return val.get_float().get(out);
#if SIMDJSON_SUPPORTS_FLOAT32_T
  } else if constexpr (std::is_same_v<T, std::float32_t>) {
    // Same reason as float.
    float x;
    SIMDJSON_TRY(val.get_float().get(x));
    out = static_cast<T>(x);
    return SUCCESS;
#endif // SIMDJSON_SUPPORTS_FLOAT32_T
  } else {
    double x;
    SIMDJSON_TRY(val.get_double().get(x));
    out = static_cast<T>(x);
    return SUCCESS;
  }
}

template <std::signed_integral T>
error_code tag_invoke(deserialize_tag, auto &val, T &out) noexcept {
  using limits = std::numeric_limits<T>;

  int64_t x;
  SIMDJSON_TRY(val.get_int64().get(x));
  if (x > (limits::max)() || x < (limits::min)()) {
    return NUMBER_OUT_OF_RANGE;
  }
  out = static_cast<T>(x);
  return SUCCESS;
}

//////////////////////////////
// String deserialization
//////////////////////////////

// just a character!
error_code tag_invoke(deserialize_tag, auto &val, char &out) noexcept {
  std::string_view x;
  SIMDJSON_TRY(val.get_string().get(x));
  if(x.size() != 1) {
    return INCORRECT_TYPE;
  }
  out = x[0];
  return SUCCESS;
}

// any string-like type (can be constructed from std::string_view)
template <concepts::constructible_from_string_view T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(std::is_nothrow_constructible_v<T, std::string_view>) {
  if constexpr (std::is_same_v<T, std::string>) {
    // get_string(std::string&) has a faster path for short strings.
    return val.get_string(out);
  }
  std::string_view str;
  SIMDJSON_TRY(val.get_string().get(str));
  if constexpr (requires { out.assign(str.data(), str.size()); }) {
    // Copy straight into out (e.g., std::string): building a temporary and
    // move-assigning it is markedly slower.
    out.assign(str.data(), str.size());
  } else {
    out = T{str};
  }
  return SUCCESS;
}

#if SIMDJSON_SUPPORTS_CHAR8_T
// any C++20 char8_t string-like type (can be constructed from std::u8string_view),
// such as std::u8string
template <concepts::constructible_from_u8string_view T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(std::is_nothrow_constructible_v<T, std::u8string_view>) {
  std::u8string_view str;
  SIMDJSON_TRY(val.get_u8string().get(str));
  if constexpr (requires { out.assign(str.data(), str.size()); }) {
    // Copy straight into out (e.g., std::u8string), as for std::string above.
    out.assign(str.data(), str.size());
  } else {
    out = T{str};
  }
  return SUCCESS;
}
#endif // SIMDJSON_SUPPORTS_CHAR8_T


namespace details {
// Whether to deserialize the elements of the container T directly into a new
// element (emplace_one(out) and then get) rather than into a temporary that is
// then moved into the container. A temporary of a trivially copyable type lives
// in registers and is cheap to move, and value-initializing a small element in
// place costs more than it saves (GCC zeroes it with rep stos). But moving a
// large element, or a string (whose deserialization then needs a temporary
// string and a move assignment of its own), is expensive.
template <typename T>
concept deserialize_in_place =
    concepts::returns_reference<T> && requires(T &c) { c.pop_back(); } &&
    !std::is_trivially_copyable_v<typename T::value_type> &&
    (sizeof(typename T::value_type) > 32 || concepts::constructible_from_string_view<typename T::value_type>);

// A container with try_emplace_back, such as std::inplace_vector, has a fixed
// capacity and throws when it is exceeded.
template <typename T>
concept fixed_capacity = requires(T &c, typename T::value_type &&v) {
  c.try_emplace_back(std::move(v));
  { c.size() } -> std::convertible_to<size_t>;
  { c.max_size() } -> std::convertible_to<size_t>;
};

// Removes the last element of the container on destruction while armed.
template <typename T>
struct pop_back_guard {
  T &container;
  bool armed{true};
  ~pop_back_guard() {
    if (armed) { container.pop_back(); }
  }
};

// Empties the optional on destruction while armed.
template <typename T>
struct reset_guard {
  T &optional;
  bool armed{true};
  ~reset_guard() {
    if (armed) { optional.reset(); }
  }
};
} // namespace details

/**
 * STL containers have several constructors including one that takes a single
 * size argument. Thus, some compilers (Visual Studio) will not be able to
 * disambiguate between the size and container constructor. Users should
 * explicitly specify the type of the container as needed: e.g.,
 * doc.get<std::vector<int>>().
 */
template <concepts::appendable_containers T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(false) {
  using value_type = typename std::remove_cvref_t<T>::value_type;
  static_assert(
      deserializable<value_type, ValT>,
      "The specified type inside the container must itself be deserializable");
  static_assert(
      std::is_default_constructible_v<value_type>,
      "The specified type inside the container must be default constructible.");
  SIMDJSON_IMPLEMENTATION::ondemand::array arr;
  if constexpr (std::is_same_v<std::remove_cvref_t<ValT>, SIMDJSON_IMPLEMENTATION::ondemand::array>) {
    arr = val;
  } else {
    SIMDJSON_TRY(val.get_array().get(arr));
  }

  if constexpr (std::is_same_v<T, std::vector<value_type>> && !std::is_same_v<value_type, bool>) {
    // Avoid touching thread-local scratch storage for empty arrays. The inner
    // scope releases array_iterator before the main loop under
    // SIMDJSON_DEVELOPMENT_CHECKS.
    {
      auto it = arr.begin();
      SIMDJSON_TRY(it.error());
      auto end = arr.end();
      if (it == end) {
        return SUCCESS;
      }
    }
    // Collect the elements in a per-thread scratch vector that keeps its
    // capacity from call to call, then move them into out after reserving the
    // exact size: out is allocated once instead of being regrown. A nested
    // array of the same type finds the scratch busy and takes the paths below.
    // Prior related work: jsonifier keeps a thread-local vector and sizes the
    // caller's vector from that element count (parse_impl.hpp,
    // https://github.com/nihilai-collective/Jsonifier).
    struct scratch_space {
      std::vector<value_type> elements{};
      bool busy{false};
    };
    static thread_local scratch_space scratch;
    if (!scratch.busy && out.empty()) {
      struct release_scratch {
        scratch_space &s;
        T &out;
        size_t parsed{0};
        bool complete{false};
        // On an error or an exception, out gets the elements parsed so far (as
        // with the loops below), without allocating. Kept out of the hot path.
        simdjson_never_inline void keep_parsed() noexcept {
          s.elements.resize(parsed);
          out.swap(s.elements);
        }
        ~release_scratch() {
          if (simdjson_unlikely(!complete)) { keep_parsed(); }
          s.elements.clear();
          // Do not hold on to the memory of a very large array.
          if (s.elements.capacity() * sizeof(value_type) > (1 << 20)) { std::vector<value_type>().swap(s.elements); }
          s.busy = false;
        }
      } release{scratch, out};
      scratch.busy = true;
      for (auto v : arr) {
        SIMDJSON_TRY(v.get<value_type>(scratch.elements.emplace_back()));
        release.parsed++;
      }
      if constexpr (std::is_trivially_copyable_v<value_type>) {
        out.assign(scratch.elements.begin(), scratch.elements.end());
        release.complete = true;
      } else if (sizeof(value_type) <= 32 && scratch.elements.capacity() / 2 < release.parsed) {
        // Hand the buffer over only when it is at least half full, so that out
        // does not keep the capacity of an earlier, larger array. Swapping
        // large structs is slower than moving them (recipe_book benchmark).
        size_t const capacity = scratch.elements.capacity();
        out.swap(scratch.elements);
        release.complete = true;
        if (capacity * sizeof(value_type) <= (1 << 20)) { scratch.elements.reserve(capacity); }
      } else {
        out.reserve(release.parsed);
        release.complete = true;
        for (auto &e : scratch.elements) { out.emplace_back(std::move(e)); }
      }
      return SUCCESS;
    }
  }
  if constexpr (details::deserialize_in_place<T>) {
    for (auto v : arr) {
      if constexpr (details::fixed_capacity<T>) {
        if (out.size() >= out.max_size()) { return CAPACITY; }
      }
      auto &slot = concepts::emplace_one(out);
      // An error or an exception (a user tag_invoke may throw) must not leave
      // a partially deserialized element behind.
      details::pop_back_guard<T> guard{out};
      SIMDJSON_TRY(v.get<value_type>(slot));
      guard.armed = false;
    }
  } else {
    for (auto v : arr) {
      // Deserialize into a temporary first: an error or an exception (a user
      // tag_invoke may throw) must not leave a default-constructed element behind.
      if constexpr (details::fixed_capacity<T>) {
        if (out.size() >= out.max_size()) { return CAPACITY; }
      }
      value_type temp;
      if (auto const err = v.get<value_type>(temp); err) {
        return err;
      }
      concepts::emplace_one(out, std::move(temp));
    }
  }
  return SUCCESS;
}


/**
 * We want to support std::map and std::unordered_map but only for
 * string-keyed types.
 */
template <concepts::string_view_keyed_map T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(false) {
  using value_type = typename std::remove_cvref_t<T>::mapped_type;
  static_assert(
      deserializable<value_type, SIMDJSON_IMPLEMENTATION::ondemand::value>,
      "The specified value type inside the container must itself be deserializable");
  static_assert(
      std::is_default_constructible_v<value_type>,
      "The specified value type inside the container must be default constructible.");

  SIMDJSON_IMPLEMENTATION::ondemand::object obj;
  if constexpr (std::is_same_v<std::remove_cvref_t<ValT>, SIMDJSON_IMPLEMENTATION::ondemand::object>) {
    obj = val;
  } else {
    SIMDJSON_TRY(val.get_object().get(obj));
  }

  out.clear();
  for (auto field : obj) {
    std::string_view key;
    SIMDJSON_TRY(field.unescaped_key().get(key));

    SIMDJSON_IMPLEMENTATION::ondemand::value value_obj;
    SIMDJSON_TRY(field.value().get(value_obj));

    value_type this_value;
    SIMDJSON_TRY(value_obj.get(this_value));
    out.emplace(typename T::key_type(key), std::move(this_value));
  }
  return SUCCESS;
}


/**
 * This CPO (Customization Point Object) will help deserialize into
 * smart pointers.
 *
 * @tparam T The type inside the smart pointer
 * @tparam ValT document/value type
 * @param val document/value
 * @param out a reference to the smart pointer
 * @return status of the conversion
 */
template <concepts::smart_pointer T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(false) {
  using element_type = typename std::remove_cvref_t<T>::element_type;

  // For better error messages, don't use these as constraints on
  // the tag_invoke CPO.
  static_assert(
      deserializable<element_type, ValT>,
      "The specified type inside the unique_ptr must itself be deserializable");
  static_assert(
      std::is_default_constructible_v<element_type>,
      "The specified type inside the unique_ptr must be default constructible.");

  // A null pointer is serialized as null.
  bool is_null_value;
  SIMDJSON_TRY( val.is_null().get(is_null_value) );
  if (is_null_value) {
    out.reset();
    return SUCCESS;
  }

  // Own the allocation before get(): a user tag_invoke may throw.
  std::unique_ptr<element_type> ptr(new (std::nothrow) element_type());
  if (!ptr) {
    return MEMALLOC;
  }
  SIMDJSON_TRY(val.template get<element_type>(*ptr));
  out = std::move(ptr);
  return SUCCESS;
}

/**
 * This CPO (Customization Point Object) will help deserialize into optional types.
 */
template <concepts::optional_type T, typename ValT>
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(
    nothrow_deserializable<typename std::remove_cvref_t<T>::value_type, std::remove_cvref_t<ValT>>) {
  using value_type = typename std::remove_cvref_t<T>::value_type;

  static_assert(
      deserializable<value_type, ValT>,
      "The specified type inside the optional must itself be deserializable");
  static_assert(
      std::is_default_constructible_v<value_type>,
      "The specified type inside the optional must be default constructible.");

  // Check if the value is null
  bool is_null_value;
  SIMDJSON_TRY( val.is_null().get(is_null_value) );
  if (is_null_value) {
    out.reset(); // Set to nullopt
    return SUCCESS;
  }

  // On an error or an exception (a user tag_invoke may throw), out is left as
  // it was: empty, or holding its previous value.
  if (!out) {
    // Deserialize in place (no temporary to move, which matters for large
    // types), and empty out again if that fails.
    out.emplace();
    details::reset_guard<std::remove_cvref_t<T>> guard{out};
    SIMDJSON_TRY(val.template get<value_type>(*out));
    guard.armed = false;
  } else {
    // out holds a value: deserialize into a fresh value and replace it on
    // success. (A container is thus replaced rather than appended to.)
    value_type temp;
    SIMDJSON_TRY(val.template get<value_type>(temp));
    out.emplace(std::move(temp));
  }
  return SUCCESS;
}


#if SIMDJSON_STATIC_REFLECTION


template <typename T>
constexpr bool user_defined_type = (std::is_class_v<T>
&& !std::is_same_v<T, std::string> && !std::is_same_v<T, std::string_view>
#if SIMDJSON_SUPPORTS_CHAR8_T
// The char8_t string types are class types with no reflectable members, so
// without this they would be taken for user structs and the reflection
// overload below would compete with the u8 string overload in
// std_deserialize.h, making every tag_invoke call on them ambiguous.
&& !std::is_same_v<T, std::u8string> && !std::is_same_v<T, std::u8string_view>
#endif // SIMDJSON_SUPPORTS_CHAR8_T
&& !concepts::optional_type<T> &&
!concepts::appendable_containers<T>
// Smart pointers are handled by the generic smart-pointer tag_invoke.
&& !concepts::smart_pointer<T>
// String-keyed maps are handled by the generic string_view_keyed_map tag_invoke.
&& !concepts::string_view_keyed_map<T>
// simdjson's own types (array, object, value, raw_json_string, number,
// document, document_reference) have dedicated get<T>() specializations and
// must never go through reflection.
&& !is_builtin_deserializable_v<T>
&& !std::is_same_v<T, SIMDJSON_IMPLEMENTATION::ondemand::number>
&& !std::is_same_v<T, SIMDJSON_IMPLEMENTATION::ondemand::document>
&& !std::is_same_v<T, SIMDJSON_IMPLEMENTATION::ondemand::document_reference>);


// key_selector_reflection_detail is defined unconditionally (it only requires
// static reflection). It provides the compile-time machinery for building a
// key_selector from a struct's members, the per-member helpers shared by every
// deserialization path (they implement the annotations of annotations.h), the
// ordered per-member path used by the opt-out build (see
// deserialize_struct_ordered below), and the scan used for structs annotated
// with deny_unknown_fields and as an automatic fallback (see
// deserialize_struct_scan and keys_fit_selector below).
namespace key_selector_reflection_detail {

// A member participates if it is public, non-const, not a bit-field (a
// bit-field cannot bind to a reference), and not annotated with skip or
// skip_deserializing.
consteval bool is_eligible_member(std::meta::info mem) {
  return !std::meta::is_const(mem) && !std::meta::is_bit_field(mem) && std::meta::is_public(mem)
      && !simdjson::detail::has_annotation(mem, ^^simdjson::detail::skip_tag)
      && !simdjson::detail::has_annotation(mem, ^^simdjson::detail::skip_deserializing_tag);
}

// A field is a data member reached from T through a chain of base specifiers
// and members: usually a direct member of T (a path of length one), a member
// inherited from a public base, or a member of a member annotated with flatten
// (the members of a flattened structure are fields of the enclosing one). A
// field is identified by the type member_path<step, ..., leaf>, where a step is
// a base specifier or a data member. Splicing a base specifier yields the base
// subobject, so member_path::get chains through bases unchanged.
template <std::meta::info First, std::meta::info... Rest>
struct member_path {
  // The data member holding the value; its annotations drive (de)serialization.
  static constexpr std::meta::info leaf = [] {
    std::meta::info members[] = {First, Rest...};
    return members[sizeof...(Rest)];
  }();
  template <typename T>
  static simdjson_inline constexpr auto &get(T &obj) noexcept {
    if constexpr (sizeof...(Rest) == 0) {
      return obj.[:First:];
    } else {
      return member_path<Rest...>::get(obj.[:First:]);
    }
  }
};

// A chain of base specifiers, used to reach the base subobjects of T in
// traversal order (see public_base_paths).
template <std::meta::info First, std::meta::info... Rest>
struct base_path {
  template <typename T>
  static simdjson_inline constexpr auto &get(T &obj) noexcept {
    if constexpr (sizeof...(Rest) == 0) {
      return obj.[:First:];
    } else {
      return base_path<Rest...>::get(obj.[:First:]);
    }
  }
};

// True when T can be flattened: a structure deserialized member by member (not
// a string, a container, an optional, a smart pointer, ...).
template <typename T>
constexpr bool flattenable_type = user_defined_type<T> && !concepts::string_view_keyed_map<T>
    && !concepts::container_but_not_string<T> && !concepts::smart_pointer<T>;

// Collect the fields: public bases first, in base-clause order and depth first,
// then the type's own data members in declaration order. A base type is visited
// once (first occurrence wins, so a non-virtual diamond uses the first path);
// non-public bases are skipped and not marked visited, so a public path to the
// same base type still contributes its members. Each flattened member starts
// its own hierarchy: it is a separate object, not a base subobject.
consteval void append_eligible_fields(std::meta::info type, std::vector<std::meta::info> &prefix,
                                      std::vector<std::meta::info> &fields,
                                      std::vector<std::meta::info> &visited_bases) {
  for (std::meta::info base : std::meta::bases_of(type, std::meta::access_context::unchecked())) {
    if (!std::meta::is_public(base)) { continue; }
    std::meta::info base_type = std::meta::dealias(std::meta::type_of(base));
    bool already_visited = false;
    for (std::meta::info visited : visited_bases) {
      if (visited == base_type) { already_visited = true; break; }
    }
    if (already_visited) { continue; }
    visited_bases.push_back(base_type);
    prefix.push_back(std::meta::reflect_constant(base));
    append_eligible_fields(base_type, prefix, fields, visited_bases);
    prefix.pop_back();
  }
  for (std::meta::info mem : std::meta::nonstatic_data_members_of(type, std::meta::access_context::unchecked())) {
    if (!is_eligible_member(mem)) { continue; }
    prefix.push_back(std::meta::reflect_constant(mem));
    if (simdjson::detail::has_annotation(mem, ^^simdjson::detail::flatten_tag)) {
      std::meta::info flattened = simdjson::detail::flattened_type(mem);
      if (!std::meta::extract<bool>(std::meta::substitute(^^flattenable_type, {flattened}))) {
#if defined(__cpp_exceptions)
        throw std::meta::exception(u8"simdjson::flatten requires a member whose type is a structure deserialized member by member", mem);
#else
        simdjson::detail::flatten_requires_a_member_deserialized_member_by_member();
#endif
      }
      std::vector<std::meta::info> flattened_bases;
      append_eligible_fields(flattened, prefix, fields, flattened_bases);
    } else {
      fields.push_back(std::meta::substitute(^^member_path, prefix));
    }
    prefix.pop_back();
  }
}

// The fields of `type` that participate in deserialization, in the order of
// append_eligible_fields (the fields of a flattened member take its place). A
// field's position in this list is its "field index" below.
consteval std::vector<std::meta::info> eligible_fields(std::meta::info type) {
  std::vector<std::meta::info> prefix;
  std::vector<std::meta::info> fields;
  std::vector<std::meta::info> visited_bases;
  append_eligible_fields(type, prefix, fields, visited_bases);
  return fields;
}

// Append a base_path per public base subobject of `type`, in the same order and
// with the same deduplication as append_eligible_fields (a base after its own
// bases so that its members follow the fields it inherits).
consteval void append_public_base_paths(std::meta::info type, std::vector<std::meta::info> &prefix,
                                        std::vector<std::meta::info> &paths,
                                        std::vector<std::meta::info> &visited_bases) {
  for (std::meta::info base : std::meta::bases_of(type, std::meta::access_context::unchecked())) {
    if (!std::meta::is_public(base)) { continue; }
    std::meta::info base_type = std::meta::dealias(std::meta::type_of(base));
    bool already_visited = false;
    for (std::meta::info visited : visited_bases) {
      if (visited == base_type) { already_visited = true; break; }
    }
    if (already_visited) { continue; }
    visited_bases.push_back(base_type);
    prefix.push_back(std::meta::reflect_constant(base));
    append_public_base_paths(base_type, prefix, paths, visited_bases);
    paths.push_back(std::meta::substitute(^^base_path, prefix));
    prefix.pop_back();
  }
}

consteval std::vector<std::meta::info> public_base_paths(std::meta::info type) {
  std::vector<std::meta::info> prefix;
  std::vector<std::meta::info> paths;
  std::vector<std::meta::info> visited_bases;
  append_public_base_paths(type, prefix, paths, visited_bases);
  return paths;
}

// One base_path<...> type reflection for every public base subobject of T.
template <typename T>
inline constexpr auto cached_public_base_paths = std::define_static_array(public_base_paths(^^T));

// The data member at the end of a field path.
consteval std::meta::info field_leaf(std::meta::info path) {
  return std::meta::extract<std::meta::info>(std::meta::template_arguments_of(path).back());
}

template <typename T>
inline constexpr auto cached_eligible_fields = std::define_static_array(eligible_fields(^^T));

// Number of fields that participate in deserialization. A class can have zero
// eligible fields (e.g. std::chrono::time_point, whose only data member is
// private): an empty key_selector cannot be built, so the tag_invoke below
// special-cases this count.
template <typename T>
consteval std::size_t eligible_field_count() {
  return cached_eligible_fields<T>.size();
}

// The keys accepted for a member (or an enumerator): its JSON key followed by its
// aliases. They are static strings, so they can be used as template arguments.
consteval std::vector<const char *> accepted_keys_of(std::meta::info entity) {
  std::vector<const char *> keys;
  for (std::string_view key : simdjson::detail::json_key_names(entity)) {
    bool repeated = false;
    for (const char *previous : keys) { repeated = repeated || std::string_view(previous) == key; }
    if (!repeated) { keys.push_back(std::define_static_string(key)); }
  }
  return keys;
}

// Every key accepted for T, in field order: each eligible field followed by its
// aliases. This is the key list of T's key_selector.
template <typename T>
consteval std::vector<const char *> accepted_keys_for_type() {
  std::vector<const char *> keys;
  for (std::meta::info path : cached_eligible_fields<T>) {
    for (const char *key : accepted_keys_of(field_leaf(path))) { keys.push_back(key); }
  }
  return keys;
}

template <typename T>
inline constexpr auto cached_accepted_keys = std::define_static_array(accepted_keys_for_type<T>());

// The field index of each entry of cached_accepted_keys<T>.
template <typename T>
consteval std::vector<std::size_t> accepted_key_fields_for_type() {
  std::vector<std::size_t> key_fields;
  for (std::size_t i = 0; i < cached_eligible_fields<T>.size(); ++i) {
    for (std::size_t j = 0; j < accepted_keys_of(field_leaf(cached_eligible_fields<T>[i])).size(); ++j) {
      key_fields.push_back(i);
    }
  }
  return key_fields;
}

template <typename T>
inline constexpr auto cached_accepted_key_fields = std::define_static_array(accepted_key_fields_for_type<T>());

// True when T has a public base class. Inherited members can repeat an
// identifier (`struct D : B { int x; }` hides `B::x`), so the identifier-only
// fast paths below cannot assume that keys are distinct when T has a public
// base. A non-public base contributes no fields, so it does not affect the keys.
template <typename T>
consteval bool type_has_public_base() {
  for (std::meta::info base : std::meta::bases_of(^^T, std::meta::access_context::unchecked())) {
    if (std::meta::is_public(base)) { return true; }
  }
  return false;
}

template <typename T>
inline constexpr bool type_has_public_base_v = type_has_public_base<T>();

// True when T, a public base, or a data member of either carries an annotation.
// Without annotations in the public hierarchy the keys are the C++ identifiers,
// made only of characters that JSON does not escape and with no aliases.
// Flatten implies an annotation on the flattened member, so the flattened type
// need not be inspected separately. Uniqueness still needs type_has_public_base.
consteval bool type_or_public_bases_have_annotations(std::meta::info type,
                                                     std::vector<std::meta::info> &visited_bases) {
  if (!std::meta::annotations_of(type).empty()) { return true; }
  for (std::meta::info base : std::meta::bases_of(type, std::meta::access_context::unchecked())) {
    if (!std::meta::is_public(base)) { continue; }
    std::meta::info base_type = std::meta::dealias(std::meta::type_of(base));
    bool already_visited = false;
    for (std::meta::info visited : visited_bases) {
      if (visited == base_type) { already_visited = true; break; }
    }
    if (already_visited) { continue; }
    visited_bases.push_back(base_type);
    if (type_or_public_bases_have_annotations(base_type, visited_bases)) { return true; }
  }
  for (std::meta::info mem : std::meta::nonstatic_data_members_of(type, std::meta::access_context::unchecked())) {
    if (!std::meta::annotations_of(mem).empty()) { return true; }
  }
  return false;
}

template <typename T>
consteval bool type_has_annotations() {
  std::vector<std::meta::info> visited_bases;
  return type_or_public_bases_have_annotations(^^T, visited_bases);
}

template <typename T>
inline constexpr bool type_has_annotations_v = type_has_annotations<T>();

// A repeated JSON key among the eligible fields of a structure, with the first
// and second field paths that accept it.
struct duplicate_accepted_key {
  bool found;
  const char *key;
  std::meta::info type;
  std::meta::info first_path;
  std::meta::info second_path;
};

consteval duplicate_accepted_key find_duplicate_accepted_key(
    std::meta::info type, const std::vector<std::meta::info> &fields) {
  struct seen_key {
    const char *key;
    std::meta::info path;
  };
  std::vector<seen_key> seen;
  for (std::meta::info path : fields) {
    std::meta::info leaf = field_leaf(path);
    for (const char *key : accepted_keys_of(leaf)) {
      for (const seen_key &previous : seen) {
        if (std::string_view(previous.key) == std::string_view(key)) {
          return {true, key, type, previous.path, path};
        }
      }
      seen.push_back({key, path});
    }
  }
  return {false, nullptr, type, std::meta::info{}, std::meta::info{}};
}

template <typename T>
consteval duplicate_accepted_key duplicate_accepted_key_of() {
  if constexpr (!type_has_annotations_v<T> && !type_has_public_base_v<T>) {
    // Direct member identifiers are unique within a type.
    return {false, nullptr, ^^T, std::meta::info{}, std::meta::info{}};
  }
  return find_duplicate_accepted_key(^^T, eligible_fields(^^T));
}

consteval std::string duplicate_accepted_key_message(const duplicate_accepted_key &duplicate) {
  if (!duplicate.found) { return {}; }
  return std::string("two members of structure ") +
      std::string(std::meta::display_string_of(duplicate.type)) + " (" +
      simdjson::detail::member_path_name(duplicate.type, duplicate.first_path) + " and " +
      simdjson::detail::member_path_name(duplicate.type, duplicate.second_path) +
      ") accept the same JSON key \"" + std::string(duplicate.key) +
      "\" (check rename, alias, rename_all and flatten, including inherited members and base classes)";
}

// True when some accepted key of T is written with escape sequences in JSON (a
// double quote, a backslash or a control character). Such a key can only be
// matched by comparing unescaped keys (deserialize_struct_scan): obj[key] and
// the key_selector compare the raw bytes.
template <typename T>
consteval bool keys_need_unescaping() {
  if constexpr (!type_has_annotations_v<T>) {
    // A C++ identifier cannot contain a character that JSON escapes.
    return false;
  }
  for (std::string_view key : cached_accepted_keys<T>) {
    for (char c : key) {
      if (c == '\\' || c == '"' || static_cast<unsigned char>(c) < 0x20) { return true; }
    }
  }
  return false;
}

// True when some eligible field of T has aliases: several selector keys may then
// map to the same field.
template <typename T>
consteval bool has_aliases() {
  if constexpr (!type_has_annotations_v<T>) {
    return false;
  }
  return cached_accepted_keys<T>.size() != cached_eligible_fields<T>.size();
}

// True when `mem` is annotated with default_value or default_from (directly, or
// through a default_value annotation on the enclosing structure).
template <auto mem>
consteval bool has_default() {
  return simdjson::detail::has_annotation(mem, ^^simdjson::detail::default_value_tag)
      || simdjson::detail::has_annotation(std::meta::parent_of(mem), ^^simdjson::detail::default_value_tag)
      || simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::default_from_t) != std::meta::info{};
}

// True when a missing key for `mem` is not an error: optional members and
// members with a default.
template <auto mem>
consteval bool may_be_absent() {
  return concepts::optional_type<typename [: std::meta::type_of(mem) :]> || has_default<mem>();
}

// True when every eligible field of T is required (none may be absent). In that
// case presence can be checked with a single match count instead of a per-field
// "seen" array.
template <typename T>
consteval bool all_eligible_fields_required() {
  bool all_required = true;
  template for (constexpr auto path : cached_eligible_fields<T>) {
    if constexpr (may_be_absent<[: path :]::leaf>()) {
      all_required = false;
    }
  }
  return all_required;
}

// `key` as a constevalutil::fixed_string usable as an NTTP.
template <const char *key>
consteval auto key_fixed_string() {
  constexpr std::string_view key_view{ key };
  char buffer[key_view.size() + 1] = {};
  for (std::size_t i = 0; i < key_view.size(); ++i) { buffer[i] = key_view[i]; }
  return constevalutil::fixed_string<key_view.size() + 1>(buffer);
}

// key_selector template arguments (one fixed_string per accepted key), in the
// order of accepted_keys.
template <typename T>
consteval std::vector<std::meta::info> selector_key_args() {
  std::vector<std::meta::info> args;
  template for (constexpr const char *key : cached_accepted_keys<T>) {
    args.push_back(std::meta::reflect_constant(key_fixed_string<key>()));
  }
  return args;
}

// key_selector whose keys are exactly T's accepted keys (index i <-> i-th key).
template <typename T>
using selector_for = typename [: std::meta::substitute(
    ^^SIMDJSON_IMPLEMENTATION::ondemand::key_selector, selector_key_args<T>()) :];

// True when T's accepted keys satisfy every key_selector requirement, so a
// key_selector can be built for T without a compile-time error. This mirrors the
// key_selector limits (see key_selector.h): at most 255 keys, each key non-empty
// and at most 63 characters, no backslash / double-quote / null byte, and all
// keys distinct. Keys with any other control character are excluded too: they
// are escaped in JSON, so their raw bytes never match. When this returns false
// the deserializer falls back to deserialize_struct_scan instead of failing to
// compile.
template <typename T>
consteval bool keys_fit_selector() {
  if constexpr (!type_has_annotations_v<T> && !type_has_public_base_v<T>) {
    // Without annotations or public bases the keys are the member identifiers:
    // unique, and made only of characters the selector accepts. Only its length
    // limits can reject them.
    if (cached_eligible_fields<T>.size() > 255) { return false; }
    for (std::meta::info path : cached_eligible_fields<T>) {
      if (std::meta::identifier_of(field_leaf(path)).size() > 63) { return false; }
    }
    return true;
  }
  std::vector<std::string_view> keys;
  for (const char *key : cached_accepted_keys<T>) { keys.push_back(key); }
  if (keys.size() > 255) { return false; }
  for (std::size_t i = 0; i < keys.size(); ++i) {
    if (keys[i].empty() || keys[i].size() > 63) { return false; }
    for (char c : keys[i]) {
      if (c == '\\' || c == '"' || static_cast<unsigned char>(c) < 0x20) { return false; }
    }
    for (std::size_t j = i + 1; j < keys.size(); ++j) {
      if (keys[i] == keys[j]) { return false; }
    }
  }
  return true;
}

// True when the class `adapter` declares a member named deserialize.
consteval bool declares_deserialize(std::meta::info adapter) {
  for (std::meta::info m : std::meta::members_of(adapter, std::meta::access_context::unchecked())) {
    if (std::meta::has_identifier(m) && std::meta::identifier_of(m) == "deserialize") { return true; }
  }
  return false;
}

// Deserialize a JSON value into `target`, the storage of member `mem`, through
// the member's with<Adapter> annotation when the adapter provides a deserialize
// function.
template <auto mem, typename ValueT, typename M>
simdjson_warn_unused simdjson_inline error_code deserialize_member_value(ValueT &field_value, M &target) noexcept(false) {
  constexpr std::meta::info with_type = simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::with_t);
  if constexpr (with_type != std::meta::info{}) {
    using adapter = typename [: with_type :]::adapter;
    using ondemand_value = SIMDJSON_IMPLEMENTATION::ondemand::value;
    if constexpr (requires { { adapter::deserialize(field_value, target) } -> std::convertible_to<error_code>; }) {
      return adapter::deserialize(field_value, target);
    } else if constexpr (requires(ondemand_value &v) { { adapter::deserialize(v, target) } -> std::convertible_to<error_code>; }
                         && requires { field_value.get_value(); }) {
      // A transparent structure read from a document: the adapter takes an
      // ondemand::value. A scalar document cannot be viewed as a value, so it
      // reports SCALAR_DOCUMENT_AS_VALUE (an adapter taking auto& receives the
      // document itself and has no such limitation).
      ondemand_value v;
      SIMDJSON_TRY(field_value.get_value().get(v));
      return adapter::deserialize(v, target);
    } else {
      static_assert(!declares_deserialize(^^adapter),
                    "the deserialize function of a simdjson::with adapter must be callable as "
                    "Adapter::deserialize(simdjson::ondemand::value &, T &) and return an error_code");
      return field_value.get(target);
    }
  } else {
    return field_value.get(target);
  }
}

// Deserialize the storage `target` of member `mem` from a JSON value.
template <auto mem, typename ValueT, typename M>
simdjson_warn_unused simdjson_inline error_code deserialize_member(ValueT &field_value, M &target) noexcept(false) {
  if constexpr (has_default<mem>() && std::is_default_constructible_v<M> && std::is_move_assignable_v<M>) {
    // A present key replaces the default value: deserialize into a fresh
    // temporary so that, e.g., a container does not append to its default
    // content, and a failure leaves the default untouched.
    M value{};
    SIMDJSON_TRY(deserialize_member_value<mem>(field_value, value));
    target = std::move(value);
    return SUCCESS;
  } else {
    return deserialize_member_value<mem>(field_value, target);
  }
}

// Deserialize the field with the given field index.
template <typename T>
simdjson_warn_unused simdjson_inline error_code deserialize_field_at(
    std::size_t field_index, SIMDJSON_IMPLEMENTATION::ondemand::value field_value, T &out) noexcept(false) {
  std::size_t counter = 0;
  template for (constexpr auto path : cached_eligible_fields<T>) {
    using field = [: path :];
    if (field_index == counter) { return deserialize_member<field::leaf>(field_value, field::get(out)); }
    ++counter;
  }
  return SUCCESS;
}

// Called when the key(s) of member `mem`, stored in `target`, are missing from
// the JSON object: an error for a required member, a call to the default_from
// factory, or nothing at all.
template <auto mem, typename M>
simdjson_warn_unused simdjson_inline error_code on_missing_member(M &target) noexcept(false) {
  constexpr std::meta::info default_from_type = simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::default_from_t);
  if constexpr (default_from_type != std::meta::info{}) {
    target = [: default_from_type :]::factory();
    return SUCCESS;
  } else if constexpr (may_be_absent<mem>()) {
    // For optional and default_value members, a missing key is not an error:
    // leave the member at its current (default) value.
    (void)target;
    return SUCCESS;
  } else {
    (void)target;
    return NO_SUCH_FIELD;
  }
}

// Report or handle every field that was not seen in the JSON object.
template <typename T, std::size_t N>
simdjson_warn_unused simdjson_inline error_code handle_missing_fields(
    const std::array<bool, N> &seen_field, T &out) noexcept(false) {
  std::size_t counter = 0;
  template for (constexpr auto path : cached_eligible_fields<T>) {
    using field = [: path :];
    if (!seen_field[counter]) { SIMDJSON_TRY(on_missing_member<field::leaf>(field::get(out))); }
    ++counter;
  }
  return SUCCESS;
}

template <typename T, typename... Visiting>
consteval bool type_hooks_are_noexcept();

// True when the annotations used to read member `mem` cannot throw: the
// deserialize function of its with<Adapter> annotation and its default_from
// factory, if any, are noexcept, and so are those of the structures found in its
// type. extract_into is noexcept and requires it.
template <auto mem, typename... Visiting>
consteval bool member_hooks_are_noexcept() {
  using M = typename [: std::meta::type_of(mem) :];
  constexpr std::meta::info with_type = simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::with_t);
  constexpr std::meta::info default_from_type = simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::default_from_t);
  bool hooks_noexcept = true;
  constexpr bool adapter_deserializes = [] {
    if constexpr (with_type != std::meta::info{}) {
      using adapter = typename [: with_type :]::adapter;
      return requires(SIMDJSON_IMPLEMENTATION::ondemand::value &v, M &m) { adapter::deserialize(v, m); };
    }
    return false;
  }();
  if constexpr (adapter_deserializes) {
    hooks_noexcept = noexcept([: with_type :]::adapter::deserialize(
        std::declval<SIMDJSON_IMPLEMENTATION::ondemand::value &>(), std::declval<M &>()));
  } else {
    hooks_noexcept = type_hooks_are_noexcept<std::remove_cvref_t<M>, Visiting...>();
  }
  if constexpr (default_from_type != std::meta::info{}) {
    hooks_noexcept = hooks_noexcept && noexcept([: default_from_type :]::factory());
  }
  return hooks_noexcept;
}

// member_hooks_are_noexcept for every member read by get<T>(), looking through
// optionals, smart pointers, maps and containers. A structure with a noexcept
// tag_invoke is not read member by member. Visiting lists the types being
// searched, so that the search terminates.
template <typename T, typename... Visiting>
consteval bool type_hooks_are_noexcept() {
  if constexpr ((std::is_same_v<T, Visiting> || ...) || !std::is_class_v<T> || is_builtin_deserializable_v<T>) {
    return true;
  } else if constexpr (concepts::optional_type<T> || concepts::smart_pointer<T>) {
    return type_hooks_are_noexcept<std::remove_cvref_t<decltype(*std::declval<T &>())>, T, Visiting...>();
  } else if constexpr (concepts::string_view_keyed_map<T>) {
    return type_hooks_are_noexcept<std::remove_cvref_t<typename T::mapped_type>, T, Visiting...>();
  } else if constexpr (concepts::appendable_containers<T>) {
    // Not necessarily a range: e.g., std::queue and std::stack.
    return type_hooks_are_noexcept<std::remove_cvref_t<typename T::value_type>, T, Visiting...>();
  } else if constexpr (concepts::container_but_not_string<T>) {
    return type_hooks_are_noexcept<std::remove_cvref_t<std::ranges::range_value_t<T>>, T, Visiting...>();
  } else if constexpr (user_defined_type<T> && !nothrow_custom_deserializable<T, SIMDJSON_IMPLEMENTATION::ondemand::value>) {
    bool hooks_noexcept = true;
    template for (constexpr auto path : cached_eligible_fields<T>) {
      hooks_noexcept = hooks_noexcept && member_hooks_are_noexcept<[: path :]::leaf, T, Visiting...>();
    }
    return hooks_noexcept;
  } else {
    return true;
  }
}

// A repeated accepted key among the fields selected by FieldNames, including
// all the fields under a requested flatten member.
template <typename T, constevalutil::fixed_string... FieldNames>
consteval duplicate_accepted_key find_selected_duplicate_accepted_key() {
  struct seen_key {
    const char *key;
    std::meta::info path;
  };
  std::vector<seen_key> seen;
  for (std::meta::info path : cached_eligible_fields<T>) {
    bool selected = false;
    for (std::meta::info arg : std::meta::template_arguments_of(path)) {
      std::meta::info step = std::meta::extract<std::meta::info>(arg);
      if (std::meta::is_nonstatic_data_member(step)
          && simdjson::detail::requested_json_key<FieldNames...>(step).found) {
        selected = true;
        break;
      }
    }
    if (!selected) { continue; }
    for (const char *key : accepted_keys_of(field_leaf(path))) {
      for (const seen_key &previous : seen) {
        if (std::string_view(previous.key) == std::string_view(key)) {
          return {true, key, ^^T, previous.path, path};
        }
      }
      seen.push_back({key, path});
    }
  }
  return {false, nullptr, ^^T, std::meta::info{}, std::meta::info{}};
}

template <bool All, constevalutil::fixed_string... FieldNames, typename Source, typename T>
simdjson_warn_unused simdjson_inline error_code extract_members(Source &source, T &out) noexcept(false);

// Extract the data members declared directly by T (not inherited ones),
// recursing into flattened members. `out` may be a base subobject of the
// object that extract_into was called on.
template <bool All, constevalutil::fixed_string... FieldNames, typename Source, typename T>
simdjson_warn_unused simdjson_inline error_code extract_declared_members(Source &source, T &out) noexcept(false) {
  template for (constexpr auto mem : std::define_static_array(
      std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()))) {
    if constexpr (simdjson::detail::is_extractable_member(mem, true)) {
      constexpr auto requested = simdjson::detail::requested_json_key<FieldNames...>(mem);
      if constexpr (simdjson::detail::has_annotation(mem, ^^simdjson::detail::flatten_tag)) {
        static_assert(flattenable_type<std::remove_cvref_t<decltype(out.[:mem:])>>,
                      "simdjson::flatten requires a member whose type is a structure deserialized member by member");
        SIMDJSON_TRY((extract_members<All || requested.found, FieldNames...>(source, out.[:mem:])));
      } else if constexpr (!All && requested.found && !has_default<mem>() && accepted_keys_of(mem).size() == 1
                           && simdjson::detail::annotation_of_template(mem, ^^simdjson::detail::with_t) == std::meta::info{}) {
        static_assert(member_hooks_are_noexcept<mem>(),
                      "extract_into is noexcept: the deserialize function of a with<Adapter> annotation "
                      "and a default_from factory must be noexcept");
        constexpr std::string_view key{requested.key};
        if constexpr (concepts::optional_type<decltype(out.[:mem:])>) {
          // For optional fields, a missing key is not an error
          auto field_result = source.find_field_unordered(key);
          if (!field_result.error()) {
            auto error = field_result.get(out.[:mem:]);
            if (error && error != NO_SUCH_FIELD) {
              return error;
            }
          } else if (field_result.error() != NO_SUCH_FIELD) {
            return field_result.error();
          } else {
            out.[:mem:].reset();
          }
        } else {
          // For required fields (in the requested list), fail if missing
          SIMDJSON_TRY(source[key].get(out.[:mem:]));
        }
      } else if constexpr (All || requested.found) {
        // A member with a default, an alias or a with<Adapter> annotation, or a
        // member of a requested flattened member: read it as get() would.
        static_assert(member_hooks_are_noexcept<mem>(),
                      "extract_into is noexcept: the deserialize function of a with<Adapter> annotation "
                      "and a default_from factory must be noexcept");
        SIMDJSON_IMPLEMENTATION::ondemand::value field_value;
        error_code error = NO_SUCH_FIELD;
        template for (constexpr const char *key : std::define_static_array(accepted_keys_of(mem))) {
          if (error == NO_SUCH_FIELD) { error = source.find_field_unordered(std::string_view(key)).get(field_value); }
        }
        if (error == NO_SUCH_FIELD) {
          if constexpr (!All && concepts::optional_type<decltype(out.[:mem:])> && !has_default<mem>()) {
            out.[:mem:].reset();
          } else {
            SIMDJSON_TRY(on_missing_member<mem>(out.[:mem:]));
          }
        } else if (error) {
          return error;
        } else {
          SIMDJSON_TRY(deserialize_member<mem>(field_value, out.[:mem:]));
        }
      }
    }
  };
  return SUCCESS;
}

// extract_into: deserialize the members of `out` requested by FieldNames, or
// all of them when All, looking up their keys in `source` (a document or an
// object). Public base subobjects are visited first, in traversal order (see
// public_base_paths), then the members declared by T; so inherited members are
// extracted like direct ones, including flatten members inside bases. Requesting
// a flattened member requests all of its members; they are read from `source`,
// like the other members. A member with aliases is looked up under all of its
// keys, whichever one was requested.
template <bool All, constevalutil::fixed_string... FieldNames, typename Source, typename T>
simdjson_warn_unused simdjson_inline error_code extract_members(Source &source, T &out) noexcept(false) {
  if constexpr (!All) {
    constexpr duplicate_accepted_key duplicate = find_selected_duplicate_accepted_key<T, FieldNames...>();
    static_assert(!duplicate.found, duplicate_accepted_key_message(duplicate));
  }
  template for (constexpr auto base_path_type : cached_public_base_paths<T>) {
    auto &base_out = [:base_path_type:]::get(out);
    SIMDJSON_TRY((extract_declared_members<All, FieldNames...>(source, base_out)));
  }
  return extract_declared_members<All, FieldNames...>(source, out);
}

// Ordered, per-field deserialization: one obj[key] lookup per eligible field
// (and per alias, until one is found). This is the opt-out path
// (-DSIMDJSON_DISABLE_KEY_SELECTOR_REFLECTION=1), except for structs with keys
// that need unescaping (see keys_need_unescaping).
template <typename T>
simdjson_warn_unused error_code deserialize_struct_ordered(
    SIMDJSON_IMPLEMENTATION::ondemand::object &obj, T &out) noexcept(false) {
  template for (constexpr auto path : cached_eligible_fields<T>) {
    using field = [: path :];
    SIMDJSON_IMPLEMENTATION::ondemand::value field_value;
    error_code error = NO_SUCH_FIELD;
    template for (constexpr const char *key : std::define_static_array(accepted_keys_of(field::leaf))) {
      if (error == NO_SUCH_FIELD) { error = obj[std::string_view(key)].get(field_value); }
    }
    if (error == NO_SUCH_FIELD) {
      SIMDJSON_TRY(on_missing_member<field::leaf>(field::get(out)));
    } else if (error) {
      return error;
    } else {
      SIMDJSON_TRY(deserialize_member<field::leaf>(field_value, field::get(out)));
    }
  }
  return SUCCESS;
}

// Append the JSON keys that serialization writes for members of `type` that
// deserialization cannot assign (const or non-public members, directly or
// through flatten). `all` is true inside a flattened member that is itself
// unassignable. Same base traversal as serialization; non-public bases are
// skipped, so their keys are unknown. Keys of skip_deserializing members are
// not included: they are unknown keys, as documented.
consteval void append_unassignable_keys(std::meta::info type, bool all, std::vector<const char *> &keys,
                                        std::vector<std::meta::info> &visited_bases) {
  for (std::meta::info base : std::meta::bases_of(type, std::meta::access_context::unchecked())) {
    if (!std::meta::is_public(base)) { continue; }
    std::meta::info base_type = std::meta::dealias(std::meta::type_of(base));
    bool already_visited = false;
    for (std::meta::info visited : visited_bases) {
      if (visited == base_type) { already_visited = true; break; }
    }
    if (already_visited) { continue; }
    visited_bases.push_back(base_type);
    append_unassignable_keys(base_type, all, keys, visited_bases);
  }
  for (std::meta::info mem : std::meta::nonstatic_data_members_of(type, std::meta::access_context::unchecked())) {
    if (simdjson::detail::has_annotation(mem, ^^simdjson::detail::skip_tag)
        || simdjson::detail::has_annotation(mem, ^^simdjson::detail::skip_serializing_tag)
        || simdjson::detail::has_annotation(mem, ^^simdjson::detail::skip_deserializing_tag)) {
      continue;
    }
    bool unassignable = all || !is_eligible_member(mem);
    if (simdjson::detail::has_annotation(mem, ^^simdjson::detail::flatten_tag)) {
      std::vector<std::meta::info> flattened_bases;
      append_unassignable_keys(simdjson::detail::flattened_type(mem), unassignable, keys, flattened_bases);
    } else if (unassignable) {
      keys.push_back(std::define_static_string(simdjson::detail::json_key_name(mem)));
    }
  }
}

consteval std::vector<const char *> unassignable_keys(std::meta::info type) {
  std::vector<const char *> keys;
  std::vector<std::meta::info> visited_bases;
  append_unassignable_keys(type, false, keys, visited_bases);
  return keys;
}

// Deserialization by a single pass over every field of the object, comparing
// unescaped keys. It is used for structs annotated with deny_unknown_fields
// (DenyUnknown = true), where a key that does not map to an eligible field is
// reported as UNKNOWN_FIELD, and as the fallback for structs whose keys the
// key_selector or obj[key] cannot match (see keys_fit_selector and
// keys_need_unescaping). As with object::for_each, the first occurrence of a
// field wins (later duplicates, or aliases of a field already seen, are ignored).
template <bool DenyUnknown, typename T>
simdjson_warn_unused error_code deserialize_struct_scan(
    SIMDJSON_IMPLEMENTATION::ondemand::object &obj, T &out) noexcept(false) {
  static constexpr auto keys = cached_accepted_keys<T>;
  static constexpr auto key_fields = cached_accepted_key_fields<T>;
  std::array<bool, cached_eligible_fields<T>.size()> seen_field{};
  for (auto field_result : obj) {
    SIMDJSON_IMPLEMENTATION::ondemand::field json_field;
    SIMDJSON_TRY(std::move(field_result).get(json_field));
    std::string_view key;
    SIMDJSON_TRY(json_field.unescaped_key().get(key));
    std::size_t key_index = keys.size();
    for (std::size_t i = 0; i < keys.size(); ++i) {
      if (key == std::string_view(keys[i])) { key_index = i; break; }
    }
    if (key_index == keys.size()) {
      if constexpr (DenyUnknown) {
        // A key that T itself serializes (e.g. of a const member) is not
        // unknown: a serialized value must parse back.
        static constexpr auto ignored_keys = std::define_static_array(unassignable_keys(^^T));
        bool ignored = false;
        for (const char *ignored_key : ignored_keys) {
          if (key == std::string_view(ignored_key)) { ignored = true; break; }
        }
        if (!ignored) { return UNKNOWN_FIELD; }
      }
      continue;
    }
    const std::size_t field_index = key_fields[key_index];
    if (seen_field[field_index]) { continue; }
    seen_field[field_index] = true;
    SIMDJSON_TRY(deserialize_field_at(field_index, json_field.value(), out));
  }
  return handle_missing_fields(seen_field, out);
}

template <typename T>
consteval bool is_transparent() {
  return simdjson::detail::has_annotation(^^T, ^^simdjson::detail::transparent_tag);
}

} // namespace key_selector_reflection_detail

// Deserialize a reflected struct. By default this builds a compile-time
// key_selector from the struct's members and walks each object once with
// object::for_each (perfect-hash key matching), instead of one obj[key] lookup
// per member. Other paths are used instead:
//   - globally, the ordered per-member path when defining
//     -DSIMDJSON_DISABLE_KEY_SELECTOR_REFLECTION=1;
//   - automatically and per-type, a scan of the object comparing unescaped keys
//     when the struct's keys do not fit the key_selector limits (see
//     keys_fit_selector) or cannot be compared raw (see keys_need_unescaping),
//     so that long member names and the like keep compiling rather than
//     tripping a static_assert.
// Structs annotated with deny_unknown_fields always use the strict scan, and
// structs annotated with transparent are deserialized as their single member.
//
// noexcept(false): a member's tag_invoke may throw and the exception must reach
// the caller of get<T>().
template <typename T, typename ValT>
  requires(user_defined_type<T> && std::is_class_v<T>)
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept(false) {
  if constexpr (key_selector_reflection_detail::is_transparent<T>()) {
    constexpr auto mem = simdjson::detail::transparent_member(^^T);
    static_assert(!std::meta::is_bit_field(mem),
                  "simdjson::transparent requires a data member that is not a bit-field for deserialization");
    if constexpr (std::is_same_v<std::remove_cvref_t<ValT>, SIMDJSON_IMPLEMENTATION::ondemand::object>) {
      // We were handed an object: only a structure can be deserialized from it.
      if constexpr (user_defined_type<typename [: std::meta::type_of(mem) :]>) {
        return tag_invoke(deserialize_tag{}, val, out.[:mem:]);
      } else {
        return INCORRECT_TYPE;
      }
    } else {
      return key_selector_reflection_detail::deserialize_member<mem>(val, out.[:mem:]);
    }
  } else {
  constexpr key_selector_reflection_detail::duplicate_accepted_key duplicate_key =
      key_selector_reflection_detail::duplicate_accepted_key_of<T>();
  static_assert(!duplicate_key.found,
                key_selector_reflection_detail::duplicate_accepted_key_message(duplicate_key));
  SIMDJSON_IMPLEMENTATION::ondemand::object obj;
  if constexpr (std::is_same_v<std::remove_cvref_t<ValT>, SIMDJSON_IMPLEMENTATION::ondemand::object>) {
    obj = val;
  } else {
    SIMDJSON_TRY(val.get_object().get(obj));
  }
  if constexpr (simdjson::detail::has_annotation(^^T, ^^simdjson::detail::deny_unknown_fields_tag)) {
    return key_selector_reflection_detail::deserialize_struct_scan<true>(obj, out);
  } else {
#if defined(SIMDJSON_DISABLE_KEY_SELECTOR_REFLECTION) && SIMDJSON_DISABLE_KEY_SELECTOR_REFLECTION
  // Opt-out build: use the ordered per-member path, unless obj[key] cannot
  // match T's keys.
  if constexpr (key_selector_reflection_detail::keys_need_unescaping<T>()) {
    return key_selector_reflection_detail::deserialize_struct_scan<false>(obj, out);
  } else {
    return key_selector_reflection_detail::deserialize_struct_ordered(obj, out);
  }
#else
  if constexpr (key_selector_reflection_detail::eligible_field_count<T>() == 0) {
    // No fields to deserialize: an empty key_selector cannot be built, so just
    // validate that the input is an object (done above) and succeed. Mirrors the
    // ordered per-member path, which iterates over zero members.
    (void)out;
    (void)obj;
    return SUCCESS;
  } else if constexpr (!key_selector_reflection_detail::keys_fit_selector<T>()) {
    // Automatic fallback: T's accepted keys do not fit the key_selector limits
    // (e.g. a member name longer than 63 characters, or a key with a double
    // quote), so building a selector would be a compile error. Scan the object
    // instead, so the default never breaks a struct that the opt-out path would
    // accept.
    return key_selector_reflection_detail::deserialize_struct_scan<false>(obj, out);
  } else {
  using selector = key_selector_reflection_detail::selector_for<T>;
  if constexpr (key_selector_reflection_detail::all_eligible_fields_required<T>()
                && !key_selector_reflection_detail::has_aliases<T>()) {
    // Fast path: every member is required and has a single key. A single
    // for_each pass parses each matched field; the returned match count then
    // tells us whether every member was present (matched_count ==
    // selector::size()) without a per-member "seen" array. A value-parse error
    // (e.g. a type mismatch) is propagated by for_each.
    auto walk = obj.template for_each<selector>(
        [&](std::size_t matched_index, SIMDJSON_IMPLEMENTATION::ondemand::value field_value) -> error_code {
      std::size_t counter = 0;
      template for (constexpr auto path : key_selector_reflection_detail::cached_eligible_fields<T>) {
        using field = [: path :];
        if (matched_index == counter) { return key_selector_reflection_detail::deserialize_member<field::leaf>(field_value, field::get(out)); }
        ++counter;
      }
      return SUCCESS;
    });
    if (walk.error) { return walk.error; }
    // A missing required member shows up as a short match count and is reported as
    // NO_SUCH_FIELD, mirroring the ordered obj[key] path.
    if (walk.matched_count != selector::size()) { return NO_SUCH_FIELD; }
    return SUCCESS;
  } else {
    static constexpr auto key_fields = key_selector_reflection_detail::cached_accepted_key_fields<T>;
    std::array<bool, key_selector_reflection_detail::cached_eligible_fields<T>.size()> seen_field{};
    // Single pass over the object: each field whose key matches a member (or one
    // of its aliases) yields its selector index, which we map back to the
    // corresponding member. The first key seen for a member wins. The callback
    // returns an error_code so that a value-parse error (e.g. a type mismatch on
    // a matched field) is propagated by for_each instead of being silently dropped.
    error_code walk_error = obj.template for_each<selector>(
        [&](std::size_t matched_index, SIMDJSON_IMPLEMENTATION::ondemand::value field_value) -> error_code {
      const std::size_t field_index = key_fields[matched_index];
      if (seen_field[field_index]) { return SUCCESS; }
      seen_field[field_index] = true;
      return key_selector_reflection_detail::deserialize_field_at(field_index, field_value, out);
    });
    if (walk_error) { return walk_error; }
    // Required members must be present: a missing one is reported as
    // NO_SUCH_FIELD, mirroring the ordered obj[key] path. Optional and defaulted
    // members may be absent.
    return key_selector_reflection_detail::handle_missing_fields(seen_field, out);
  }
  }
#endif // SIMDJSON_DISABLE_KEY_SELECTOR_REFLECTION
  }
  }
}

// Support for enum deserialization - deserialize from string representation using
// expand approach from P2996R12. The accepted strings are the enumerator's JSON key
// (see rename and rename_all) and its aliases.
template <typename T, typename ValT>
  requires(std::is_enum_v<T>)
error_code tag_invoke(deserialize_tag, ValT &val, T &out) noexcept {
#if SIMDJSON_STATIC_REFLECTION
  std::string_view str;
  SIMDJSON_TRY(val.get_string().get(str));
  static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^T));
  template for (constexpr auto enum_val : enumerators) {
    template for (constexpr const char *key : std::define_static_array(key_selector_reflection_detail::accepted_keys_of(enum_val))) {
      if (str == std::string_view(key)) {
        out = [:enum_val:];
        return SUCCESS;
      }
    }
  };

  return INCORRECT_TYPE;
#else
  // Fallback: deserialize as integer if reflection not available
  std::underlying_type_t<T> int_val;
  SIMDJSON_TRY(val.get(int_val));
  out = static_cast<T>(int_val);
  return SUCCESS;
#endif
}

#endif // SIMDJSON_STATIC_REFLECTION

} // namespace simdjson

#endif // SIMDJSON_ONDEMAND_DESERIALIZE_H
#endif // SIMDJSON_SUPPORTS_CONCEPTS

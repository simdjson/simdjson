#ifndef SIMDJSON_GENERIC_BUILDER_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_GENERIC_BUILDER_H
#include "simdjson/generic/builder/json_string_builder.h"
#include "simdjson/concepts.h"
#include "simdjson/annotations.h"
#include "simdjson/internal/json_escape.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE
#if SIMDJSON_STATIC_REFLECTION

#include <array>
#include <charconv>
#include <cstring>
#include <exception>
#include <meta>
#include <memory>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>
// #include <static_reflection> // for std::define_static_string - header not available yet

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace builder {

// Forward-declare helpers defined in json_string_builder-inl.h so the
// writer-based atom code below can call them (the -inl.h is not yet
// included at the point this header is parsed; without these forwards,
// name lookup falls back to the wrong outer namespace).
namespace internal {
using simdjson::internal::write_uint;
simdjson_inline char *write_double(char *p, double v) noexcept;
} // namespace internal

SIMDJSON_PUSH_DISABLE_WARNINGS
SIMDJSON_DISABLE_GCC_WARNING(-Warray-bounds)
#if !defined(__clang__)
SIMDJSON_DISABLE_GCC_WARNING(-Wstringop-overflow)
#endif

// =============================================================
// `writer`: position-as-local hot-path writer used by the reflection
// atom code below. Holds the buffer pointer, write position and
// capacity in three fields that, once `writer` itself is a stack-local
// in the caller and all atom() functions are inlined, become true
// register-resident locals after SROA. Glaze achieves the same effect
// by passing `B&& b, auto&& ix` through every helper. Holding `pos`
// in a register (rather than as a member of string_builder) is what
// breaks the strict-aliasing penalty on every char* write through the
// buffer, which forces a reload of `b.position` and `b.capacity`
// after every byte.
//
// basic_writer<false> (below) is the unchecked variant: the caller has
// already reserved enough capacity for everything the write chain can
// produce (see bound_detail::size_bound), so ensure() compiles away.
// =============================================================
template <bool Checked>
struct basic_writer {
  static constexpr bool checked = Checked;
  char *ptr;        // buffer pointer (refreshed after a grow)
  size_t pos;       // write position (local)
  size_t cap;       // capacity (refreshed after a grow)
  string_builder &sb;  // back-ref for grow / sync

  // Snapshot string_builder state into a writer for the duration of
  // a write chain.
  simdjson_really_inline basic_writer(string_builder &builder) noexcept
      : ptr(builder.unsafe_data())
      , pos(builder.unsafe_position())
      , cap(builder.unsafe_capacity())
      , sb(builder) {}

  // Write the local position back to the underlying string_builder.
  // Caller is responsible for invoking before the writer is dropped
  // (otherwise data is lost). Idempotent.
  simdjson_really_inline void sync() noexcept {
    sb.unsafe_set_position(pos);
  }

  // Ensure at least `n` more bytes of free capacity. Grows the
  // underlying buffer if needed (rare path). Returns false on
  // allocation failure.
  simdjson_really_inline bool ensure(size_t n) noexcept {
    // pos <= cap, and cap is the size of a live allocation, so pos + n
    // cannot wrap when n is a small constant or a compile-time length.
    // Callers passing a size derived from input (the string atoms) must
    // bound it against pos themselves. Keep the `pos + n <= cap` form:
    // `n <= cap - pos` is measurably slower once the serializer is inlined.
    if (simdjson_likely(pos + n <= cap)) { return true; }
    return grow_slow(n);
  }

  simdjson_really_inline char *cursor() const noexcept { return ptr + pos; }
  simdjson_really_inline void advance(size_t n) noexcept { pos += n; }
  simdjson_really_inline void set_cursor(char *p) noexcept { pos = static_cast<size_t>(p - ptr); }
  simdjson_really_inline void put(char c) noexcept { ptr[pos++] = c; }
  simdjson_really_inline void put_bytes(const char *src, size_t copy_len, size_t adv_len) noexcept {
    std::memcpy(ptr + pos, src, copy_len);
    pos += adv_len;
  }

  simdjson_never_inline bool grow_slow(size_t n) noexcept {
    // Detect overflow.
    // This is pedantic except maybe on 32-bit targets.
    if (simdjson_unlikely(pos + n < pos)) return false;
    sb.unsafe_set_position(pos);
    // even if 2*capacity overflows, the (std::max) below will pick the needed value,
    // so we do not need a separate overflow check here.
    if (!sb.unsafe_grow((std::max)(cap * 2, pos + n))) {
      // The string_builder freed its buffer and is now invalid (null buffer,
      // zero capacity and position). Mirror that state so that every later
      // ensure() fails too: callers only return from the current atom, and
      // their callers keep writing.
      ptr = nullptr;
      pos = 0;
      cap = 0;
      return false;
    }
    ptr = sb.unsafe_data();
    cap = sb.unsafe_capacity();
    return true;
  }
};

// The unchecked writer writes into a raw buffer that the caller sized with
// serialized_size_bound: it never grows and needs no string_builder. Keeping a
// single write pointer instead of a base+offset pair avoids recomputing
// base+offset and end-base around every write_uint / write_string_escaped call.
template <>
struct basic_writer<false> {
  static constexpr bool checked = false;
  char *cur;

  simdjson_really_inline explicit basic_writer(char *buffer) noexcept
      : cur(buffer) {}
  simdjson_really_inline basic_writer(char *buffer, size_t position) noexcept
      : cur(buffer + position) {}

  simdjson_really_inline bool ensure(size_t) const noexcept { return true; }
  simdjson_really_inline char *cursor() const noexcept { return cur; }
  simdjson_really_inline void advance(size_t n) noexcept { cur += n; }
  simdjson_really_inline void set_cursor(char *p) noexcept { cur = p; }
  simdjson_really_inline void put(char c) noexcept { *cur++ = c; }
  simdjson_really_inline void put_bytes(const char *src, size_t copy_len, size_t adv_len) noexcept {
    std::memcpy(cur, src, copy_len);
    cur += adv_len;
  }
};

using writer = basic_writer<true>;
using unchecked_writer = basic_writer<false>;

// Bytes reserved past the size bound for an unchecked writer: it may then
// write a little past the end of what it produces (e.g., copy keys as whole
// 16-byte blocks).
inline constexpr size_t unchecked_slack = 64;

// === Helper: invoke a string_builder member that writes variable-length
// content (escape_and_append_with_quotes etc), syncing the writer's local
// state before the call and reloading after. Used for string fields where
// rewriting the entire SIMD escape path through the writer would be a much
// bigger refactor. f may be user code (a with<Adapter> serializer) that
// throws: the exception then propagates to the caller.
template <class W, class F>
simdjson_really_inline void call_through_string_builder(W &w, F &&f) noexcept(noexcept(f(w.sb))) {
  w.sync();
  f(w.sb);
  w.ptr = w.sb.unsafe_data();
  w.pos = w.sb.unsafe_position();
  w.cap = w.sb.unsafe_capacity();
}

// Helpers implementing the serialization side of the annotations (see
// simdjson/annotations.h) for reflected structures.
namespace annotation_detail {

// A member is serialized unless it is annotated with skip or skip_serializing.
consteval bool is_serialized_member(std::meta::info dm) {
  return !simdjson::detail::has_annotation(dm, ^^simdjson::detail::skip_tag)
      && !simdjson::detail::has_annotation(dm, ^^simdjson::detail::skip_serializing_tag);
}

// Whether atom() can write a T: a string, a number, an enum, a structure, a
// type with a custom serializer, or an optional, smart pointer, map or
// container of such a type.
template <class T>
consteval bool has_writer() {
  if constexpr (require_custom_serialization<T> || std::is_same_v<T, std::string> ||
                std::is_same_v<T, std::string_view> || std::is_same_v<T, const char *> ||
                std::is_arithmetic_v<T> || std::is_enum_v<T>) {
    return true;
  } else if constexpr (concepts::optional_type<T> || concepts::smart_pointer<T>) {
    return has_writer<std::remove_cvref_t<decltype(*std::declval<const T &>())>>();
  } else if constexpr (concepts::string_view_keyed_map<T>) {
    return has_writer<std::remove_cvref_t<typename T::mapped_type>>();
  } else if constexpr (concepts::container_but_not_string<T> || concepts::appendable_containers<T>) {
    return std::is_class_v<T> && has_writer<std::remove_cvref_t<std::ranges::range_value_t<T>>>();
  } else {
    return std::is_class_v<T>;
  }
}

// Whether the member dm can be written, by atom() or by the serialize function
// of its with<Adapter> annotation. If not, compilation fails with a message
// that names the member and its type.
template <std::meta::info dm>
consteval bool member_has_writer() {
  using member_type = std::remove_cvref_t<typename [: std::meta::type_of(dm) :]>;
  constexpr std::meta::info with_type = simdjson::detail::annotation_of_template(dm, ^^simdjson::detail::with_t);
  constexpr bool ok = [] {
    if constexpr (with_type != std::meta::info{}) {
      using adapter = typename [: with_type :]::adapter;
      if constexpr (requires(string_builder &b, const member_type &value) { adapter::serialize(b, value); }) {
        return true;
      }
    }
    return has_writer<member_type>();
  }();
  static_assert(ok, std::string("simdjson builder: no JSON writer for member ") +
                    std::string(std::meta::display_string_of(dm)) + " of type " +
                    std::string(std::meta::display_string_of(std::meta::type_of(dm))));
  return ok;
}

template <class T>
inline constexpr auto cached_data_members = std::define_static_array(
    std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()));

template <class Target, class T, class... Visiting>
consteval bool members_reach(std::vector<std::meta::info> &visited_bases);

// Whether a value of type T may hold a value of type Target, directly or
// through optionals, smart pointers, containers and members. Visiting lists
// the structures being searched, so that the search terminates.
template <class Target, class T, class... Visiting>
consteval bool reaches(std::vector<std::meta::info> &visited_bases) {
  if constexpr (std::is_same_v<T, Target>) {
    return true;
  } else if constexpr ((std::is_same_v<T, Visiting> || ...) || require_custom_serialization<T> ||
                       std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view>) {
    return false;
  } else if constexpr (concepts::optional_type<T> || concepts::smart_pointer<T>) {
    return reaches<Target, std::remove_cvref_t<decltype(*std::declval<const T &>())>, Visiting...>(visited_bases);
  } else if constexpr (concepts::string_view_keyed_map<T>) {
    return reaches<Target, std::remove_cvref_t<typename T::mapped_type>, Visiting...>(visited_bases);
  } else if constexpr (concepts::container_but_not_string<T> || concepts::appendable_containers<T>) {
    return reaches<Target, std::remove_cvref_t<std::ranges::range_value_t<T>>, Visiting...>(visited_bases);
  } else if constexpr (std::is_class_v<T>) {
    return members_reach<Target, T, Visiting...>(visited_bases);
  } else {
    return false;
  }
}

template <class Target, class T, class... Visiting>
consteval bool members_reach(std::vector<std::meta::info> &visited_bases) {
  bool found = false;
  template for (constexpr auto base : std::define_static_array(
      std::meta::bases_of(^^T, std::meta::access_context::unchecked()))) {
    if constexpr (std::meta::is_public(base)) {
      constexpr std::meta::info base_key = std::meta::dealias(std::meta::type_of(base));
      bool already_visited = false;
      for (std::meta::info visited : visited_bases) {
        if (visited == base_key) { already_visited = true; break; }
      }
      if (!already_visited) {
        visited_bases.push_back(base_key);
        using base_type = typename [: base_key :];
        found = found || reaches<Target, std::remove_cvref_t<base_type>, T, Visiting...>(visited_bases);
      }
    }
  };
  template for (constexpr auto dm : cached_data_members<T>) {
    if constexpr (is_serialized_member(dm)) {
      found = found || reaches<Target, std::remove_cvref_t<decltype(std::declval<const T &>().[:dm:])>, T, Visiting...>(visited_bases);
    }
  };
  return found;
}

// Whether the structure T may contain itself, as in
// struct Rule { std::unique_ptr<Rule> subrule; }. Serializing such a type
// recurses at runtime, which simdjson_really_inline functions cannot do.
template <class T>
consteval bool is_recursive() {
  std::vector<std::meta::info> visited_bases;
  return members_reach<T, T>(visited_bases);
}

template <class T>
inline constexpr bool is_recursive_v = is_recursive<T>();

// False when the member has a skip_serializing_if<pred> annotation and
// pred(value) is true.
template <auto dm, typename V>
simdjson_really_inline bool should_serialize([[maybe_unused]] const V &value) {
  constexpr std::meta::info skip_if_type = simdjson::detail::annotation_of_template(dm, ^^simdjson::detail::skip_serializing_if_t);
  if constexpr (skip_if_type != std::meta::info{}) {
    using skip_if = typename [: skip_if_type :];
    if constexpr (std::is_volatile_v<V> && (std::is_scalar_v<V> || std::is_enum_v<V>)) {
      const std::remove_cv_t<V> copy = value;
      return !skip_if::predicate(copy);
    } else {
      return !skip_if::predicate(value);
    }
  } else {
    return true;
  }
}

// True when T can be flattened: a structure serialized member by member.
template <class T>
constexpr bool flattenable_type =
    !concepts::container_but_not_string<T> && !concepts::string_view_keyed_map<T> &&
    !concepts::appendable_containers<T> && !concepts::optional_type<T> &&
    !concepts::smart_pointer<T> && !std::is_same_v<T, std::string> &&
    !std::is_same_v<T, std::string_view> && !require_custom_serialization<T>;

// A field is a data member reached through base specifiers and members (a base,
// a flatten member, or the leaf). Splicing a step yields the subobject, so
// get() chains through the path unchanged. Serialization traverses public bases
// only; non-public bases are skipped.
template <std::meta::info First, std::meta::info... Rest>
struct member_path {
  // The data member holding the value; its annotations drive serialization.
  static constexpr std::meta::info leaf = [] {
    std::meta::info steps[] = {First, Rest...};
    return steps[sizeof...(Rest)];
  }();
  // A bit-field cannot bind to a reference, so a bit-field leaf is returned by
  // value. Other leaves are returned by const reference.
  static constexpr bool leaf_is_bit_field = std::meta::is_bit_field(leaf);
  using leaf_type = typename [: std::meta::type_of(leaf) :];
  using get_result_t = std::conditional_t<
      leaf_is_bit_field,
      std::remove_cv_t<leaf_type>,
      const std::remove_reference_t<leaf_type> &>;
  template <typename T>
  static simdjson_really_inline constexpr get_result_t get(const T &obj) noexcept {
    if constexpr (sizeof...(Rest) == 0) {
      return obj.[:First:];
    } else {
      return member_path<Rest...>::get(obj.[:First:]);
    }
  }
};

// Validate a member annotated with flatten and return its structure type.
template <std::meta::info dm>
consteval std::meta::info flatten_member_type() {
  constexpr std::meta::info flattened = simdjson::detail::flattened_type(dm);
  static_assert(std::meta::is_class_type(flattened),
                "simdjson::flatten requires a member of class type");
  using flattened_type_t = typename [: flattened :];
  static_assert(flattenable_type<std::remove_cvref_t<flattened_type_t>>,
                "simdjson::flatten requires a member whose type is a structure serialized member by member");
  return flattened;
}

// Collect fields in atom_fields order: public bases first in base-clause DFS
// (each base type once; first occurrence wins), then own members. flatten
// expands in place and starts its own base traversal.
template <class T>
consteval void append_serialization_fields(std::vector<std::meta::info> &prefix,
                                           std::vector<std::meta::info> &visited_bases,
                                           std::vector<std::meta::info> &fields) {
  template for (constexpr auto base : std::define_static_array(
      std::meta::bases_of(^^T, std::meta::access_context::unchecked()))) {
    if constexpr (std::meta::is_public(base)) {
      using base_type = typename [: std::meta::dealias(std::meta::type_of(base)) :];
      constexpr std::meta::info base_key = std::meta::dealias(std::meta::type_of(base));
      bool already_visited = false;
      for (std::meta::info visited : visited_bases) {
        if (visited == base_key) { already_visited = true; break; }
      }
      if (!already_visited) {
        visited_bases.push_back(base_key);
        prefix.push_back(std::meta::reflect_constant(base));
        append_serialization_fields<std::remove_cvref_t<base_type>>(prefix, visited_bases, fields);
        prefix.pop_back();
      }
    }
  };
  template for (constexpr auto dm : cached_data_members<T>) {
    if constexpr (is_serialized_member(dm)) {
      prefix.push_back(std::meta::reflect_constant(dm));
      if constexpr (simdjson::detail::has_annotation(dm, ^^simdjson::detail::flatten_tag)) {
        using flattened = typename [: flatten_member_type<dm>() :];
        std::vector<std::meta::info> flattened_bases;
        append_serialization_fields<std::remove_cvref_t<flattened>>(prefix, flattened_bases, fields);
      } else {
        fields.push_back(std::meta::substitute(^^member_path, prefix));
      }
      prefix.pop_back();
    }
  };
}

// The fields serialized for T, in output order. A transparent root serializes
// only its single member (see atom_object); a transparent annotation on a base
// type is not applied while traversing bases.
template <class T>
consteval std::vector<std::meta::info> serialization_fields() {
  std::vector<std::meta::info> fields;
  std::vector<std::meta::info> prefix;
  std::vector<std::meta::info> visited_bases;
  if constexpr (simdjson::detail::has_annotation(^^T, ^^simdjson::detail::transparent_tag)) {
    constexpr std::meta::info dm = simdjson::detail::transparent_member(^^T);
    prefix.push_back(std::meta::reflect_constant(dm));
    fields.push_back(std::meta::substitute(^^member_path, prefix));
  } else {
    append_serialization_fields<T>(prefix, visited_bases, fields);
  }
  return fields;
}

// A repeated JSON key among the fields serialized for a structure.
struct duplicate_serialized_key {
  bool found;
  std::meta::info type;
  std::string_view key;
  std::meta::info first_path;
  std::meta::info path;
};

// The first repeated primary JSON key among field paths (json_key_name;
// aliases are not emitted).
consteval duplicate_serialized_key find_duplicate_serialized_key(
    std::meta::info type, const std::vector<std::meta::info> &fields) {
  struct seen_key {
    std::string_view key;
    std::meta::info path;
  };
  std::vector<seen_key> keys;
  for (std::meta::info path : fields) {
    std::meta::info leaf = std::meta::extract<std::meta::info>(
        std::meta::template_arguments_of(path).back());
    std::string_view key = simdjson::detail::json_key_name(leaf);
    for (const seen_key &previous : keys) {
      if (previous.key == key) { return {true, type, key, previous.path, path}; }
    }
    keys.push_back({key, path});
  }
  return {false, type, std::string_view{}, std::meta::info{}, std::meta::info{}};
}

consteval std::string duplicate_serialized_key_message(const duplicate_serialized_key &duplicate) {
  if (!duplicate.found) { return {}; }
  return std::string("simdjson builder: duplicate JSON key \"") +
      std::string(duplicate.key) +
      "\" in structure " + std::string(std::meta::display_string_of(duplicate.type)) +
      " (" + simdjson::detail::member_path_name(duplicate.type, duplicate.first_path) + " and " +
      simdjson::detail::member_path_name(duplicate.type, duplicate.path) + ")";
}

template <class T>
consteval bool serialized_keys_are_distinct() {
  constexpr duplicate_serialized_key duplicate =
      find_duplicate_serialized_key(^^T, serialization_fields<T>());
  static_assert(!duplicate.found, duplicate_serialized_key_message(duplicate));
  return true;
}

template <class T>
consteval auto make_cached_serialization_fields() {
  (void)serialized_keys_are_distinct<T>();
  return std::define_static_array(serialization_fields<T>());
}

// The serialized fields of T, computed once per type.
template <class T>
inline constexpr auto cached_serialization_fields = make_cached_serialization_fields<T>();

// Each flatten member on the serialization or extract paths, as a member_path
// ending at that member, including flatten members with no serialized leaves.
template <class T, bool Extract>
consteval void append_flatten_ancestor_paths(std::vector<std::meta::info> &prefix,
                                             std::vector<std::meta::info> &visited_bases,
                                             std::vector<std::meta::info> &paths) {
  template for (constexpr auto base : std::define_static_array(
      std::meta::bases_of(^^T, std::meta::access_context::unchecked()))) {
    if constexpr (std::meta::is_public(base)) {
      constexpr std::meta::info base_key = std::meta::dealias(std::meta::type_of(base));
      bool already_visited = false;
      for (std::meta::info visited : visited_bases) {
        if (visited == base_key) { already_visited = true; break; }
      }
      if (!already_visited) {
        visited_bases.push_back(base_key);
        using base_type = typename [: base_key :];
        prefix.push_back(std::meta::reflect_constant(base));
        append_flatten_ancestor_paths<std::remove_cvref_t<base_type>, Extract>(prefix, visited_bases, paths);
        prefix.pop_back();
      }
    }
  };
  template for (constexpr auto dm : cached_data_members<T>) {
    if constexpr (Extract ? simdjson::detail::is_extractable_member(dm, false) : is_serialized_member(dm)) {
      prefix.push_back(std::meta::reflect_constant(dm));
      if constexpr (simdjson::detail::has_annotation(dm, ^^simdjson::detail::flatten_tag)) {
        paths.push_back(std::meta::substitute(^^member_path, prefix));
        using flattened = typename [: flatten_member_type<dm>() :];
        std::vector<std::meta::info> flattened_bases;
        append_flatten_ancestor_paths<std::remove_cvref_t<flattened>, Extract>(prefix, flattened_bases, paths);
      }
      prefix.pop_back();
    }
  };
}

template <class T, bool Extract>
consteval std::vector<std::meta::info> flatten_ancestor_paths() {
  std::vector<std::meta::info> prefix;
  std::vector<std::meta::info> visited_bases;
  std::vector<std::meta::info> paths;
  append_flatten_ancestor_paths<T, Extract>(prefix, visited_bases, paths);
  return paths;
}

template <class T>
inline constexpr auto cached_flatten_ancestor_paths =
    std::define_static_array(flatten_ancestor_paths<T, false>());

template <class Fields>
consteval std::vector<std::size_t> flatten_ancestor_indices(std::meta::info field, const Fields &paths) {
  std::vector<std::size_t> indices;
  std::vector<std::meta::info> steps = std::meta::template_arguments_of(field);
  std::vector<std::meta::info> prefix;
  for (std::size_t i = 0; i < steps.size(); ++i) {
    std::meta::info step = std::meta::extract<std::meta::info>(steps[i]);
    prefix.push_back(std::meta::reflect_constant(step));
    if (i + 1 < steps.size() && std::meta::is_nonstatic_data_member(step)) {
      std::meta::info path = std::meta::substitute(^^member_path, prefix);
      for (std::size_t index = 0; index < paths.size(); ++index) {
        if (paths[index] == path) { indices.push_back(index); break; }
      }
    }
  }
  return indices;
}

// Evaluate a flatten member's skip_serializing_if predicate once per group:
// state 0 = unknown, 1 = serialize, 2 = skip.
template <class T, std::meta::info FieldPath, std::size_t N>
simdjson_really_inline bool flatten_ancestors_should_serialize(
    const T &t, std::array<unsigned char, N> &state) {
  template for (constexpr std::size_t index : std::define_static_array(
      flatten_ancestor_indices(FieldPath, cached_flatten_ancestor_paths<T>))) {
    using step = [: cached_flatten_ancestor_paths<T>[index] :];
    if (state[index] == 0) {
      state[index] = should_serialize<step::leaf>(step::get(t)) ? 1 : 2;
    }
    if (state[index] == 2) { return false; }
  }
  return true;
}

template <class T, std::size_t N>
simdjson_really_inline void finish_flatten_ancestors_should_serialize(
    const T &t, std::array<unsigned char, N> &state) {
  [[maybe_unused]] std::size_t index = 0;
  template for (constexpr auto ancestor_path : cached_flatten_ancestor_paths<T>) {
    if (state[index] == 0 && flatten_ancestors_should_serialize<T, ancestor_path>(t, state)) {
      using step = [: ancestor_path :];
      state[index] = should_serialize<step::leaf>(step::get(t)) ? 1 : 2;
    }
    ++index;
  }
}

// Serialize a member value, through its with<Adapter> annotation when the
// adapter provides a serialize function.
template <auto dm, class W, typename V>
simdjson_really_inline void atom_member(W &w, const V &value) {
  if constexpr (std::is_volatile_v<V> && (std::is_scalar_v<V> || std::is_enum_v<V>)) {
    const std::remove_cv_t<V> copy = value;
    atom_member<dm>(w, copy);
  } else {
    constexpr std::meta::info with_type = simdjson::detail::annotation_of_template(dm, ^^simdjson::detail::with_t);
    if constexpr (!member_has_writer<dm>()) {
      (void)w;
      (void)value;
    } else if constexpr (with_type != std::meta::info{}) {
      using adapter = typename [: with_type :]::adapter;
      if constexpr (requires(string_builder &b) { adapter::serialize(b, value); }) {
        call_through_string_builder(w, [&](string_builder &b) { adapter::serialize(b, value); });
      } else {
        atom(w, value);
      }
    } else {
      atom(w, value);
    }
  }
}

// One escaped member key, shared by atom_fields and fields_bound.
template <auto dm>
struct atom_key {
  // With -fsanitize=undefined, GCC does not accept that a std::string is built
  // from a pointer to a static string in a constant expression (the pointer is
  // compared with nullptr), so the keys below are built from this function.
  static consteval std::string escaped() {
    return constevalutil::consteval_to_quoted_escaped(simdjson::get_json_key_name<dm>());
  }
  static constexpr size_t first_key_len = escaped().size() + 1; // the colon
  static constexpr size_t rest_key_len = first_key_len + 1; // the leading comma
  static constexpr size_t first_padded_len = constevalutil::padded_key_length(first_key_len);
  static constexpr size_t rest_padded_len = constevalutil::padded_key_length(rest_key_len);
  static constexpr const char *first = std::define_static_string(
      escaped() + ":" + std::string(first_padded_len - first_key_len, '\0'));
  static constexpr const char *rest = std::define_static_string(
      "," + escaped() + ":" + std::string(rest_padded_len - rest_key_len, '\0'));
};

template <auto enum_val>
inline constexpr const char *cached_enum_key = std::define_static_string(
    constevalutil::consteval_to_quoted_escaped(simdjson::get_json_key_name<enum_val>()));

// Write the "key":value pairs of the members of t (without the braces), each
// preceded by a comma unless it is the first one. The fields of a member
// annotated with flatten are written in its place, and inherited fields come
// before t's own fields (see serialization_fields).
template <class W, class T>
simdjson_really_inline void atom_fields(W &w, const T &t, bool &first) {
  // Per-field block: ensure key+value worst case, then write key + value
  // through the writer's local pos. For arithmetic fields, the integer
  // write happens directly via write_uint on w.ptr+w.pos, so pos
  // never round-trips through memory.
  std::array<unsigned char, cached_flatten_ancestor_paths<T>.size()> state{};
  template for (constexpr auto path : cached_serialization_fields<T>) {
    using field = [: path :];
    if (flatten_ancestors_should_serialize<T, path>(t, state) &&
        should_serialize<field::leaf>(field::get(t))) {
      // Copy the key as whole 16-byte blocks from a zero-padded copy (one
      // load and one store); ensure() reserves the padded length, and the
      // unchecked writer has slack past its bound. Prior related work:
      // jsonifier copies a power-of-two padded key and advances the cursor
      // by the real length (serialize_impl.hpp, packed_blitter,
      // https://github.com/nihilai-collective/Jsonifier).
      using key = atom_key<field::leaf>;
      if (!w.ensure(key::rest_padded_len)) { return; }
      if (first) {
        w.put_bytes(key::first, key::first_padded_len, key::first_key_len);
      } else {
        w.put_bytes(key::rest, key::rest_padded_len, key::rest_key_len);
      }
      first = false;
      atom_member<field::leaf>(w, field::get(t));
    }
  };
  finish_flatten_ancestors_should_serialize(t, state);
}

} // namespace annotation_detail

template <class W, class T>
  requires(concepts::container_but_not_string<T> && !require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &t) {
  auto it = t.begin();
  auto end = t.end();
  if (it == end) {
    if (!w.ensure(2)) return;
    w.put_bytes("[]", 2, 2);
    return;
  }
  if (!w.ensure(1)) return;
  w.put('[');
  atom(w, *it);
  ++it;
  for (; it != end; ++it) {
    if (!w.ensure(1)) return;
    w.put(',');
    atom(w, *it);
  }
  if (!w.ensure(1)) return;
  w.put(']');
}

template <class W, class T>
  requires(std::is_same_v<T, std::string> ||
           std::is_same_v<T, std::string_view> ||
           std::is_same_v<T, const char *> ||
           std::is_same_v<T, char>)
simdjson_really_inline constexpr void atom(W &w, const T &t) {
  // Inline the escape path through the writer so we never round-trip
  // pos through memory for string fields (Twitter is dominated by
  // these -- sync/reload around each string was a real cost).
  std::string_view input;
  if constexpr (std::is_same_v<T, char>) {
    input = std::string_view(&t, 1);
  } else {
    input = std::string_view(t);
  }
  // Worst-case escape: every byte expands to \uXXXX (6 chars), plus 2 quotes.
  // Guard against w.pos + 2 + 6 * input.size() wrapping for huge inputs -- if
  // it wrapped to a small value, ensure() would spuriously succeed and the
  // subsequent escape would overflow the buffer. max - w.pos cannot wrap, and
  // size < (max - pos) / 6 implies pos + 6 * size + 6 <= max.
  // Note that this is pedantic except maybe on 32-bit targets.
  if constexpr (W::checked) {
    if (simdjson_unlikely(input.size() >= ((std::numeric_limits<size_t>::max)() - w.pos) / 6)) { return; }
    if (!w.ensure(2 + 6 * input.size())) { return; }
  }
  w.put('"');
  w.advance(write_string_escaped(input, w.cursor()));
  w.put('"');
}

template <class W, concepts::string_view_keyed_map T>
  requires(!require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &m) {
  if (m.empty()) {
    if (!w.ensure(2)) return;
    w.put_bytes("{}", 2, 2);
    return;
  }
  if (!w.ensure(1)) return;
  w.put('{');
  bool first = true;
  for (const auto& [key, value] : m) {
    if (!first) {
      if (!w.ensure(1)) return;
      w.put(',');
    }
    first = false;
    // Keys must be convertible to string_view per the concept.
    std::string_view key_sv(key);
    // Guard against w.pos + 3 + 6 * key_sv.size() wrapping for huge keys, if
    // it wrapped to a small value, ensure() would spuriously succeed and the
    // subsequent escape would overflow the buffer. max - w.pos cannot wrap, and
    // size < (max - pos) / 6 implies pos + 6 * size + 6 <= max.
    // Note that this is pedantic except maybe on 32-bit targets.
    if constexpr (W::checked) {
      if (simdjson_unlikely(key_sv.size() >= ((std::numeric_limits<size_t>::max)() - w.pos) / 6)) { return; }
      if (!w.ensure(2 + 6 * key_sv.size() + 1)) { return; }
    }
    w.put('"');
    w.advance(write_string_escaped(key_sv, w.cursor()));
    w.put('"');
    w.put(':');
    atom(w, value);
  }
  if (!w.ensure(1)) return;
  w.put('}');
}


template<class W, typename number_type,
         typename = typename std::enable_if<std::is_arithmetic<number_type>::value && !std::is_same_v<number_type, char>>::type>
simdjson_really_inline constexpr void atom(W &w, const number_type t) {
  static_assert(sizeof(number_type) <= sizeof(uint64_t),
                "Integers wider than 64 bits are not supported");
  // Booleans / floats: defer to string_builder (rare path; keeps writer hot
  // path free of float-formatter machinery). For integers, write directly
  // via write_uint using local pos.
  if constexpr (std::is_same_v<number_type, bool>) {
    if (t) {
      if (!w.ensure(4)) return;
      w.put_bytes("true", 4, 4);
    } else {
      if (!w.ensure(5)) return;
      w.put_bytes("false", 5, 5);
    }
  } else if constexpr (std::is_floating_point_v<number_type>) {
    if constexpr (W::checked) {
      call_through_string_builder(w, [&](string_builder &b) { b.append(t); });
    } else {
      w.set_cursor(internal::write_double(w.cursor(), double(t)));
    }
  } else if constexpr (std::is_unsigned_v<number_type>) {
    if (!w.ensure(20)) return;
    w.set_cursor(internal::write_uint(w.cursor(), static_cast<uint64_t>(t)));
  } else {
    // signed integral
    if (!w.ensure(20)) return;
    using U = typename std::make_unsigned<number_type>::type;
    bool negative = t < 0;
    U pv = negative ? U(0) - static_cast<U>(t) : static_cast<U>(t);
    char *p = w.cursor();
    *p = '-';
    p += negative;
    w.set_cursor(internal::write_uint(p, static_cast<uint64_t>(pv)));
  }
}

namespace annotation_detail {

template <class W, class T>
simdjson_really_inline void atom_object(W &w, const T &t) {
  if constexpr (simdjson::detail::has_annotation(^^T, ^^simdjson::detail::transparent_tag)) {
    // A transparent structure is serialized as its single member.
    constexpr auto dm = simdjson::detail::transparent_member(^^T);
    atom_member<dm>(w, t.[:dm:]);
  } else {
    bool first = true;
    if (!w.ensure(1)) { return; }
    w.put('{');
    atom_fields(w, t, first);
    if (!w.ensure(1)) { return; }
    w.put('}');
  }
}

template <class W, class T>
void atom_object_outlined(W &w, const T &t) {
  atom_object(w, t);
}

} // namespace annotation_detail

template <class W, class T>
  requires(std::is_class_v<T> && !concepts::container_but_not_string<T> &&
           !concepts::string_view_keyed_map<T> &&
           !concepts::optional_type<T> &&
           !concepts::smart_pointer<T> &&
           !concepts::appendable_containers<T> &&
           !std::is_same_v<T, std::string> &&
           !std::is_same_v<T, std::string_view> &&
           !std::is_same_v<T, const char*> &&
           !std::is_same_v<T, char> && !require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &t) {
  if constexpr (annotation_detail::is_recursive_v<T>) {
    // Break the cycle of simdjson_really_inline calls.
    annotation_detail::atom_object_outlined(w, t);
  } else {
    annotation_detail::atom_object(w, t);
  }
}

// Support for optional types (std::optional, etc.)
template <class W, concepts::optional_type T>
  requires(!require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &opt) {
  if (opt) {
    atom(w, opt.value());
  } else {
    if (!w.ensure(4)) return;
    w.put_bytes("null", 4, 4);
  }
}

// Support for smart pointers (std::unique_ptr, std::shared_ptr, etc.)
template <class W, concepts::smart_pointer T>
  requires(!require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &ptr) {
  if (ptr) {
    atom(w, *ptr);
  } else {
    if (!w.ensure(4)) return;
    w.put_bytes("null", 4, 4);
  }
}

// Support for enums - serialize as string representation using expand approach from P2996R12
template <class W, typename T>
  requires(std::is_enum_v<T> && !require_custom_serialization<T>)
simdjson_really_inline void atom(W &w, const T &e) {
#if SIMDJSON_STATIC_REFLECTION
  static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^T));
  template for (constexpr auto enum_val : enumerators) {
    constexpr const char *enum_str = annotation_detail::cached_enum_key<enum_val>;
    constexpr size_t enum_str_len = std::char_traits<char>::length(enum_str);
    if (e == [:enum_val:]) {
      if (!w.ensure(enum_str_len)) return;
      w.put_bytes(enum_str, enum_str_len, enum_str_len);
      return;
    }
  };
  // Fallback to integer if enum value not found
  atom(w, static_cast<std::underlying_type_t<T>>(e));
#else
  // Fallback: serialize as integer if reflection not available
  atom(w, static_cast<std::underlying_type_t<T>>(e));
#endif
}

// Support for appendable containers that don't have operator[] (sets, etc.)
template <class W, concepts::appendable_containers T>
  requires(!concepts::container_but_not_string<T> && !concepts::string_view_keyed_map<T> &&
           !concepts::optional_type<T> && !concepts::smart_pointer<T> &&
           !std::is_same_v<T, std::string> &&
           !std::is_same_v<T, std::string_view> && !std::is_same_v<T, const char*> && !require_custom_serialization<T>)
simdjson_really_inline constexpr void atom(W &w, const T &container) {
  if (container.empty()) {
    if (!w.ensure(2)) return;
    w.put_bytes("[]", 2, 2);
    return;
  }
  if (!w.ensure(1)) return;
  w.put('[');
  bool first = true;
  for (const auto& item : container) {
    if (!first) {
      if (!w.ensure(1)) return;
      w.put(',');
    }
    first = false;
    atom(w, item);
  }
  if (!w.ensure(1)) return;
  w.put(']');
}

// =============================================================
// Size bound: an upper bound on the number of bytes that atom(w, t) writes.
// Computing it first lets append() reserve the capacity once and then run
// the whole write chain through an unchecked_writer, without a capacity
// check before every write. It mirrors the atom() overloads above.
//
// Prior related work: jsonifier sizes the document first, counting 6 bytes
// per string byte, resizes once to that bound plus slack, and writes with
// no capacity check on each store. to_json() does that resize through
// std::string::resize_and_overwrite. See serializer.hpp and
// serialize_impl.hpp in https://github.com/nihilai-collective/Jsonifier
// and https://nihilai-collective.net/serialization.
// =============================================================
namespace bound_detail {

// Whether size_bound covers everything that atom() writes for T: not when a
// member is serialized by a with<Adapter> serializer, which writes an unknown
// amount through the string_builder.
// Visiting lists the structures being checked, so that a recursive type
// (struct Node { std::unique_ptr<Node> next; }) does not recurse forever: a
// type already being visited adds nothing, its members get checked once.
template <class T, class... Visiting>
consteval bool is_bounded() {
  if constexpr ((std::is_same_v<T, Visiting> || ...)) {
    return true;
  } else if constexpr (require_custom_serialization<T>) {
    return false;
  } else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view> ||
                       std::is_same_v<T, const char *> || std::is_arithmetic_v<T> || std::is_enum_v<T>) {
    return true;
  } else if constexpr (concepts::optional_type<T> || concepts::smart_pointer<T>) {
    return is_bounded<std::remove_cvref_t<decltype(*std::declval<const T &>())>, Visiting...>();
  } else if constexpr (concepts::string_view_keyed_map<T>) {
    return is_bounded<std::remove_cvref_t<typename T::mapped_type>, Visiting...>();
  } else if constexpr (concepts::container_but_not_string<T> || concepts::appendable_containers<T>) {
    return is_bounded<std::remove_cvref_t<std::ranges::range_value_t<T>>, Visiting...>();
  } else {
    bool bounded = true;
    template for (constexpr auto path : annotation_detail::cached_serialization_fields<T>) {
      using field = [: path :];
      constexpr std::meta::info dm = field::leaf;
      if constexpr (!annotation_detail::member_has_writer<dm>() ||
                    simdjson::detail::annotation_of_template(dm, ^^simdjson::detail::with_t) != std::meta::info{}) {
        bounded = false;
      } else {
        using member_type = std::remove_cvref_t<typename [: std::meta::type_of(dm) :]>;
        bounded = bounded && is_bounded<member_type, T, Visiting...>();
      }
    };
    return bounded;
  }
}

template <class T>
inline constexpr bool is_bounded_v = is_bounded<T>();

template <class T>
consteval size_t enum_bound() {
  size_t bound = 20; // the integer fallback
  template for (constexpr auto enum_val : std::define_static_array(std::meta::enumerators_of(^^T))) {
    constexpr size_t len = std::char_traits<char>::length(annotation_detail::cached_enum_key<enum_val>);
    bound = (std::max)(bound, len);
  };
  return bound;
}

template <class T>
simdjson_really_inline size_t size_bound(const T &t) noexcept;

template <class T>
size_t size_bound_outlined(const T &t) noexcept;

// Bound for the "key":value pairs of a structure, commas included.
template <class T>
simdjson_really_inline size_t fields_bound(const T &t) noexcept {
  size_t bound = 0;
  template for (constexpr auto path : annotation_detail::cached_serialization_fields<T>) {
    using field = [: path :];
    constexpr size_t rest_key_len = annotation_detail::atom_key<field::leaf>::rest_key_len;
    bound += rest_key_len + size_bound(field::get(t));
  };
  return bound;
}

template <class T>
size_t fields_bound_outlined(const T &t) noexcept {
  return fields_bound(t);
}

template <class T>
simdjson_really_inline size_t size_bound([[maybe_unused]] const T &t) noexcept {
  if constexpr (std::is_same_v<T, char>) {
    return 2 + 6;
  } else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, std::string_view> ||
                       std::is_same_v<T, const char *>) {
    // Every byte may become \uXXXX, plus the quotes.
    return 2 + 6 * std::string_view(t).size();
  } else if constexpr (std::is_same_v<T, bool>) {
    return 5;
  } else if constexpr (std::is_floating_point_v<T>) {
    return simdjson::internal::to_chars_buffer_size;
  } else if constexpr (std::is_arithmetic_v<T>) {
    return 20;
  } else if constexpr (std::is_enum_v<T>) {
    return enum_bound<T>();
  } else if constexpr (concepts::optional_type<T> || concepts::smart_pointer<T>) {
    return t ? size_bound(*t) : 4;
  } else if constexpr (concepts::string_view_keyed_map<T>) {
    size_t bound = 2;
    for (const auto &[key, value] : t) {
      // comma, quotes, colon
      bound += 4 + 6 * std::string_view(key).size() + size_bound(value);
    }
    return bound;
  } else if constexpr (concepts::container_but_not_string<T> || concepts::appendable_containers<T>) {
    using value_type = std::remove_cvref_t<std::ranges::range_value_t<T>>;
    if constexpr (std::is_arithmetic_v<value_type> && !std::is_same_v<value_type, char>) {
      // A fixed bound per element: no need to visit them.
      return 2 + size_t(std::ranges::distance(t)) * (1 + size_bound(value_type{}));
    } else {
      size_t bound = 2;
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC novector // a vector loop is slower on short containers
#endif
#pragma GCC unroll 4
      for (const auto &item : t) {
        bound += 1 + size_bound(item);
      }
      return bound;
    }
  } else if constexpr (simdjson::detail::has_annotation(^^T, ^^simdjson::detail::transparent_tag)) {
    constexpr auto dm = simdjson::detail::transparent_member(^^T);
    if constexpr (annotation_detail::is_recursive_v<T>) {
      // Break the cycle of simdjson_really_inline calls.
      return size_bound_outlined(t.[:dm:]);
    } else {
      return size_bound(t.[:dm:]);
    }
  } else if constexpr (annotation_detail::is_recursive_v<T>) {
    // Break the cycle of simdjson_really_inline calls.
    return 2 + fields_bound_outlined(t);
  } else {
    return 2 + fields_bound(t);
  }
}

template <class T>
size_t size_bound_outlined(const T &t) noexcept {
  return size_bound(t);
}

} // namespace bound_detail

// Write t through an unchecked writer when its size bound is available,
// reserving that many bytes first, and through the checked writer otherwise.
template <class T>
simdjson_really_inline void append_bounded(string_builder &b, const T &t) {
  // On 32-bit systems, the bound could overflow: keep the checked writer.
  if constexpr (sizeof(size_t) >= 8 && bound_detail::is_bounded_v<T>) {
    const size_t bound = bound_detail::size_bound(t) + unchecked_slack;
    const size_t pos = b.unsafe_position();
    // The bound is a sum of in-memory sizes times a small constant: it cannot
    // overflow on a 64-bit system. Be pedantic elsewhere.
    if (sizeof(size_t) >= 8 || bound <= (std::numeric_limits<size_t>::max)() - pos) {
      const size_t cap = b.unsafe_capacity();
      // Grow geometrically so that many small appends stay amortized.
      if (pos + bound <= cap || b.unsafe_grow((std::max)(cap * 2, pos + bound))) {
        char *const base = b.unsafe_data();
        unchecked_writer w(base, pos);
        atom(w, t);
        b.unsafe_set_position(size_t(w.cursor() - base));
      }
      return;
    }
  }
  writer w(b);
  atom(w, t);
  w.sync();
}

// append() -- top-level entry. Each overload constructs a stack-local
// writer, runs atom(w, t) through the inlined call chain, then syncs
// the local position back into the string_builder.
template <class T>
  requires(std::is_arithmetic_v<T> && !std::is_same_v<T, char>)
simdjson_inline void append(string_builder &b, const T &t) {
  writer w(b);
  atom(w, t);
  w.sync();
}

template <class T>
  requires(std::is_same_v<T, std::string> ||
           std::is_same_v<T, std::string_view> ||
           std::is_same_v<T, const char *> ||
           std::is_same_v<T, char>)
simdjson_inline void append(string_builder &b, const T &t) {
  writer w(b);
  atom(w, t);
  w.sync();
}

template <concepts::optional_type T>
  requires(!require_custom_serialization<T>)
simdjson_inline void append(string_builder &b, const T &t) {
  append_bounded(b, t);
}

template <concepts::smart_pointer T>
  requires(!require_custom_serialization<T>)
simdjson_inline void append(string_builder &b, const T &t) {
  append_bounded(b, t);
}

template <concepts::appendable_containers T>
  requires(!concepts::container_but_not_string<T> && !concepts::string_view_keyed_map<T> &&
           !concepts::optional_type<T> && !concepts::smart_pointer<T> &&
           !std::is_same_v<T, std::string> &&
           !std::is_same_v<T, std::string_view> && !std::is_same_v<T, const char*> && !require_custom_serialization<T>)
simdjson_inline void append(string_builder &b, const T &t) {
  append_bounded(b, t);
}

template <concepts::string_view_keyed_map T>
  requires(!require_custom_serialization<T>)
simdjson_inline void append(string_builder &b, const T &t) {
  append_bounded(b, t);
}

// works for struct
template <class Z>
  requires(std::is_class_v<Z> && !concepts::container_but_not_string<Z> &&
           !concepts::string_view_keyed_map<Z> &&
           !concepts::optional_type<Z> &&
           !concepts::smart_pointer<Z> &&
           !concepts::appendable_containers<Z> &&
           !std::is_same_v<Z, std::string> &&
           !std::is_same_v<Z, std::string_view> &&
           !std::is_same_v<Z, const char*> &&
           !std::is_same_v<Z, char> && !require_custom_serialization<Z>)
simdjson_inline void append(string_builder &b, const Z &z) {
  append_bounded(b, z);
}

// works for container that have begin() and end() iterators
template <class Z>
  requires(concepts::container_but_not_string<Z> && !require_custom_serialization<Z>)
simdjson_inline void append(string_builder &b, const Z &z) {
  append_bounded(b, z);
}

template <class Z>
  requires (require_custom_serialization<Z>)
void append(string_builder &b, const Z &z) {
  b.append(z);
}


template <class Z>
simdjson_warn_unused error_code to_json(const Z &z, std::string &s, size_t initial_capacity = string_builder::DEFAULT_INITIAL_CAPACITY) {
  if constexpr (sizeof(size_t) >= 8 && bound_detail::is_bounded_v<Z>) {
    // Write straight into s, sized by the bound: no intermediate buffer, no copy.
    // Prior related work: jsonifier's serializeJson resizes once through
    // resize_and_overwrite (serializer.hpp).
    (void)initial_capacity;
    const size_t bound = bound_detail::size_bound(z) + unchecked_slack;
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    // resize_and_overwrite requires its callback not to throw. Catch an
    // exception from a predicate or serializer, let the resize finish with a
    // valid empty string, then rethrow it to the caller.
    std::exception_ptr failure;
    auto write = [&z, &failure](char *p) noexcept {
      try {
        unchecked_writer w(p);
        atom(w, z);
        return size_t(w.cursor() - p);
      } catch (...) {
        failure = std::current_exception();
        return size_t(0);
      }
    };
#else
    auto write = [&z](char *p) noexcept {
      unchecked_writer w(p);
      atom(w, z);
      return size_t(w.cursor() - p);
    };
#endif
#if defined(__cpp_lib_string_resize_and_overwrite) && __cpp_lib_string_resize_and_overwrite >= 202110L
    s.resize_and_overwrite(bound, [&write](char *p, size_t) noexcept { return write(p); });
#else
    s.resize(bound);
    s.resize(write(s.data()));
#endif
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    if (failure) { std::rethrow_exception(failure); }
#endif
    return SUCCESS;
  } else {
    string_builder b(initial_capacity);
    append(b, z);
    return b.move_to(s);
  }
}

template <class Z>
simdjson_warn_unused simdjson_result<std::string> to_json_string(const Z &z, size_t initial_capacity = string_builder::DEFAULT_INITIAL_CAPACITY) {
  std::string s;
  if(auto e = to_json(z, s, initial_capacity); e) { return e; }
  return s;
}

template <class Z>
string_builder& operator<<(string_builder& b, const Z& z) {
  append(b, z);
  return b;
}

namespace annotation_detail {

// Collect the fields extract_from can request from T: same base traversal as
// serialization. A flatten member contributes a request entry for its own key
// followed by its nested fields in place.
template <class T>
consteval void append_extract_entries(std::vector<std::meta::info> &prefix,
                                      std::vector<std::meta::info> &visited_bases,
                                      std::vector<std::meta::info> &entries) {
  template for (constexpr auto base : std::define_static_array(
      std::meta::bases_of(^^T, std::meta::access_context::unchecked()))) {
    if constexpr (std::meta::is_public(base)) {
      using base_type = typename [: std::meta::dealias(std::meta::type_of(base)) :];
      constexpr std::meta::info base_key = std::meta::dealias(std::meta::type_of(base));
      bool already_visited = false;
      for (std::meta::info visited : visited_bases) {
        if (visited == base_key) { already_visited = true; break; }
      }
      if (!already_visited) {
        visited_bases.push_back(base_key);
        prefix.push_back(std::meta::reflect_constant(base));
        append_extract_entries<std::remove_cvref_t<base_type>>(prefix, visited_bases, entries);
        prefix.pop_back();
      }
    }
  };
  template for (constexpr auto dm : cached_data_members<T>) {
    if constexpr (simdjson::detail::is_extractable_member(dm, false)) {
      prefix.push_back(std::meta::reflect_constant(dm));
      if constexpr (simdjson::detail::has_annotation(dm, ^^simdjson::detail::flatten_tag)) {
        using flattened = typename [: flatten_member_type<dm>() :];
        entries.push_back(std::meta::substitute(^^member_path, prefix));
        std::vector<std::meta::info> flattened_bases;
        append_extract_entries<std::remove_cvref_t<flattened>>(prefix, flattened_bases, entries);
      } else {
        entries.push_back(std::meta::substitute(^^member_path, prefix));
      }
      prefix.pop_back();
    }
  };
}

template <class T>
consteval std::vector<std::meta::info> extract_entries() {
  std::vector<std::meta::info> prefix;
  std::vector<std::meta::info> entries;
  std::vector<std::meta::info> visited_bases;
  append_extract_entries<T>(prefix, visited_bases, entries);
  return entries;
}

template <class T>
consteval auto make_cached_extract_entries() {
  return std::define_static_array(extract_entries<T>());
}

template <class T>
inline constexpr auto cached_extract_entries = make_cached_extract_entries<T>();

template <class T>
inline constexpr auto cached_extract_flatten_ancestor_paths =
    std::define_static_array(flatten_ancestor_paths<T, true>());

template <class T, std::meta::info FieldPath, std::size_t N>
simdjson_really_inline bool extract_flatten_ancestors_should_serialize(
    const T &t, std::array<unsigned char, N> &state) {
  template for (constexpr std::size_t index : std::define_static_array(
      flatten_ancestor_indices(FieldPath, cached_extract_flatten_ancestor_paths<T>))) {
    using step = [: cached_extract_flatten_ancestor_paths<T>[index] :];
    if (state[index] == 0) {
      state[index] = should_serialize<step::leaf>(step::get(t)) ? 1 : 2;
    }
    if (state[index] == 2) { return false; }
  }
  return true;
}

template <class T, std::size_t N>
simdjson_really_inline void finish_extract_flatten_ancestors_should_serialize(
    const T &t, std::array<unsigned char, N> &state) {
  [[maybe_unused]] std::size_t index = 0;
  template for (constexpr auto ancestor_path : cached_extract_flatten_ancestor_paths<T>) {
    if (state[index] == 0 && extract_flatten_ancestors_should_serialize<T, ancestor_path>(t, state)) {
      using step = [: ancestor_path :];
      state[index] = should_serialize<step::leaf>(step::get(t)) ? 1 : 2;
    }
    ++index;
  }
}

// True when a data member on the path (a flatten ancestor) accepts one of
// FieldNames; its key then requests all of the flatten member's nested fields.
template <constevalutil::fixed_string... FieldNames>
consteval bool has_requested_flatten_ancestor(std::meta::info path) {
  std::vector<std::meta::info> steps = std::meta::template_arguments_of(path);
  for (std::size_t i = 0; i + 1 < steps.size(); ++i) {
    std::meta::info step = std::meta::extract<std::meta::info>(steps[i]);
    if (std::meta::is_nonstatic_data_member(step) &&
        simdjson::detail::requested_json_key<FieldNames...>(step).found) {
      return true;
    }
  }
  return false;
}

// A repeated emitted key among the entries selected by FieldNames.
template <class T, constevalutil::fixed_string... FieldNames>
consteval duplicate_serialized_key extract_duplicate_key() {
  if (simdjson::detail::has_annotation(^^T, ^^simdjson::detail::transparent_tag)) {
    (void)simdjson::detail::transparent_member(^^T);
  }
  std::vector<std::meta::info> selected;
  for (std::meta::info path : extract_entries<T>()) {
    std::meta::info leaf = std::meta::extract<std::meta::info>(
        std::meta::template_arguments_of(path).back());
    if (simdjson::detail::has_annotation(leaf, ^^simdjson::detail::flatten_tag)) { continue; }
    if (simdjson::detail::requested_json_key<FieldNames...>(leaf).found ||
        has_requested_flatten_ancestor<FieldNames...>(path)) {
      selected.push_back(path);
    }
  }
  return find_duplicate_serialized_key(^^T, selected);
}

// extract_from: write the "key":value pairs of the members of obj requested by
// FieldNames, each preceded by a comma unless it is the first one. Requesting a
// flattened member writes all of its members, as atom_fields does. Inherited
// members come from public bases only, in the same base order as serialization.
template <constevalutil::fixed_string... FieldNames, class T>
simdjson_really_inline void extract_fields(writer &w, const T &obj, bool &first) {
  std::array<unsigned char, cached_extract_flatten_ancestor_paths<T>.size()> state{};
  template for (constexpr auto path : cached_extract_entries<T>) {
    using field = [: path :];
    constexpr std::meta::info leaf = field::leaf;
    if constexpr (!simdjson::detail::has_annotation(leaf, ^^simdjson::detail::flatten_tag)) {
      // The requested JSON key (the member's JSON key after rename / rename_all,
      // or one of its aliases) accepted by this member, if any. Requesting the
      // key of a flatten member selects all of its nested fields.
      constexpr bool requested = simdjson::detail::requested_json_key<FieldNames...>(leaf).found;
      if constexpr (requested || has_requested_flatten_ancestor<FieldNames...>(path)) {
        if (extract_flatten_ancestors_should_serialize<T, path>(obj, state) &&
            should_serialize<leaf>(field::get(obj))) {
          using key = atom_key<leaf>;
          if (!w.ensure(key::rest_padded_len)) { return; }
          if (first) {
            w.put_bytes(key::first, key::first_padded_len, key::first_key_len);
          } else {
            w.put_bytes(key::rest, key::rest_padded_len, key::rest_key_len);
          }
          first = false;
          atom_member<leaf>(w, field::get(obj));
        }
      }
    }
  };
  finish_extract_flatten_ancestors_should_serialize(obj, state);
}

} // namespace annotation_detail

// extract_from: Serialize only specific fields from a struct to JSON
template<constevalutil::fixed_string... FieldNames, typename T>
  requires(std::is_class_v<T> && (sizeof...(FieldNames) > 0))
void extract_from(string_builder &b, const T &obj) {
  constexpr auto duplicate = annotation_detail::extract_duplicate_key<T, FieldNames...>();
  static_assert(!duplicate.found, annotation_detail::duplicate_serialized_key_message(duplicate));
  static_assert(simdjson::detail::requested_json_keys_match_members<FieldNames...>(^^T, false),
                simdjson::detail::requested_json_keys_error_message<FieldNames...>(^^T, false));
  writer w(b);
  if (!w.ensure(1)) { w.sync(); return; }
  w.ptr[w.pos++] = '{';
  bool first = true;
  annotation_detail::extract_fields<FieldNames...>(w, obj, first);

  if (!w.ensure(1)) { w.sync(); return; }
  w.ptr[w.pos++] = '}';
  w.sync();
}

template<constevalutil::fixed_string... FieldNames, typename T>
  requires(std::is_class_v<T> && (sizeof...(FieldNames) > 0))
simdjson_warn_unused simdjson_result<std::string> extract_from(const T &obj, size_t initial_capacity = string_builder::DEFAULT_INITIAL_CAPACITY) {
  string_builder b(initial_capacity);
  extract_from<FieldNames...>(b, obj);
  std::string s;
  if(auto e = b.move_to(s); e) { return e; }
  return s;
}

SIMDJSON_POP_DISABLE_WARNINGS

} // namespace builder
} // namespace SIMDJSON_IMPLEMENTATION
// Alias the function template to 'to' in the global namespace
template <class Z>
simdjson_warn_unused simdjson_result<std::string> to_json(const Z &z, size_t initial_capacity = SIMDJSON_IMPLEMENTATION::builder::string_builder::DEFAULT_INITIAL_CAPACITY) {
  return SIMDJSON_IMPLEMENTATION::builder::to_json_string(z, initial_capacity);
}
template <class Z>
simdjson_warn_unused error_code to_json(const Z &z, std::string &s, size_t initial_capacity = SIMDJSON_IMPLEMENTATION::builder::string_builder::DEFAULT_INITIAL_CAPACITY) {
  return SIMDJSON_IMPLEMENTATION::builder::to_json(z, s, initial_capacity);
}
// Global namespace function for extract_from
template<constevalutil::fixed_string... FieldNames, typename T>
  requires(std::is_class_v<T> && (sizeof...(FieldNames) > 0))
simdjson_warn_unused simdjson_result<std::string> extract_from(const T &obj, size_t initial_capacity = SIMDJSON_IMPLEMENTATION::builder::string_builder::DEFAULT_INITIAL_CAPACITY) {
  SIMDJSON_IMPLEMENTATION::builder::string_builder b(initial_capacity);
  SIMDJSON_IMPLEMENTATION::builder::extract_from<FieldNames...>(b, obj);
  std::string s;
  if(auto e = b.move_to(s); e) { return e; }
  return s;
}

} // namespace simdjson

#endif // SIMDJSON_STATIC_REFLECTION

#endif // SIMDJSON_GENERIC_BUILDER_H

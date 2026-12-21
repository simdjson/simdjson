#
# This directory contains files aimed to verify that constructs that
# are supposed to fail at compile time, indeed do so.
# To prevent bit rot, the same source file is compiled twice with
# the macro COMPILATION_TEST_USE_FAILING_CODE set to 0 or 1.
#

# adds a compilation test. Two targets are created, one expected to
# succeed compilation and one that is expected to fail.
function(add_dual_compile_test TEST_NAME)
  add_cpp_test(${TEST_NAME}_should_compile SOURCES ${TEST_NAME}.cpp COMPILE_ONLY LABELS no_mingw)
  add_cpp_test(${TEST_NAME}_should_not_compile SOURCES ${TEST_NAME}.cpp COMPILE_ONLY WILL_FAIL LABELS acceptance no_mingw)
  target_compile_definitions(${TEST_NAME}_should_not_compile PRIVATE COMPILATION_TEST_USE_FAILING_CODE=1)
endfunction(add_dual_compile_test)


if(NOT BUILD_SHARED_LIBS)
  # Add multiple_include BEFORE link_libraries(simdjson) so that myexe only receives
  # simdjson once (through mylib PUBLIC simdjson::simdjson) and not a second time from
  # a directory-wide link entry.
  add_subdirectory(multiple_include)
endif()

# Dual-compile tests build executables that reference simdjson symbols, so they need
# the library linked in.
link_libraries(simdjson)

add_dual_compile_test(example_compiletest)
add_dual_compile_test(object_position_opaque)
# These don't compile with exceptions off
if (SIMDJSON_EXCEPTIONS)
  add_dual_compile_test(bad_array_count)
  add_dual_compile_test(dangling_parser_load)
  add_dual_compile_test(dangling_parser_parse_uint8)
  add_dual_compile_test(dangling_parser_parse_uchar)
  add_dual_compile_test(dangling_parser_parse_stdstring)
  add_dual_compile_test(dangling_parser_parse_padstring)
  add_dual_compile_test(unsafe_parse_many)
  # parse_many()/iterate_many() return a document_stream that points at the input,
  # so they must reject temporaries. A std::string_view argument converts implicitly
  # to a padded_string temporary.
  add_dual_compile_test(dangling_parse_many_stdstring)
  add_dual_compile_test(dangling_parse_many_string_view)
  add_dual_compile_test(dangling_parse_many_format)
  add_dual_compile_test(dangling_iterate_many_stdstring)
  add_dual_compile_test(dangling_iterate_many_padstring)
  add_dual_compile_test(dangling_iterate_many_load)
  add_dual_compile_test(dangling_iterate_many_string_view)
  add_dual_compile_test(dangling_iterate_many_format)
  if(NOT SIMDJSON_DISABLE_DEPRECATED_API)
    add_dual_compile_test(dangling_iterate_many_deprecated)
  endif()
endif()

# A padded_input may point into its std::string argument, so it must reject a
# temporary. We match "deleted" so that the test cannot pass because of some
# unrelated error.
add_dual_compile_test(dangling_padded_input_stdstring)
set_property(TEST dangling_padded_input_stdstring_should_not_compile PROPERTY WILL_FAIL FALSE)
set_property(TEST dangling_padded_input_stdstring_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "deleted")

# An array, object or value taken from the temporary returned by simdjson::from
# would point into a destroyed document. simdjson::from needs C++20; we match
# "deleted" so that the test cannot pass because of some unrelated error.
if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
  foreach(name dangling_from_array dangling_from_get)
    add_dual_compile_test(${name})
    target_compile_features(${name}_should_compile PRIVATE cxx_std_20)
    target_compile_features(${name}_should_not_compile PRIVATE cxx_std_20)
    set_property(TEST ${name}_should_not_compile PROPERTY WILL_FAIL FALSE)
    set_property(TEST ${name}_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "deleted")
  endforeach()
endif()

# string_builder::append() must reject 128-bit integers rather than truncate
# them. We match "deleted" in the compiler output so that the test cannot pass
# because of some unrelated error.
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
#ifndef __SIZEOF_INT128__
#error no 128-bit integers
#endif
int main() { return 0; }
" SIMDJSON_HAS_INT128)
if(SIMDJSON_HAS_INT128)
  foreach(TEST_NAME string_builder_append_int128 string_builder_append_uint128)
    add_dual_compile_test(${TEST_NAME})
    set_property(TEST ${TEST_NAME}_should_not_compile PROPERTY WILL_FAIL FALSE)
    set_property(TEST ${TEST_NAME}_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "deleted")
  endforeach()
  # The range overloads of append() exist only from C++20.
  if(CMAKE_CXX_STANDARD VERSION_GREATER_EQUAL 20)
    add_dual_compile_test(string_builder_append_int128_range)
    set_property(TEST string_builder_append_int128_range_should_not_compile PROPERTY WILL_FAIL FALSE)
    set_property(TEST string_builder_append_int128_range_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "deleted")
  endif()
endif()

# key_selector enforces a 63-character key-length limit at compile time. This
# needs C++20 concepts, which in this project are enabled together with static
# reflection, so we only register it there.
if (SIMDJSON_STATIC_REFLECTION_ENABLED)
  # (1) A 63-character key (exactly at the limit) must compile.
  add_cpp_test(key_selector_too_long_should_compile SOURCES key_selector_too_long.cpp COMPILE_ONLY LABELS acceptance no_mingw)
  # (2) A 64-character key must fail to compile with the documented static_assert
  #     message. We check the message text -- not merely that it fails -- so the
  #     pass/fail is driven from the compiler output via PASS_REGULAR_EXPRESSION
  #     (which ignores the build's non-zero exit code) rather than WILL_FAIL.
  add_cpp_test(key_selector_too_long_should_not_compile SOURCES key_selector_too_long.cpp COMPILE_ONLY LABELS acceptance no_mingw)
  target_compile_definitions(key_selector_too_long_should_not_compile PRIVATE COMPILATION_TEST_USE_FAILING_CODE=1)
  set_property(TEST key_selector_too_long_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "key_selector keys must be at most 63 characters long")

  # A number that overflows binary64 has no representation to return and no way
  # to report an error from a constant expression, so it must fail to compile.
  add_dual_compile_test(compile_time_json_overflow)

  # A struct with a 128-bit integer member must not be serialized with a
  # truncated value.
  if(SIMDJSON_HAS_INT128)
    add_dual_compile_test(to_json_int128)
    set_property(TEST to_json_int128_should_not_compile PROPERTY WILL_FAIL FALSE)
    set_property(TEST to_json_int128_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION "Integers wider than 64 bits are not supported")
  endif()

  # A member without a writer must be named in the error.
  add_dual_compile_test(to_json_unsupported_member)
  set_property(TEST to_json_unsupported_member_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST to_json_unsupported_member_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "no JSON writer for member inner::p of type int")

  # Misused annotations must fail to compile with a message that names the
  # problem: the text of std::meta::exception with exceptions, the name of the
  # function that stops the constant evaluation without them.
  add_dual_compile_test(annotation_flatten_reference)
  set_property(TEST annotation_flatten_reference_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_flatten_reference_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "flatten requires a member that is not a reference|flatten_requires_a_member_that_is_not_a_reference")
  add_dual_compile_test(annotation_flatten_non_class)
  set_property(TEST annotation_flatten_non_class_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_flatten_non_class_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "flatten requires a member of class type|flatten_requires_a_member_of_class_type")
  add_dual_compile_test(annotation_transparent_two_members)
  set_property(TEST annotation_transparent_two_members_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_transparent_two_members_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires exactly one data member|transparent_requires_exactly_one_data_member")
  add_dual_compile_test(annotation_flatten_container)
  set_property(TEST annotation_flatten_container_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_flatten_container_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "flatten requires a member whose type is a structure|flatten_requires_a_member_deserialized_member_by_member")

  # A field name that matches no member of the structure (after rename and
  # alias) must fail to compile instead of being silently skipped.
  add_dual_compile_test(extract_into_unknown_field)
  set_property(TEST extract_into_unknown_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_unknown_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"modle\" matches no member")
  add_dual_compile_test(extract_from_unknown_field)
  set_property(TEST extract_from_unknown_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_from_unknown_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_from: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"modle\" matches no member")
  # A skipped member cannot be requested, even under its own name.
  add_dual_compile_test(extract_into_skipped_field)
  set_property(TEST extract_into_skipped_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_skipped_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"secret\" matches no member")
  add_dual_compile_test(extract_from_skipped_field)
  set_property(TEST extract_from_skipped_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_from_skipped_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_from: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"secret\" matches no member")
  # extract_into is noexcept: a with<Adapter> deserialize function that may
  # throw must fail to compile.
  add_dual_compile_test(extract_into_throwing_adapter)
  set_property(TEST extract_into_throwing_adapter_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_throwing_adapter_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into is noexcept")
  # The same applies to the structures nested in a requested member.
  add_dual_compile_test(extract_into_nested_throwing_adapter)
  set_property(TEST extract_into_nested_throwing_adapter_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_nested_throwing_adapter_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into is noexcept")
  # The same applies to a with<Adapter> annotation on a member of a base class.
  add_dual_compile_test(extract_into_inherited_throwing_adapter)
  set_property(TEST extract_into_inherited_throwing_adapter_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_inherited_throwing_adapter_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into is noexcept")
  # A flattened member must be a structure read or written member by member.
  add_dual_compile_test(extract_into_flatten_string)
  set_property(TEST extract_into_flatten_string_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_flatten_string_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "flatten requires a member whose type is a structure deserialized")
  add_dual_compile_test(extract_from_flatten_string)
  set_property(TEST extract_from_flatten_string_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_from_flatten_string_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "flatten requires a member whose type is a structure serialized")
  # A derived member that hides an inherited member collides during
  # serialization; two bases with the same key collide during deserialization.
  # Separate tests keep the two diagnostics independent.
  add_dual_compile_test(reflection_inherited_duplicate_key)
  set_property(TEST reflection_inherited_duplicate_key_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_inherited_duplicate_key_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "duplicate JSON key \"x\" in structure derived \\(derived::base::x and derived::x\\)")
  # Two bases that declare the same JSON key collide during deserialization.
  add_dual_compile_test(reflection_inherited_duplicate_key_deserialize)
  set_property(TEST reflection_inherited_duplicate_key_deserialize_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_inherited_duplicate_key_deserialize_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "\\(derived::left::x and derived::right::x\\) accept the same JSON key \"x\"")
  # A transparent structure cannot have base classes.
  add_dual_compile_test(annotation_transparent_base)
  set_property(TEST annotation_transparent_base_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_transparent_base_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires a structure without base classes|transparent_requires_no_base_classes")
  add_dual_compile_test(reflection_transparent_base_deserialize)
  set_property(TEST reflection_transparent_base_deserialize_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_transparent_base_deserialize_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires a structure without base classes|transparent_requires_no_base_classes")
  # extract_from and extract_into reject the same transparent structure.
  add_dual_compile_test(extract_from_transparent_base)
  set_property(TEST extract_from_transparent_base_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_from_transparent_base_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires a structure without base classes|transparent_requires_no_base_classes")
  add_dual_compile_test(extract_into_transparent_base)
  set_property(TEST extract_into_transparent_base_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_transparent_base_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires a structure without base classes|transparent_requires_no_base_classes")
  # A transparent bit-field serializes but cannot be deserialized.
  add_dual_compile_test(annotation_transparent_bit_field)
  set_property(TEST annotation_transparent_bit_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST annotation_transparent_bit_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "transparent requires a data member that is not a bit-field for deserialization")
  add_dual_compile_test(extract_into_bit_field)
  set_property(TEST extract_into_bit_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_bit_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "key \"value\" matches no member \\(bit-field members cannot be deserialized\\)")
  # An alias of an inherited member can collide with a derived member's key.
  add_dual_compile_test(reflection_inherited_alias_collision)
  set_property(TEST reflection_inherited_alias_collision_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_inherited_alias_collision_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "\\(derived::base::x and derived::y\\) accept the same JSON key \"y\"")
  # A requested field name that matches more than one member names them.
  add_dual_compile_test(extract_into_ambiguous_key)
  set_property(TEST extract_into_ambiguous_key_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_ambiguous_key_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "key \"x\" matches more than one member \\(derived::left::x, derived::right::x\\)")
  # extract_from rejects a repeated emitted key among the requested members.
  add_dual_compile_test(reflection_inherited_duplicate_key_extract)
  set_property(TEST reflection_inherited_duplicate_key_extract_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_inherited_duplicate_key_extract_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "duplicate JSON key \"x\" in structure derived \\(derived::left::x and derived::right::x\\)")
  # Requesting a flatten member selects its fields, including duplicate keys.
  add_dual_compile_test(reflection_flatten_extract_into_duplicate)
  set_property(TEST reflection_flatten_extract_into_duplicate_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_flatten_extract_into_duplicate_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "\\(outer::nested::left::x and outer::nested::right::x\\) accept the same JSON key \"x\"")
  # A derived member hiding an inherited member collides during deserialization.
  add_dual_compile_test(reflection_inherited_duplicate_key_shadow)
  set_property(TEST reflection_inherited_duplicate_key_shadow_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_inherited_duplicate_key_shadow_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "\\(derived::base::x and derived::x\\) accept the same JSON key \"x\"")
  # A derived member colliding with a flattened inherited key.
  add_dual_compile_test(reflection_flatten_inherited_duplicate_key)
  set_property(TEST reflection_flatten_inherited_duplicate_key_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_flatten_inherited_duplicate_key_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "duplicate JSON key \"x\" in structure derived \\(derived::base::p::x and derived::x\\)")
  # Requesting a flatten member selects its fields; duplicates are rejected by extract_from too.
  add_dual_compile_test(reflection_flatten_extract_from_duplicate)
  set_property(TEST reflection_flatten_extract_from_duplicate_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST reflection_flatten_extract_from_duplicate_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "duplicate JSON key \"x\" in structure outer \\(outer::nested::left::x and outer::nested::right::x\\)")
  # A bit-field in a public base or inside a flattened member cannot be deserialized.
  add_dual_compile_test(extract_into_inherited_bit_field)
  set_property(TEST extract_into_inherited_bit_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_inherited_bit_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "key \"bits\" matches no member \\(bit-field members cannot be deserialized\\)")
  add_dual_compile_test(extract_into_flatten_bit_field)
  set_property(TEST extract_into_flatten_bit_field_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_flatten_bit_field_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "key \"bits\" matches no member \\(bit-field members cannot be deserialized\\)")
  # Inherited private and const members cannot be extracted.
  add_dual_compile_test(extract_from_inherited_private_member)
  set_property(TEST extract_from_inherited_private_member_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_from_inherited_private_member_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_from: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"secret\" matches no member")
  add_dual_compile_test(extract_into_inherited_private_member)
  set_property(TEST extract_into_inherited_private_member_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_inherited_private_member_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"secret\" matches no member")
  add_dual_compile_test(extract_into_inherited_const_member)
  set_property(TEST extract_into_inherited_const_member_should_not_compile PROPERTY WILL_FAIL FALSE)
  set_property(TEST extract_into_inherited_const_member_should_not_compile PROPERTY PASS_REGULAR_EXPRESSION
    "extract_into: a requested field name does not match exactly one member of T \\(after rename, alias and skip\\): key \"version\" matches no member")
endif()

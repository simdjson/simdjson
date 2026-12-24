# Helper so we don't have to repeat ourselves so much
# Usage: add_cpp_test(testname [COMPILE_ONLY] [NEEDS_DATA] [SOURCES a.cpp b.cpp ...] [LABELS acceptance per_implementation ...])
# SOURCES defaults to testname.cpp if not specified.
# NEEDS_DATA: the test reads simdjson-data files; it is skipped without them
# (SIMDJSON_HAS_TEST_DATA, see dependencies/CMakeLists.txt).

# COMPILE_ONLY tests run their compile command directly when we can get it from
# compile_commands.json: they can then run in parallel. Otherwise, they go
# through "cmake --build", one at a time.
if(CMAKE_EXPORT_COMPILE_COMMANDS AND CMAKE_HOST_UNIX
    AND CMAKE_GENERATOR MATCHES "^(Unix Makefiles|Ninja)$"
    AND NOT CMAKE_VERSION VERSION_LESS 3.19)
  set(SIMDJSON_DIRECT_COMPILE_TESTS ON)
else()
  set(SIMDJSON_DIRECT_COMPILE_TESTS OFF)
endif()

function(add_cpp_test TEST_NAME)
  # Parse arguments
  cmake_parse_arguments(PARSE_ARGV 1 ARGS "COMPILE_ONLY;LIBRARY;WILL_FAIL;NEEDS_DATA" "" "SOURCES;LABELS;DEPENDENCY_OF")
  if (ARGS_NEEDS_DATA AND NOT SIMDJSON_HAS_TEST_DATA)
    return()
  endif()
  if (NOT ARGS_SOURCES)
    list(APPEND ARGS_SOURCES ${TEST_NAME}.cpp)
  endif()
  if (ARGS_COMPILE_ONLY)
    list(APPEND ${ARGS_LABELS} compile_only)
  endif()

  # Add the compile target
  if (ARGS_LIBRARY)
    add_library(${TEST_NAME} STATIC ${ARGS_SOURCES})
  else(ARGS_LIBRARY)
    add_executable(${TEST_NAME} ${ARGS_SOURCES})
  endif(ARGS_LIBRARY)

  # Add test
  list(LENGTH ARGS_SOURCES source_count)
  if (ARGS_COMPILE_ONLY AND SIMDJSON_DIRECT_COMPILE_TESTS AND source_count EQUAL 1)
    # The commands are relative to a directory that depends on the generator.
    if (CMAKE_GENERATOR STREQUAL "Ninja")
      set(command_directory ${CMAKE_BINARY_DIR})
    else()
      set(command_directory ${CMAKE_CURRENT_BINARY_DIR})
    endif()
    add_test(
      NAME ${TEST_NAME}
      COMMAND ${CMAKE_COMMAND}
        -D BUILD_DIR=${CMAKE_BINARY_DIR}
        -D DIRECTORY=${command_directory}
        -D TARGET_NAME=${TEST_NAME}
        -P ${PROJECT_SOURCE_DIR}/cmake/run_compile_command.cmake
    )
    set_target_properties(${TEST_NAME} PROPERTIES EXCLUDE_FROM_ALL TRUE EXCLUDE_FROM_DEFAULT_BUILD TRUE)
  elseif (ARGS_COMPILE_ONLY OR ARGS_LIBRARY)
    add_test(
      NAME ${TEST_NAME}
      COMMAND ${CMAKE_COMMAND} --build . --target ${TEST_NAME} --config $<CONFIGURATION>
      WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    )
    set_property(TEST ${TEST_NAME} PROPERTY RESOURCE_LOCK simdjson_build_directory)
    set_target_properties(${TEST_NAME} PROPERTIES EXCLUDE_FROM_ALL TRUE EXCLUDE_FROM_DEFAULT_BUILD TRUE)
  else()
    add_test(${TEST_NAME} ${TEST_NAME})

    # Add to <label>_tests make targets
    foreach(label ${ARGS_LABELS})
      list(APPEND ARGS_DEPENDENCY_OF ${label})
    endforeach(label ${ARGS_LABELS})
  endif()

  # Add to test labels
  if (ARGS_LABELS)
    set_property(TEST ${TEST_NAME} APPEND PROPERTY LABELS ${ARGS_LABELS})
  endif()

  # Add as a dependency of given targets
  foreach(dependency_of ${ARGS_DEPENDENCY_OF})
    if (NOT TARGET ${dependency_of}_tests)
      add_custom_target(${dependency_of}_tests)
      add_dependencies(all_tests ${dependency_of}_tests)
    endif(NOT TARGET ${dependency_of}_tests)
    add_dependencies(${dependency_of}_tests ${TEST_NAME})
  endforeach(dependency_of ${ARGS_DEPENDENCY_OF})

  # If it will fail, mark the test as such
  if (ARGS_WILL_FAIL)
    set_property(TEST ${TEST_NAME} PROPERTY WILL_FAIL TRUE)
  endif()
endfunction()

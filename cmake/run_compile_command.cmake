# Usage: cmake -D BUILD_DIR=... -D DIRECTORY=... -D TARGET_NAME=... -P run_compile_command.cmake
#
# Compiles the single source file of a target with the command recorded in
# compile_commands.json. Unlike "cmake --build", it does not touch the state
# shared by the whole build directory, so that tests can do it in parallel.
cmake_minimum_required(VERSION 3.19)

string(REGEX REPLACE "([][+.*()^$?|\\])" "\\\\\\1" target_regex "${TARGET_NAME}")
file(STRINGS ${BUILD_DIR}/compile_commands.json line
  REGEX "^ *\"command\": .*[ /]CMakeFiles/${target_regex}\\.dir/")
string(REGEX REPLACE ",$" "" line "${line}")
string(JSON command ERROR_VARIABLE error GET "{${line}}" command)
if(error)
  message(FATAL_ERROR "No unique compile command for ${TARGET_NAME}: ${error}")
endif()

# Ninja creates the object directories during the build.
string(REGEX MATCH "[^ ]*CMakeFiles/${target_regex}\\.dir" object_dir "${command}")
file(MAKE_DIRECTORY ${DIRECTORY}/${object_dir})

execute_process(COMMAND sh -c "${command}" WORKING_DIRECTORY ${DIRECTORY} RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "Compilation of ${TARGET_NAME} failed: ${result}")
endif()

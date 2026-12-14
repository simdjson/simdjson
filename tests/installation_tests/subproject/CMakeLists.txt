cmake_minimum_required(VERSION 3.15)

project(test_simdjson_subproject_install LANGUAGES CXX)

add_subdirectory(../../.. simdjson)

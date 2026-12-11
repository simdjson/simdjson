// A moved-from dom::document or dom::parser gave its buffers away: it must
// report a zero capacity and reallocate when it is used again.
#include "simdjson.h"
#include "test_macros.h"
#include "test_main.h"

#include <cstdio>
#include <string>

using namespace simdjson;

namespace move_tests {

bool check_key(dom::element root, const char *key, int64_t expected) {
  int64_t value;
  ASSERT_SUCCESS( root[key].get_int64().get(value) );
  ASSERT_EQUAL( value, expected );
  return true;
}

bool document_move_construct() {
  TEST_START();
  dom::parser parser;
  dom::document doc;
  dom::element root;
  ASSERT_SUCCESS( parser.parse_into_document(doc, R"({"a":1})"_padded).get(root) );
  dom::document moved(std::move(doc));
  ASSERT_EQUAL( doc.capacity(), 0 );
  if (!check_key(moved.root(), "a", 1)) { return false; }
  ASSERT_SUCCESS( parser.parse_into_document(doc, R"({"b":2})"_padded).get(root) );
  if (!check_key(root, "b", 2)) { return false; }
  if (!check_key(moved.root(), "a", 1)) { return false; }
  TEST_SUCCEED();
}

bool document_move_assign() {
  TEST_START();
  dom::parser parser;
  dom::document doc;
  dom::document other;
  dom::element root;
  ASSERT_SUCCESS( parser.parse_into_document(doc, R"({"a":1})"_padded).get(root) );
  ASSERT_SUCCESS( parser.parse_into_document(other, R"({"b":2})"_padded).get(root) );
  other = std::move(doc);
  ASSERT_EQUAL( doc.capacity(), 0 );
  if (!check_key(other.root(), "a", 1)) { return false; }
  ASSERT_SUCCESS( parser.parse_into_document(doc, R"({"c":3})"_padded).get(root) );
  if (!check_key(root, "c", 3)) { return false; }
  // And back.
  doc = std::move(other);
  ASSERT_EQUAL( other.capacity(), 0 );
  if (!check_key(doc.root(), "a", 1)) { return false; }
  ASSERT_SUCCESS( parser.parse_into_document(other, R"({"d":4})"_padded).get(root) );
  if (!check_key(root, "d", 4)) { return false; }
  TEST_SUCCEED();
}

bool write_file(const char *path, const char *content) {
  std::FILE *fp = std::fopen(path, "wb");
  if (fp == nullptr) { return false; }
  const std::string s(content);
  const bool ok = std::fwrite(s.data(), 1, s.size(), fp) == s.size();
  return std::fclose(fp) == 0 && ok;
}

bool parser_move_then_load() {
  TEST_START();
  const char *path = "dom_move_tests.json";
  ASSERT_TRUE( write_file(path, R"({"a":1})") );
  dom::parser parser;
  dom::element root;
  ASSERT_SUCCESS( parser.load(path).get(root) );
  dom::parser moved(std::move(parser));
  ASSERT_EQUAL( parser.capacity(), 0 );
  // The moved-from parser has no loaded buffer: it must allocate one.
  ASSERT_SUCCESS( parser.load(path).get(root) );
  if (!check_key(root, "a", 1)) { return false; }
  dom::parser other;
  other = std::move(parser);
  ASSERT_SUCCESS( parser.load(path).get(root) );
  if (!check_key(root, "a", 1)) { return false; }
  ASSERT_SUCCESS( moved.load(path).get(root) );
  if (!check_key(root, "a", 1)) { return false; }
  std::remove(path);
  TEST_SUCCEED();
}

bool run() {
  return document_move_construct() &&
         document_move_assign() &&
         parser_move_then_load();
}

} // namespace move_tests

int main(int argc, char *argv[]) {
  return test_main(argc, argv, move_tests::run);
}

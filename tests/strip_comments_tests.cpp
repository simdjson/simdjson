#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "simdjson.h"

namespace {

struct strip_case {
  std::string input;
  std::string expected;
  simdjson::error_code error;
};

const std::vector<strip_case> &cases() {
  static const std::vector<strip_case> c = {
    {"", "", simdjson::SUCCESS},
    {"[1,2]", "[1,2]", simdjson::SUCCESS},
    {"[1,// x\n2]", "[1,    \n2]", simdjson::SUCCESS},
    {"[1,// x\r\n2]", "[1,    \r\n2]", simdjson::SUCCESS},
    {"[1,/* x */2]", "[1,       2]", simdjson::SUCCESS},
    {"[1,/* a\nb\r*/2]", "[1,    \n \r  2]", simdjson::SUCCESS},
    {"[1/**/,2]", "[1    ,2]", simdjson::SUCCESS},
    {"[1/***/,2]", "[1     ,2]", simdjson::SUCCESS},
    {"[1/*/ */,2]", "[1      ,2]", simdjson::SUCCESS},
    {"[1/* ** /*/,2]", "[1         ,2]", simdjson::SUCCESS},
    {"{\"a\"://\n1}", "{\"a\":  \n1}", simdjson::SUCCESS},
    {"// end", "      ", simdjson::SUCCESS},
    {"1//", "1  ", simdjson::SUCCESS},
    {"[\"//\",\"/*\"]", "[\"//\",\"/*\"]", simdjson::SUCCESS},
    {"[\"\\\"//\"]", "[\"\\\"//\"]", simdjson::SUCCESS},
    {"[\"\\\\\"//x\n]", "[\"\\\\\"   \n]", simdjson::SUCCESS},
    {"[\"/* x */\" /* \"y\" */]", "[\"/* x */\"          ]", simdjson::SUCCESS},
    {"/* \"x // */[]", "           []", simdjson::SUCCESS},
    {"// \"x\n[]", "     \n[]", simdjson::SUCCESS},
    {"[1/2]", "[1/2]", simdjson::SUCCESS},
    {"[1/", "[1/", simdjson::SUCCESS},
    {"[1/\"//\"]", "[1/\"//\"]", simdjson::SUCCESS},
    {"\\//x", "\\//x", simdjson::SUCCESS},
    {"// caf\xc3\xa9\n[]", "        \n[]", simdjson::SUCCESS},
    {"[1]/* x", "[1]    ", simdjson::UNCLOSED_COMMENT},
    {"[1]/* x *", "[1]      ", simdjson::UNCLOSED_COMMENT},
    {"[1]/*/", "[1]   ", simdjson::UNCLOSED_COMMENT},
    {"[\"x//", "[\"x//", simdjson::UNCLOSED_STRING},
  };
  return c;
}

// An independent implementation of the specification, one byte at a time.
simdjson::error_code reference_strip(std::string &s) {
  size_t i = 0;
  bool in_string = false;
  while (i < s.size()) {
    const char c = s[i];
    if (in_string) {
      if (c == '\\') {
        i += 2;
        continue;
      }
      if (c == '"') { in_string = false; }
      i++;
    } else if (c == '\\') {
      i += 2;
    } else if (c == '"') {
      in_string = true;
      i++;
    } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
      while (i < s.size() && s[i] != '\n' && s[i] != '\r') { s[i++] = ' '; }
    } else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
      s[i] = ' ';
      s[i + 1] = ' ';
      i += 2;
      bool closed = false;
      while (i < s.size()) {
        if (s[i] == '*' && i + 1 < s.size() && s[i + 1] == '/') {
          s[i] = ' ';
          s[i + 1] = ' ';
          i += 2;
          closed = true;
          break;
        }
        if (s[i] != '\n' && s[i] != '\r') { s[i] = ' '; }
        i++;
      }
      if (!closed) { return simdjson::UNCLOSED_COMMENT; }
    } else {
      i++;
    }
  }
  return in_string ? simdjson::UNCLOSED_STRING : simdjson::SUCCESS;
}

bool check(const simdjson::implementation *impl, const std::string &input,
           const std::string &expected, simdjson::error_code expected_error) {
  std::string buffer = input;
  const simdjson::error_code error = impl->strip_comments(reinterpret_cast<uint8_t *>(&buffer[0]), buffer.size());
  if (error != expected_error || buffer != expected) {
    std::cerr << impl->name() << " failed on input of " << input.size() << " bytes:\n"
              << "input:    [" << input << "]\n"
              << "expected: [" << expected << "] " << simdjson::error_message(expected_error) << "\n"
              << "got:      [" << buffer << "] " << simdjson::error_message(error) << std::endl;
    return false;
  }
  return true;
}

bool table_tests(const simdjson::implementation *impl) {
  for (const strip_case &c : cases()) {
    if (!check(impl, c.input, c.expected, c.error)) { return false; }
  }
  return true;
}

// Moves each case across the 64-byte block boundaries, after either white
// space or a long string, and with a long comment in front.
bool shifted_tests(const simdjson::implementation *impl) {
  for (const strip_case &c : cases()) {
    for (size_t shift = 0; shift < 200; shift++) {
      const std::string spaces(shift, ' ');
      if (!check(impl, spaces + c.input, spaces + c.expected, c.error)) { return false; }
      if (shift >= 2) {
        // Filled, not built as "\"" + string + "\"". GCC 12 in C++20 reports
        // that concatenation as an overlapping memcpy (-Wrestrict), and the
        // tests are built with -Werror.
        std::string str(shift, 'x');
        str.front() = '"';
        str.back() = '"';
        if (!check(impl, str + c.input, str + c.expected, c.error)) { return false; }
        std::string comment(shift + 2, '/');
        comment[1] = '*';
        comment[comment.size() - 2] = '*';
        const std::string blank(comment.size(), ' ');
        if (!check(impl, comment + c.input, blank + c.expected, c.error)) { return false; }
        std::string line(shift + 1, '*');
        line[0] = '/';
        line[1] = '/';
        line.back() = '\n';
        std::string line_blank(line.size(), ' ');
        line_blank.back() = '\n';
        if (!check(impl, line + c.input, line_blank + c.expected, c.error)) { return false; }
      }
    }
  }
  return true;
}

bool random_tests(const simdjson::implementation *impl) {
  // The first eight characters have no slash or star, so that segments drawn
  // from them can be skipped a block at a time.
  const char alphabet[] = {'"', '\\', '\n', '\r', 'a', ' ', '{', ',', '/', '*'};
  std::mt19937_64 rng(1234);
  for (size_t trial = 0; trial < 100000; trial++) {
    std::string input;
    const size_t segments = 1 + size_t(rng() % 6);
    for (size_t k = 0; k < segments; k++) {
      const size_t len = size_t(rng() % 150);
      // Skewed alphabets give long strings or long comments.
      const size_t first = size_t(rng() % 3);
      const size_t span = 1 + size_t(rng() % (rng() % 2 ? 8 - first : 10 - first));
      for (size_t j = 0; j < len; j++) { input.push_back(alphabet[first + rng() % span]); }
    }
    std::string expected = input;
    const simdjson::error_code expected_error = reference_strip(expected);
    if (!check(impl, input, expected, expected_error)) { return false; }
  }
  return true;
}

bool parse_test() {
  std::string jsonc = R"(// A configuration file.
{
  /* Block comment. */
  "url": "https://example.com/a//b", // Not a comment: "//"
  "options": { "size": 10 /* bytes */, "ratio": 0.5/**/ },
  "list": [1, 2, /* three, */ 4]
}
/* The end. */)";
  const size_t length = jsonc.size();
  if (simdjson::strip_comments(&jsonc[0], jsonc.size()) != simdjson::SUCCESS) { return false; }
  if (jsonc.size() != length) { return false; }
  simdjson::dom::parser parser;
  simdjson::dom::element doc;
  if (parser.parse(jsonc).get(doc)) { std::cerr << "parse failed: " << jsonc << std::endl; return false; }
  std::string_view url;
  // GCC 11 does not see that get() writes size before it is read.
  int64_t size = 0;
  if (doc["url"].get(url) || url != "https://example.com/a//b") { return false; }
  if (doc["options"]["size"].get(size) || size != 10) { return false; }
  simdjson::dom::array list;
  if (doc["list"].get(list) || list.size() != 3) { return false; }
  return true;
}

bool reference_tests() {
  for (const strip_case &c : cases()) {
    std::string buffer = c.input;
    if (reference_strip(buffer) != c.error || buffer != c.expected) {
      std::cerr << "reference disagrees with the table on [" << c.input << "]" << std::endl;
      return false;
    }
  }
  return true;
}

} // namespace

int main() {
  bool ok = reference_tests() && parse_test();
  for (const simdjson::implementation *impl : simdjson::get_available_implementations()) {
    if (!impl->supported_by_runtime_system()) { continue; }
    std::cout << "Testing " << impl->name() << std::endl;
    ok = ok && table_tests(impl) && shifted_tests(impl) && random_tests(impl);
  }
  if (!ok) {
    std::cerr << "strip_comments tests failed" << std::endl;
    return EXIT_FAILURE;
  }
  std::cout << "strip_comments tests succeeded" << std::endl;
  return EXIT_SUCCESS;
}

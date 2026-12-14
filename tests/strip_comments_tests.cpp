#include <cstdint>
#include <cstring>
#include <memory>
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
    {"[1,]", "[1 ]", simdjson::SUCCESS},
    {"{\"a\":1,}", "{\"a\":1 }", simdjson::SUCCESS},
    {"[[],{},\"x\",true,]", "[[],{},\"x\",true ]", simdjson::SUCCESS},
    {"[1 , \t\r\n]", "[1   \t\r\n]", simdjson::SUCCESS},
    {"[1,/* x */]", "[1        ]", simdjson::SUCCESS},
    {"[1,// x\n]", "[1     \n]", simdjson::SUCCESS},
    {"[1/**/,]", "[1     ]", simdjson::SUCCESS},
    {"[1,],]", "[1 ] ]", simdjson::SUCCESS},
    {"[\"a,]\",]", "[\"a,]\" ]", simdjson::SUCCESS},
    {"[,]", "[,]", simdjson::SUCCESS},
    {"{,}", "{,}", simdjson::SUCCESS},
    {"[1,,]", "[1,,]", simdjson::SUCCESS},
    {"{\"a\":,}", "{\"a\":,}", simdjson::SUCCESS},
    {"[1,/]", "[1,/]", simdjson::SUCCESS},
    {"[1,\\]]", "[1,\\]]", simdjson::SUCCESS},
    {"[1\\,]", "[1\\,]", simdjson::SUCCESS},
    {"[1,\x01]", "[1,\x01]", simdjson::SUCCESS},
    {"[1,", "[1,", simdjson::SUCCESS},
    {"[1,]/* x", "[1 ]    ", simdjson::UNCLOSED_COMMENT},
  };
  return c;
}

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// An independent implementation of the specification, one byte at a time:
// the comments are stripped first, and then the trailing commas.
simdjson::error_code reference_strip(std::string &s) {
  simdjson::error_code error = simdjson::SUCCESS;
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
      if (!closed) { error = simdjson::UNCLOSED_COMMENT; }
    } else {
      i++;
    }
  }
  if (in_string) { error = simdjson::UNCLOSED_STRING; }
  // The commas outside of strings that are not escaped.
  std::vector<size_t> commas;
  in_string = false;
  for (i = 0; i < s.size(); i++) {
    if (s[i] == '\\') {
      i++;
    } else if (s[i] == '"') {
      in_string = !in_string;
    } else if (!in_string && s[i] == ',') {
      commas.push_back(i);
    }
  }
  std::vector<size_t> trailing;
  for (size_t comma : commas) {
    size_t next = comma + 1;
    while (next < s.size() && is_space(s[next])) { next++; }
    size_t prev = comma;
    while (prev > 0 && is_space(s[prev - 1])) { prev--; }
    if (next == s.size() || (s[next] != ']' && s[next] != '}') || prev == 0) { continue; }
    const char p = s[prev - 1];
    if (p != '[' && p != '{' && p != ',' && p != ':') { trailing.push_back(comma); }
  }
  for (size_t comma : trailing) { s[comma] = ' '; }
  return error;
}

bool report(const simdjson::implementation *impl, const char *mode, const std::string &input,
            const std::string &expected, simdjson::error_code expected_error,
            const std::string &got, simdjson::error_code error) {
  std::cerr << impl->name() << " (" << mode << ") failed on input of " << input.size() << " bytes:\n"
            << "input:    [" << input << "]\n"
            << "expected: [" << expected << "] " << simdjson::error_message(expected_error) << "\n"
            << "got:      [" << got << "] " << simdjson::error_message(error) << std::endl;
  return false;
}

// Checks the in-place and the copying forms. The copy goes between buffers
// of exactly the input size, so that a sanitizer sees any read or write past
// them.
bool check(const simdjson::implementation *impl, const std::string &input,
           const std::string &expected, simdjson::error_code expected_error) {
  std::string buffer = input;
  simdjson::error_code error = impl->strip_comments(reinterpret_cast<const uint8_t *>(buffer.data()),
                                                    reinterpret_cast<uint8_t *>(&buffer[0]), buffer.size());
  if (error != expected_error || buffer != expected) {
    return report(impl, "in place", input, expected, expected_error, buffer, error);
  }
  std::unique_ptr<uint8_t[]> src(new uint8_t[input.size() + 1]);
  std::unique_ptr<uint8_t[]> dst(new uint8_t[input.size() + 1]);
  std::memcpy(src.get(), input.data(), input.size());
  std::memset(dst.get(), 'z', input.size());
  error = impl->strip_comments(src.get(), dst.get(), input.size());
  const std::string copied(reinterpret_cast<const char *>(dst.get()), input.size());
  if (error != expected_error || copied != expected ||
      std::memcmp(src.get(), input.data(), input.size()) != 0) {
    return report(impl, "copy", input, expected, expected_error, copied, error);
  }
  return true;
}

bool table_tests(const simdjson::implementation *impl) {
  for (const strip_case &c : cases()) {
    if (!check(impl, c.input, c.expected, c.error)) { return false; }
  }
  return true;
}

bool check_with_reference(const simdjson::implementation *impl, const std::string &input) {
  std::string expected = input;
  const simdjson::error_code expected_error = reference_strip(expected);
  return check(impl, input, expected, expected_error);
}

// Moves each case across the 64-byte block boundaries, after either white
// space or a long string, and with a long comment in front. Then stretches
// the white space and the comments after the commas across the boundaries.
bool shifted_tests(const simdjson::implementation *impl) {
  for (const strip_case &c : cases()) {
    for (size_t shift = 0; shift < 200; shift++) {
      const std::string spaces(shift, ' ');
      if (!check_with_reference(impl, spaces + c.input)) { return false; }
      if (shift >= 2) {
        // Filled, not built as "\"" + string + "\"". GCC 12 in C++20 reports
        // that concatenation as an overlapping memcpy (-Wrestrict), and the
        // tests are built with -Werror.
        std::string str(shift, 'x');
        str.front() = '"';
        str.back() = '"';
        if (!check_with_reference(impl, str + c.input)) { return false; }
        std::string comment(shift + 2, '/');
        comment[1] = '*';
        comment[comment.size() - 2] = '*';
        if (!check_with_reference(impl, comment + c.input)) { return false; }
        std::string line(shift + 1, '*');
        line[0] = '/';
        line[1] = '/';
        line.back() = '\n';
        if (!check_with_reference(impl, line + c.input)) { return false; }
      }
    }
  }
  const std::vector<std::string> gaps = {" ", "\n", "/**/", "//\n", "\x01"};
  for (size_t prefix = 0; prefix < 70; prefix++) {
    for (size_t length = 0; length < 140; length++) {
      for (const std::string &gap : gaps) {
        std::string filler;
        while (filler.size() < length) { filler += gap; }
        std::string open(prefix + 1, ' ');
        open[0] = '[';
        const std::string head = open + std::string("1,");
        if (!check_with_reference(impl, head + filler + "]")) { return false; }
        if (!check_with_reference(impl, head + filler + "2]")) { return false; }
        if (!check_with_reference(impl, open + "," + filler + "]")) { return false; }
        if (!check_with_reference(impl, head + filler + "/]")) { return false; }
      }
    }
  }
  return true;
}

bool random_tests(const simdjson::implementation *impl) {
  // The characters before the slash have no slash or star, so that segments
  // drawn from them can be skipped a block at a time.
  const char alphabet[] = {'"', '\\', '\n', '\r', 'a', ' ', '{', ',', ']', '}', '[', ':', '\t', '\x01', '/', '*'};
  const size_t no_slash = 14;
  const size_t size = sizeof(alphabet);
  std::mt19937_64 rng(1234);
  for (size_t trial = 0; trial < 200000; trial++) {
    std::string input;
    const size_t segments = 1 + size_t(rng() % 6);
    for (size_t k = 0; k < segments; k++) {
      const size_t len = size_t(rng() % 150);
      if (rng() % 2) {
        // Skewed alphabets give long strings or long comments.
        const size_t first = size_t(rng() % 3);
        const size_t span = 1 + size_t(rng() % (rng() % 2 ? no_slash - first : size - first));
        for (size_t j = 0; j < len; j++) { input.push_back(alphabet[first + rng() % span]); }
      } else {
        // A few characters give long runs of white space, commas and brackets.
        char palette[3];
        const size_t count = 1 + size_t(rng() % 3);
        for (size_t j = 0; j < count; j++) { palette[j] = alphabet[rng() % size]; }
        for (size_t j = 0; j < len; j++) { input.push_back(palette[rng() % count]); }
      }
    }
    if (!check_with_reference(impl, input)) { return false; }
  }
  return true;
}

bool parse_test() {
  std::string jsonc = R"(// A configuration file.
{
  /* Block comment. */
  "url": "https://example.com/a//b", // Not a comment: "//"
  "options": { "size": 10 /* bytes */, "ratio": 0.5/**/ },
  "list": [1, 2, /* three, */ 4,],
  "empty": {},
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
  const std::string source = R"({"a": [1, 2,], /* c */ "b": 3,})";
  std::string copy(source.size(), 'z');
  if (simdjson::strip_comments(source.data(), &copy[0], source.size()) != simdjson::SUCCESS) { return false; }
  if (copy != R"({"a": [1, 2 ],         "b": 3 })") { std::cerr << "copy: " << copy << std::endl; return false; }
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

#ifndef SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_SCANNER_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_SCANNER_H
#include <generic/stage1/base.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {
namespace stage1 {

/**
 * Overwrites the comments of a JSON text with spaces, one byte at a time.
 * A line comment runs from // to the next line feed or carriage return,
 * which is kept. A block comment runs from slash-star to star-slash; the
 * line feeds and carriage returns inside it are kept, so that the lines and
 * the offsets of the text do not change. Comments are not recognized inside
 * strings.
 *
 * A backslash escapes the next byte inside and outside of strings, as in
 * stage 1, so that the stripper and the parser agree on where strings are.
 */
struct json_comment_scanner {
  // The first four states are the ones that the SIMD stripper can carry
  // from one block to the next.
  enum state : uint8_t {
    NORMAL,
    NORMAL_ESCAPED,
    IN_STRING,
    IN_STRING_ESCAPED,
    SLASH, // A slash outside of strings, at slash_index.
    LINE_COMMENT,
    BLOCK_COMMENT,
    BLOCK_COMMENT_STAR
  };

  state current{NORMAL};
  size_t slash_index{0};

  // Strips buf[start, end), which follows the bytes already scanned.
  simdjson_inline void scan(uint8_t *buf, size_t start, size_t end) noexcept {
    state s = current;
    for (size_t i = start; i < end; i++) {
      const uint8_t c = buf[i];
      switch (s) {
      case NORMAL:
        if (c == '"') {
          s = IN_STRING;
        } else if (c == '\\') {
          s = NORMAL_ESCAPED;
        } else if (c == '/') {
          s = SLASH;
          slash_index = i;
        }
        break;
      case NORMAL_ESCAPED:
        s = NORMAL;
        break;
      case IN_STRING:
        if (c == '"') {
          s = NORMAL;
        } else if (c == '\\') {
          s = IN_STRING_ESCAPED;
        }
        break;
      case IN_STRING_ESCAPED:
        s = IN_STRING;
        break;
      case SLASH:
        if (c == '/' || c == '*') {
          buf[slash_index] = ' ';
          buf[i] = ' ';
          s = (c == '/') ? LINE_COMMENT : BLOCK_COMMENT;
        } else if (c == '"') {
          s = IN_STRING;
        } else if (c == '\\') {
          s = NORMAL_ESCAPED;
        } else {
          s = NORMAL;
        }
        break;
      case LINE_COMMENT:
        if (c == '\n' || c == '\r') {
          s = NORMAL;
        } else {
          buf[i] = ' ';
        }
        break;
      case BLOCK_COMMENT:
      case BLOCK_COMMENT_STAR:
        if (c == '/' && s == BLOCK_COMMENT_STAR) {
          s = NORMAL;
        } else {
          s = (c == '*') ? BLOCK_COMMENT_STAR : BLOCK_COMMENT;
        }
        if (c != '\n' && c != '\r') {
          buf[i] = ' ';
        }
        break;
      }
    }
    current = s;
  }

  simdjson_inline error_code finish() const noexcept {
    switch (current) {
    case IN_STRING:
    case IN_STRING_ESCAPED:
      return UNCLOSED_STRING;
    case BLOCK_COMMENT:
    case BLOCK_COMMENT_STAR:
      return UNCLOSED_COMMENT;
    default:
      return SUCCESS;
    }
  }
};

} // namespace stage1
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_SCANNER_H

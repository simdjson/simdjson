#ifndef SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_STRIPPER_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_STRIPPER_H
#include <generic/stage1/base.h>
#include <generic/stage1/json_escape_scanner.h>
#include <generic/stage1/json_comment_scanner.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {
namespace stage1 {

/**
 * Overwrites the comments of a JSON text with spaces, 64 bytes at a time, with
 * the same result as json_comment_scanner.
 *
 * As in stage 1, the escaped characters and a prefix XOR of the quotes give
 * the bytes inside strings. A block that starts outside of comments and has
 * no slash outside of strings is left alone. In the other blocks, strip_block
 * jumps from a comment start to its end and back, using the masks.
 */
class json_comment_stripper {
public:
  static error_code strip(uint8_t *buf, size_t len) noexcept;

private:
  using state = json_comment_scanner::state;
  static state strip_block(uint8_t *block, state s, uint8_t *&pending_slash) noexcept;
  static void blank(uint8_t *block, size_t from, size_t to, uint64_t lf, uint64_t cr) noexcept;
};

// Overwrites block[from, to) with spaces, except for the line feeds and
// carriage returns.
simdjson_inline void json_comment_stripper::blank(uint8_t *block, size_t from, size_t to, uint64_t lf, uint64_t cr) noexcept {
  std::memset(block + from, ' ', to - from);
  uint64_t range = ~0ULL << from;
  if (to < 64) { range &= (1ULL << to) - 1; }
  for (uint64_t bits = lf & range; bits != 0; bits &= bits - 1) { block[trailing_zeroes(bits)] = '\n'; }
  for (uint64_t bits = cr & range; bits != 0; bits &= bits - 1) { block[trailing_zeroes(bits)] = '\r'; }
}

// Strips a block that starts in a comment or after a slash, or that has a
// slash outside of strings, and returns the state after it. The escaped
// characters were found with the escape state at the start of the block; past
// the end of a comment, they are still right, because a comment does not end
// with a backslash.
simdjson_never_inline json_comment_scanner::state json_comment_stripper::strip_block(
    uint8_t *block, state s, uint8_t *&pending_slash) noexcept {
  const simd::simd8x64<uint8_t> in(block);
  json_escape_scanner escapes{};
  escapes.next_is_escaped = (s == json_comment_scanner::NORMAL_ESCAPED || s == json_comment_scanner::IN_STRING_ESCAPED) ? 1 : 0;
  const uint64_t prev_in_string = (s == json_comment_scanner::IN_STRING || s == json_comment_scanner::IN_STRING_ESCAPED) ? ~0ULL : 0ULL;
  const uint64_t escaped = escapes.next(in.eq('\\')).escaped;
  const uint64_t escape_out = escapes.next_is_escaped;
  const uint64_t quote = in.eq('"') & ~escaped;
  const uint64_t slash = in.eq('/');
  const uint64_t star = in.eq('*');
  const uint64_t lf = in.eq('\n');
  const uint64_t cr = in.eq('\r');
  // Bit k is set if bytes k and k+1 close a block comment.
  const uint64_t comment_end = star & (slash >> 1);
  // The bytes before p are done.
  size_t p = 0;
  if (s == json_comment_scanner::SLASH) {
    if (block[0] == '/') {
      *pending_slash = ' ';
      s = json_comment_scanner::LINE_COMMENT;
    } else if (block[0] == '*') {
      *pending_slash = ' ';
      block[0] = ' ';
      s = json_comment_scanner::BLOCK_COMMENT;
      p = 1;
    } else {
      s = json_comment_scanner::NORMAL;
    }
  } else if (s == json_comment_scanner::BLOCK_COMMENT_STAR) {
    if (slash & 1) {
      block[0] = ' ';
      s = json_comment_scanner::NORMAL;
      p = 1;
    } else {
      s = json_comment_scanner::BLOCK_COMMENT;
    }
  }
  while (true) {
    if (s == json_comment_scanner::LINE_COMMENT) {
      const uint64_t ends = (lf | cr) & (~0ULL << p);
      if (ends == 0) {
        std::memset(block + p, ' ', 64 - p);
        return json_comment_scanner::LINE_COMMENT;
      }
      const size_t end = size_t(trailing_zeroes(ends));
      std::memset(block + p, ' ', end - p);
      p = end;
      s = json_comment_scanner::NORMAL;
    } else if (s == json_comment_scanner::BLOCK_COMMENT) {
      const uint64_t ends = comment_end & (~0ULL << p);
      if (ends == 0) {
        blank(block, p, 64, lf, cr);
        return (star >> 63) ? json_comment_scanner::BLOCK_COMMENT_STAR : json_comment_scanner::BLOCK_COMMENT;
      }
      const size_t end = size_t(trailing_zeroes(ends)) + 2;
      blank(block, p, end, lf, cr);
      if (end == 64) { return json_comment_scanner::NORMAL; }
      p = end;
      s = json_comment_scanner::NORMAL;
    } else {
      // Past the end of a comment (p > 0), the state is NORMAL.
      const uint64_t from = ~0ULL << p;
      const uint64_t in_string = prefix_xor(quote & from) ^ (p == 0 ? prev_in_string : 0);
      const uint64_t outside = slash & ~escaped & ~in_string & from;
      if (outside == 0) {
        return state(int(in_string >> 63) * 2 + int(escape_out));
      }
      const size_t q = size_t(trailing_zeroes(outside));
      if (q == 63) {
        pending_slash = block + 63;
        return json_comment_scanner::SLASH;
      }
      if (block[q + 1] == '/') {
        p = q;
        s = json_comment_scanner::LINE_COMMENT;
      } else if (block[q + 1] == '*') {
        block[q] = ' ';
        block[q + 1] = ' ';
        if (q + 2 == 64) { return json_comment_scanner::BLOCK_COMMENT; }
        p = q + 2;
        s = json_comment_scanner::BLOCK_COMMENT;
      } else {
        p = q + 1;
        s = json_comment_scanner::NORMAL;
      }
    }
  }
}

error_code json_comment_stripper::strip(uint8_t *buf, size_t len) noexcept {
  json_escape_scanner escapes{};
  state s = json_comment_scanner::NORMAL;
  uint8_t *pending_slash = nullptr;
  const auto strip_one = [&](uint8_t *block) {
    if (simdjson_likely(s <= json_comment_scanner::IN_STRING_ESCAPED)) {
      const simd::simd8x64<uint8_t> in(block);
      escapes.next_is_escaped = (s == json_comment_scanner::NORMAL_ESCAPED || s == json_comment_scanner::IN_STRING_ESCAPED) ? 1 : 0;
      const uint64_t prev_in_string = (s >= json_comment_scanner::IN_STRING) ? ~0ULL : 0ULL;
      const uint64_t escaped = escapes.next(in.eq('\\')).escaped;
      const uint64_t in_string = prefix_xor(in.eq('"') & ~escaped) ^ prev_in_string;
      if (simdjson_likely((in.eq('/') & ~escaped & ~in_string) == 0)) {
        s = state(int(in_string >> 63) * 2 + int(escapes.next_is_escaped));
        return;
      }
    }
    s = strip_block(block, s, pending_slash);
  };
  size_t i = 0;
  for (; i + 64 <= len; i += 64) {
    strip_one(buf + i);
  }
  if (i < len) {
    // The spaces after the text do not change the result.
    uint8_t block[64];
    std::memset(block, ' ', 64);
    std::memcpy(block, buf + i, len - i);
    strip_one(block);
    std::memcpy(buf + i, block, len - i);
  }
  switch (s) {
  case json_comment_scanner::IN_STRING:
  case json_comment_scanner::IN_STRING_ESCAPED:
    return UNCLOSED_STRING;
  case json_comment_scanner::BLOCK_COMMENT:
  case json_comment_scanner::BLOCK_COMMENT_STAR:
    return UNCLOSED_COMMENT;
  default:
    return SUCCESS;
  }
}

} // namespace stage1
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_STRIPPER_H

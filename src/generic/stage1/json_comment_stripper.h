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
 * Overwrites the comments and the trailing commas of a JSON text with spaces,
 * 64 bytes at a time, with the same result as json_comment_scanner.
 *
 * As in stage 1, the escaped characters and a prefix XOR of the quotes give
 * the bytes inside strings. A block that starts outside of comments, has no
 * slash outside of strings and no comma followed by white space and then by
 * ] or }, is copied as it is. In a block with a comment, strip_block jumps
 * from a comment start to its end and back, using the masks.
 *
 * Adding the bit after each comma to the white space mask carries it to the
 * next byte that is not white space: a trailing comma lands on ] or }. A
 * comma whose carry leaves the block is pending: the carry goes into the next
 * block, until the next byte that is neither white space nor in a comment.
 * Bytes up to 32 count as white space in the masks; blank_commas checks the
 * bytes between a comma and the bracket exactly before the comma goes.
 */
class json_comment_stripper {
public:
  // dst is src, or it does not overlap src.
  static error_code strip(const uint8_t *src, uint8_t *dst, size_t len) noexcept;

private:
  using state = json_comment_scanner::state;
  // The characters of a block, as bit masks. An escaped character is neither
  // a quote, a comma nor a bracket.
  struct masks {
    uint64_t escaped;
    uint64_t quote;
    uint64_t slash;
    uint64_t comma;
    uint64_t closer;
    uint64_t space;
  };
  template <bool copy>
  static error_code strip(const uint8_t *src, uint8_t *dst, size_t len) noexcept;
  template <bool copy>
  static void strip_one(const uint8_t *in_block, uint8_t *out, json_escape_scanner &escapes,
                        state &s, uint8_t *&pending_slash, uint8_t *&pending_comma,
                        const uint8_t *text, const uint8_t *before) noexcept;
  static state strip_block(uint8_t *block, state s, const masks &m, uint64_t escape_out,
                           uint8_t *&pending_slash, uint8_t *&pending_comma,
                           const uint8_t *text, const uint8_t *before) noexcept;
  static void blank_commas(uint8_t *block, uint64_t comma, uint64_t closer, uint64_t space,
                           uint8_t *&pending_comma, const uint8_t *text, const uint8_t *before) noexcept;
  static void find_commas(uint8_t *block, uint64_t comma, uint64_t closer, uint64_t space,
                          uint8_t *&pending_comma, const uint8_t *text, const uint8_t *before) noexcept;
  static void blank(uint8_t *block, uint64_t mask) noexcept;
};

// The bits from `from` to `to`, excluded.
simdjson_inline uint64_t bit_range(size_t from, size_t to) noexcept {
  const uint64_t below_to = (to < 64) ? (1ULL << to) - 1 : ~0ULL;
  return below_to & (~0ULL << from);
}

// Overwrites the bytes of block whose bits are set in mask with spaces, eight
// bytes at a time.
simdjson_inline void json_comment_stripper::blank(uint8_t *block, uint64_t mask) noexcept {
#if SIMDJSON_IS_BIG_ENDIAN
  for (; mask != 0; mask &= mask - 1) { block[trailing_zeroes(mask)] = ' '; }
#else
  for (size_t w = 0; w < 64; w += 8) {
    const uint64_t bits = (mask >> w) & 0xff;
    if (bits == 0) { continue; }
    uint64_t word;
    std::memcpy(&word, block + w, 8);
    uint64_t bytes = ~0ULL;
    if (bits != 0xff) {
      // Byte k of x keeps bit k of bits; each nonzero byte becomes 0xff.
      const uint64_t x = (bits * 0x0101010101010101) & 0x8040201008040201;
      bytes = (((x + 0x7f7f7f7f7f7f7f7f) & 0x8080808080808080) >> 7) * 0xff;
    }
    word = (word & ~bytes) | (0x2020202020202020 & bytes);
    std::memcpy(block + w, &word, 8);
  }
#endif
}

// The last character of [begin, end) that is not white space, or NO_CHARACTER.
simdjson_inline int last_significant(const uint8_t *begin, const uint8_t *end) noexcept {
  while (end != begin) {
    const uint8_t c = *--end;
    if (!json_comment_scanner::is_space(c)) { return c; }
  }
  return json_comment_scanner::NO_CHARACTER;
}

simdjson_inline bool all_space(const uint8_t *begin, const uint8_t *end) noexcept {
  return last_significant(begin, end) == json_comment_scanner::NO_CHARACTER;
}

// Overwrites the trailing commas of a block, whose comments are already
// spaces, given the commas and brackets outside of strings and comments and
// the bytes that are white space or in comments. The text that precedes the
// block is [text, before).
simdjson_never_inline void json_comment_stripper::blank_commas(uint8_t *block, uint64_t comma,
    uint64_t closer, uint64_t space, uint8_t *&pending_comma, const uint8_t *text,
    const uint8_t *before) noexcept {
  const uint64_t shifted = comma << 1;
  const uint64_t partial = shifted + space;
  const uint64_t sum = partial + (pending_comma != nullptr ? 1 : 0);
  const bool carried = (partial < shifted) || (sum < partial) || (comma >> 63);
  const simd::simd8x64<uint8_t> in(block);
  const uint64_t significant = ~(in.eq(' ') | in.eq('\t') | in.eq('\n') | in.eq('\r'));
  for (uint64_t bits = sum & ~space & closer; bits != 0; bits &= bits - 1) {
    const int t = trailing_zeroes(bits);
    const uint64_t below = comma & ((1ULL << t) - 1);
    if (below == 0) {
      if ((significant & ((1ULL << t) - 1)) == 0 && all_space(pending_comma + 1, before) &&
          json_comment_scanner::follows_value(last_significant(text, pending_comma))) {
        *pending_comma = ' ';
      }
    } else {
      const int i = 63 - leading_zeroes(below);
      if ((significant & bit_range(size_t(i) + 1, size_t(t))) == 0) {
        const uint64_t prev = significant & ((1ULL << i) - 1);
        const int c = prev ? block[63 - leading_zeroes(prev)] : last_significant(text, before);
        if (json_comment_scanner::follows_value(c)) { block[i] = ' '; }
      }
    }
  }
  if (!carried) {
    pending_comma = nullptr;
  } else if (comma != 0) {
    pending_comma = block + 63 - leading_zeroes(comma);
  }
}

// Tracks the pending comma through a block, and leaves the blocks with a
// trailing comma to blank_commas. The arguments are those of blank_commas.
simdjson_inline void json_comment_stripper::find_commas(uint8_t *block, uint64_t comma,
    uint64_t closer, uint64_t space, uint8_t *&pending_comma, const uint8_t *text,
    const uint8_t *before) noexcept {
  const uint64_t shifted = comma << 1;
  const uint64_t partial = shifted + space;
  const uint64_t sum = partial + (pending_comma != nullptr ? 1 : 0);
  if (simdjson_likely((sum & ~space & closer) == 0)) {
    if ((partial < shifted) || (sum < partial) || (comma >> 63)) {
      if (comma != 0) { pending_comma = block + 63 - leading_zeroes(comma); }
    } else {
      pending_comma = nullptr;
    }
  } else {
    blank_commas(block, comma, closer, space, pending_comma, text, before);
  }
}

// Strips a block that starts in a comment or after a slash, or that has a
// slash outside of strings, and returns the state after it. The escaped
// characters were found with the escape state at the start of the block; past
// the end of a comment, they are still right, because a comment does not end
// with a backslash.
simdjson_never_inline json_comment_scanner::state json_comment_stripper::strip_block(
    uint8_t *block, state s, const masks &m, uint64_t escape_out, uint8_t *&pending_slash,
    uint8_t *&pending_comma, const uint8_t *text, const uint8_t *before) noexcept {
  const simd::simd8x64<uint8_t> in(block);
  const uint64_t prev_in_string = (s == json_comment_scanner::IN_STRING || s == json_comment_scanner::IN_STRING_ESCAPED) ? ~0ULL : 0ULL;
  const uint64_t star = in.eq('*');
  const uint64_t lf = in.eq('\n');
  const uint64_t cr = in.eq('\r');
  // Bit k is set if bytes k and k+1 close a block comment.
  const uint64_t comment_end = star & (m.slash >> 1);
  const uint64_t quote_xor = prefix_xor(m.quote);
  // The bytes in comments, which become spaces.
  uint64_t blanked = 0;
  // The bytes before p are done.
  size_t p = 0;
  state end;
  if (s == json_comment_scanner::SLASH) {
    if (block[0] == '/') {
      *pending_slash = ' ';
      s = json_comment_scanner::LINE_COMMENT;
    } else if (block[0] == '*') {
      *pending_slash = ' ';
      blanked = 1;
      s = json_comment_scanner::BLOCK_COMMENT;
      p = 1;
    } else {
      s = json_comment_scanner::NORMAL;
    }
  } else if (s == json_comment_scanner::BLOCK_COMMENT_STAR) {
    if (m.slash & 1) {
      blanked = 1;
      s = json_comment_scanner::NORMAL;
      p = 1;
    } else {
      s = json_comment_scanner::BLOCK_COMMENT;
    }
  }
  while (true) {
    if (s == json_comment_scanner::LINE_COMMENT) {
      const uint64_t ends = (lf | cr) & (~0ULL << p);
      const size_t to = (ends == 0) ? 64 : size_t(trailing_zeroes(ends));
      blanked |= bit_range(p, to);
      if (ends == 0) {
        end = json_comment_scanner::LINE_COMMENT;
        break;
      }
      p = to;
      s = json_comment_scanner::NORMAL;
    } else if (s == json_comment_scanner::BLOCK_COMMENT) {
      const uint64_t ends = comment_end & (~0ULL << p);
      const size_t to = (ends == 0) ? 64 : size_t(trailing_zeroes(ends)) + 2;
      blanked |= bit_range(p, to);
      if (ends == 0) {
        end = (star >> 63) ? json_comment_scanner::BLOCK_COMMENT_STAR : json_comment_scanner::BLOCK_COMMENT;
        break;
      }
      if (to == 64) {
        end = json_comment_scanner::NORMAL;
        break;
      }
      p = to;
      s = json_comment_scanner::NORMAL;
    } else {
      // Past the end of a comment (p > 0), the state is NORMAL: the quotes
      // before p do not count.
      const uint64_t from = ~0ULL << p;
      const uint64_t in_string = quote_xor ^ (p == 0 ? prev_in_string : 0 - ((quote_xor >> (p - 1)) & 1));
      const uint64_t outside = m.slash & ~m.escaped & ~in_string & from;
      if (outside == 0) {
        end = state(int(in_string >> 63) * 2 + int(escape_out));
        break;
      }
      const size_t q = size_t(trailing_zeroes(outside));
      if (q == 63) {
        pending_slash = block + 63;
        end = json_comment_scanner::SLASH;
        break;
      }
      if (block[q + 1] == '/') {
        p = q;
        s = json_comment_scanner::LINE_COMMENT;
      } else if (block[q + 1] == '*') {
        blanked |= bit_range(q, q + 2);
        if (q + 2 == 64) {
          end = json_comment_scanner::BLOCK_COMMENT;
          break;
        }
        p = q + 2;
        s = json_comment_scanner::BLOCK_COMMENT;
      } else {
        p = q + 1;
        s = json_comment_scanner::NORMAL;
      }
    }
  }
  // The line feeds and carriage returns in comments are kept.
  blank(block, blanked & ~(lf | cr));
  // Without the comments, the quotes give the strings of the whole block.
  const uint64_t outside = ~(prefix_xor(m.quote & ~blanked) ^ prev_in_string) & ~blanked;
  const uint64_t comma = m.comma & outside;
  if (comma != 0 || pending_comma != nullptr) {
    // A slash at the end may start a comment.
    const uint64_t space = m.space | blanked | (end == json_comment_scanner::SLASH ? 1ULL << 63 : 0);
    find_commas(block, comma, m.closer & outside, space, pending_comma, text, before);
  }
  return end;
}

// Strips the block at in_block into out, which is in_block or does not overlap
// it. The text before out is [text, before).
template <bool copy>
simdjson_inline void json_comment_stripper::strip_one(const uint8_t *in_block, uint8_t *out,
    json_escape_scanner &escapes, state &s, uint8_t *&pending_slash, uint8_t *&pending_comma,
    const uint8_t *text, const uint8_t *before) noexcept {
  const simd::simd8x64<uint8_t> in(in_block);
  escapes.next_is_escaped = (s == json_comment_scanner::NORMAL_ESCAPED || s == json_comment_scanner::IN_STRING_ESCAPED) ? 1 : 0;
  masks m;
  m.escaped = escapes.next(in.eq('\\')).escaped;
  const uint64_t escape_out = escapes.next_is_escaped;
  m.quote = in.eq('"') & ~m.escaped;
  m.slash = in.eq('/');
  m.comma = in.eq(',') & ~m.escaped;
  m.closer = (in.eq(']') | in.eq('}')) & ~m.escaped;
  m.space = in.lteq(' ');
  if (copy) { in.store(out); }
  if (simdjson_likely(s <= json_comment_scanner::IN_STRING_ESCAPED)) {
    const uint64_t prev_in_string = (s >= json_comment_scanner::IN_STRING) ? ~0ULL : 0ULL;
    const uint64_t in_string = prefix_xor(m.quote) ^ prev_in_string;
    if (simdjson_likely((m.slash & ~m.escaped & ~in_string) == 0)) {
      s = state(int(in_string >> 63) * 2 + int(escape_out));
      find_commas(out, m.comma & ~in_string, m.closer & ~in_string, m.space, pending_comma, text, before);
      return;
    }
  }
  s = strip_block(out, s, m, escape_out, pending_slash, pending_comma, text, before);
}

template <bool copy>
simdjson_inline error_code json_comment_stripper::strip(const uint8_t *src, uint8_t *dst, size_t len) noexcept {
  json_escape_scanner escapes{};
  state s = json_comment_scanner::NORMAL;
  uint8_t *pending_slash = nullptr;
  uint8_t *pending_comma = nullptr;
  size_t i = 0;
  for (; i + 64 <= len; i += 64) {
    strip_one<copy>(src + i, dst + i, escapes, s, pending_slash, pending_comma, dst, dst + i);
  }
  if (i < len) {
    // The spaces after the text do not change the result.
    uint8_t block[64];
    std::memset(block, ' ', 64);
    std::memcpy(block, src + i, len - i);
    strip_one<copy>(block, block, escapes, s, pending_slash, pending_comma, dst, dst + i);
    std::memcpy(dst + i, block, len - i);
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

inline error_code json_comment_stripper::strip(const uint8_t *src, uint8_t *dst, size_t len) noexcept {
  return src == dst ? strip<false>(src, dst, len) : strip<true>(src, dst, len);
}

} // namespace stage1
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_JSON_COMMENT_STRIPPER_H

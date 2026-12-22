#ifndef SIMDJSON_FALLBACK_STRINGPARSING_DEFS_H
#define SIMDJSON_FALLBACK_STRINGPARSING_DEFS_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#include "simdjson/fallback/base.h"
#include "simdjson/fallback/bitmanipulation.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

#include <cstring>
#ifdef SIMDJSON_IS_X86_64
#include <emmintrin.h>
#endif // SIMDJSON_IS_X86_64

namespace simdjson {
namespace fallback {
namespace {

#ifndef SIMDJSON_IS_X86_64
// Return the value of the eight bytes at src with the first byte least significant.
simdjson_inline uint64_t load_bytes_le(const uint8_t *src) {
  uint64_t v;
  std::memcpy(&v, src, sizeof(v));
#if SIMDJSON_IS_BIG_ENDIAN
  v = ((v & 0x00000000000000FFULL) << 56) |
      ((v & 0x000000000000FF00ULL) << 40) |
      ((v & 0x0000000000FF0000ULL) << 24) |
      ((v & 0x00000000FF000000ULL) << 8) |
      ((v & 0x000000FF00000000ULL) >> 8) |
      ((v & 0x0000FF0000000000ULL) >> 24) |
      ((v & 0x00FF000000000000ULL) >> 40) |
      ((v & 0xFF00000000000000ULL) >> 56);
#endif
  return v;
}

// Set the high bit of each byte in v that equals c. A byte above a match may be
// flagged by mistake, but the lowest flag is always exact.
simdjson_inline uint64_t equal_byte_high_bits(uint64_t v, uint8_t c) {
  v ^= 0x0101010101010101ULL * c;
  return (v - 0x0101010101010101ULL) & ~v & 0x8080808080808080ULL;
}

// Pack the high bits of the eight bytes in v into the low eight bits.
simdjson_inline uint32_t compact_high_bits(uint64_t v) {
  return uint32_t((((v >> 7) & 0x0101010101010101ULL) * 0x0102040810204080ULL) >> 56);
}

#endif // SIMDJSON_IS_X86_64

// Holds backslashes and quotes locations.
struct backslash_and_quote {
public:
  static constexpr uint32_t BYTES_PROCESSED = 16;
  simdjson_inline backslash_and_quote copy_and_find(const uint8_t *src, uint8_t *dst);

  simdjson_inline bool has_quote_first() { return ((bs_bits - 1) & quote_bits) != 0; }
  simdjson_inline bool has_backslash() { return ((quote_bits - 1) & bs_bits) != 0; }
  simdjson_inline int quote_index() { return trailing_zeroes(quote_bits); }
  simdjson_inline int backslash_index() { return trailing_zeroes(bs_bits); }

  uint32_t bs_bits;
  uint32_t quote_bits;
}; // struct backslash_and_quote

simdjson_inline backslash_and_quote backslash_and_quote::copy_and_find(const uint8_t *src, uint8_t *dst) {
  // store to dest unconditionally - we can overwrite the bits we don't like later
#ifdef SIMDJSON_IS_X86_64
  // Every x64 processor has SSE2. On-Demand uses this kernel in default x64 builds.
  const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(src));
  _mm_storeu_si128(reinterpret_cast<__m128i *>(dst), v);
  const uint32_t bs = uint32_t(_mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_set1_epi8('\\'))));
  const uint32_t quote = uint32_t(_mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_set1_epi8('"'))));
#else
  std::memcpy(dst, src, BYTES_PROCESSED);
  const uint64_t lo = load_bytes_le(src);
  const uint64_t hi = load_bytes_le(src + 8);
  const uint32_t bs = compact_high_bits(equal_byte_high_bits(lo, '\\')) |
                      (compact_high_bits(equal_byte_high_bits(hi, '\\')) << 8);
  const uint32_t quote = compact_high_bits(equal_byte_high_bits(lo, '"')) |
                         (compact_high_bits(equal_byte_high_bits(hi, '"')) << 8);
#endif // SIMDJSON_IS_X86_64
  return { bs, quote };
}


} // unnamed namespace
} // namespace fallback
} // namespace simdjson

#endif // SIMDJSON_FALLBACK_STRINGPARSING_DEFS_H

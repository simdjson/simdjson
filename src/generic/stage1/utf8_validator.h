#ifndef SIMDJSON_SRC_GENERIC_STAGE1_UTF8_VALIDATOR_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_SRC_GENERIC_STAGE1_UTF8_VALIDATOR_H
#include <generic/stage1/base.h>
#include <generic/stage1/buf_block_reader.h>
#include <generic/stage1/utf8_lookup4_algorithm.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {
namespace stage1 {

/**
 * Validates that the string is actual UTF-8.
 */
template<class checker>
bool generic_validate_utf8(const uint8_t * input, size_t length) {
    checker c{};
    buf_block_reader<64> reader(input, length);
#if SIMDJSON_UTF8_SKIP_ASCII_RUNS
    while (reader.has_full_block()) {
      if (is_ascii(simd::simd8x64<uint8_t>(reader.full_block()))) {
        c.check_ascii_input();
        reader.advance();
        while (reader.has_full_block()) {
          if (!is_ascii(simd::simd8x64<uint8_t>(reader.full_block()))) {
            goto non_ascii;
          }
          reader.advance();
          while (reader.block_index() + 128 < length) {
            if (!is_ascii(simd::simd8x64<uint8_t>(reader.full_block()),
                          simd::simd8x64<uint8_t>(reader.full_block() + 64))) {
              break;
            }
            reader.advance();
            reader.advance();
          }
        }
        break;
      }
    non_ascii:
      c.check_non_ascii_input(simd::simd8x64<uint8_t>(reader.full_block()));
      reader.advance();
    }
#else
    while (reader.has_full_block()) {
      simd::simd8x64<uint8_t> in(reader.full_block());
      c.check_next_input(in);
      reader.advance();
    }
#endif
    uint8_t block[64];
    reader.get_remainder_unpadded(block);
    simd::simd8x64<uint8_t> in(block);
    c.check_next_input(in);
    reader.advance();
    c.check_eof();
    return c.errors() == error_code::SUCCESS;
}

bool generic_validate_utf8(const char * input, size_t length) {
    return generic_validate_utf8<utf8_checker>(reinterpret_cast<const uint8_t *>(input),length);
}

} // namespace stage1
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_UTF8_VALIDATOR_H
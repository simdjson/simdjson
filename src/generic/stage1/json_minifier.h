#ifndef SIMDJSON_SRC_GENERIC_STAGE1_JSON_MINIFIER_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_SRC_GENERIC_STAGE1_JSON_MINIFIER_H
#include <generic/stage1/base.h>
#include <generic/stage1/json_scanner.h>
#include <generic/stage1/buf_block_reader.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

// This file contains the common code every implementation uses in stage1
// It is intended to be included multiple times and compiled multiple times
// We assume the file in which it is included already includes
// "simdjson/stage1.h" (this simplifies amalgation)

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace {
namespace stage1 {

class json_minifier {
public:
  /**
   * Goes through the input STEP_SIZE bytes at a time, and then finishes
   * TAIL_SIZE bytes at a time. Each is 64, 128, or 256. A wide step is faster
   * on long inputs but slower when the last block is mostly padding, which
   * matters for small documents: hence the distinct TAIL_SIZE.
   */
  template<size_t STEP_SIZE, size_t TAIL_SIZE = STEP_SIZE>
  static error_code minify(const uint8_t *buf, size_t len, uint8_t *dst, size_t &dst_len) noexcept;

private:
  simdjson_inline json_minifier(uint8_t *_dst)
  : dst{_dst}
  {}
  template<size_t STEP_SIZE>
  simdjson_inline void step(const uint8_t *block_buf) noexcept;
  simdjson_inline void next(const simd::simd8x64<uint8_t>& in, uint64_t mask);
  simdjson_inline void next(const simd::simd8x64<uint8_t>& in_1, uint64_t mask_1,
                            const simd::simd8x64<uint8_t>& in_2, uint64_t mask_2);
  simdjson_warn_unused simdjson_inline error_code finish(uint8_t *dst_start, size_t &dst_len);
  json_scanner scanner{};
  uint8_t *dst;
};

simdjson_inline void json_minifier::next(const simd::simd8x64<uint8_t>& in, uint64_t mask) {
  if (simdjson_unlikely(mask == 0)) {
    in.store(dst);
    dst += 64;
  } else {
    dst += in.compress(mask, dst);
  }
}

simdjson_inline void json_minifier::next(const simd::simd8x64<uint8_t>& in_1, uint64_t mask_1,
                                         const simd::simd8x64<uint8_t>& in_2, uint64_t mask_2) {
  if (simdjson_unlikely((mask_1 | mask_2) == 0)) {
    in_1.store(dst);
    in_2.store(dst + 64);
    dst += 128;
  } else {
    dst += in_1.compress(mask_1, dst);
    dst += in_2.compress(mask_2, dst);
  }
}

simdjson_warn_unused simdjson_inline error_code json_minifier::finish(uint8_t *dst_start, size_t &dst_len) {
  error_code error = scanner.finish();
  if (error) { dst_len = 0; return error; }
  dst_len = dst - dst_start;
  return SUCCESS;
}

template<>
simdjson_inline void json_minifier::step<256>(const uint8_t *block_buf) noexcept {
  simd::simd8x64<uint8_t> in_1(block_buf);
  simd::simd8x64<uint8_t> in_2(block_buf+64);
  simd::simd8x64<uint8_t> in_3(block_buf+128);
  simd::simd8x64<uint8_t> in_4(block_buf+192);
  const uint64_t mask_1 = scanner.next(in_1).whitespace();
  const uint64_t mask_2 = scanner.next(in_2).whitespace();
  const uint64_t mask_3 = scanner.next(in_3).whitespace();
  const uint64_t mask_4 = scanner.next(in_4).whitespace();
  if (simdjson_unlikely((mask_1 | mask_2 | mask_3 | mask_4) == 0)) {
    in_1.store(dst);
    in_2.store(dst + 64);
    in_3.store(dst + 128);
    in_4.store(dst + 192);
    dst += 256;
  } else {
    // Deciding for each pair of blocks is faster than for each block.
    this->next(in_1, mask_1, in_2, mask_2);
    this->next(in_3, mask_3, in_4, mask_4);
  }
}

template<>
simdjson_inline void json_minifier::step<128>(const uint8_t *block_buf) noexcept {
  simd::simd8x64<uint8_t> in_1(block_buf);
  simd::simd8x64<uint8_t> in_2(block_buf+64);
  json_block block_1 = scanner.next(in_1);
  json_block block_2 = scanner.next(in_2);
  const uint64_t mask_1 = block_1.whitespace();
  const uint64_t mask_2 = block_2.whitespace();
  this->next(in_1, mask_1, in_2, mask_2);
}

template<>
simdjson_inline void json_minifier::step<64>(const uint8_t *block_buf) noexcept {
  simd::simd8x64<uint8_t> in_1(block_buf);
  json_block block_1 = scanner.next(in_1);
  this->next(in_1, block_1.whitespace());
}

template<size_t STEP_SIZE, size_t TAIL_SIZE>
error_code json_minifier::minify(const uint8_t *buf, size_t len, uint8_t *dst, size_t &dst_len) noexcept {
  json_minifier minifier(dst);

  // Wide steps, always leaving at least one byte for the tail
  size_t idx = 0;
  if (STEP_SIZE > TAIL_SIZE) {
    for (; len - idx > STEP_SIZE; idx += STEP_SIZE) {
      minifier.step<STEP_SIZE>(buf + idx);
    }
  }

  // Index the blocks that are left, except for the last one
  buf_block_reader<TAIL_SIZE> reader(buf + idx, len - idx);
  while (reader.has_full_block()) {
    minifier.step<TAIL_SIZE>(reader.full_block());
    reader.advance();
  }

  // Index the last (remainder) block, padded with spaces
  simdjson_indeterminate uint8_t block[TAIL_SIZE];
  size_t remaining_bytes = reader.get_remainder_unpadded(block);
  if (remaining_bytes > 0) {
    // We do not want to write directly to the output stream. Rather, we write
    // to a local buffer (for safety).
    simdjson_indeterminate uint8_t out_block[TAIL_SIZE];
    uint8_t * const guarded_dst{minifier.dst};
    minifier.dst = out_block;
    minifier.step<TAIL_SIZE>(block);
    size_t to_write = minifier.dst - out_block;
    // In some cases, we could be enticed to consider the padded spaces
    // as part of the string. This is fine as long as we do not write more
    // than we consumed.
    if(to_write > remaining_bytes) { to_write = remaining_bytes; }
    memcpy(guarded_dst, out_block, to_write);
    minifier.dst = guarded_dst + to_write;
  }
  return minifier.finish(dst, dst_len);
}

} // namespace stage1
} // unnamed namespace
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

#endif // SIMDJSON_SRC_GENERIC_STAGE1_JSON_MINIFIER_H
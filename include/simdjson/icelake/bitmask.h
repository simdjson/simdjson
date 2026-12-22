#ifndef SIMDJSON_ICELAKE_BITMASK_H
#define SIMDJSON_ICELAKE_BITMASK_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#include "simdjson/icelake/base.h"
#include "simdjson/icelake/intrinsics.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

namespace simdjson {
namespace icelake {
namespace {

//
// Perform a "cumulative bitwise xor," flipping bits each time a 1 is encountered.
//
// For example, prefix_xor(00100100) == 00011100
//
simdjson_inline uint64_t prefix_xor(const uint64_t bitmask) {
  // Depositing the alternating pattern at the set bits keeps the second, fourth, ... set bit: the
  // closing quotes. Subtracting the opening quotes sets the bits from each opening quote up to, but
  // not including, its closing quote. The pairs do not overlap, and an unmatched last quote borrows
  // through to bit 63, as the prefix XOR does. No processor with AVX-512 VBMI2 implements pdep in
  // microcode, and it runs on an integer unit while the carry-less multiplication needs a vector unit.
  const uint64_t closing = _pdep_u64(0xAAAAAAAAAAAAAAAA, bitmask);
  return closing - (bitmask & ~closing);
}

} // unnamed namespace
} // namespace icelake
} // namespace simdjson

#endif // SIMDJSON_ICELAKE_BITMASK_H

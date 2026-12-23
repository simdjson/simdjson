#include "FuzzUtils.h"
#include "simdjson.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

// Fuzzer for the FracturedJson DOM formatting engine
// (simdjson::fractured_json / simdjson::fractured_json_string).
//
// Threat model: an attacker controls (a) a JSON document, which is parsed
// with the DOM API, and (b) the formatting options. Both enter simdjson
// through the public formatting entry points, which recursively walk the
// parsed structure (attacker-shaped nesting) and build the output with
// inline / compact-multiline / table / expanded layout decisions, column
// padding arithmetic and comma placement. No other fuzz target reaches this
// engine: it shows 0/1194 covered lines on every fuzz target in the
// 20261105 coverage report.
//
// Property (the invariant upstream's own fractured_json_tests roundtrip
// test asserts): formatting a successfully parsed document must produce
// text that itself parses as JSON. A violation aborts, which surfaces as a
// libFuzzer crash and is a genuine formatter bug, never fuzzer noise.
//
// Options are fuzz-driven but bounded: unbounded sizes would only produce
// allocation failures, which are not bugs. Invalid option combinations
// (for example a tiny line length with a high row complexity) are accepted
// input and must not crash.
//
// Two lanes per input, so both plain-JSON corpora (the shared corpus.zip)
// and option-prefixed seeds are useful:
//   lane A: the whole input is the document, default options;
//   lane B: 15 option bytes (in make_options order) then the document.

namespace {

constexpr int kMaxLineLength = 4096;
constexpr int kMaxIndent = 32;
constexpr int kMaxComplexity = 8;

// Indentation grows with depth, so a deeply nested document of a few
// kilobytes can format to gigabytes. Such inputs are skipped.
constexpr uint64_t kMaxOutputEstimate = uint64_t(64) << 20;

// Adds to budget_used an upper bound on the bytes that formatting elem at
// the given depth can produce: each value takes at most one line holding
// its indentation and at most max_total_line_length bytes of padding. The
// text of the document itself is accounted for by the caller. Returns false
// once the budget is exceeded.
bool within_output_budget(const simdjson::dom::element &elem, size_t depth,
                          const simdjson::fractured_json_options &opts,
                          uint64_t &budget_used) {
  budget_used += uint64_t(depth + 1) * opts.indent_spaces +
                 opts.max_total_line_length + 2;
  if (budget_used > kMaxOutputEstimate) {
    return false;
  }
  simdjson::dom::array arr;
  if (elem.get_array().get(arr) == simdjson::SUCCESS) {
    for (simdjson::dom::element child : arr) {
      if (!within_output_budget(child, depth + 1, opts, budget_used)) {
        return false;
      }
    }
    budget_used += uint64_t(depth + 1) * opts.indent_spaces + 2;
    return budget_used <= kMaxOutputEstimate;
  }
  simdjson::dom::object obj;
  if (elem.get_object().get(obj) == simdjson::SUCCESS) {
    for (simdjson::dom::key_value_pair field : obj) {
      if (!within_output_budget(field.value, depth + 1, opts, budget_used)) {
        return false;
      }
    }
    budget_used += uint64_t(depth + 1) * opts.indent_spaces + 2;
    return budget_used <= kMaxOutputEstimate;
  }
  return true;
}

// Consumes 15 bytes from the front of fd (getInt<Min,Max> with range < 256
// takes exactly one byte each).
simdjson::fractured_json_options make_options(FuzzData &fd) {
  simdjson::fractured_json_options opts;
  opts.max_total_line_length =
      1 + static_cast<size_t>(fd.getInt<0, 255>()) * (kMaxLineLength / 256);
  opts.max_inline_complexity =
      static_cast<size_t>(fd.getInt<0, 255>()) % (kMaxComplexity + 1);
  opts.max_compact_array_complexity =
      static_cast<size_t>(fd.getInt<0, 255>()) % (kMaxComplexity + 1);
  opts.indent_spaces =
      static_cast<size_t>(fd.getInt<0, 255>()) % (kMaxIndent + 1);
  opts.always_expand_depth = fd.getInt<-1, 8>();
  opts.enable_table_format = fd.getInt<0, 1>() == 1;
  opts.max_table_row_complexity =
      static_cast<size_t>(fd.getInt<0, 255>()) % (kMaxComplexity + 1);
  opts.enable_compact_multiline = fd.getInt<0, 1>() == 1;
  opts.min_compact_array_row_items = 1 + static_cast<size_t>(fd.getInt<0, 63>());
  opts.simple_bracket_padding = fd.getInt<0, 1>() == 1;
  opts.nested_bracket_padding = fd.getInt<0, 1>() == 1;
  opts.colon_padding = fd.getInt<0, 1>() == 1;
  opts.comma_padding = fd.getInt<0, 1>() == 1;
  switch (fd.getInt<0, 2>()) {
  case 1:
    opts.comma_placement = simdjson::table_comma_placement::after_padding;
    break;
  case 2:
    opts.comma_placement =
        simdjson::table_comma_placement::before_padding_except_numbers;
    break;
  default:
    opts.comma_placement = simdjson::table_comma_placement::before_padding;
    break;
  }
  opts.number_alignment = fd.getInt<0, 1>() == 1
                              ? simdjson::number_list_alignment::right
                              : simdjson::number_list_alignment::left;
  return opts;
}

// Throws only on allocation failure or an internal error; neither is a
// finding, so both are swallowed. The re-parse property below is the one
// invariant worth aborting on. Returns false when the input is skipped
// because its output could exceed the budget.
bool format_and_check(const simdjson::dom::element &elem,
                      const simdjson::fractured_json_options &opts,
                      size_t input_size) {
  // Escaping can expand a byte of the input to six bytes of output.
  uint64_t budget_used = uint64_t(input_size) * 6;
  if (!within_output_budget(elem, 0, opts, budget_used)) {
    return false;
  }
  std::string formatted;
#if SIMDJSON_EXCEPTIONS
  try {
    formatted = simdjson::fractured_json(elem, opts);
  } catch (...) {
    return true;
  }
#else
  formatted = simdjson::fractured_json(elem, opts);
#endif
  simdjson::dom::parser reparser;
  simdjson::dom::element reparsed;
  const simdjson::error_code reparse_error =
      reparser.parse(formatted).get(reparsed);
  // Fuzzing builds cap padded allocations at 1 MiB, and table layouts can
  // legitimately grow the output well past that.
  if (reparse_error == simdjson::MEMALLOC) {
    return true;
  }
  if (reparse_error) {
    std::fprintf(stderr,
                 "fractured_json produced output that fails to re-parse\n");
    abort(); // genuine formatter bug, classify as a real finding
  }
  return true;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *Data, size_t Size) {
  simdjson::dom::parser parser;

  // Lane A: whole input as a document, default options.
  simdjson::dom::element elem;
  if (!parser.parse(std::string_view(as_chars(Data), Size)).get(elem)) {
    // Same engine through the string entry point; parse errors from
    // arbitrary bytes are accepted behaviour, so swallow everything.
    if (format_and_check(elem, simdjson::fractured_json_options{}, Size)) {
#if SIMDJSON_EXCEPTIONS
      try {
        (void)simdjson::fractured_json_string(
            std::string_view(as_chars(Data), Size));
      } catch (...) {
      }
#else
      (void)simdjson::fractured_json_string(
          std::string_view(as_chars(Data), Size));
#endif
    }
  }

  // Lane B: fuzzed (bounded) options, then the document.
  FuzzData fd(Data, Size);
  const simdjson::fractured_json_options opts = make_options(fd);
  if (fd) {
    simdjson::dom::parser parser2;
    simdjson::dom::element elem2;
    const std::string_view doc = fd.remainder_as_stringview();
    if (!parser2.parse(doc).get(elem2)) {
      (void)format_and_check(elem2, opts, doc.size());
    }
  }

  return 0;
}

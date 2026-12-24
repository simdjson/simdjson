#ifndef SIMDJSON_SRC_FALLBACK_CPP
#define SIMDJSON_SRC_FALLBACK_CPP

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#include <base.h>
#endif // SIMDJSON_CONDITIONAL_INCLUDE

#include <simdjson/fallback.h>
#include <simdjson/fallback/implementation.h>

#include <simdjson/fallback/begin.h>
#include <generic/stage1/find_next_document_index.h>
#include <generic/stage1/json_comment_scanner.h>
#include <generic/stage2/stringparsing.h>
#include <generic/stage2/logger.h>
#include <generic/stage2/json_iterator.h>
#include <generic/stage2/tape_writer.h>
#include <generic/stage2/tape_builder.h>

//
// Stage 1
//

namespace simdjson {
namespace fallback {

simdjson_warn_unused error_code implementation::create_dom_parser_implementation(
  size_t capacity,
  size_t max_depth,
  std::unique_ptr<internal::dom_parser_implementation>& dst
) const noexcept {
  dst.reset( new (std::nothrow) SIMDJSON_IMPLEMENTATION::dom_parser_implementation() );
  if (!dst) { return MEMALLOC; }
  if (auto err = dst->set_capacity(capacity))
    return err;
  if (auto err = dst->set_max_depth(max_depth))
    return err;
  return SUCCESS;
}

namespace {
namespace stage1 {

class structural_scanner {
public:

simdjson_inline structural_scanner(dom_parser_implementation &_parser, stage1_mode _partial)
  : buf{_parser.buf},
    next_structural_index{_parser.structural_indexes.get()},
    parser{_parser},
    len{static_cast<uint32_t>(_parser.len)},
    partial{_partial} {
}

simdjson_inline void add_structural() {
  *next_structural_index = idx;
  next_structural_index++;
}

simdjson_inline bool is_continuation(uint8_t c) {
  return (c & 0xc0) == 0x80;
}

// The input ends inside the n-byte character at idx: the bytes after it, as
// far as they go, are continuation bytes. Such a character belongs to a string
// that does not close: it is not an error, as with streaming.
simdjson_inline bool is_cut_by_end(size_t n) {
  for (size_t i = size_t(idx) + 1; i < size_t(idx) + n; i++) {
    if (i >= len) { return true; }
    if (!is_continuation(buf[i])) { return false; }
  }
  return false;
}

simdjson_inline void validate_utf8_character() {
  // Continuation
  if (simdjson_unlikely((buf[idx] & 0x40) == 0)) {
    // extra continuation
    error = UTF8_ERROR;
    idx++;
    return;
  }

  // 2-byte
  if ((buf[idx] & 0x20) == 0) {
    // missing continuation
    if (simdjson_unlikely(idx+1 >= len || !is_continuation(buf[idx+1]))) {
      if (idx+1 >= len && is_cut_by_end(2)) { idx = len; return; }
      error = UTF8_ERROR;
      idx++;
      return;
    }
    // overlong: 1100000_ 10______
    if (buf[idx] <= 0xc1) { error = UTF8_ERROR; }
    idx += 2;
    return;
  }

  // 3-byte
  if ((buf[idx] & 0x10) == 0) {
    // missing continuation
    if (simdjson_unlikely(idx+2 >= len || !is_continuation(buf[idx+1]) || !is_continuation(buf[idx+2]))) {
      if (idx+2 >= len && is_cut_by_end(3)) { idx = len; return; }
      error = UTF8_ERROR;
      idx++;
      return;
    }
    // overlong: 11100000 100_____ ________
    if (buf[idx] == 0xe0 && buf[idx+1] <= 0x9f) { error = UTF8_ERROR; }
    // surrogates: U+D800-U+DFFF 11101101 101_____
    if (buf[idx] == 0xed && buf[idx+1] >= 0xa0) { error = UTF8_ERROR; }
    idx += 3;
    return;
  }

  // 4-byte
  // missing continuation
  if (simdjson_unlikely(idx+3 >= len || !is_continuation(buf[idx+1]) || !is_continuation(buf[idx+2]) || !is_continuation(buf[idx+3]))) {
    if (idx+3 >= len && is_cut_by_end(4)) { idx = len; return; }
    error = UTF8_ERROR;
    idx++;
    return;
  }
  // overlong: 11110000 1000____ ________ ________
  if (buf[idx] == 0xf0 && buf[idx+1] <= 0x8f) { error = UTF8_ERROR; }
  // too large: > U+10FFFF:
  // 11110100 (1001|101_)____
  // 1111(1___|011_|0101) 10______
  // also includes 5, 6, 7 and 8 byte characters:
  // 11111___
  if (buf[idx] == 0xf4 && buf[idx+1] >= 0x90) { error = UTF8_ERROR; }
  if (buf[idx] >= 0xf5) { error = UTF8_ERROR; }
  idx += 4;
}

static const uint8_t CHAR_TYPE_SPACE     = 1 << 0;
static const uint8_t CHAR_TYPE_OPERATOR  = 1 << 1;
static const uint8_t CHAR_TYPE_ESC_ASCII = 1 << 2;
static const uint8_t CHAR_TYPE_NON_ASCII = 1 << 3;

const uint8_t char_table[256] = {
  0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
  0x04, 0x05, 0x05, 0x04, 0x04, 0x05, 0x04, 0x04,
  0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
  0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
  0x01, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x02, 0x04, 0x02, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x02, 0x00, 0x02, 0x00, 0x00,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08,
  0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08
};

simdjson_inline bool char_is_type(uint8_t c, uint8_t type) {
  return (char_table[c] & type);
}

simdjson_inline bool char_is_space(uint8_t c) {
  return char_is_type(c, CHAR_TYPE_SPACE);
}

simdjson_inline bool char_is_operator(uint8_t c) {
  return char_is_type(c, CHAR_TYPE_OPERATOR);
}

simdjson_inline bool char_is_space_or_operator(uint8_t c) {
  return char_is_type(c, CHAR_TYPE_SPACE | CHAR_TYPE_OPERATOR);
}

simdjson_inline bool char_is_ascii_stop(uint8_t c) {
  return char_is_type(c, CHAR_TYPE_ESC_ASCII | CHAR_TYPE_NON_ASCII);
}

// Whether the bytes up to and including i end with an odd number of backslashes.
static simdjson_never_inline bool ends_with_odd_backslashes(const uint8_t *buf, uint32_t i) {
  bool odd = false;
  while (buf[i] == '\\') {
    odd = !odd;
    if (i == 0) { break; }
    i--;
  }
  return odd;
}

// Whether the byte at i is white space, an operator or an unescaped quote.
static simdjson_inline bool ends_token(const uint8_t *buf, uint32_t i) {
  switch (buf[i]) {
    case ' ': case '\t': case '\n': case '\r':
    case '[': case ']': case '{': case '}': case ',': case ':':
      return true;
    case '"':
      return i == 0 || !ends_with_odd_backslashes(buf, i - 1);
    default:
      return false;
  }
}

// As in json_scanner.h, a quote that touches the scalar before it does not start
// a token. This is never valid JSON, so scan() indexes such quotes like others
// and they are removed here. Returns the new end. Not inlined, and static, so
// that the members stay in registers in scan(). In a JSON sequence, a quote after
// an RS starts a record: it stays.
static simdjson_never_inline uint32_t *remove_quotes_after_scalars(const uint8_t *buf, uint32_t *begin, uint32_t *end, bool keep_last, bool json_sequence) {
  uint32_t *const last = keep_last ? end - 1 : end;
  uint32_t *out = begin;
  for (const uint32_t *in = begin; in != last; in++) {
    const uint32_t i = *in;
    if (buf[i] != '"' || i == 0 || ends_token(buf, i - 1) || (json_sequence && buf[i - 1] == 0x1E)) { *out++ = i; }
  }
  if (keep_last) { *out++ = *last; }
  return out;
}

static const uint32_t QUOTE_AFTER_SCALAR = 1;
static const uint32_t QUOTE_AFTER_RS = 2;

// Classifies the quote that follows the scalar ending at last. Returns 0 when the
// quote is escaped.
static simdjson_never_inline uint32_t classify_touching_quote(const uint8_t *buf, uint32_t last) {
  if (buf[last] == 0x1E) { return QUOTE_AFTER_RS; }
  return ends_with_odd_backslashes(buf, last) ? 0 : QUOTE_AFTER_SCALAR;
}

// Returns true if the string is unclosed.
simdjson_inline bool validate_string() {
  idx++; // skip first quote
  while (idx < len) {
    do {
      if (char_is_ascii_stop(buf[idx])) { break; }
      idx++;
    } while (idx < len);
    if (idx >= len) { return true; }
    if (buf[idx] == '"') {
      return false;
    }
    if (buf[idx] == '\\') {
      // Length first. parse_unpadded has no byte past len.
      if (idx + 1 < len && simdjson_unlikely(buf[idx + 1] < 0x20)) { unescaped_chars = true; }
      idx += 2;
    } else if (simdjson_unlikely(buf[idx] & 0x80)) {
      validate_utf8_character();
    } else {
      if (buf[idx] < 0x20) { unescaped_chars = true; }
      idx++;
    }
  }
  if (idx >= len) { return true; }
  return false;
}

//
// Parse the entire input in STEP_SIZE-byte chunks.
//
simdjson_warn_unused simdjson_inline error_code scan() {
  bool unclosed_string = false;
  uint32_t touching_quotes = 0;
  for (;idx<len;idx++) {
    do {
      if (!char_is_space(buf[idx])) { break; }
      idx++;
    } while (idx < len);
    if (idx >= len) { break; }
    // String
    if (buf[idx] == '"') {
      add_structural();
      if (validate_string()) { unclosed_string = true; break; }
    // Operator
    } else if (char_is_operator(buf[idx])) {
      add_structural();
    // Primitive or invalid character (invalid characters will be checked in stage 2)
    } else {
      // Anything else, add the structural and go until we find the next one.
      // We also stop on '"' so that an unclosed string still reaches
      // validate_string().
      add_structural();
      while (idx+1<len && !char_is_space_or_operator(buf[idx+1])) {
        if (simdjson_unlikely(buf[idx+1] == '"')) {
          const uint32_t kind = classify_touching_quote(buf, idx);
          touching_quotes |= kind;
          if (kind != 0) { break; }
        }
        idx++;
      }
    }
  }
  const bool json_sequence = partial == stage1_mode::json_sequence_partial || partial == stage1_mode::json_sequence_final;
  if (json_sequence) { touching_quotes &= ~QUOTE_AFTER_RS; }
  if (simdjson_unlikely(touching_quotes != 0)) {
    // The truncation below drops the last index when a string is unclosed. As in
    // the SIMD kernels, that is the scalar when the quote touches one. The JSON
    // sequence modes need the position of the quote instead.
    next_structural_index = remove_quotes_after_scalars(buf, parser.structural_indexes.get(), next_structural_index, unclosed_string && json_sequence, json_sequence);
  }
  // We pad beyond.
  // https://github.com/simdjson/simdjson/issues/906
  // See json_structural_indexer.h for an explanation.
  *next_structural_index = len; // assumed later in partial == stage1_mode::streaming_final
  next_structural_index[1] = len;
  next_structural_index[2] = 0;
  parser.n_structural_indexes = uint32_t(next_structural_index - parser.structural_indexes.get());
  parser.next_structural_index = 0;
  // As in json_structural_indexer.h, before any truncation can discard it.
  if (simdjson_unlikely(unescaped_chars)) { return UNESCAPED_CHARS; }
  if (simdjson_unlikely(parser.n_structural_indexes == 0)) { return EMPTY; }
  // Return a UTF-8 error before streaming truncation.
  if (error != SUCCESS) { return error; }
  if (partial == stage1_mode::streaming_partial) {
    if(unclosed_string) {
      parser.n_structural_indexes--;
      if (simdjson_unlikely(parser.n_structural_indexes == 0)) {
        return parser.structural_indexes[0] == 0 ? CAPACITY : EMPTY;
      }
    }
    // We truncate the input to the end of the last complete document (or zero).
    // See json_structural_indexer.h for ends_with_unfinished_document().
    const bool partial_scalar = !unclosed_string && ends_with_partial_scalar(parser, len);
    const bool unfinished = ends_with_unfinished_document(parser);
    auto new_structural_indexes = find_next_document_index(parser, partial_scalar || unfinished);
    if (new_structural_indexes == 0 && parser.n_structural_indexes > 0) {
      // The batch holds a single document, whose brackets balance but which
      // cannot be valid JSON: it is not too big, it is invalid.
      if (unfinished && find_next_document_index(parser, partial_scalar) != 0) { return TAPE_ERROR; }
      if(parser.structural_indexes[0] == 0) {
        // If the buffer is partial and we started at index 0 but the document is
        // incomplete, it's too big to parse.
        return CAPACITY;
      } else {
        // It is possible that the document could be parsed, we just had a lot
        // of white space.
        parser.n_structural_indexes = 0;
        return EMPTY;
      }
    }
    parser.n_structural_indexes = new_structural_indexes;
  } else if(partial == stage1_mode::streaming_final) {
    if(unclosed_string) { parser.n_structural_indexes--; }
    // We truncate the input to the end of the last complete document (or zero).
    // Because partial == stage1_mode::streaming_final, it means that we may
    // silently ignore trailing garbage. Though it sounds bad, we do it
    // deliberately because many people who have streams of JSON documents
    // will truncate them for processing. E.g., imagine that you are uncompressing
    // the data from a size file or receiving it in chunks from the network. You
    // may not know where exactly the last document will be. Meanwhile the
    // document_stream instances allow people to know the JSON documents they are
    // parsing (see the iterator.source() method).
    parser.n_structural_indexes = find_next_document_index(parser);
    // We store the initial n_structural_indexes so that the client can see
    // whether we used truncation. If initial_n_structural_indexes == parser.n_structural_indexes,
    // then this will query parser.structural_indexes[parser.n_structural_indexes] which is len,
    // otherwise, it will copy some prior index.
    parser.structural_indexes[parser.n_structural_indexes + 1] = parser.structural_indexes[parser.n_structural_indexes];
    // This next line is critical, do not change it unless you understand what you are
    // doing.
    parser.structural_indexes[parser.n_structural_indexes] = uint32_t(len);
    if (parser.n_structural_indexes == 0) { return EMPTY; }
  } else if (partial == stage1_mode::json_sequence_partial) {
    // RFC 7464: use RS positions for batch boundaries
    // A discarded unclosed string also caps how far the filter may scan.
    size_t scan_len = len;
    if(unclosed_string) {
      parser.n_structural_indexes--;
      if (simdjson_unlikely(parser.n_structural_indexes == 0)) { return CAPACITY; }
      scan_len = parser.structural_indexes[parser.n_structural_indexes];
    }
    uint32_t next_batch_start = uint32_t(len);
    auto new_structural_indexes = find_next_document_index_json_sequence(parser, len, false, next_batch_start, scan_len);
    if (new_structural_indexes == DOCUMENT_TOO_LARGE) {
      return CAPACITY;
    }
    if (new_structural_indexes == 0) {
      // An EMPTY batch must still advance next_batch_start, or document_stream
      // re-parses the same bytes forever. CAPACITY when it cannot.
      if (next_batch_start == 0) { return CAPACITY; }
      parser.n_structural_indexes = 0;
      parser.structural_indexes[0] = next_batch_start;
      return EMPTY;
    }
    parser.n_structural_indexes = new_structural_indexes;
    parser.structural_indexes[parser.n_structural_indexes] = next_batch_start;
    // Repeat the RS that starts the next batch, as in json_structural_indexer.h:
    // an invalid last document may make the On-Demand API skip it as a value.
    parser.structural_indexes[parser.n_structural_indexes + 1] = next_batch_start;
  } else if (partial == stage1_mode::json_sequence_final) {
    // RFC 7464: final batch, last document extends to EOF
    // As above: a discarded unclosed string caps how far the filter may scan.
    size_t scan_len = len;
    if(unclosed_string) {
      parser.n_structural_indexes--;
      scan_len = parser.structural_indexes[parser.n_structural_indexes];
    }
    uint32_t next_batch_start = uint32_t(len);
    parser.n_structural_indexes = find_next_document_index_json_sequence(parser, len, true, next_batch_start, scan_len);
    // The filter compacted structural_indexes in place and restored the EOF
    // sentinel past the compacted end, so the copy below is either the start
    // of a truncated document or len, as in streaming_final.
    parser.structural_indexes[parser.n_structural_indexes + 1] = parser.structural_indexes[parser.n_structural_indexes];
    parser.structural_indexes[parser.n_structural_indexes] = uint32_t(len);
    if (simdjson_unlikely(parser.n_structural_indexes == 0)) { return EMPTY; }
  } else if (partial == stage1_mode::comma_delimited_partial) {
    // Comma-delimited: filter root-level commas, use comma positions for batch boundaries
    if(unclosed_string) {
      parser.n_structural_indexes--;
      if (simdjson_unlikely(parser.n_structural_indexes == 0)) {
        return parser.structural_indexes[0] == 0 ? CAPACITY : EMPTY;
      }
    }
    uint32_t next_batch_start = uint32_t(len);
    auto new_structural_indexes = filter_comma_delimited(parser, len, false, next_batch_start);
    if (new_structural_indexes == DOCUMENT_TOO_LARGE) {
      return CAPACITY;
    }
    if (new_structural_indexes == 0) {
      // An EMPTY batch must still advance next_batch_start, or document_stream
      // re-parses the same bytes forever. CAPACITY when it cannot.
      if (next_batch_start == 0) { return CAPACITY; }
      parser.n_structural_indexes = 0;
      parser.structural_indexes[0] = next_batch_start;
      return EMPTY;
    }
    parser.n_structural_indexes = new_structural_indexes;
    parser.structural_indexes[parser.n_structural_indexes] = next_batch_start;
    // As in json_structural_indexer.h: the index past the new end may be stale.
    parser.structural_indexes[parser.n_structural_indexes + 1] = next_batch_start;
  } else if (partial == stage1_mode::comma_delimited_final) {
    // Comma-delimited: final batch, last document extends to EOF
    if(unclosed_string) { parser.n_structural_indexes--; }
    uint32_t next_batch_start = uint32_t(len);
    parser.n_structural_indexes = filter_comma_delimited(parser, len, true, next_batch_start);
    parser.structural_indexes[parser.n_structural_indexes + 1] = parser.structural_indexes[parser.n_structural_indexes];
    parser.structural_indexes[parser.n_structural_indexes] = uint32_t(len);
    if (simdjson_unlikely(parser.n_structural_indexes == 0)) { return EMPTY; }
  } else if(unclosed_string && error == SUCCESS) {
    // Keep an earlier UTF8_ERROR or UNESCAPED_CHARS: iterate_allow_incomplete_json()
    // accepts UNCLOSED_STRING.
    error = UNCLOSED_STRING;
  }
  return error;
}

private:
  const uint8_t *buf;
  uint32_t *next_structural_index;
  dom_parser_implementation &parser;
  uint32_t len;
  uint32_t idx{0};
  error_code error{SUCCESS};
  bool unescaped_chars{false};
  stage1_mode partial;
}; // structural_scanner

} // namespace stage1
} // unnamed namespace

simdjson_warn_unused error_code dom_parser_implementation::stage1(const uint8_t *_buf, size_t _len, stage1_mode partial) noexcept {
  this->buf = _buf;
  this->len = _len;
  stage1::structural_scanner scanner(*this, partial);
  return scanner.scan();
}

// big table for the minifier
static uint8_t jump_table[256 * 3] = {
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 0,
    1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0,
    1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1,
    1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
    0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1,
};

simdjson_warn_unused error_code implementation::strip_comments(const uint8_t *src, uint8_t *dst, size_t len) const noexcept {
  if (src != dst && len != 0) { std::memcpy(dst, src, len); }
  stage1::json_comment_scanner scanner{};
  scanner.scan(dst, 0, len);
  return scanner.finish();
}

simdjson_warn_unused error_code implementation::minify(const uint8_t *buf, size_t len, uint8_t *dst, size_t &dst_len) const noexcept {
  size_t i = 0, pos = 0;
  uint8_t quote = 0;
  uint8_t nonescape = 1;

  // Bytes 0x80 where the byte of word equals c.
  const auto bytes_equal = [](uint64_t word, uint8_t c) -> uint64_t {
    const uint64_t x = word ^ (0x0101010101010101 * c);
    return ~(((x & 0x7F7F7F7F7F7F7F7F) + 0x7F7F7F7F7F7F7F7F) | x | 0x7F7F7F7F7F7F7F7F);
  };
  // A word without quotes or backslashes leaves the string state unchanged:
  // within a string it is copied, outside it loses its white space.
  while (i + 8 <= len) {
    uint64_t word;
    std::memcpy(&word, buf + i, 8);
    if (bytes_equal(word, '"') | bytes_equal(word, '\\')) {
      for (size_t end = i + 8; i < end; i++) {
        unsigned char c = buf[i];
        uint8_t *meta = jump_table + 3 * c;
        quote = quote ^ (meta[0] & nonescape);
        dst[pos] = c;
        pos += meta[2] | quote;
        nonescape = uint8_t(~nonescape) | (meta[1]);
      }
      continue;
    }
    nonescape = 1;
    if (quote || !(bytes_equal(word, ' ') | bytes_equal(word, '\n') | bytes_equal(word, '\r') | bytes_equal(word, '\t'))) {
      std::memcpy(dst + pos, &word, 8);
      pos += 8;
      i += 8;
    } else {
      for (size_t end = i + 8; i < end; i++) {
        unsigned char c = buf[i];
        dst[pos] = c;
        pos += jump_table[3 * c + 2];
      }
    }
  }

  while (i < len) {
    unsigned char c = buf[i];
    uint8_t *meta = jump_table + 3 * c;

    quote = quote ^ (meta[0] & nonescape);
    dst[pos] = c;
    pos += meta[2] | quote;

    i += 1;
    nonescape = uint8_t(~nonescape) | (meta[1]);
  }
  dst_len = pos; // we intentionally do not work with a reference
  // for fear of aliasing
  return quote ? UNCLOSED_STRING : SUCCESS;
}

// credit: based on code from Google Fuchsia (Apache Licensed)
simdjson_warn_unused bool implementation::validate_utf8(const char *buf, size_t len) const noexcept {
  const uint8_t *data = reinterpret_cast<const uint8_t *>(buf);
  uint64_t pos = 0;
  uint32_t code_point = 0;
  while (pos < len) {
    // check of the next 8 bytes are ascii.
    uint64_t next_pos = pos + 16;
    if (next_pos <= len) { // if it is safe to read 8 more bytes, check that they are ascii
      uint64_t v1;
      memcpy(&v1, data + pos, sizeof(uint64_t));
      uint64_t v2;
      memcpy(&v2, data + pos + sizeof(uint64_t), sizeof(uint64_t));
      uint64_t v{v1 | v2};
      if ((v & 0x8080808080808080) == 0) {
        pos = next_pos;
        continue;
      }
    }
    unsigned char byte = data[pos];
    if (byte < 0x80) {
      pos++;
      continue;
    } else if ((byte & 0xe0) == 0xc0) {
      next_pos = pos + 2;
      if (next_pos > len) { return false; }
      if ((data[pos + 1] & 0xc0) != 0x80) { return false; }
      // range check
      code_point = (byte & 0x1f) << 6 | (data[pos + 1] & 0x3f);
      if (code_point < 0x80 || 0x7ff < code_point) { return false; }
    } else if ((byte & 0xf0) == 0xe0) {
      next_pos = pos + 3;
      if (next_pos > len) { return false; }
      if ((data[pos + 1] & 0xc0) != 0x80) { return false; }
      if ((data[pos + 2] & 0xc0) != 0x80) { return false; }
      // range check
      code_point = (byte & 0x0f) << 12 |
                   (data[pos + 1] & 0x3f) << 6 |
                   (data[pos + 2] & 0x3f);
      if (code_point < 0x800 || 0xffff < code_point ||
          (0xd7ff < code_point && code_point < 0xe000)) {
        return false;
      }
    } else if ((byte & 0xf8) == 0xf0) { // 0b11110000
      next_pos = pos + 4;
      if (next_pos > len) { return false; }
      if ((data[pos + 1] & 0xc0) != 0x80) { return false; }
      if ((data[pos + 2] & 0xc0) != 0x80) { return false; }
      if ((data[pos + 3] & 0xc0) != 0x80) { return false; }
      // range check
      code_point =
          (byte & 0x07) << 18 | (data[pos + 1] & 0x3f) << 12 |
          (data[pos + 2] & 0x3f) << 6 | (data[pos + 3] & 0x3f);
      if (code_point <= 0xffff || 0x10ffff < code_point) { return false; }
    } else {
      // we may have a continuation
      return false;
    }
    pos = next_pos;
  }
  return true;
}

} // namespace fallback
} // namespace simdjson

//
// Stage 2
//

namespace simdjson {
namespace fallback {

simdjson_warn_unused error_code dom_parser_implementation::stage2(dom::document &_doc) noexcept {
  return stage2::tape_builder::parse_document(*this, _doc);
}

simdjson_warn_unused error_code dom_parser_implementation::stage2_next(dom::document &_doc) noexcept {
  return stage2::tape_builder::next_document</*BOUNDED=*/false>()(*this, _doc);
}

internal::dom_parser_implementation::stage2_next_function_t dom_parser_implementation::stage2_next_function(bool bounded) const noexcept {
  return bounded ? stage2::tape_builder::next_document</*BOUNDED=*/true>() : stage2::tape_builder::next_document</*BOUNDED=*/false>();
}

SIMDJSON_NO_SANITIZE_MEMORY
simdjson_warn_unused uint8_t *dom_parser_implementation::parse_string(const uint8_t *src, uint8_t *dst, bool replacement_char) const noexcept {
  return fallback::stringparsing::parse_string(src, dst, replacement_char);
}

simdjson_warn_unused uint8_t *dom_parser_implementation::parse_wobbly_string(const uint8_t *src, uint8_t *dst) const noexcept {
  return fallback::stringparsing::parse_wobbly_string(src, dst);
}

simdjson_warn_unused error_code dom_parser_implementation::parse(const uint8_t *_buf, size_t _len, dom::document &_doc) noexcept {
  auto error = stage1(_buf, _len, stage1_mode::regular);
  if (error) { return error; }
  return stage2(_doc);
}

} // namespace fallback
} // namespace simdjson

#include <simdjson/fallback/end.h>

#endif // SIMDJSON_SRC_FALLBACK_CPP

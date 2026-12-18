#ifndef SIMDJSON_GENERIC_ONDEMAND_DOCUMENT_STREAM_INL_H

#ifndef SIMDJSON_CONDITIONAL_INCLUDE
#define SIMDJSON_GENERIC_ONDEMAND_DOCUMENT_STREAM_INL_H
#include "simdjson/generic/ondemand/base.h"
#include "simdjson/generic/ondemand/document_stream.h"
#include "simdjson/generic/ondemand/document-inl.h"
#include "simdjson/generic/implementation_simdjson_result_base-inl.h"
#endif // SIMDJSON_CONDITIONAL_INCLUDE

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace simdjson {
namespace SIMDJSON_IMPLEMENTATION {
namespace ondemand {

#ifdef SIMDJSON_THREADS_ENABLED

inline void stage1_worker::finish() {
  // After calling "run" someone would call finish() to wait
  // for the end of the processing.
  // This function will wait until either the thread has done
  // the processing or, else, the destructor has been called.
  std::unique_lock<std::mutex> lock(locking_mutex);
  cond_var.wait(lock, [this]{return has_work == false;});
}

inline stage1_worker::~stage1_worker() {
  // The thread may never outlive the stage1_worker instance
  // and will always be stopped/joined before the stage1_worker
  // instance is gone.
  stop_thread();
}

inline void stage1_worker::start_thread() {
  std::unique_lock<std::mutex> lock(locking_mutex);
  if(thread.joinable()) {
    return; // This should never happen but we never want to create more than one thread.
  }
  thread = std::thread([this]{
      while(true) {
        std::unique_lock<std::mutex> thread_lock(locking_mutex);
        // We wait for either "run" or "stop_thread" to be called.
        cond_var.wait(thread_lock, [this]{return has_work || !can_work;});
        // If, for some reason, the stop_thread() method was called (i.e., the
        // destructor of stage1_worker is called, then we want to immediately destroy
        // the thread (and not do any more processing).
        if(!can_work) {
          break;
        }
        this->owner->stage1_thread_error = this->owner->run_stage1(*this->stage1_thread_parser,
              this->_next_batch_start);
        this->has_work = false;
        // The condition variable call should be moved after thread_lock.unlock() for performance
        // reasons but thread sanitizers may report it as a data race if we do.
        // See https://stackoverflow.com/questions/35775501/c-should-condition-variable-be-notified-under-lock
        cond_var.notify_one(); // will notify "finish"
        thread_lock.unlock();
      }
    }
  );
}


inline void stage1_worker::stop_thread() {
  std::unique_lock<std::mutex> lock(locking_mutex);
  // We have to make sure that all locks can be released.
  can_work = false;
  has_work = false;
  cond_var.notify_all();
  lock.unlock();
  if(thread.joinable()) {
    thread.join();
  }
}

inline void stage1_worker::run(document_stream * ds, parser * stage1, size_t next_batch_start) {
  std::unique_lock<std::mutex> lock(locking_mutex);
  owner = ds;
  _next_batch_start = next_batch_start;
  stage1_thread_parser = stage1;
  has_work = true;
  // The condition variable call should be moved after thread_lock.unlock() for performance
  // reasons but thread sanitizers may report it as a data race if we do.
  // See https://stackoverflow.com/questions/35775501/c-should-condition-variable-be-notified-under-lock
  cond_var.notify_one(); // will notify the thread lock that we have work
  lock.unlock();
}

#endif  // SIMDJSON_THREADS_ENABLED

simdjson_inline document_stream::document_stream(
  ondemand::parser &_parser,
  const uint8_t *_buf,
  size_t _len,
  size_t _batch_size,
  bool _allow_comma_separated,
  stream_format _format
) noexcept
  : parser{&_parser},
    buf{_buf},
    len{_len},
    batch_size{_batch_size <= MINIMAL_BATCH_SIZE ? MINIMAL_BATCH_SIZE : _batch_size},
    allow_comma_separated{_allow_comma_separated},
    format{_format},
    error{SUCCESS}
    #ifdef SIMDJSON_THREADS_ENABLED
    , use_thread(_parser.threaded) // we need to make a copy because _parser.threaded can change
    #endif
{
}

simdjson_inline document_stream::document_stream() noexcept
  : parser{nullptr},
    buf{nullptr},
    len{0},
    batch_size{0},
    allow_comma_separated{false},
    format{stream_format::whitespace_delimited},
    error{UNINITIALIZED}
    #ifdef SIMDJSON_THREADS_ENABLED
    , use_thread(false)
    #endif
{
}

simdjson_inline document_stream::document_stream(document_stream &&other) noexcept
  : document_stream() {
  *this = std::move(other);
}

simdjson_inline document_stream &document_stream::operator=(document_stream &&other) noexcept {
  if (this == &other) { return *this; }
  #ifdef SIMDJSON_THREADS_ENABLED
  // The stage 1 thread reads the fields of its stream and writes its
  // stage1_thread_parser and stage1_thread_error: stop ours and let the
  // pending batch of the other stream complete before touching either.
  worker.reset();
  if (other.worker) { other.worker->finish(); }
  #endif
  parser = other.parser;
  buf = other.buf;
  len = other.len;
  batch_size = other.batch_size;
  allow_comma_separated = other.allow_comma_separated;
  format = other.format;
  doc = std::move(other.doc);
  error = other.error;
  batch_start = other.batch_start;
  doc_index = other.doc_index;
  #ifdef SIMDJSON_THREADS_ENABLED
  use_thread = other.use_thread;
  stage1_thread_error = other.stage1_thread_error;
  worker = std::move(other.worker);
  stage1_thread_parser = std::move(other.stage1_thread_parser);
  #endif
  return *this;
}

simdjson_inline document_stream::~document_stream() noexcept
{
  #ifdef SIMDJSON_THREADS_ENABLED
  worker.reset();
  #endif
}

inline size_t document_stream::size_in_bytes() const noexcept {
  return len;
}

inline size_t document_stream::truncated_bytes() const noexcept {
  // Stage 1 returns EMPTY on zero-length input before it writes the index
  // sentinels read below, so they would still hold a previous stream's values.
  if (len == 0) { return 0; }
  if(error == CAPACITY) { return len - batch_start; }
  return parser->implementation->structural_indexes[parser->implementation->n_structural_indexes] - parser->implementation->structural_indexes[parser->implementation->n_structural_indexes + 1];
}

simdjson_inline document_stream::iterator::iterator() noexcept
  : stream{nullptr}, finished{true} {
}

simdjson_inline document_stream::iterator::iterator(document_stream* _stream, bool is_end) noexcept
  : stream{_stream}, finished{is_end} {
}

simdjson_inline simdjson_result<ondemand::document_reference> document_stream::iterator::operator*() noexcept {
  return simdjson_result<ondemand::document_reference>(stream->doc, stream->error);
}

simdjson_inline document_stream::iterator& document_stream::iterator::operator++() noexcept {
  // If there is an error, then we want the iterator
  // to be finished, no matter what. (E.g., we do not
  // keep generating documents with errors, or go beyond
  // a document with errors.)
  //
  // Users do not have to call "operator*()" when they use operator++,
  // so we need to end the stream in the operator++ function.
  //
  // Note that setting finished = true is essential otherwise
  // we would enter an infinite loop.
  if (stream->error) { finished = true; }
  // Note that stream->error() is guarded against error conditions
  // (it will immediately return if stream->error casts to false).
  // In effect, this next function does nothing when (stream->error)
  // is true (hence the risk of an infinite loop).
  stream->next();
  // If that was the last document, we're finished.
  // It is the only type of error we do not want to appear
  // in operator*.
  if (stream->error == EMPTY) { finished = true; }
  // If we had any other kind of error (not EMPTY) then we want
  // to pass it along to the operator* and we cannot mark the result
  // as "finished" just yet.
  return *this;
}

simdjson_inline bool document_stream::iterator::at_end() const noexcept {
  return finished;
}


simdjson_inline bool document_stream::iterator::operator!=(const document_stream::iterator &other) const noexcept {
  return finished != other.finished;
}

simdjson_inline bool document_stream::iterator::operator==(const document_stream::iterator &other) const noexcept {
  return finished == other.finished;
}

simdjson_inline document_stream::iterator document_stream::begin() noexcept {
  start();
  // If there are no documents, we're finished.
  return iterator(this, error == EMPTY);
}

simdjson_inline document_stream::iterator document_stream::end() noexcept {
  return iterator(this, true);
}

inline void document_stream::start() noexcept {
  if (error) { return; }
  error = parser->allocate(batch_size, parser->max_depth());
  if (error) { return; }
  // Always run the first stage 1 parse immediately
  batch_start = 0;
  error = run_stage1(*parser, batch_start);
  while(error == EMPTY) {
    // In exceptional cases, we may start with an empty block
    batch_start = next_batch_start();
    if (batch_start >= len) { return; }
    error = run_stage1(*parser, batch_start);
  }
  if (error) { return; }
  // For json_sequence mode, structural_indexes[0] points to the actual JSON value
  // after the RS delimiter and any following whitespace. For regular mode, it is
  // the offset from batch_start to the first document in the batch.
  doc_index = batch_start + parser->implementation->structural_indexes[0];
  // A colon is never a document. Stage 1 can leave one between two values.
  if (doc_index < len && buf[doc_index] == ':') { error = TAPE_ERROR; return; }
  doc = document(json_iterator(&buf[batch_start], parser));
  doc.iter._streaming = true;

  #ifdef SIMDJSON_THREADS_ENABLED
  // A cut at stray punctuation is reported when this batch's documents are
  // consumed. Do not stage the batch that starts on that punctuation.
  if (use_thread && next_batch_start() < len && !parser->invalid_tail_error) {
    // Kick off the first thread on next batch if needed
    if (worker.get() == nullptr) {
      worker.reset(new(std::nothrow) stage1_worker());
      if (worker.get() == nullptr) { error = MEMALLOC; return; }
    }
    // load_from_stage1_thread() swaps *parser with stage1_thread_parser, which
    // then parses every other batch: give it the same settings.
    stage1_thread_parser.set_max_capacity(parser->max_capacity());
    stage1_thread_parser.set_allocator(parser->get_allocator());
    error = stage1_thread_parser.allocate(batch_size, parser->max_depth());
    if (error) { return; }
    worker->start_thread();
    start_stage1_thread();
    if (error) { return; }
  }
  #endif // SIMDJSON_THREADS_ENABLED
}

inline void document_stream::next() noexcept {
  // We always enter at once once in an error condition.
  if (error) { return; }
  next_document();
  if (error) { return; }
  auto indexes = parser->implementation->structural_indexes.get();
  auto cur_struct_index = doc.iter._root - indexes;
  const auto n_structural =
      static_cast<int64_t>(parser->implementation->n_structural_indexes);
  doc_index = batch_start + indexes[cur_struct_index];
  // The index at n_structural is the batch sentinel. One comparison separates
  // that from an in-batch root, so a well-formed document does not repeat the
  // range test. A colon between values is not a document: the tail scan does
  // not run when the batch ends on an ordinary object.
  if (cur_struct_index >= n_structural) {
    // The batch was cut at stray punctuation. Stop after the documents that
    // completed, at that punctuation, instead of parsing it as a document.
    if (parser->invalid_tail_error) {
      doc_index = batch_start + parser->invalid_tail_offset;
      error = parser->invalid_tail_error;
      return;
    }
    error = EMPTY;
    // Load another batch (if available)
    while (error == EMPTY) {
      batch_start = next_batch_start();
      if (batch_start >= len) { break; }
      #ifdef SIMDJSON_THREADS_ENABLED
      if(use_thread) {
        load_from_stage1_thread();
      } else {
        error = run_stage1(*parser, batch_start);
      }
      #else
      error = run_stage1(*parser, batch_start);
      #endif
      /**
       * Whenever we move to another window, we need to update all pointers to make
       * it appear as if the input buffer started at the beginning of the window.
       *
       * Take this input:
       *
       * {"z":5}  {"1":1,"2":2,"4":4} [7,  10,   9]  [15,  11,   12, 13]  [154,  110,   112, 1311]
       *
       * Say you process the following window...
       *
       * '{"z":5}  {"1":1,"2":2,"4":4} [7,  10,   9]'
       *
       * When you do so, the json_iterator has a pointer at the beginning of the memory region
       * (pointing at the beginning of '{"z"...'.
       *
       * When you move to the window that starts at...
       *
       * '[7,  10,   9]  [15,  11,   12, 13] ...
       *
       * then it is not sufficient to just run stage 1. You also need to re-anchor the
       * json_iterator so that it believes we are starting at '[7,  10,   9]...'.
       *
       * Under the DOM front-end, this gets done automatically because the parser owns
       * the pointer the data, and when you call stage1 and then stage2 on the same
       * parser, then stage2 will run on the pointer acquired by stage1.
       *
       * That is, stage1 calls "this->buf = _buf" so the parser remembers the buffer that
       * we used. But json_iterator has no callback when stage1 is called on the parser.
       * In fact, I think that the parser is unaware of json_iterator.
       *
       *
       * So we need to re-anchor the json_iterator after each call to stage 1 so that
       * all of the pointers are in sync.
       */
      doc.iter = json_iterator(&buf[batch_start], parser);
      doc.iter._streaming = true;
      /**
       * End of resync.
       */

      if (error) { continue; } // If the error was EMPTY, we may want to load another batch.
      doc_index = batch_start + parser->implementation->structural_indexes[0];
      if (doc_index < len && buf[doc_index] == ':') { error = TAPE_ERROR; return; }
    }
  } else if (simdjson_unlikely(cur_struct_index >= 0 && doc_index < len && buf[doc_index] == ':')) {
    // In-batch root. The index is already known to be inside this batch.
    error = TAPE_ERROR;
  }
}

simdjson_inline uint8_t document_stream::document_delimiter() const noexcept {
  switch (format) {
    case stream_format::newline_delimited: return '\n';
    case stream_format::json_sequence: return 0x1E;
    default: return 0;
  }
}

simdjson_inline bool document_stream::skip_to_delimiter(uint8_t delimiter) noexcept {
  const uint8_t *const base = &buf[batch_start];
  const token_position pos = doc.iter.position();
  const token_position end = doc.iter.end_position();
  if (pos >= end) { return false; }
  const size_t here = size_t(doc.iter.token.peek(pos) - base);
  const size_t batch_len =
      (len - batch_start < batch_size) ? len - batch_start : batch_size;
  if (here >= batch_len) { return false; }
  const uint8_t *const found = static_cast<const uint8_t *>(
      std::memchr(base + here, delimiter, batch_len - here));
  if (found == nullptr) { return false; }

  const uint32_t boundary = uint32_t(found - base);
  // The answer is near `pos`: the delimiter ends the current document, while
  // `end` spans the whole batch. Gallop first so the cost follows the distance
  // rather than the size of the batch.
  token_position lo = pos;
  size_t hop = 1;
  while (lo + hop < end && lo[hop] < boundary) { lo += hop; hop <<= 1; }
  token_position hi = (lo + hop < end) ? lo + hop : end;
  while (lo < hi) {
    const token_position mid = lo + ((hi - lo) >> 1);
    if (*mid < boundary) { lo = mid + 1; } else { hi = mid; }
  }
  doc.iter.token.set_position(lo);
  return true;
}

inline void document_stream::next_document() noexcept {
  // Iteration stops at the first document that met a fatal error. The error
  // may have abandoned the document's iterator, which then no longer has a
  // parser to walk the rest of the document with.
  if (!doc.iter.is_alive() || doc.iter.error) {
    error = doc.iter.error ? doc.iter.error : TAPE_ERROR;
    return;
  }
  // A delimiter that cannot occur inside a document tells us where the current
  // one ends, so we can jump there instead of walking every structural. Only
  // valid while the iterator is still inside the document: a consumed document
  // already sits on the next one's first token, and skip_child() returns at
  // once for it.
  //
  // The jump does not structure-validate the unread remainder of the current
  // document: under newline_delimited / json_sequence the next delimiter is
  // assumed to be the true document boundary. Callers that leave depth() > 0
  // while violating that contract (e.g. pretty multi-line JSON under
  // newline_delimited) can mis-align following documents; use
  // whitespace_delimited if unsure.
  const uint8_t delimiter = document_delimiter();
  if (delimiter != 0 && !error && doc.iter.depth() > 0 &&
      skip_to_delimiter(delimiter)) {
    doc.iter._depth = 1;
    doc.iter._string_buf_loc = parser->string_buf.get();
#if SIMDJSON_DEVELOPMENT_CHECKS
    parser->start_string_pass();
#endif
    doc.iter._root = doc.iter.position();
    return;
  }
  // Go to next place where depth=0 (document depth)
  error = doc.iter.skip_child(0);
  if (error) { return; }
  // Always set depth=1 at the start of document
  doc.iter._depth = 1;
  // consume comma if comma separated is allowed
  if (allow_comma_separated) {
    error_code ignored = doc.iter.consume_character(',');
    static_cast<void>(ignored); // ignored on purpose
  }
  // Resets the string buffer at the beginning, thus invalidating the strings.
  doc.iter._string_buf_loc = parser->string_buf.get();
#if SIMDJSON_DEVELOPMENT_CHECKS
  parser->start_string_pass();
#endif
  doc.iter._root = doc.iter.position();
}

inline size_t document_stream::next_batch_start() const noexcept {
  return batch_start + parser->implementation->structural_indexes[parser->implementation->n_structural_indexes];
}

// End of the complete documents in [pos, end). Balanced brackets are not
// enough: On-Demand may skip the ] in `[1,]` as a value. The result is end
// when every document is complete. Nesting is tracked in an inline bitset of
// 1024 levels and grows only past that. parser.max_depth() is a development
// check: it does not end a release stream, and it is not allocated up front.
// On failure to grow the bitset, error is MEMALLOC and the returned pointer is
// the last complete document (or pos, when none completed).
inline const uint32_t *end_of_complete_documents(const uint8_t *batch, const uint32_t *pos, const uint32_t *end, error_code &error) noexcept {
  error = SUCCESS;
  uint64_t inline_bits[16]{};
  std::unique_ptr<uint64_t[]> extra_bits;
  uint64_t *is_object = inline_bits;
  size_t capacity = 1024;
  size_t depth = 0;
  enum { value, first_value, key, first_key, colon, comma_or_close } expected = value;
  const uint32_t *cut = pos;
  for (; pos < end; pos++) {
    const uint8_t c = batch[*pos];
    if (expected == comma_or_close && depth == 0) { // next document
      cut = pos;
      expected = value;
    }
    const bool in_object = depth > 0 && ((is_object[(depth - 1) / 64] >> ((depth - 1) % 64)) & 1);
    switch (expected) {
      case value: case first_value:
        if (c == ']' && expected == first_value) { depth--; expected = comma_or_close; break; }
        if (c == ',' || c == ':' || c == ']' || c == '}') { error = TAPE_ERROR; return cut; }
        expected = comma_or_close;
        if (c == '[' || c == '{') {
          if (depth == capacity) {
            const size_t room = size_t(end - pos);
            size_t grown = capacity << 1;
            if (grown < capacity) { error = MEMALLOC; return cut; }
            const size_t need = depth + room;
            if (need >= depth && grown > need) { grown = need; }
            if (grown <= capacity) { error = MEMALLOC; return cut; }
            const size_t words = (grown + 63) / 64;
            std::unique_ptr<uint64_t[]> bigger(new (std::nothrow) uint64_t[words]());
            if (!bigger) { error = MEMALLOC; return cut; }
            const size_t old_words = (capacity + 63) / 64;
            std::memcpy(bigger.get(), is_object, old_words * sizeof(uint64_t));
            extra_bits = std::move(bigger);
            is_object = extra_bits.get();
            capacity = grown;
          }
          const uint64_t bit = uint64_t(1) << (depth % 64);
          is_object[depth / 64] = (c == '{') ? (is_object[depth / 64] | bit) : (is_object[depth / 64] & ~bit);
          depth++;
          expected = (c == '{') ? first_key : first_value;
        }
        break;
      case key: case first_key:
        if (c == '}' && expected == first_key) { depth--; expected = comma_or_close; break; }
        if (c != '"') { error = TAPE_ERROR; return cut; }
        expected = colon;
        break;
      case colon:
        if (c != ':') { error = TAPE_ERROR; return cut; }
        expected = value;
        break;
      case comma_or_close:
        if (c == ',') { expected = in_object ? key : value; break; }
        if (c != (in_object ? '}' : ']')) { error = TAPE_ERROR; return cut; }
        depth--;
        break;
    }
  }
  if (depth == 0 && expected == comma_or_close) { return end; }
  return cut;
}

// If the byte past the batch could continue its last document, end the batch
// before an invalid tail, so that On-Demand cannot read past it. Once per batch.
// A syntax error at the cut is stored in tail_error and reported after the
// documents that completed. An allocation failure is not stored there.
simdjson_never_inline error_code end_batch_before_invalid_tail(
    internal::dom_parser_implementation &impl, const uint8_t *batch, size_t window,
    error_code &tail_error, uint32_t &tail_offset) noexcept {
  tail_error = SUCCESS;
  tail_offset = 0;
  const uint32_t n = impl.n_structural_indexes;
  if (n == 0) { return SUCCESS; }
  const uint32_t *const first = impl.structural_indexes.get();
  const uint32_t *const end = first + n;
  const uint8_t next = batch[*end];
  const uint8_t last = batch[*(end - 1)];
  if (!(next == ',' || next == ':' || next == ']' || next == '}' ||
        last == ',' || last == ':' || last == '[' || last == '{')) {
    return SUCCESS;
  }
  // A valid tail is the last document. Walk back only while the structural
  // could still belong to it, and scan the whole batch only when that span
  // is not finished. A comma between documents is not a comma inside the
  // document before it.
  const uint32_t *start = end - 1;
  for (; start > first; start--) {
    const uint8_t c = batch[*start];
    const uint8_t previous = batch[*(start - 1)];
    if (c != ',' && c != ':' && c != ']' && c != '}' &&
        previous != '[' && previous != '{' && previous != ',' && previous != ':') {
      break;
    }
  }
  error_code scan_error = SUCCESS;
  const uint32_t *cut = end_of_complete_documents(batch, start, end, scan_error);
  // The short span starts in the value state, so punctuation that belongs to
  // an earlier document looks like a syntax error. Trust only a scan from the
  // first index.
  if (start != first && (scan_error || cut != end)) {
    scan_error = SUCCESS;
    cut = end_of_complete_documents(batch, first, end, scan_error);
  }
  // A nesting bitmap that cannot grow is not a malformed tail. Documents that
  // already ended stay in the batch. If none did, fail with MEMALLOC.
  if (scan_error == MEMALLOC) {
    if (cut != first && cut != end) {
      impl.n_structural_indexes = uint32_t(cut - first);
      impl.structural_indexes[impl.n_structural_indexes + 1] = *cut; // for truncated_bytes()
      return SUCCESS;
    }
    return MEMALLOC;
  }
  if (cut == end) {
    // Stage 1 may already start the next batch on a colon. A colon is not a
    // separator. ',' and ']' still end a comma-delimited batch cleanly.
    if (size_t(*end) < window && next == ':') {
      tail_error = TAPE_ERROR;
      tail_offset = *end;
    }
    return SUCCESS;
  }
  if (cut == first) { return TAPE_ERROR; }
  impl.n_structural_indexes = uint32_t(cut - first);
  impl.structural_indexes[impl.n_structural_indexes + 1] = *cut; // for truncated_bytes()
  // An incomplete document continues in the next batch. A syntax error does not.
  if (scan_error == TAPE_ERROR) {
    tail_error = TAPE_ERROR;
    tail_offset = *cut;
  }
  return SUCCESS;
}

inline error_code document_stream::run_stage1(ondemand::parser &p, size_t _batch_start) noexcept {
  // This code only updates the structural index in the parser, it does not update any json_iterator
  // instance.
  p.invalid_tail_error = SUCCESS;
  p.invalid_tail_offset = 0;
  size_t remaining = len - _batch_start;
  stage1_mode mode;
  if (remaining <= batch_size) {
    // Final batch
    switch (format) {
      case stream_format::json_sequence:
        mode = stage1_mode::json_sequence_final;
        break;
      case stream_format::comma_delimited:
        mode = stage1_mode::comma_delimited_final;
        break;
      default:
        mode = stage1_mode::streaming_final;
        break;
    }
    error_code err = p.implementation->stage1(&buf[_batch_start], remaining, mode);
#if SIMDJSON_ALLOW_TRAILING_COMMAS
    if (!err) { p.drop_trailing_commas(&buf[_batch_start]); }
#endif
    return err ? err : end_batch_before_invalid_tail(
        *p.implementation, &buf[_batch_start], remaining,
        p.invalid_tail_error, p.invalid_tail_offset);
  } else {
    // Partial batch
    switch (format) {
      case stream_format::json_sequence:
        mode = stage1_mode::json_sequence_partial;
        break;
      case stream_format::comma_delimited:
        mode = stage1_mode::comma_delimited_partial;
        break;
      default:
        mode = stage1_mode::streaming_partial;
        break;
    }
    error_code err = p.implementation->stage1(&buf[_batch_start], batch_size, mode);
#if SIMDJSON_ALLOW_TRAILING_COMMAS
    if (!err) { p.drop_trailing_commas(&buf[_batch_start]); }
#endif
    return err ? err : end_batch_before_invalid_tail(
        *p.implementation, &buf[_batch_start], batch_size,
        p.invalid_tail_error, p.invalid_tail_offset);
  }
}

simdjson_inline size_t document_stream::iterator::current_index() const noexcept {
  return stream->doc_index;
}

simdjson_inline std::string_view document_stream::iterator::source() const noexcept {
  // On error (e.g., CAPACITY), there is no document to walk: return the rest of
  // the input, as the DOM document_stream does.
  if (stream->error) {
    return std::string_view(reinterpret_cast<const char*>(stream->buf) + current_index(), stream->len - current_index());
  }
  // Always walk from the root of the document, whatever the current position
  // of the document iterator: the user may have already consumed part of the
  // document, so the iterator's current depth must not be used here.
  depth_t depth = 1;
  auto cur_struct_index = stream->doc.iter._root - stream->parser->implementation->structural_indexes.get();

  // Process the first token to determine if scalar value
  {
    switch (stream->buf[stream->batch_start + stream->parser->implementation->structural_indexes[cur_struct_index]]) {
      case '{': case '[':   // Depth=1 already at start of document
        break;
      case '}': case ']':
        depth--;
        break;
      default:    // Scalar value document
        // This returns a string spanning from start of value to the beginning of the next document (excluded)
        {
          auto next_index = stream->batch_start + stream->parser->implementation->structural_indexes[++cur_struct_index];
          // normally the length would be next_index - current_index() - 1, except for the last document
          size_t svlen = next_index - current_index();
          const char *start = reinterpret_cast<const char*>(stream->buf) + current_index();
          // When the scalar is followed by a truncated document, the structural
          // indexes of that document were dropped and next_index is the end of
          // the input, so we bound the scalar by scanning the token itself.
          size_t token_len = 0;
          if (*start == '"') {
            token_len = 1;
            while (token_len < svlen) {
              char c = start[token_len++];
              if (c == '\\') {
                token_len++;
              } else if (c == '"') {
                break;
              }
            }
          } else {
            while (token_len < svlen) {
              char c = start[token_len];
              if (std::isspace(static_cast<unsigned char>(c)) || c == ',' || c == '{' || c == '[' || c == '\0' || static_cast<uint8_t>(c) == 0x1E) {
                break;
              }
              token_len++;
            }
          }
          if (token_len > 0 && token_len < svlen) {
            svlen = token_len;
          }
          // Trim trailing whitespace, NUL, and RS (0x1E). In RFC 7464
          // json_sequence mode the scanner classifies RS as a scalar
          // character, so an RS-prefixed scalar document (number / true /
          // false / null / string) has no closing structural index and the
          // slice runs all the way up to the next document's RS. RS cannot
          // legally appear in a JSON value at the source level (control
          // characters in strings must be escaped as \u001E), so stripping
          // it is safe in every stream_format.
          while(svlen > 1 && (std::isspace(static_cast<unsigned char>(start[svlen-1])) || start[svlen-1] == '\0' || static_cast<uint8_t>(start[svlen-1]) == 0x1E || (stream->format == stream_format::comma_delimited && start[svlen-1] == ','))) {
            svlen--;
          }
          return std::string_view(start, svlen);
        }
    }
    cur_struct_index++;
  }

  // The structural index at n_structural_indexes is the end of the batch, not
  // a token: it must not be read as a closing bracket.
  const int64_t n_structural_indexes = static_cast<int64_t>(stream->parser->implementation->n_structural_indexes);
  while (cur_struct_index < n_structural_indexes) {
    switch (stream->buf[stream->batch_start + stream->parser->implementation->structural_indexes[cur_struct_index]]) {
      case '{': case '[':
        depth++;
        break;
      case '}': case ']':
        depth--;
        break;
    }
    if (depth == 0) { break; }
    cur_struct_index++;
  }
  // An invalid last document such as "[1 2" is never closed: it runs to the
  // end of the batch, and not one byte past it.
  if (cur_struct_index >= n_structural_indexes) {
    return std::string_view(reinterpret_cast<const char*>(stream->buf) + current_index(), stream->batch_start + stream->parser->implementation->structural_indexes[cur_struct_index] - current_index());
  }

  return std::string_view(reinterpret_cast<const char*>(stream->buf) + current_index(), stream->parser->implementation->structural_indexes[cur_struct_index] - current_index() + stream->batch_start + 1);;
}

inline error_code document_stream::iterator::error() const noexcept {
  return stream->error;
}

#ifdef SIMDJSON_THREADS_ENABLED

inline void document_stream::load_from_stage1_thread() noexcept {
  worker->finish();
  // Swap to the parser that was loaded up in the thread. Make sure the parser has
  // enough memory to swap to, as well.
  std::swap(stage1_thread_parser,*parser);
  error = stage1_thread_error;
  // An EMPTY batch (no complete document in it, e.g. a run of white space at
  // least batch_size long) is not the end of the stream: next() moves on to
  // the batch after it, so queue that batch now as we would after a success.
  // Returning here would leave no job for the next call, which then swaps
  // the stale previous batch back in and ends the stream early.
  if (error && error != EMPTY) { return; }
  // The documents of this batch are still yielded. Do not stage the batch
  // that starts on the stray punctuation.
  if (parser->invalid_tail_error) { return; }

  // If there's anything left, start the stage 1 thread!
  if (next_batch_start() < len) {
    start_stage1_thread();
  }
}

inline void document_stream::start_stage1_thread() noexcept {
  // we call the thread on a lambda that will update
  // this->stage1_thread_error
  // there is only one thread that may write to this value
  // TODO this is NOT exception-safe.
  this->stage1_thread_error = UNINITIALIZED; // In case something goes wrong, make sure it's an error
  size_t _next_batch_start = this->next_batch_start();

  worker->run(this, & this->stage1_thread_parser, _next_batch_start);
}

#endif // SIMDJSON_THREADS_ENABLED

} // namespace ondemand
} // namespace SIMDJSON_IMPLEMENTATION
} // namespace simdjson

namespace simdjson {

simdjson_inline simdjson_result<SIMDJSON_IMPLEMENTATION::ondemand::document_stream>::simdjson_result(
  error_code error
) noexcept :
    implementation_simdjson_result_base<SIMDJSON_IMPLEMENTATION::ondemand::document_stream>(error)
{
}
simdjson_inline simdjson_result<SIMDJSON_IMPLEMENTATION::ondemand::document_stream>::simdjson_result(
  SIMDJSON_IMPLEMENTATION::ondemand::document_stream &&value
) noexcept :
    implementation_simdjson_result_base<SIMDJSON_IMPLEMENTATION::ondemand::document_stream>(
      std::forward<SIMDJSON_IMPLEMENTATION::ondemand::document_stream>(value)
    )
{
}

}

#endif // SIMDJSON_GENERIC_ONDEMAND_DOCUMENT_STREAM_INL_H

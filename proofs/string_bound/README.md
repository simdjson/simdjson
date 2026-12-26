# String buffer bound

This Lake project proves that the string buffer allocated by simdjson is always
large enough. `document::allocate` and `ondemand::parser::allocate` reserve

    5 * (capacity / 3) + SIMDJSON_PADDING, rounded up to a multiple of 64

bytes. The theorems bound the last byte that is stored to, not only the bytes
that are kept: the string parser stores whole SIMD vectors, up to 64 bytes at a
time, and these run past the end of each string.

## What is proved

The statements are in `StringBound/Main.lean`.

- `dom_string_buffer_sufficient`: `dom_parser_implementation::parse` stays in
  the buffer for every input, valid or not, with any bytes after the document.
  Stage 1 is modeled too. This covers padded and unpadded input, any maximum
  depth, and `number_as_string`.
- `stream_string_buffer_sufficient`: the same for each document of a
  `dom::document_stream`, for structural indexes that satisfy the hypotheses
  `Indexed`, `BatchEnd` and `Tail` (see below).
- `ondemand_string_buffer_sufficient`: On-Demand stays in the buffer when each
  string of a document is read at most once, in any order, with or without
  replacement characters or WTF-8. This is the documented rule for On-Demand
  strings. Reading a string again without a rewind is outside of the theorem.
- `string_capacity_fits_32_bits`: the capacities accepted by
  `document::allocate` on a 32-bit system do not overflow the computation.

`StringBound/Witness.lean` checks two inputs by evaluation:

- With 64-byte stores, an array of 64 empty strings (193 bytes) stores to byte
  383 of the 384 that are allocated. There is one byte to spare.
- The document `""` with a capacity of 2 would overflow with 64-byte stores.
  The DOM theorems thus require a capacity of at least 3. The DOM parser always
  allocates for at least `MINIMAL_DOCUMENT_CAPACITY` (32) bytes.

## Why it holds

A string with `n` bytes between its quotes takes `n + 2` bytes of the document.
It takes at most `n + 5` bytes of the DOM string buffer: a 4-byte length, the
content, and a null byte. No escape sequence grows when it is decoded. Inside a
container, a `[`, `{`, `,` or `:` comes before each string. After `j` strings
and `t` content bytes, the buffer holds at most `5 * j + t` bytes and the
document offset is at least `3 * j + t`. A big integer kept as a string has at
least 19 digits, so its 5 extra bytes are covered.

The last string must also leave one byte of the document after it. Otherwise
the bound fails by one byte. A single document ends with a closing bracket. For
streams, this is the hypothesis `Tail`.

## The hypotheses for streams

The batch code in `src/generic/stage1/find_next_document_index.h` is not
modeled. The stream theorem relies on these facts about it:

- `Indexed`: the indexes increase, each string closes before the next index,
  and the digits of a number end before the next index. Stage 1 gives this, and
  the filters for JSON sequences and comma-delimited documents keep it.
- `BatchEnd`: what `set_bounded_batch` decides. Either stage 2 stops at the end
  of the batch, or the token after the batch cannot continue a document.
- `Tail`: the last token is not a scalar, or a byte of the batch follows it, or
  `find_next_document_index` found a document boundary or balanced brackets.

## Where the model differs from the C++ code

- Loops take a bound on their number of iterations. The theorems hold for every
  bound.
- Whether a number or an atom is valid is an arbitrary function. This includes
  `NaN` and `Infinity` with `SIMDJSON_ENABLE_NAN_INF`. The model assumes that
  `parse_number` reports a big integer only from 19 digits on.
- Stage 1 errors other than an unclosed string are ignored, so the model
  accepts more documents than the parser.
- `parse_string_safe` finishes from a copy of the end of the input. The model
  uses the same loop on the input itself.
- Offsets are natural numbers. They do not overflow.
- `SIMDJSON_EXPERIMENTAL_ALLOW_INCOMPLETE_JSON` is not modeled.

## Which code the model follows

| Model | C++ |
| --- | --- |
| `stringCapacity` | `include/simdjson/dom/document-inl.h`, `include/simdjson/generic/ondemand/parser-inl.h` |
| `scan` | `src/generic/stage1/json_scanner.h`, `json_string_scanner.h`, `src/fallback.cpp` |
| `unescape` | `src/generic/stage2/stringparsing.h`, `include/simdjson/*/stringparsing_defs.h` |
| `walk`, `step` | `src/generic/stage2/json_iterator.h` |
| `visitString`, `visitNumber` | `src/generic/stage2/tape_builder.h` |
| `BatchEnd` | `set_bounded_batch` in `include/simdjson/dom/document_stream-inl.h` |
| `Read`, `locAfter` | `unescape` in `include/simdjson/generic/ondemand/json_iterator-inl.h` |

## Build

Lean 4.24.0 is required.

```bash
cd proofs/string_bound
lake build
```

The build prints the axioms of the theorems: only `propext`,
`Classical.choice`, and `Quot.sound`.

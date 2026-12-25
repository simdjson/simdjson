# DOM tape bound

This Lake project proves a tape-word bound for the executable model in
`TapeBound/Model.lean`. The theorem is about that model. It is evidence for
the DOM allocation `capacity + 5`, and the model follows the default parser
closely enough to count the words written before the parse returns.

## What is proved

`TapeBound.least_tape_bound_constant` says:

- for every buffer, padding byte, and maximum depth, the model writes at most
  `buf.length + 5` tape words;
- no smaller constant works for every input of the model.

The lower bound uses the length-5 input `[[[1]` with padding byte `]`. That
input writes 10 tape words. The same count is checked for the next two members
of the family `[[[1` followed by `k` copies of `,1` and then `]`:

- `k = 0` writes 10 words and has length 5;
- `k = 1` writes 12 words and has length 7;
- `k = 2` writes 14 words and has length 9.

The general statement for every `k` is not proved here. The three checked
witnesses, together with the upper bound, already show that 5 is minimal for
the model.

## Where the model differs from the C++ parser

The theorem counts words written by `tapeWordsList`. Two parser behaviors are
outside that count:

- `parsePrimitive` accepts `true`, `false`, `null`, strings, and numbers.
  It rejects `NaN` and `Infinity`. That matches the default build, where
  `SIMDJSON_ENABLE_NAN_INF` is 0. With that option enabled, a nonfinite atom
  is a two-word value, and the model stops without writing those words.
- `stage1Go` treats every quote outside a string as the start of a string.
  The SIMD scanner in `src/generic/stage1/json_string_scanner.h` clears a
  quote when the preceding backslash run has odd length, including outside a
  string. For `[1] \" ]`, the model reports an unclosed string and counts
  zero words. The default parser writes six tape words and then returns
  `TAPE_ERROR`.

On the default parser, `[1] \" ]` wrote 6 tape words and `[NaN,1]` wrote no
completed root word. Both counts are within `length + 5`. The proved
statement is the bound on the model.

## Build

Lean 4.24.0 is required.

```bash
cd proofs/tape_bound
lake build
```

`#print axioms TapeBound.least_tape_bound_constant` reports only `propext`,
`Classical.choice`, and `Quot.sound`.

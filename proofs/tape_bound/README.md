# DOM tape bound

This Lake project proves that the DOM tape allocation `capacity + 5` is large
enough, and that 5 is the least constant that works for every input.

The model is in `TapeBound/Model.lean`. It follows stage 1 structural indexing
and the stage 2 tape walk closely enough to count the words written before the
parse returns.

## What is proved

`TapeBound.least_tape_bound_constant` says:

- for every buffer, padding byte, and maximum depth, the model writes at most
  `buf.length + 5` tape words;
- no smaller constant works for every input.

The lower bound uses the length-5 input `[[[1]` with padding byte `]`. That
input writes 10 tape words. The same count is checked for the next two members
of the family `[[[1` followed by `k` copies of `,1` and then `]`:

- `k = 0` writes 10 words and has length 5;
- `k = 1` writes 12 words and has length 7;
- `k = 2` writes 14 words and has length 9.

The general statement for every `k` is not proved here. The three checked
witnesses, together with the upper bound, already show that 5 is minimal.

## Build

Lean 4.24.0 is required.

```bash
cd proofs/tape_bound
lake build
```

`#print axioms TapeBound.least_tape_bound_constant` reports only `propext`,
`Classical.choice`, and `Quot.sound`.

import Lake
open Lake DSL

package «tape_bound» where
  -- Self-contained model of the DOM tape bound. No Mathlib.

@[default_target]
lean_lib TapeBound where
  roots := #[`TapeBound]

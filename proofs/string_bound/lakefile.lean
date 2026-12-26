import Lake
open Lake DSL

package «string_bound» where
  -- Self-contained model of the string buffer bound. No Mathlib.

@[default_target]
lean_lib StringBound where
  roots := #[`StringBound]

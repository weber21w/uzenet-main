# Iteration 19: Mode 13 linker/build correction

The iteration 18 link failure had two causes.

1. `SetFrameRate()` was supplied only by the host test stub and is not part of
   the normal Uzebox kernel API. The call was removed; the target already runs
   at the kernel's 60 Hz video rate.
2. Generic kernel object filenames could survive an in-place project update.
   A video core built for a different mode then linked against Mode 13 C code,
   producing unresolved renderer-state symbols such as `overlay_tile_table`.

Iteration 19 uses project-specific kernel object names and a compile-option
configuration stamp to prevent recurrence.

# Iteration 68 status

Focus: non-graphics data semantics and next-level transition behavior.

Graphics work remains intentionally paused. This pass continues the cleanup from iteration 67, but instead of touching graphics/backend names it extracts the remaining `SetupNextLevel()` semantics into named helpers.

Implemented:

- Added public/testable next-level helpers:
  - `AddOneBcdByte()`
  - `GetNextLevelBcd()`
  - `GetNextLevelValue()`
  - `GetLevelIntroRoutineSlot()`
  - `GetLevelIntroRoutineIndex()`
  - `GetWaveTransitionRoutineIndex()`
- Updated `SetupNextLevel()` to use those helpers.
- Preserved original side effects:
  - inactive `LevelBCD == 0` stays zero
  - active BCD wave count increments with original one-byte decimal-adjust behavior
  - level `0x27` advances/repeats to `0x20`
  - level `0x01` schedules wave-1 lava setup in ES slot `0x0A` with routine `0x0C`
  - level `0x02` schedules wave-2 lava setup in ES slot `0x0B` with routine `0x0E`
  - end-wave transition slot `0x0C` is only set to `0x10` when idle
- Added regression coverage for helper edge cases and the preserved `SetupNextLevel()` RAM effects.
- Updated `docs/routine_index.md` around the next-level setup routine group.

Naming note:

- No additional non-graphics `Joust*` function/type names were found after iteration 67's cleanup.
- Graphics/view/backend symbols remain prefixed for now because graphics work is still paused.

Validation:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run passed with `make -n`.

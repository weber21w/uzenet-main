# Iteration 74 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around egg hatch timing and riderless hunter spawn setup.

Implemented:

- Added public/testable egg lifecycle helpers:
  - `EggSlipCheckAppliesForLevel()`
  - `EggHatchDifficultyAllowsHatching()`
  - `EggHatchEnemyCapacityAllowsHatching()`
  - `GetEggHatchRetryCountdownLo()`
  - `GetEggHatchRetryCountdownHi()`
  - `GetEggHatchStartCountdownLo()`
  - `GetEggHatchStartCountdownHi()`
  - `GetEggHatchingStepCountdownLo()`
  - `GetRiderOnShellCountdownLo()`
  - `ShouldScheduleEggWiggleSfx()`
- Added public/testable riderless hunter spawn helpers:
  - `FindDeadEnemyBirdSlot()`
  - `DetermineInitialHunterBirdDirection()`
  - `GetHunterBirdXVelocityForDirection()`
  - `GetHunterBirdSpawnXForDirection()`
  - `GetHunterBirdSpawnY()`
- Updated `RunEggObjectProcessing()` to use named helper semantics for:
  - level-3 egg slipping check
  - hatching countdown and wiggle SFX cadence
  - transition from hatching egg to rider-on-shell
  - non-beginner hatch gating
  - max-enemy hatch retry timer
  - hatch-start timer values
- Updated rider-on-shell-to-standing-rider hunter setup to use named helper semantics for:
  - first available dead enemy slot
  - platform-derived initial direction
  - direction-derived offscreen spawn X and X velocity
  - Y coordinate above the rider
- Added focused regression coverage for helper edge cases and preserved egg lifecycle/hunter-spawn RAM side effects.
- Updated `docs/routine_index.md` around the egg lifecycle and hunter-spawn groups.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

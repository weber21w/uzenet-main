# Iteration 83 status

Scope remains non-graphics. This pass focused on normal-game NMI input sampling, fire-latch edge behavior, and frame timer semantics.

## Implemented

- Added public/testable NMI fire-input helpers:
  - `Platform_GetFireSample()`
  - `Platform_FireSampleChanged()`
  - `Platform_FireReleaseTransitionDelaysCurrent()`
  - `Platform_GetFireLastAfterSample()`
  - `Platform_GetFireCurrentAfterSample()`
- Added public/testable frame timer helpers:
  - `Platform_StepFrameTimerLo()`
  - `Platform_StepFrameTimerHi()`
- Updated `NmiProcessNormalGame()` and its fire-input sampling path to use the named helpers.
- Preserved original behavior:
  - NMI samples SWCHA, SWCHB, INPT4, and INPT5 into RAM/register shadows.
  - SFX service still runs before input sampling.
  - fire samples are active-low and reduced to bit 7.
  - press transition updates both `LastFire` and `CurrentFire` in the same NMI.
  - release transition updates `LastFire` immediately but delays `CurrentFire` by one NMI.
  - `TimerLo` increments every normal-game NMI.
  - `TimerHi` increments only when `TimerLo` wraps from `$FF` to `$00`.
- Added regression coverage for helper edge cases and direct NMI RAM side effects.
- Updated `docs/routine_index.md` around the NMI input/timer routine group.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.

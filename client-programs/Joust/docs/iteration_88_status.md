# Iteration 88 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes egg-wave placement semantics explicit and testable.

New helpers:

- `GetEggWaveFirstSlot()`
- `GetEggWaveLastSlot()`
- `GetEggWaveInitialPlatformIndex()`
- `GetNextEggWavePlatformIndex()`
- `GetEggObjectIndexForEggSlot()`
- `GetEggWaveMaxEggsPerPlatform()`
- `GetEggWaveMinimumSamePlatformSpacing()`
- `EggWaveRandomFitsPlatform()`
- `GetEggWaveSpawnX()`
- `GetEggWaveSpawnY()`
- `EggWaveDistanceTooCloseOnSamePlatform()`
- `EggWaveCandidateLocationIsValid()`

Updated routines:

- `SetupEggWave()` now uses the named placement helpers.
- The previous private candidate validation loop is now public/testable as `EggWaveCandidateLocationIsValid()`.

## Behavior locked by tests

- Egg-wave placement still uses slots `$0B` down to `$00`.
- Egg object storage still maps egg slot `n` to object slot `$0D+n`.
- Platform search still starts at platform `7` and wraps `0 -> 7`.
- A random value fits a platform only when it is strictly less than that platform's `NewEggXMaximum` entry.
- Spawn X still equals random value plus `NewEggXOffset[platform]`.
- Spawn Y still comes from `NewEggYCoordinate[platform]`.
- Same-platform egg spacing still rejects distances below `5`.
- The fifth egg on a platform is allowed.
- The sixth egg on a platform is rejected.
- `SetupEggWave()` still initializes twelve eggs, clears active enemy count, assigns egg type/state, initializes timers, and clears movement/airborne fields.

## Validation

Validated in the working tree before packaging:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check`
- no-frame-stream compile guard with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

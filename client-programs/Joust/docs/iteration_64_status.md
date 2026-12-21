# Iteration 64 status

Graphics work remains intentionally paused. This iteration focuses on non-graphics parity: wave data semantics, level setup helpers, egg-wave metadata, and platform-present bitmask decoding.

## Implemented

- Added public/testable wave-data semantic helpers:
  - `DecodeEnemyWavePackedType()`
  - `GetWaveTableIndex()`
  - `GetEnemyWavePackedByte()`
  - `GetEnemyTypeForWaveSlot()`
  - `GetMaxActiveEnemyIndexForWave()`
- Added public/testable platform and egg-wave helpers:
  - `GetPlatformsInLevel()`
  - `BuildPlatformPresentBitmask()`
  - `GetEggWaveIndexForLevel()`
  - `GetEggWaveMaxEnemyCount()`
  - `GetEggWaveEnemyType()`
- Updated `SetupWaveForCurrentLevel()` to use these helpers instead of keeping all unpacking/clamping semantics private.
- Updated `SetupPlatformsForWave()` to use the shared platform-present bitmask builder.
- Updated egg-wave setup to use the named egg-wave metadata helpers.

## Regression coverage added

- Verifies 2-bit packed enemy wave decoding for every slot class and invalid slots.
- Verifies wave-table level/difficulty clamping.
- Verifies A/B packed enemy-wave byte selection.
- Verifies enemy type extraction and max-active-enemy-index calculation.
- Verifies platform table level clamping and present-bitmask generation.
- Verifies egg-wave index clamping and egg-wave metadata lookup.
- Verifies `SetupWaveForCurrentLevel()` mirrors the same semantic helpers for enemy types, max active enemy index, platform table value, and platform-present bitmask.

## Validation

Validated in the working tree before packaging:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.

## Notes

This does not change graphics output. It makes the core wave setup data path more explicit and regression-locked, which should help when tightening gameplay parity and when later mapping the semantics into the final Uzebox-specific graphics system.

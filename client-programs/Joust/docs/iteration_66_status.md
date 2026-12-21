# Iteration 66 status

Graphics work remains intentionally paused. This iteration focuses on non-graphics parity: spawn-platform safety semantics used by player respawn, enemy bird spawn placement, and invincible spawn-platform exclusion.

## Implemented

- Added public/testable spawn-platform search helpers:
  - `GetSpawnSearchStartPlatform()`
  - `GetNextSpawnSearchPlatform()`
- Added public/testable spawn safety helpers:
  - `SpawnObjectStateIsIgnored()`
  - `IsSpawnPlatformAvailable()`
  - `ObjectBlocksSpawnPlatform()`
- Updated `SpawnPointSafetyCheck()` to consume those helpers while preserving original RAM side effects:
  - player objects search platforms `0 -> 1 -> 2 -> 3`
  - enemy objects search platforms `3 -> 2 -> 1 -> 0`
  - dissolved/unavailable platforms increment `TempSpawnUnsafeCounter + platform`
  - available platforms clear that platform's unsafe counter before object checks
  - same-platform invincible objects increment the unsafe counter and force the scan to continue
  - normal proximity blocks use the original `< 0x1E` Y and `< 0x28` X thresholds
  - dead, hit, born1, and born2 objects are ignored by spawn proximity checks

## Regression coverage added

- Verifies player/enemy spawn-platform scan start and next-platform order.
- Verifies scan termination with `0xFF` after the last candidate.
- Verifies ignored object states for spawn proximity checks.
- Verifies spawn-platform availability, including out-of-range rejection.
- Verifies near normal objects block a spawn point.
- Verifies X/Y threshold edge behavior for non-blocking objects.
- Verifies same-platform invincible objects block even when far away.
- Verifies different-platform invincible objects do not block when outside proximity range.
- Verifies out-of-range object indices cannot block a spawn point.

## Validation

Validated in the working tree before packaging:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.

## Notes

This does not change graphics output. It makes one more formerly opaque game-logic setup routine explicit and testable before further gameplay/audio/input parity work.

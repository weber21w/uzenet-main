# Iteration 87 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes pterry spawn and countdown semantics explicit and testable.

New helpers:

- `GetPterrySpawnYIndex()`
- `GetPterrySpawnXDirVelIndex()`
- `GetPterrySpawnYCoord()`
- `GetPterrySpawnXCoord()`
- `GetPterrySpawnDirection()`
- `GetPterrySpawnXVelocity()`
- `GetPterryMinimumSpawnDistanceX()`
- `GetPterryMinimumSpawnDistanceY()`
- `GetPterrySpawnXProximityMetric()`
- `GetPterrySpawnYProximityMetric()`
- `PterrySpawnTooCloseToPlayer()`
- `PterryStateBlocksCountdownSpawn()`
- `PterryCountdownDisabledForDifficulty()`
- `PterryAliveCountAtMax()`
- `StepPterryCountdownLo()`
- `PterryCountdownLoBorrowed()`
- `StepPterryCountdownHiOnBorrow()`
- `PterryCountdownExpired()`
- `GetFirstPterryObjectSlot()`
- `GetLastPterryObjectSlot()`
- `GetPterrySpawnBlockScanStartSlot()`
- `GetPterrySpawnBlockScanEndSlot()`
- `GetPterryCountdownDelayWhenSpawnBlocked()`

Updated routines:

- `SetPterryInitialSpawnParameters()` now uses the spawn table/index/proximity helpers.
- `SpawnPterryFromCountdown()` now uses the spawn-blocking and pterry slot helpers.
- `RunPterryCountdown()` now uses the named countdown gating, borrow, and expiry helpers.

## Behavior locked by tests

- Spawn Y random index still masks with `$03`.
- Spawn X/direction/velocity random index still masks with `$01`.
- Spawn Y choices remain `$94,$52,$52,$15`.
- Spawn X choices remain `$15,$BA`.
- Spawn direction/velocity pairs remain right/`$05` and left/`$FB`.
- Minimum spawn thresholds remain X `$30` and Y `$20`.
- The original pterry spawn proximity metric is preserved, including its unusual Y-axis equal-position result.
- `State_Born1`, `State_Born2`, and `State_Invincible` still block pterry countdown spawning.
- Beginner difficulty still disables the pterry countdown.
- Three active pterrys still max out spawning.
- Countdown low-byte decrement still borrows at `$00 -> $FF`.
- Countdown high-byte negative bit still triggers spawning.
- Spawn-blocked countdown still increments low byte after the expired-spawn attempt.
- Expired countdown still spawns into the first dead pterry slot and increments `PterryAliveCount`.

## Validation

Validated in the working tree before packaging:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check`
- no-frame-stream compile guard with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

# Iteration 89 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes bird spawn lifecycle semantics explicit and testable.

New helpers:

- `ObjectIndexIsEnemyBirdSlot()`
- `ObjectIndexIsPlayerBirdSlot()`
- `SpawnControlFirePressed()`
- `NormalizeSpawnJoyForPlayer()`
- `SpawnControlJoyDirectionPressed()`
- `SpawnControlForcesAirSteeringExit()`
- `EnemyBirdSpawnBlocked()`
- `PlayerLivesBlockSpawn()`
- `SpawnPlatformSearchFailed()`
- `GetSpawnPlatformX()`
- `GetSpawnPlatformY()`
- `GetBirdSpawnSelectedState()`
- `GetBirdSpawnInitialHunterIndex()`
- `GetBirdSpawnInitialVelocity()`
- `GetBirdSpawnInitialInvulnerableValue()`
- `GetBirdSpawnSfx()`

Updated routines:

- `BirdBorn1Processing()` now uses object slot classification and the shared spawn-control exit helper.
- `BirdBorn2Processing()` now uses named enemy/player spawn-blocking helpers and named initial spawn state/value helpers.

## Behavior locked by tests

- Object slots `0` and `1` are player birds; slots `2+` are enemy birds for spawn gating.
- Spawn air-steering exits on active-low fire or any active-low P0/P1 direction bit after player-specific SWCHA normalization.
- Enemy Born2 spawn waits while another enemy is spawning.
- Enemy Born2 spawn waits while any pterry state byte is active.
- Player Born2 spawn waits when the signed life count is negative.
- Failed spawn-platform search is detected by bit 7.
- Spawn-platform X/Y lookup masks the platform index to two bits.
- Successful Born2 spawn still sets alive, spawn platform, X/Y, `State_Invincible`, not-in-air, hunter index zero, X velocity zero, invulnerable zero, and the correct born SFX.

## Validation

Validated in the working tree before packaging:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check`
- no-frame-stream compile guard with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

# Iteration 73 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around the player-death lifecycle.

Implemented:

- Added public/testable player-death score helpers:
  - `GetPlayerDeathScoreHi()`
  - `GetPlayerDeathScoreLo()`
- Added public/testable player-death lifecycle helpers:
  - `ShouldForcePterryCountdownAfterPlayerDeath()`
  - `GetPlayerDeathNextState()`
  - `GetPlayerDeathRespawnCountdown()`
  - `GetPlayerDeathExplosionY()`
  - `GetPlayerDeathExplosionSchedulerSlot()`
  - `GetPlayerDeathExplosionRoutineIndex()`
  - `GetPlayerHitTimerResetValue()`
- Added public/testable defeated-pterry cleanup helpers:
  - `PterryShouldLeaveAfterPlayerDeath()`
  - `GetPterryLeavingVelocityForDirection()`
- Updated `StartPlayerDeath()` to use the named helpers while preserving original RAM side effects:
  - pterry countdown high byte is forced to `1` only when zero
  - death score temp bytes remain `$0005`
  - normal player death transitions to `State_Hit`
  - already-dead/troll-death branch transitions to `State_Born1`
  - respawn countdown remains `$1E`
  - explosion routine remains scheduler slot `5 + player`, routine `$16`
  - already-defeated active pterrys switch to leaving with direction-derived X velocity
- Added focused regression coverage for helper edge cases and `StartPlayerDeath()` RAM effects.
- Updated `docs/routine_index.md` around the player-death routine group.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

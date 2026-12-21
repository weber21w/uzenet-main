# Iteration 04 status

This pass translates the main enemy bird AI path and the riderless-hunter recovery path. It still is not a complete playable game, but enemy birds now run the original-style autopilot state machine instead of a placeholder.

## Added / changed

- Added `src/enemy_ai.c`.
- Wired non-player bird processing through `AutoPilotBirdLogic`.
- Added the general enemy bird autopilot path:
  - platform idle pacing
  - skid early-exit
  - low/mid/upper altitude checks
  - short event timer / flap-action timer
  - main 16-bit AI decision timer
  - alive vs dead-flying branch
- Added AI retargeting:
  - best target search
  - target delay cooldown
  - proximity metric
  - turn timer decrement and random turn reset
- Added proximity category logic and action-timer selection for passive/aggressive AI modes.
- Added the missing timer/action tables:
  - `AITimerDistantAggressive_ByType`
  - `AITimerApproachPassive_ByType`
  - `AITimerEngagePassive_ByType`
  - `AITimerMixedEngageAttack_ByType`
  - `AITimerAttackAggressive_ByType`
  - `BirdAIActionCategoryByProximityLUT`
- Added riderless hunter recovery states:
  - state `$14` seek rider
  - state `$15` prepare slide
  - state `$16` slide
  - state `$17` final approach
  - pickup clears the standing rider and decrements `EggsPresentCount`
- Added `UpdateAIParametersForLevel`:
  - level/difficulty-dependent enemy target delay
  - bird min/max physics index setup
  - troll pull/grab thresholds
  - wave bonus flag reset hook
- `ColdInit`, `InitializeNewGame`, and `SetupNextLevel` now refresh AI physics parameters.

## Still incomplete

- Full wave setup/scheduler is still not translated, so enemy spawn composition by wave is not exact yet.
- Full pterry spawn/target/charge/defeated visual sequence remains incomplete.
- Troll AI state machine remains a stub, though its level parameters are now populated.
- Exact spawn invulnerability animation/palette sequence remains simplified.
- Exact ROM `$B0xx` random table extraction remains pending.
- Video/sound/input remain portable stubs.

## Build check

`make clean && make` passes with `-Wall -Wextra -Werror`.

`./joust7800_port` runs the smoke-test harness.

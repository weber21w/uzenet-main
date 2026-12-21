# Iteration 94 Status

Focus: behavior-preserving cleanup of the lower-arena enemy bird autopilot guard.

## Changes

- Named the lower-arena Y thresholds used by `AutoPilotBirdLogic()`:
  - event-timer clear boundary `$A2`
  - soft dive-guard boundary `$92`
  - hard dive-guard boundary `$88`
- Named the lower-arena downward-velocity thresholds:
  - soft guard minimum Y velocity high byte `$01`
  - hard guard minimum Y velocity high byte `$02`
- Added semantic helpers for the lower-arena guard path:
  - `BirdLowerArenaClearsEventTimer()`
  - `GetBirdLowerArenaDiveGuardVelocityThreshold()`
  - `BirdYVelocityHiMeetsPositiveThreshold()`
  - `BirdLowerArenaForcesDistantAggressiveTimer()`
- Refactored `AutoPilotBirdLogic()` to use the helpers instead of inline raw Y-band checks.
- Reused the existing hunter slide timer constants when a hunter reaches its rider, removing the last duplicated `$0A/$04` literals in that path.
- Added regression coverage for the lower-arena guard thresholds, velocity interpretation, and event-timer-clear precedence.

## Validation

Passed:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, graphics, asset, or gameplay-intent changes were made. This pass keeps the enemy AI cleanup incremental by isolating another raw Atari 7800 autopilot branch before larger state-machine extraction.

# Iteration 77 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around troll AI target selection, grab positioning, pull velocity, and lava-death thresholds.

Implemented:

- Added public/testable troll utility helpers:
  - `Abs8AfterSub()`
  - `ClampTrollTargetIndex()`
- Added public/testable troll state/threshold helpers:
  - `GetTrollTargetSearchStartIndex()`
  - `GetTrollJumpStartY()`
  - `GetTrollRetreatFinishedY()`
  - `GetTrollRetreatHiddenY()`
  - `GetTrollHeldObjectDeathY()`
  - `TrollHeldObjectReachedDeathY()`
- Added public/testable troll grab and graphics-frame helpers:
  - `GetTrollGrabY()`
  - `GetTrollGfxFrameForDelta()`
  - `GetTrollGfxFrameForTargetY()`
- Added public/testable troll target-selection helpers:
  - `TrollObjectStateAllowsTarget()`
  - `TrollXInGrabZone()`
  - `TrollTargetCandidateIsValid()`
  - `TrollAiEnabledForLevelDifficulty()`
- Added public/testable troll grab/pull helpers:
  - `TrollGrabYReachesTroll()`
  - `TrollGrabYReachesMinimum()`
  - `GetTrollPullVelocityLoAfterGrab()`
  - `GetTrollPullVelocityHiAfterGrab()`
- Updated `TrollAiLogic()` internals to use the named helpers while preserving:
  - level/difficulty gating
  - highest-index target search from slot 9 down to 0
  - left/right grab-zone X boundaries `$33` and `$A4`
  - jump start Y `$B6`
  - retreat finish Y `$B6` and hidden Y `0`
  - grab-frame thresholds at deltas `<3`, `<6`, `<9`, and default
  - grab Y calculation through `ObjectGrabYOffsetLUT`
  - pull velocity low-byte wrap/carry into high byte
- Updated held-object physics lava-depth handling to use `TrollHeldObjectReachedDeathY()`.
- Added focused regression coverage for helper edge cases and existing troll behavior.
- Updated `docs/routine_index.md` around troll grab/lava and troll AI helper routines.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

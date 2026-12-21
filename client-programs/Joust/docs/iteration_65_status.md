# Iteration 65 status

Graphics work remains intentionally paused. This iteration focuses on non-graphics parity: enemy AI setup semantics, spawn timer/mode formulas, troll AI parameter setup, and bird physics limit tables.

## Implemented

- Added public/testable bird-spawn semantic helpers:
  - `GetBirdSpawnProgressionValue()`
  - `GetBirdSpawnTurnTimerBucket()`
  - `GetBirdSpawnTurnTimerIndex()`
  - `GetBirdSpawnAITimerBucket()`
  - `GetBirdSpawnAITimerLo()`
  - `GetBirdSpawnAITimerHi()`
  - `GetBirdSpawnAIMode()`
- Added public/testable AI action timer helper:
  - `GetAIActionTimerForCategory()`
- Added public/testable level/difficulty AI setup helpers:
  - `GetTrollMinimumGrabYForLevel()`
  - `GetTrollMinimumTargetYForLevel()`
  - `GetTrollPullingVelocityForLevelDifficulty()`
  - `GetEnemyAITargetDelayBaseForLevelDifficulty()`
  - `GetBirdPhysicsIndexMaxForType()`
  - `GetBirdPhysicsIndexMinForType()`
- Updated `SpawnNewBird()` to use the named spawn AI/timer helpers while preserving the original `Temp66`, `TempCollisionOverlap`, turn timer, AI timer, and AI mode side effects.
- Updated enemy action-timer selection to use `GetAIActionTimerForCategory()`.
- Updated `UpdateAIParametersForLevel()` to use the named troll and bird-physics helpers.

## Regression coverage added

- Verifies spawn progression clamping and turn-timer bucket/index semantics.
- Verifies AI-timer bucket/lo/hi lookup semantics.
- Verifies spawn AI mode threshold behavior and invalid type/difficulty handling.
- Verifies passive/aggressive AI action-category timer selection.
- Verifies troll minimum Y, target Y, pull velocity, and enemy target-delay base formulas.
- Verifies bird physics min/max index selection across early/later levels, beginner/harder difficulties, and invalid types.
- Verifies `UpdateAIParametersForLevel()` writes RAM values matching helper-decoded semantics and clears wave bonus flags.
- Verifies `SpawnNewBird()` writes RAM values matching helper-decoded spawn semantics.

## Validation

Validated in the working tree before packaging:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.

## Notes

This does not change graphics output. It makes more of the core gameplay tuning data explicit and testable before we move the final Uzebox graphics strategy back into scope.

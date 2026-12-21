# Iteration 102 Status

Focus: behavior-preserving cleanup of level/difficulty AI parameter setup.

## Changed

- Named the remaining raw troll setup constants used by `UpdateAIParametersForLevel()`:
  - minimum grab base Y (`$AE`),
  - minimum target Y offset (`$18`),
  - pull base velocity (`$0A`),
  - difficulty bonus count (`$02`).
- Added helper functions for:
  - troll minimum grab/target threshold construction,
  - troll level+difficulty pull term construction,
  - pull velocity construction from level and difficulty,
  - enemy AI target-delay scaling/inversion from troll pull velocity.
- Refactored `GetEnemyAITargetDelayBaseForLevelDifficulty()` to use the named pull-delay helpers instead of embedding the ASL/carry/invert sequence directly.
- Updated the bird physics setup loop to use `GetBirdPhysicsValidTypeCount()` rather than a raw type-count literal.
- Expanded regression coverage for troll setup constants, pull velocity edge cases, target-delay double/single scaling, high-bit boundary behavior, and helper mirroring in `UpdateAIParametersForLevel()`.

## Validation

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, asset, physics, timer-value, AI decision, or gameplay-behavior changes were intended in this pass.

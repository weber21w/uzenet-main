# Iteration 98 Status

Focus: enemy bird turn-check timer semantics cleanup.

## Changes

- Added named bird turn-check timer constants for:
  - expired/sign high-byte mask `$80`
  - low-byte borrow value `$FF`
  - random low nibble mask `$0F`
- Added helper functions for the bird turn-check countdown path:
  - `BirdTurnTimerHiIsExpired()`
  - `StepBirdTurnTimerLo()`
  - `BirdTurnTimerLoBorrowed()`
  - `StepBirdTurnTimerHiAfterLoStep()`
  - `BirdTurnTimerExpiredAfterStep()`
  - `GetBirdTurnRandomLowMask()`
  - `BuildBirdTurnOppositeDirectionSeed()`
- Refactored `DecrementAndProcessBirdTurnTimer()` to use the named countdown helpers.
- Updated `SetBirdRandomTurnTimers()` to use the named random-mask helper.
- Added regression coverage in `TestAIDataSemanticHelpers()`.

## Validation

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

Renderer and video-mode code were intentionally left unchanged.

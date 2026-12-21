# Iteration 91 status

Scope: non-graphics gameplay semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration begins the enemy AI state cleanup by naming and testing the hunter-bird rider recovery sub-state machine.

New named hunter recovery states:

- `State_BirdPrepareSlideForRider` (`$15`)
- `State_BirdSlidingToRider` (`$16`)
- `State_BirdFinalApproachToRider` (`$17`)

New helper constants/accessors:

- `GetHunterRiderYOffset()`
- `GetHunterSlideEventTimerReload()`
- `GetHunterSlideChargeTimerReload()`
- `GetHunterSlideCloseXThreshold()`

New predicate helpers:

- `HunterIsVerticallyAlignedWithRider()`
- `HunterIsCloseEnoughToPrepareSlide()`

Updated routines:

- `EnemyBirdIsSeekingRider()` now uses the named recovery states, timing constants, vertical-alignment predicate, and close-X predicate instead of raw state/timer literals.
- Hunter recovery tests now assert against the named state constants and helper-derived timer values.

## Behavior locked by tests

- Hunter recovery state values remain `$15`, `$16`, and `$17`.
- Rider target Y offset remains `$06`.
- Slide/recovery event timer reload remains `$0A`.
- Slide charge timer reload remains `$04`.
- Close-X slide threshold remains exclusive `< $03`.
- Vertical alignment still compares `rider_y - 6 >= hunter_y` with 8-bit wrap semantics.
- Existing seeking, prepare-slide, slide, final-approach, pickup, and fail/reposition behavior remains covered.

## Validation

Validated in the working tree before packaging:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `default/Makefile` AVR dry-run with `make -n -C default`

# Iteration 95 Status

Focus: behavior-preserving cleanup of the hunter seeking-rider vertical velocity clamp.

## Changes

- Named the hunter seeking vertical velocity clamp values:
  - upward high byte `$FF`
  - upward low-byte floor `$80`
  - downward high byte `$01`
- Added semantic helper accessors/predicates:
  - `GetHunterSeekingUpwardYVelocityHi()`
  - `GetHunterSeekingUpwardYVelocityLoMinimum()`
  - `GetHunterSeekingDownwardYVelocityHi()`
  - `HunterSeekingYVelocityIsUpward()`
  - `HunterSeekingYVelocityLoNeedsUpwardClamp()`
- Extracted `ClampHunterSeekingVerticalVelocity()` from the `State_BirdSeekingRider` branch.
- Replaced the remaining raw hunter rider Y offset in that branch with `HUNTER_RIDER_Y_OFFSET`.
- Added regression coverage for the named clamp constants and signed-byte helper predicates.

## Validation

Passed:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, asset, or gameplay-intent changes were made. This pass continues isolating the hunter/rider recovery state machine before broader enemy AI state-handler extraction.

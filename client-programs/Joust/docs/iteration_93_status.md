# Iteration 93 Status

Focus: behavior-preserving cleanup of the enemy AI proximity classifier.

## Changes

- Named the target-slot boundary used by AI proximity scoring:
  - player/Pterry/object band below `$0D`
  - egg/rider band from `$0D` upward
- Named the proximity vertical probe constants:
  - object top-probe subtrahend `$02`
  - egg/rider top-probe subtrahend `$F2`
  - object vertical band height `$06`
  - egg/rider vertical band height `$02`
- Named the base proximity index bands:
  - target above `$00`
  - target level `$04`
  - target below `$08`
- Named the final velocity-bias step:
  - stationary / unit-negative velocity bias `$01`
  - moving velocity bias `$02`
- Refactored `CalculateProximityCategoryIndexForAI()` to use semantic helpers while preserving the original unsigned wraparound math.
- Added regression coverage for the new proximity helpers and index construction.

## Validation

Passed:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, graphics, asset, or gameplay-intent changes were made. This pass continues the enemy AI cleanup by making the proximity-category calculation explicit before any larger AI state-machine extraction.

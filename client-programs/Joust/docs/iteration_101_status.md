# Iteration 101 Status

Focus: behavior-preserving cleanup of enemy AI action-category timer selection.

## Changed

- Named the two previously raw distant-action values used by the proximity lookup table:
  - distant hold (`$04`),
  - distant fallback/sentinel (`$FF`).
- Replaced the raw action-category values in `BirdAIActionCategoryByProximityLUT` with the named category constants.
- Named the AI action timer selector semantics:
  - valid bird-type count (`$05`),
  - invalid timer sentinel (`$FF`),
  - passive AI mode (`$00`).
- Added helper predicates/functions for:
  - valid action-timer bird types,
  - passive versus aggressive AI mode,
  - categories that intentionally use the distant timer profile,
  - named valid-count and invalid-timer values.
- Refactored `GetAIActionTimerForCategory()` to use the named helpers while preserving the original category and fallback behavior.
- Expanded regression tests across all explicit categories, both distant table values, an unknown fallback category, passive/aggressive modes, bird type 4, and invalid bird type 5.

## Validation

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, asset, physics, timer-value, AI decision, or gameplay-behavior changes were intended in this pass.

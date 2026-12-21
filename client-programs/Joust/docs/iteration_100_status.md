# Iteration 100 Status

Focus: behavior-preserving cleanup of bird physics-index profile selection.

## Changed

- Named the bird physics valid type count (`$05`) and invalid index sentinel (`$FF`).
- Named the early-level cutoff (`$02`) and the early/later fast-profile bird-type thresholds (`$03/$04`).
- Named the full bird physics index profile matrix:
  - early/later wave profile,
  - beginner/non-beginner difficulty profile,
  - fast/slow bird-type profile,
  - min/max physics index bounds.
- Added helper predicates/functions for:
  - valid bird physics type checks,
  - early-vs-later level profile selection,
  - per-level fast-profile type count,
  - beginner difficulty profile selection,
  - max/min profile index lookup.
- Refactored `GetBirdPhysicsIndexMaxForType()` and `GetBirdPhysicsIndexMinForType()` to use the named helpers instead of embedded raw branches.
- Expanded AI semantic regression tests to lock the new helper behavior.

## Validation

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, asset, physics-behavior, or gameplay-behavior changes were intended in this pass.

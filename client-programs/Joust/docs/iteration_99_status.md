# Iteration 99 Status

Focus: behavior-preserving cleanup of bird spawn difficulty/timer setup semantics.

## Changed

- Named the bird spawn progression clamp (`$40`) and exposed it through helpers.
- Named bird spawn turn timer and AI timer bucket maxima (`$03` and `$07`).
- Named the spawn invalid timer index (`$FF`) and AI mode sentinel (`$7F`).
- Added helper predicates/functions for:
  - clamping the spawn progression level,
  - validating bird types that use difficulty timer tables,
  - validating spawn AI mode inputs,
  - building difficulty timer table indexes.
- Refactored `GetBirdSpawnProgressionValue()`, `GetBirdSpawnTurnTimerBucket()`, `GetBirdSpawnTurnTimerIndex()`, `GetBirdSpawnAITimerBucket()`, and `GetBirdSpawnAIMode()` to use the named helpers.
- Expanded AI semantic regression tests to lock the new helper behavior.

## Validation

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, asset, physics, or gameplay-behavior changes were intended in this pass.

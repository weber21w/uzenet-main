# Iteration 92 Status

Focus: behavior-preserving cleanup of enemy altitude targeting.

## Changes

- Named the three bird altitude correction bands used by `AdjustBirdYBasedOnAltitude()`:
  - low band `$94`
  - middle band `$52`
  - high band `$15`
- Named the snap/near-band threshold `$02`.
- Added public semantic helpers:
  - `GetBirdAltitudeLowBandY()`
  - `GetBirdAltitudeMidBandY()`
  - `GetBirdAltitudeHighBandY()`
  - `GetBirdAltitudeBandSnapThreshold()`
  - `BirdAltitudeIsNearBand()`
- Replaced raw altitude literals in the enemy AI vertical-adjust routine with the named constants/helpers.
- Added regression coverage for the altitude band constants and exclusive snap threshold behavior.

## Validation

Passed:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Notes

No renderer, graphics, or gameplay-intent changes were made. This pass only gives names to another piece of the enemy AI decision logic so later AI cleanup can proceed safely.

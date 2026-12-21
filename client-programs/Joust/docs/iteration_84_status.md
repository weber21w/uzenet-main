# Iteration 84 status

Scope remains non-graphics. This pass focused on generic object-collision semantics and bird-to-bird bounce constants.

## Implemented

- Added public/testable object-collision helpers:
  - `GetObjectCollisionOffsetX()`
  - `GetObjectCollisionOffsetY()`
  - `GetObjectCollisionWidth()`
  - `GetObjectCollisionHeight()`
  - `GetObjectCollisionHeightForTarget()`
  - `GetObjectEffectiveCollisionX()`
  - `GetObjectEffectiveCollisionY()`
  - `GetObjectCollisionDeltaX()`
  - `GetObjectCollisionDeltaY()`
  - `ObjectCollisionDeltaXHits()`
  - `ObjectCollisionDeltaYHits()`
- Updated `GameObjCollisionDetection()` to use those helpers while preserving original side effects:
  - `Temp66` stores X overlap/distance.
  - `TempCollisionOverlap` stores Y overlap/distance only after X overlap succeeds.
  - a failed X overlap leaves the previous Y temp value untouched.
  - player-1 target collision height still uses the special height path.
- Added public/testable bird-bounce helpers:
  - `BirdBounceIsVertical()`
  - `BirdSideBounceAirborneYOverlapTriggersVertical()`
  - `AdjustBirdHorizontalBounceVelocity()`
- Updated bird-to-bird bounce code to use the named helpers while preserving vertical-bounce threshold, airborne side-bounce threshold, and original horizontal velocity reversal math.
- Added regression coverage for helper edge cases and `GameObjCollisionDetection()` RAM side effects.
- Updated `docs/routine_index.md` around object-collision LUTs, generic collision detection, and bird-bounce helper labels.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.

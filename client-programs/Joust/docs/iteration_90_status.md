# Iteration 90 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes the shared airborne physics path more explicit and testable.

New helpers:

- `GetPhysicsXVelocityLutIndex()`
- `ClampPhysicsXVelocityLutIndex()`
- `GetPhysicsXVelocityFromLutIndex()`
- `ObjectXPastRightWrapEdge()`
- `ObjectXPastLeftWrapEdge()`
- `ObjectStateRemovedOnWrap()`
- `ObjectSlotCanBeRemovedOnWrap()`
- `GetWrappedXAfterRightExit()`
- `GetWrappedXAfterLeftExit()`
- `ObjectUsesGravity()`
- `ApplyGravityAndClampYVelocity()`
- `ObjectPastTopBoundary()`
- `YVelocityIsUpward()`
- `GetTopBoundaryBounceVelocity()`
- `GetTopBoundaryY()`

Updated routines:

- `UpdateAirborneObjectPhysics()` now uses the named X-speed clamp, wrap/removal, gravity, and top-boundary helpers.
- `UpdateEggPhysicsAndPlatformInteraction()` now reuses the same X-speed clamp, wrap, and gravity helper logic.

## Behavior locked by tests

- X velocity LUT index is still `velocity + 5`.
- Negative/out-of-range X velocity indices clamp to the max-speed index first, then to the min-speed index.
- Right screen exit wraps to the left edge; left screen exit wraps to the right edge.
- Only object slots below `$0D` are eligible for wrap removal.
- `State_Hit` birds and `PterryState_Leaving` pterrys are still removed on wrap.
- Gravity applies to airborne objects and type-4 birds even when grounded.
- Gravity low-byte carry still propagates into the high byte.
- Fall and rise velocity clamps still zero the subpixel low byte when clamped.
- Top-boundary collision still clamps Y to `$10`.
- Upward top-boundary bounce still negates velocity and divides by four.

## Validation

Validated in the working tree before packaging:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check`
- no-frame-stream compile guard with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

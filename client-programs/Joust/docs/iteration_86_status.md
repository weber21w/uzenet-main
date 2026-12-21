# Iteration 86 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes egg airborne platform-collision response semantics explicit and testable.

New helpers:

- `EggCollisionIsLanding()`
- `EggCollisionHitsLeftSide()`
- `EggCollisionHitsRightSide()`
- `EggCollisionHitsVerticalSide()`
- `GetEggLandingVelocityThresholdLo()`
- `EggLandingVelocityIsSettled()`
- `GetEggTopBounceVelocity()`
- `EggVerticalSideBounceReversesY()`
- `GetEggVerticalSideBounceVelocity()`
- `DecelerateEggXVelocityValue()`
- `GetEggLeftSideBounceXVelocity()`
- `GetEggRightSideBounceXVelocity()`

Updated routines:

- `UpdateEggPhysicsAndPlatformInteraction()` now uses the named helpers for collision branch selection, settled landing checks, top bounce velocity, vertical side bounce velocity, X deceleration, and left/right side bounce X velocity reversal.

## Behavior locked by tests

- Egg top/landing collision is still bit `$80`.
- Left side collision is still bit `$01`.
- Right side collision is still bit `$08`.
- Vertical side collision is still bits `$02/$04`.
- Settled landing still requires Y velocity high `$00`, X velocity `$00`, and Y velocity low `< $28`.
- Top-platform bounce still negates the signed Y velocity and halves it.
- Vertical-side bounce still only negates Y velocity when the high byte is negative.
- Egg X deceleration still moves positive velocity down by one and negative velocity up by one.
- Left-side bounce only reverses non-negative X velocity.
- Right-side bounce only reverses negative X velocity.

## Validation

Validated in the working tree before packaging:

- `make test`

Full packaged validation is recorded in the assistant response for this iteration.

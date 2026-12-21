# Iteration 85 status

Scope: non-graphics gameplay/data semantics only. Graphics and renderer work remain paused.

## Implemented

This iteration makes platform-collision point selection and platform-edge support semantics explicit and testable.

New helpers:

- `GetEggPlatformCollisionPoint()`
- `GetBirdPlatformCollisionPoint()`
- `GetShallowPlatformCollisionPoint()`
- `GetPterryPlatformCollisionPoint()`
- `GetPlatformCollisionPointXOffset()`
- `GetPlatformCollisionPointYOffset()`
- `GetPlatformCollisionPointX()`
- `GetPlatformCollisionPointY()`
- `GetPlatformEdgeCheckX()`
- `GetPlatformEdgeCheckY()`
- `MovingLeftForShallowBridgeCollision()`
- `BirdShallowBridgeCollisionApplies()`
- `PterryShallowBridgeCollisionApplies()`
- `GetShallowBridgeCollisionFlag()`
- `GetShallowBridgeCollisionX()`
- `GetShallowBridgeCollisionY()`
- `PlatformEdgeXInBounds()`
- `GetLavaBridgeEdgeCheckY()`
- `GetLavaBridgeRightEdge()`
- `LavaBridgeEdgeXInBounds()`

Updated routines:

- `CheckPlatformCollisionWithPoint()` now uses the named collision-point coordinate helpers.
- `SelectEggCollisionPointAndCheck()` now uses the named egg collision point.
- `SelectCollisionPointsAndCheckPlatform()` now uses the named bird/skid collision point selector.
- `CheckForShallowPlatformCollision()` now uses named shallow bridge window/flag/coordinate helpers.
- `CheckPterryPlatformCollision()` now uses named pterry shallow bridge and collision-point helpers.
- `PerformPlatformEdgeCheck()` now uses named edge-coordinate, platform-edge bounds, and lava-bridge bounds helpers.
- `CheckIfEggSlippingOffPlatform()` and `CheckIfBirdNearPlatformEdge()` now use the shared collision point selectors.

## Behavior locked by tests

- Egg platform checks use collision point `$04`.
- Normal bird platform checks use collision point `$00`.
- Skidding bird edge/platform checks use collision point `$0A`.
- Shallow bird checks use point `$02` except player 1, which uses `$08`.
- Pterry platform checks use point `$06`.
- Platform edge Y check adds one pixel after applying the point Y offset.
- Shallow bridge collision uses collision flag `$02`, contact X `$AA`, and contact Y `$73`.
- Bird shallow bridge window is X `$AB-$AF`, Y `$62-$65`, moving left.
- Pterry shallow bridge window is X `$AA-$AC`, Y `$62-$66`, moving left.
- Platform edge support checks use the original three-pixel left/right tolerances.
- Lava bridge support checks use Y `$B0`, bridge width as the left boundary, and `$E0 - bridge_width` as the right boundary.
- `Temp60/Temp61/Temp62/Temp65/Temp66` side effects remain compatible with the existing gameplay code.

## Validation

Validated in the working tree before packaging:

- `make test`

Full packaged validation is recorded in the assistant response for this iteration.

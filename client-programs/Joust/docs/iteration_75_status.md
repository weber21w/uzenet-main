# Iteration 75 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around bird/platform interaction, especially collision flag interpretation and bounce/landing constants.

Implemented:

- Added public/testable bird/platform collision helpers:
  - `BirdCollisionIsLanding()`
  - `BirdCollisionHitsLeftSide()`
  - `BirdCollisionHitsRightSide()`
  - `BirdCollisionHitsVerticalSide()`
  - `BirdCollisionNeedsShallowCheck()`
  - `BirdShouldSkipPlatformAfterSideCollision()`
- Added public/testable bird/platform constant helpers:
  - `GetGroundedBirdEdgeReverseCollision()`
  - `GetBirdLandingAnimationFrame()`
  - `GetBirdPlatformBounceLandingVelocityLo()`
  - `GetBirdPlatformBounceLandingVelocityHi()`
  - `GetBirdPlatformBounceVerticalVelocityLo()`
  - `GetBirdPlatformBounceVerticalVelocityHi()`
  - `GetHitBirdPlatformTimerResetValue()`
- Updated `ProcessBirdPlatformInteraction()` and its bounce path to use named helper semantics for:
  - grounded edge reverse collision
  - landing detection
  - shallow side-collision recheck selection
  - platform-skip threshold after side/glancing collision
  - landing animation frame
  - landing and vertical bounce velocities
  - hit-bird AI/event timer reset values after side bounce
- Preserved existing behavior for:
  - top/landing collision setting the bird grounded
  - side/glancing collision shallow recheck
  - skip-platform latch for high side collisions
  - top-screen bounce handoff
  - `State_Hit` timer reload from `AITimerDistantPassive_Or_ApproachAggressive_ByType`
- Added focused regression coverage for helper edge cases and hit-bird timer reset table values.
- Updated `docs/routine_index.md` around `ProcessBirdPlatformInteraction`.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`

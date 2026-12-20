# Iteration 16: cue elevation and advanced ball physics

## Controls

Select cycles Aim -> English -> Cue Elevation -> Aim.

In Cue Elevation:

- Up/down changes elevation by 5 degrees.
- Range is 0 to 60 degrees.
- B resets to a level cue.
- Y shoots using the current power, English, and elevation.

The bottom HUD displays `PWR nnn` and `ELV nn`.

## Vertical representation

Each ball now has compact Q8.8 vertical state:

- `z_q8`: center-height increase above the cloth, in pixels.
- `vz_q8`: vertical velocity, in pixels per second.

This adds six bytes per ball when the masse envelope is included, or 96 bytes
for all 16 balls. Horizontal position, velocity, and spin remain Q16.16.

## Elevated shots and jumps

Cue elevation divides shot speed into horizontal and vertical components. A
small compression-loss factor is applied to the vertical component. Elevations
below 15 degrees stay grounded to avoid tiny accidental hops.

While airborne:

- Cloth sliding and rolling friction are suspended.
- Gravity updates vertical velocity.
- Horizontal velocity is retained.
- Surface orientation continues to rotate.
- A light air-spin damping term is applied.

Landing uses a low restitution bounce and small horizontal energy loss. Small
vertical rebounds settle immediately.

## 3D ball contact

Ball/ball overlap now includes vertical separation. A jump shot only hits an
object ball when the two spheres overlap in three dimensions. A sufficiently
high cue ball can therefore pass over a nearby object ball without satisfying
the first-contact rule.

A low airborne hit uses a 3D normal impulse and can transfer some vertical
velocity to the contacted object ball. The existing side-spin throw impulse is
kept only for nearly horizontal contact normals.

The grounded fast path avoids the additional vertical fixed-point multiply, so
ordinary 2D rack simulation retains the previous pair-test cost as closely as
possible.

## Masse approximation

At elevations of 25 degrees or more, side English creates a finite masse
envelope. Curvature strength depends on cue elevation and side-tip offset. The
curve is applied only while the ball is on the cloth and moving, and its sign
comes from side spin.

This is an arcade-scale masse model rather than a full cue/cloth deformation
simulation. It produces a readable curved route without storing a long shot
history or evaluating expensive continuous contact mechanics.

## Visual feedback

Airborne balls receive a small pseudo-3D vertical screen offset. Physics and
pocket coordinates remain top-down. The HUD reports `AIRBORNE` while any ball
has vertical state.

## Deliberate limits

- Airborne balls still reflect from the table boundary; balls leaving the table
  are not yet modeled.
- Cushion height and rail-jump fouls are not modeled.
- Cue miscues and illegal scoop shots are not modeled.
- Pocket-jaw height is simplified: balls above one radius are not captured.
- Cue-stick animation is not yet rendered.

## Validation

Strict host syntax checking passed for all source files with the compact Mode
13 profile.

Directional Clang-AVR object comparison against iteration 15:

- Application text increased by approximately 3,185 bytes.
- Application static data/BSS increased by 98 bytes.

Host physics checks showed:

- A high jump reached approximately 12.2 pixels above the cloth.
- A low jump contacted a nearby blocker.
- The high jump cleared the same nearby blocker.
- Opposite side-spin masse settings curved to opposite sides.

The official AVR-GCC link, map file, and hardware test remain authoritative.

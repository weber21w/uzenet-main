# Iteration 15: shot meter and English physics

## Controls

### Aim mode

- Left/right: rotate the cue direction one degree per frame.
- Up/down: increase/decrease shot power.
- Select: open the cue-tip/English selector.
- Y: shoot with the current power and cue-tip offset.

The HUD shows a numeric `PWR 002` through `PWR 250` value and a vertical
24-step meter. The previous meter only displayed four distinct levels.

### English mode

- D-pad: move the cue-tip contact point inside a circular legal region.
- Up: topspin/follow.
- Down: draw/backspin.
- Left/right: left/right side English.
- B: return the cue tip to center ball.
- Select: return to aim mode.
- Y: shoot directly without first returning to aim mode.

The HUD names the selected vertical and horizontal components and displays the
cue ball with the current impact point.

## Physics changes

### Topspin and draw

The old shot initializer had the longitudinal-spin sign reversed relative to
the contact-patch equations. Striking above center could therefore behave like
draw. The sign is corrected:

- positive vertical cue-tip offset reduces forward slip and produces follow;
- negative vertical cue-tip offset increases/reverses contact slip and produces
  draw after object-ball impact;
- sliding friction transitions the cue ball toward natural roll.

### Side English on object-ball contact

Ball-ball collision now includes a clamped tangential contact impulse. It uses
the relative tangential speed of both ball centers plus their surface speed
from `wz`. This gives side English a modest, directionally correct throw effect
instead of leaving `wz` as visual rotation only.

### Side English on cushions

Cushion collision now evaluates tangential slip at the rail contact point.
The resulting friction impulse changes both the rebound tangent and `wz`.
Opposite side-spin values therefore produce opposite rebound-angle changes.

The coefficients are intentionally conservative:

```c
#define BALL_CONTACT_MU (FX_ONE >> 4)
#define RAIL_CONTACT_MU (FX_ONE >> 3)
```

They can be tuned after hardware playtesting without changing save/state
layout or adding per-ball memory.

## Validation

Host tests using the actual fixed-point physics source confirmed:

- top spin leaves the cue ball moving forward after a head-on contact;
- center ball produces less follow;
- draw reverses the cue ball after contact;
- positive and negative side spin produce opposite cushion deflection;
- positive and negative side spin produce opposite object-ball throw.

All project C files pass strict host syntax checking under the compact Mode 13
configuration.

## Deliberate limits

This is still a level-cue, top-down model. Cue elevation, jump shots, masse, and
full 3D airborne motion are not included. Those require another control axis
and collision model and should not be conflated with ordinary English.

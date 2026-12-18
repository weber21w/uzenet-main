# Pass 228 — soft kerb bump response

A car crossing onto a kerb now gets one small bump pulse when a side probe first
changes to `RCP_SURF_KERB`:

- Scrub 0.25 from the 8.8 speed value once on entry.
- If only the left side enters, apply a small heading kick and tire-slip pulse
to the right; reverse the signs for right-side entry.
- If both sides enter in the same update, retain the speed scrub but do not add
an arbitrary left/right yaw.
- Do not repeat the pulse while the car rides the kerb. Leaving and entering
again produces another pulse.

This represents a mild suspension and tire disturbance in the existing top-down
physics. It does not implement vertical position or a sprite hop. `move_step()`
continues to collide only with `RCP_SURF_WALL`; a kerb never blocks movement or
uses wall-impact recovery.

The effect is based on the existing left/right side probes, so it does not yet
distinguish a front-corner hit from the rear tire rolling over the same kerb.
That keeps the response cheap and consistent with the current two-probe surface
model.

## Scope and validation

Only `car_physics.c`, the README pass note, and this document changed for Pass
228. Video mode, raster scheduling, and scanline code were not modified. The
physics source compiles in the host equivalence-test configuration, and the
existing pass223 structural validator passes. Full AVR build and NES equivalence
remain unavailable in this environment because the archive omits the Uzebox
kernel tree and `ca65`/`avr-gcc` are not installed.

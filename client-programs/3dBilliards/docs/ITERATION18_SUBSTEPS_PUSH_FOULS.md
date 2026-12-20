# Iteration 18: adaptive substeps and push/double-hit fouls

## Adaptive high-speed physics

At maximum shot power a ball can move almost half of its 8-pixel diameter in a
single 60 Hz game frame. One collision pass per frame can therefore leave a
fast pair deeply overlapped before the next pass, especially during the break
or in close combinations.

The physics entry points now inspect active-ball displacement before each
video frame:

- Normal-speed motion uses the original single step.
- Fast planar or vertical motion uses two half-duration steps.
- Ball collisions, cushion interactions, pocket jaws, gravity, and cloth
  acceleration all use the half-step `dt`.
- Side-spin damping and masse-envelope time decay are applied once per video
  frame, so entering the two-step path does not double those losses.

The current substep count is exposed as `_uze_last_physics_substeps`. During a
shot the HUD displays `ROLLING 2X` or `AIRBORNE 2X` when the high-speed path is
active.

`PHYSICS_MAX_SUBSTEPS` is a build-time setting. It defaults to 2 and may be set
to 1 for an A/B CPU test:

```sh
make clean
make PHYSICS_MAX_SUBSTEPS=1
```

This is adaptive rather than a permanent 120 Hz solver, so the expensive second
set of full-rack pair checks is normally limited to the opening portion of hard
shots.

## Push and double-hit foul envelope

The compact game applies the cue impulse instantaneously, so it does not model
the cue tip as another continuously simulated rigid body. Iteration 18 adds a
geometric approximation of the short cue-contact interval instead.

Before the shot, the game projects every object ball onto the cue direction and
checks the cue-ball-to-object-ball surface gap:

- Frozen/direct contact is a push risk.
- A normal stroke uses a quarter-pixel practical contact envelope.
- A soft stroke uses a half-pixel envelope because cue contact lasts longer.
- A thin cut is not flagged merely because the balls are close.
- Cue elevation reduces the finite-gap envelope, while a frozen direct stroke
  remains a foul.

The aiming HUD shows `PUSH` when the current setup falls inside this envelope.
Taking the shot records `FOUL PUSH` and gives the opponent ball in hand. The
same rule is active on the break.

The classifier uses Q8.8 ball positions and Q14 direction vectors. This retains
subpixel gap precision without adding AVR 64-bit multiplication to the aiming
HUD loop.

## Other correction

The transient `BALL_OFF_TABLE_EVENT` is now converted to the ordinary removed
state immediately after the game consumes it. The previous code comment said
this happened, but the assignment was missing, causing the event to be
re-read on every remaining physics frame.

## Validation

`tools/run_host_tests.sh` now checks:

- Existing finite-cushion and cue-strike tests.
- Low-speed selection of one physics step.
- High-speed selection of two half-steps.
- A fast head-on pair collides without crossing through each other.
- Masse duration decreases once per video frame, not once per substep.
- Frozen and very close direct strokes are flagged as pushes.
- A normal half-pixel gap is not over-flagged.
- A soft half-pixel stroke is flagged.
- Thin cuts and elevated close strokes receive the intended relief.
- Strict syntax checking of every game C source.

Directional Clang-AVR application-object comparison with iteration 17:

- Text: approximately +658 bytes.
- Static application data/BSS: +1 byte for the last-substep diagnostic.

The official AVR-GCC link, map file, runtime frame stability, and hardware test
remain authoritative.

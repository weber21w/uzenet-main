# Pass 227 — gentler kerb-to-grass tire response

## Change

The previous asymmetric-surface term was added to the heading impulse. With a
car-body steering model, that rotated the whole car toward whichever side had
lower traction. The new term feeds the slip update only. Unequal surface grip
can scrub the tires and change the direction of travel without directly turning
the car body.

Surface settings in `car_physics.c` are now:

| Surface | Speed cut / 256 | Grip / 16 | Drag / frame | Differential bias |
|---|---:|---:|---:|---:|
| Road | 0 | 16 | 0 | 0 |
| Kerb | 6 | 15 | 4 | 0 |
| Sand | 72 | 6 | 48 | 3 |
| Grass | 28 | 12 | 14 | 2 |

A single grass-side sample therefore reduces the target by about 11% (previously
about 19%), and the per-side drag is halved. The other side still contributes
its road grip. A kerb adds a small 2.3% target reduction and mild drag before the
grass penalty starts. Sand keeps its existing speed, grip, and drag coefficients; its asymmetric-side effect now feeds slip rather than body heading, like grass.

The differential slip bias remains deliberately small. It does not imitate a
full drivetrain differential, but preserves a low-grip-side tire response
without introducing the strong body yaw that caused the car to hook into the
grass.

## Scope and checks

The physics change is limited to `car_physics.c` and `car_physics.h`; this pass documentation and the README entry record it. No
video mode, raster, scanline, or timing files were modified.

`tools/validate_pass223_physics.py` passes. The host physics test binary compiles
with `tools/nes_equiv` settings. Full NES equivalence could not run because
`ca65` is unavailable. The normal AVR build could not run because this archive
does not include the Uzebox kernel tree and `avr-gcc` is unavailable, so no AVR
Program/Data size report is available for this pass.

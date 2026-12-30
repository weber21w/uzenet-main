# Pass 19: E1M1 one-shot lowering floor + surface stipple

## E1M1 special 36

The original E1M1 WAD contains linedef 308, special 36, tag 1. It targets sector
59. Pass 18 only imported the platform/lift families (10/21/62/88 etc.), so this
walk-over action remained at its initial height and the side passage stayed
inaccessible.

Pass 19 imports special 36 as a floor mover using the existing lift role bits and
runtime floor-height path. Its config flags are:

- bit 0: stay at the destination rather than waiting/returning;
- bit 1: fast movement (4x the reusable lift speed).

For E1M1 sector 59:

- start floor: 96 WAD;
- neighboring floors: -48 WAD;
- target: -40 WAD (8 above highest neighbor);
- trigger: walk-over, one-shot;
- destination state: permanent until map reset.

No additional SRAM state arrays are required. The existing `lift_floor88[]`,
`lift_state[]`, and `lift_timer[]` storage handles both reusable lifts and the
one-shot floor. Dynamic height continues through renderer portals, collision,
projectile/hitscan openings, grounded-player riding, and pickup placement.

## Surface stipple

`SURFACE_STIPPLE=1` is enabled by default. Before BSP rendering, the game writes
sparse dots directly into the current Mode-23 pointer-flip draw buffer:

- one candidate row out of four;
- one dot every eight columns;
- ceiling and floor use opposite diagonal phase patterns;
- the split follows the current Y-shear horizon.

This touches roughly 256 pixels in a typical 128x64 frame (~3.1%) and avoids the
call overhead of issuing hundreds of `ArduboyDrawPixel()` calls. It is a visual
orientation cue only; no surface polygons, Z buffer, or extra BSP work are added.

Disable for comparison with:

```sh
make clean && make MAP=E1M1 SURFACE_STIPPLE=0
```

## Validation

- Pass 19 mover/stipple regression check passes.
- Pass 13-18 current regression checks pass where still applicable.
- DoomWireframe host syntax compile passes with `-Wall -Wextra -Werror` for all
  four map selections, with stipple both enabled and disabled for E1M1.
- SerialLink host compile passes with strict aliasing warnings promoted to errors.
- All four generated map headers regenerate byte-for-byte identically.
- Final AVR-GCC link/size and CUzeBox/hardware behavior remain authoritative.

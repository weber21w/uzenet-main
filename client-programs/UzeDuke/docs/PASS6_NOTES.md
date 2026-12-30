# Pass 6 implementation notes

## Added

- Player feet Z (`z88`) and vertical velocity (`vz88`) in deterministic state.
- 24-WAD maximum automatic step height (3 aspect-corrected prescaled Z units).
- Height-aware two-sided portal collision: high ledges block from below until jumped.
- Portal headroom checks against the player's full 8-PS height.
- Gravity, ceiling collision, falling from drops, landing, and stair snapping.
- `X` jump; `Y` cycles SSG / rocket / plasma.
- Jump packed into bit 2 of the existing second link gameplay byte; packet size unchanged.
- Original E1M1 type-11 deathmatch starts generated directly from DOOM1.WAD.
- Deterministic seeded spawn cycling with near-opponent spawn avoidance.
- Remote-player feet/head rendering and local camera eye height now follow actual player Z.
- Projectile and hitscan spawn height now follows jumping player Z.
- SSG/direct projectile hits require the shot/projectile Z to overlap the target player height.
- Wall/ledge tangent sliding increased from two to three iterations.

## Original DM starts found in DOOM1.WAD

1. (-288, -3232), 0 degrees
2. (1056, -3552), 90 degrees
3. (1856, -2912), 270 degrees
4. (3408, -3504), 135 degrees
5. (2784, -4160), 270 degrees

## Vertical tuning

- player height: 8 PS (~53 WAD vertical units after aspect correction)
- automatic step: 3 PS (~20 WAD after aspect correction; source rule is the 24-WAD Doom threshold quantized into this renderer)
- jump impulse: 512 in 8.8 PS/tick
- gravity: 48 in 8.8 PS/tick^2
- unobstructed discrete apex: 11.6875 PS, roughly 78 WAD vertical units

A room ceiling still limits the apex. The common 72-WAD starting-room ceiling,
for example, leaves only the available headroom above the player.

## Host checks

Strict `-Wall -Wextra -Werror` compilation passes for `DoomWireframe.c`.
The Pass 6 physics harness verifies:

- type-11 DM start coordinates and angle-byte conversion
- deterministic initial and respawn selection
- a 4-PS rise blocks when grounded (above the 3-PS step maximum)
- the same rise becomes passable once jumping feet reach the high floor
- a 3-PS rise remains auto-step passable
- an unobstructed jump clears at least 9 PS and lands exactly back on its floor
- horizontal hitscan misses when its Z passes below a jumping player and hits inside the player span
- runtime-map generation is deterministic and contains all five deathmatch starts

No AVR toolchain is installed in the development container, so hardware flash/SRAM
size and feel still require the normal Uzebox build/test.

# Uze8Ball Mode 13 hardware test target

Copy the complete `Uze8Ball` directory into an official Uzebox checkout as
`demos/Uze8Ball`, then build from `default`:

```sh
cd demos/Uze8Ball/default
make safe
```

Expected outputs are `Uze8Ball.elf`, `.hex`, `.eep`, `.lss`, `.map`, and—when
`packrom` is available—`Uze8Ball.uze`.

## Hardware profile

- Standard non-scrolling Mode 13
- Letterboxed 192x144 active image (`24x18` tiles)
- `FIRST_RENDER_LINE=60`
- Extended 15-color palette; sprite nibble 15 is transparent
- 8x8 ROM sprite frame per ball
- 32 spherical stripe orientations per striped-ball color
- 16 spot orientations per solid/8-ball appearance
- Four sprite banks, 466 tiles / 14,912 bytes
- 64 tile-aligned subpixel aim-dot frames
- 32 sprite descriptors
- Audio disabled for initial video/physics testing

The compact target retains the spherical stripe-band model.  It does not use a
flat rotating oval.  Physics, spin normals, collisions, pockets, English, and
rules remain shared with the higher-resolution prototype; only the visible ball
frame is reduced to one 8x8 Mode 13 sprite.

## Build profiles

```sh
make safe       # 24 RAM tiles; first build
make balanced   # 32 RAM tiles; likely practical hardware profile
make dense      # 40 RAM tiles; only after inspecting map and stack
```

The Makefile default is 32 RAM tiles, but the first build should still be
`make safe`.  Inspect `avr-size` and `Uze8Ball.map`, then test `make balanced`.

## What changed for this test

- The game now calls `ProcessSprites()` every frame.  Iteration 11 did not, so
  it could display the table without rendering the balls.
- The renderer predicts all background tile cells required by a sprite before
  submitting it.  A ball is either complete or omitted; it cannot be clipped
  halfway by RAM-tile exhaustion.
- Cue ball and critical ghost feedback are first priority.
- Object-ball priority rotates each frame.
- Aim points use 64 offset-specific ROM frames while keeping their descriptors
  tile-aligned, reducing each point to one RAM tile.
- HUD row 3 reports `RAM`, `PEAK`, and `SKIP` counts.
- The aim ghost now marks the true first-contact location.

## First hardware checks

1. Stable sync and centered 192x144 picture.
2. Felt, rails, pockets, HUD, and palette are correct.
3. All balls appear before and during the break.
4. `RAM` does not exceed the selected profile and `SKIP` behaves as expected.
5. No ball is partially drawn; pressure should omit complete balls only.
6. Stripe direction looks coherent during horizontal, diagonal, and
   English-driven rolls.
7. Cue placement, aiming, power, collisions, and pocket drops function.

## Directional memory audit

Application-only estimate before the official kernel/startup link:

```text
flash-like:       43,757 bytes
static SRAM:       1,150 bytes
```

Known static allocation floors:

```text
RAM_TILES=24: 2,806 bytes; 1,290 remain
RAM_TILES=32: 3,086 bytes; 1,010 remain
RAM_TILES=40: 3,366 bytes;   730 remain
```

These are not substitutes for the real AVR-GCC map.  Kernel globals, compiler
helpers, and runtime stack determine the final safe profile.

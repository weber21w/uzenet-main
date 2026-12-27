# Astro Stack - Tower of Rubble intro/menu audio + play0/play1 pass

## EX presentation/audio graft

- Added the seven generated `D3thAdd3r` logo frames from Tower of Rubble.
- Added TOR `intro.raw`, `menu-click.raw`, and `menu-blip.raw` byte-for-byte.
- The EX build now runs the animated D3thAdd3r logo on cold boot and plays
  `intro.raw` once with it.
- Logo graphics are temporarily used as a flash tile table. This avoids raising
  Astro Stack's proven `RAM_TILES_COUNT=16` gameplay compositor budget even
  though the completed TOR logo frame contains 20 unique tiles.
- The TOR animation's invalid underflow tail is not copied: Astro Stack runs the
  valid 0..6 build, 5/6 shimmer, then 5..0 teardown sequence (18 frames).
- Title audio is preloaded while the screen is still black after the logo so the
  title screen does not acquire a new visible SD->SPI load pause.

## Menu SFX

- Initial graft used TOR `menu-blip.raw` for navigation and `menu-click.raw` for select.
- The later intro-fade/input/SFX-swap pass reverses those assignments: navigation uses `menu-click.raw`, select/confirm uses `menu-blip.raw`.
- Dedicated EX-only semantic IDs are used so Astro Stack's gameplay movement
  patch (which intentionally shares the normal `AS_SFX_MENU` patch number) does
  not accidentally trigger the sampled menu blip.
- The normal BASE MIDI/patch build is unchanged.

## Gameplay music order

- Added `resources/play0.raw` to `ASTROEX.DAT` generation.
- A new match always starts with `play0.raw`.
- Each subsequent round flips tracks:
  - round 1: `play0.raw`
  - round 2: `play1.raw`
  - round 3: `play0.raw`
- Returning to title and starting a new match resets the sequence to play0.

## EX SPI-RAM layout

Long-form samples share the existing `0x00000..0x1EFFF` music slot:

- `intro.raw`: 15,224 encoded bytes
- `title.raw`: 114,627 encoded bytes
- `play0.raw`: 106,210 encoded bytes
- `play1.raw`: 123,936 encoded bytes

Resident one-shot tail:

- score starts at `0x1F000`
- menu click follows score
- menu blip follows menu click
- resident end: `0x1FFA9`
- remaining 128 KiB SPI-RAM headroom: 87 bytes

## Validation

`make validate` passes all existing Astro Stack validators plus the expanded
EX audio validator. `audioEx/astro_ex_audio.c` also passes a host C99 syntax
compile with Uzebox API stubs (apart from the expected host pointer-size warning
for the AVR 16-bit mixer pointer cast).

A full AVR build was not produced in this environment because `avr-gcc` and the
Uzebox binary tools are not installed. Stale pre-change `.elf/.hex/.uze/.DAT`
outputs have therefore been removed from this handoff; build locally with the
normal `default/Makefile` so `ASTROEX.DAT` and both ROM variants are regenerated.

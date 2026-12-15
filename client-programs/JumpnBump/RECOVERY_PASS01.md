# Jump'n Bump Uzebox — Recovery Pass 01

This pass turns the uploaded half-merged snapshot into a coherent local-gameplay
baseline. The broken 2025 source is preserved under `legacy/` rather than being
silently discarded.

## What changed

- Replaced the inconsistent active `JumpnBump.c/.h` with a small, internally
  consistent local gameplay core.
- Default match is one human on joypad port 1 plus three bots.
- Restored signed 16.16 player position/velocity handling.
- Added horizontal/vertical collision against the existing 22x17 BAN map.
- Added running, braking, ice friction, jumping, water movement, stomp kills,
  stomp bounce, death delay, respawn, per-victim bump counters, and player push.
- Added a simple chase/jump bot so all four rabbits participate immediately.
- Added camera-follow rendering over the 352x256 gameplay background.
- Added 2x2 metasprite rendering for all four rabbits.
- Corrected rabbit frame interpretation: each rabbit color owns nine 16x16
  frames; facing is `SPRITE_FLIP_X`, not `frame + 9`.
- Removed broken SD/SPI-RAM/network code from the active build. Its source is
  retained in `legacy/` for later reintegration onto this stable core.
- Music streaming is deferred. Original MIDI/MOD/audio source files are retained.

## Graphics recovery

The original `tiles.png` contains 820 unique 8x8 tiles, which cannot be addressed
simultaneously by this Mode 3 configuration (`RAM_TILES_COUNT=39`, leaving 217
flash tile indices).

Pass 01 uses a 192-tile representative bank plus a 44x32 one-byte map:

- background tile pixels: 12,288 bytes
- background map: 1,408 bytes
- player/effect sprite bank: 198 sequential tiles / 12,672 bytes
- rabbit player frames consume 144 sprite tiles
- 54 sprite tiles remain available for springs, splashes, butterflies, gore, etc.

`previews/level_compact_192.png` shows the reconstructed background.

The compact bank and map are committed as source assets:

- `data/resources/png/tiles-compact-bank.png`
- `data/resources/level-compact.map`

`tools/build_assets.py` deterministically rebuilds `data/gameplay_bg.inc` and
`data/sprites.inc`. It requires Pillow only when explicitly regenerating assets;
a normal Uzebox build uses the committed includes.

## Validation

Run from `default/`:

    make host-test

The host smoke test checks:

- all 1,408 background map entries stay within the 192-tile budget
- sprite bank and rabbit frame ranges
- safe player spawning
- background VRAM write bounds
- 360 gameplay/render frames with bots moving
- horizontal world bounds
- stomp kill, scoring, and bounce behavior

Current result: **PASS**.

A final AVR/kernel link was not possible in the recovery environment because it
has no `avr-gcc` and the project intentionally references the external Uzebox
kernel tree at `../../../kernel`. The next hardware-facing checkpoint is therefore
`make clean && make` from the normal Uzebox source tree, followed by CUzeBox or
hardware play testing.

## Recommended next pass

1. Perform the real AVR link/size check and correct any kernel-version API
   differences.
2. Tune movement constants against original Jump'n Bump feel.
3. Reintroduce spring/splash/butterfly/gib objects using the 54 unused sprite
   tiles.
4. Add match HUD/round reset and local player-selection options.
5. Restore music after gameplay timing is stable.
6. Reintroduce link/UzeNet/SD/SPI-RAM features one subsystem at a time.

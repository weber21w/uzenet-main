# Pass 235: RAM-tile multiplexing and particles

## Sprite rotation (multiplexing)

There are now 12 sprite slots:

| Slots | Use |
|---|---|
| 0–7 | Multiplexed slots: cars now; wrecks, missiles and pickups later |
| 8–11 | Particle slots: dust and flying tires |

Each frame the RAM-tile claim pass walks the multiplexed slots in one order:

* even frames: 0 → 7;
* odd frames: 7 → 0.

A sprite is drawn **whole or not at all**. If its new cells would overflow the
pool (`RCPROAM_RAM_TILES`, default 32), it is skipped for that frame. Shared
cells cost nothing, so overlapping sprites are cheap. With more sprites than
the pool can hold, the ones at the end of the order drop out. They are at the
start of the order next frame, so every sprite shows at least every other
frame (flicker instead of disappearing).

**Particles.** Particle slots always claim **after** all multiplexed slots,
so they only use leftover tiles. They are also blitted last, so when drawn
they sit on top of the cars. A busy frame simply drops them.

**Implementation:**

* **Claiming** uses one 32-bit mask per screen row, so each sprite costs O(1)
  per row. The masks live in the last RAM tile (scratch until backgrounds are
  written), so they cost no .bss.
* **Backgrounds** for RAM tiles are read as one SPI span per row. The camera
  prepare reads 4 rows of row heads per SPI window.
* **Deadline guards** (`prep_lines_left()`):
  * if fewer than 28 lines remain before the visible frame, the frame is shown
    with no sprites;
  * if fewer than 16 remain, the remaining blits are skipped.

  Either way the raster never sees a half-built frame. `rcp_mux_late` counts
  how often this happens.
* **Pool size** is set with `make RCPROAM_RAM_TILES=n` (16–36). The Makefile
  places the palette page and `.data` after the pool.

## Particles

* **Frames:** 8×8 sprites, 4bpp, with their own palette. Dust has three frames
  (small, billow, thin) and the tire has one. They are drawn by a small C
  blitter (`BlitParticle8`).
* **Particle pool:** 4 particles in world space, with 1/8-pixel velocity that
  decays. Each particle lives a number of frames (dust 24).
* **Dust:** only from an especially hard power slide. The car must be at
  speed ≥ 52 with slip pinned at its limit (speed/2) for 20 frames. A second
  puff appears at 32 frames if the slide is still held. The puff appears
  behind the car and drifts back. Ordinary cornering slides never get that far.
* **Tires:** `RCP_PFRAME_TIRE` is ready for the wreck animation.

**Test builds** (`make RCP_TEST_FLAGS="..."`):

* `-DRCP_TEST_EXTRA_SPRITES` adds four extra cars circling the screen, for 8
  sprites in competition.
* `-DRCP_TEST_DUST` spawns a dust puff and a tire near the player every 24
  frames.

## Status

| Check | Result |
|---|---|
| Release: sync errors, 3,000 frames | 0 |
| Release: late prepares | 0 |
| Release: frames without idle, 4,000 frames | 0 |
| Stress (8 cars + dust + tires, 6,000 frames): sync errors / late prepares | 0 / 0 |
| Stress: deadline guard hits | about 116 of 6,000 frames (about 2%, shows as a one-frame sprite flicker) |
| Music bit-exact (`NOSFX`, 70.9 s) | yes |
| Audio clipped samples (release, SFX on, 55 s) | 0 (range 26–222) |
| Flash | 59,218 bytes (UZE record 61,952: about 2.7 KB left) |
| SRAM | `__bss_end` 0x0FA1, min SP 0x106F (206 bytes free) |

`validate_pass235_mux_particles.py` is part of `make validate`.

The `make size` target now falls back to plain `avr-size` on toolchains
without `-C`.

## Merge onto Pass 234 (frontend and UzeNet)

The figures above were measured on the Pass 232 tree. This change is
three-way merged onto Pass 234. It fits there only together with Pass 236,
which moves the banner lettering and menu font into SPI RAM and sets the
pool to 32 tiles; see `PASS236_SPI_GUI_ART.md` for the combined numbers.

# Pass 236: GUI art in SPI RAM, Pass 235 merged, SRAM recovered

Pass 235 (RAM-tile multiplexing and particles) did not fit next to the
Pass 234 frontend and UzeNet code:

* **Flash:** about 1.4 KB over.
* **Stack:** about 150 bytes short.

This pass moves GUI graphics out of flash into SPI RAM and recovers SRAM, so
that both now fit.

## GUI bank (SPI RAM 0x6000)

`tools/build_banner_tiles.py` now writes `assets/gui_bank.bin`, 4 KiB of
64-byte 8bpp tiles, plus `assets/gui_bank.h`. The bank holds:

* **Banner lettering:** READY, SET and GO!, 32 tiles. The `E` glyph stays in
  flash; the reason is under *Countdown* below.
* **Menu font:** A–Z, pre-expanded to 8×8 tiles. The ink is `0xff` on a
  `0x49` background.

The bank is appended to `RCPROAM.UZE` after the track maps, the same way as
the map. The boot loader copies it to SPI RAM 0x6000 and includes it in the
combined checksum. Nothing new is loaded after boot.

**Flash tile table:** the banner now takes 23 flash tiles (fill, lamps and
`E`) instead of 53. That frees 30 tile IDs (IDs 218–247 are no longer used)
and about 1.9 KB of flash.

## How GUI cells are drawn

This is the RAM-tile placement method: fixed cells, no sprites over them, art
fetched from SPI RAM.

* **Band map:** letter cells hold the plain background tile.
* **Overlay table:** a per-state table in flash lists `(row, col, art)` for
  each letter cell. It is 34 entries in total.
* **Claim order:** in `ProcessSpritesCustom()`, the GUI cells claim RAM tiles
  **before** the cars. Sprites are never drawn over the band, so the GUI cells
  are always the first RAM tiles in row-major order.
* **Persistence:** because they are always first, those tiles keep their
  pixels from one frame to the next. Art is fetched from SPI only when a cell
  changes, at most 8 tiles per frame. A new state therefore fills in over one
  or two frames.
* **Slide-off:** when the banner slides one tile left, the surviving cells are
  moved down the pool with `memcpy`. There are no SPI reads during the slide.
* **Recovery:** if a frame hits the 28-line deadline, or a race starts after
  the menu has reused the pool, the cache is dropped and refilled.

**Menu text** (`rcp_frontend.c`) copies the letter tile from SPI RAM and
recolours the ink. The flash font table is gone.

## SRAM

| Change | SRAM saved |
|---|---|
| RAM-tile pool 36 → 32 (33–36 tiles all round up to the same 256-byte page) | 256 bytes |
| Sprite footprints (`spr_*`) moved into the edge-pixel cache as frame scratch | 48 bytes |
| Slot "kind" byte removed (the slot index is the kind) | 12 bytes |

The edge-pixel cache is only read by the raster, and the commit at the end of
sprite preparation rebuilds it completely.

UART buffers were already at the minimum: RX 32, TX 8. At 9600 baud that is
at most 16 bytes per frame.

**Shared work buffer.** The SD load at boot already has no dedicated RAM: its
512-byte sector buffer and loader state live in the RAM-tile pool, which is
unused during the zero-active-line load. The scratch areas now in use are:

| Area | Used by | When |
|---|---|---|
| RAM-tile pool | SD sector buffer and loader state | boot only |
| Last RAM tile(s) | sprite claim masks | frame preparation, before backgrounds |
| Edge-pixel cache | sprite footprints | frame preparation, before commit |

## Countdown and flicker

* **Grid:** the grid cars moved 2 px in X so they sit on the 8-px tile grid.
  During the countdown the camera is locked to the tile grid, so each car
  needs 2×2 RAM tiles instead of 3×2.
* **READY:** needs 16 lettering tiles plus 4 cars × 4 = 32, exactly the pool.
  Keeping `E` in flash is what makes this fit. READY and SET show all four
  cars with no flicker.
* **During the race:** a 32-tile pool cannot hold four widely spaced cars that
  are each 3×3 cells. One car then flickers at 30 Hz. In a 3,350-frame
  player-AI race this happened on about 5% of frames, mostly in the bunched
  first seconds.
* **Why not 36 tiles:** the same race with 36 tiles overflowed the stack
  (min SP below `__bss_end`) and crashed.

## Status

All figures are for avr-gcc 7.3 in the emulator. Pass 234 was built and run
the same way for comparison. The user's toolchain, Atmel avr-gcc 5.4, built
Pass 234 384 bytes larger than gcc 7.3, so on 5.4 expect about 61,090 bytes.

| Check | Pass 234 | Pass 234 + 235 + 236 |
|---|---|---|
| Application flash (limit 61,440 bytes) | 61,006 bytes | 60,706 bytes |
| `__bss_end` / static stack bytes | 0x101B / 221 | 0x0F8B / 373 |
| Lowest SP seen in a menu → race run | 0x1030 (21 bytes above `__bss_end`) | 0x1047 (188 bytes above) |
| Sync errors, release, 4,000 frames through the menu and race | — | 0 |
| Late prepares | — | 0 |
| Stress (8 cars + dust + tires, 6,000 frames): sync errors / late prepares | — | 0 / 0; deadline guard on about 3.5% of frames |
| Music bit-exact (`NOSFX`, 71 s) | — | yes |
| Clipped samples after boot | — | 0 |

The only samples at 0 are the first five, at reset, before the mixer starts.

**Validation:** `validate_pass236_gui_bank.py`. `frontend_host_test.c` now
fails if any menu screen needs more than 32 tiles.

**UI change:** the SETUP heading was removed. TWO PADS / NORMAL / CENTER with
the heading needed 33 letters.

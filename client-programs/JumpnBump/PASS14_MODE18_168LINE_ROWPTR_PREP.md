# Pass 14 - 168-line raster + 8px HUD + exact row-VRAM preparation

This pass isolates the timing/headroom change from the upcoming 16-bit row-pointer
renderer.  The active renderer remains the proven 8-bit compact Mode-18 path.

## Active geometry

- Arena: **240x160** (scanlines 0..159).
- Fixed horizontal HUD: **240x8** (scanlines 160..167).
- Total active custom raster: **168 scanlines**.
- The previous build was 192 lines, so 24 complete scanlines are returned to
  foreground/game preparation every field.  At the Mode-18 1820-cycle line
  cadence this is 43,680 AVR clocks, about 1.53 ms at 28.63636 MHz.
- Camera limits over the 352x256 arena become X=0..112 and Y=0..96.

`M18_VISIBLE_LINES` now drives both the Uzebox `FRAME_LINES` definition and the
Mode-18 C-side visible/scan-row constants.  Jump'n'Bump checks at preprocessing
time that `JNB_RASTER_H` matches it.  The foreground overrun guard remains
enabled; if the extra 24 lines are enough for the active rabbit count, the guard
will no longer need to emit black protection fields.

## HUD

The two-row HUD is reduced to one 8-pixel tile row.  Four seven-tile player
fields still fit in the 30 visible columns:

    icon, spacer, tens, ones, spacer, spacer, spacer

The former separator-row tile is removed, reducing the compact bring-up bank
from 208 to 207 tiles.

## Prepared exact SPI row-VRAM

The exact RGB332 background remains 820 logical 8x8 tiles but only 2,807 unique
8-pixel rows.  `tools/build_assets.py` now also emits the next renderer's SPI
metadata:

- `data/mode18_row_vram.bin`: **22,528 bytes**.  256 source scanlines x 44
  columns x 16-bit little-endian row byte offsets.  Each value is directly an
  offset into `jnb_exact_row_pixels`; no tile multiply or tile->row lookup is
  needed by the future hot raster.
- `data/mode18_exact_tilemap.bin`: **2,816 bytes**.  44x32 16-bit logical tile
  IDs for foreground/background reconstruction.
- `data/mode18_exact_tilerows.bin`: **13,120 bytes**.  820x8 16-bit byte offsets
  into the unique-row pixel pool.

Keeping the scanline-major and tile-major forms separately costs only 38,464
bytes of SPI RAM and lets the raster and sprite compositor each use the layout
that is optimal for them.  These blobs are generated and exhaustively validated
in Pass 14 but are intentionally **not active yet**.

The next pass can replace the hot 8-bit tile-ID fetch with the two-byte row-offset
stream without also changing field height, HUD geometry, or game scheduling.

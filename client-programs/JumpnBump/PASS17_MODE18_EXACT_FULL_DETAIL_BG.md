# Pass 17 — exact full-detail `bg.png` via 16-bit row-pointer SPI VRAM

Pass 17 replaces the reduced 192-tile Mode-18 arena with the complete
`data/resources/png/bg.png` artwork. The 240x160 scrolling arena + 240x8 HUD,
36-RAM-tile rabbit compositor, Pass-15 sparse-column path, and Pass-16 cached
16-bit mask rows are retained.

## Why this is not a conventional 16-bit tile map

The 352x256 source contains 820 distinct 8x8 tiles after exact RGB332
conversion. Storing every tile as 64 flash bytes would consume 52,480 bytes
for the arena alone. Instead the asset builder deduplicates individual 8-pixel
rows. The arena plus one-row HUD contains 2,821 unique rows, requiring 22,568
flash bytes of RGB332 pixels.

The active raster uses a scanline-major SPI table. Every cell is a little-endian
16-bit *absolute AVR flash pointer* to one exact 8-pixel row. This table covers
264 source scanlines (256 arena + 8 HUD) by 44 columns:

    264 * 44 * 2 = 23,232 bytes

The scanline loop therefore does no 16-bit tile-number multiplication and no
second tile->row lookup. While eight pixels from the current row are emitted,
the two SPI bytes for the next row pointer are received and installed into Z.
The six-clock-per-pixel raster cadence is retained.

## Cold-start representation

Keeping the full 23,232-byte pointer table in flash would defeat much of the
row-deduplication saving. The ROM instead contains an 8,794-byte vertically
compressed stream of 16-bit row IDs. Startup expands it directly into absolute
row pointers in SPI RAM.

Sprite restoration needs arbitrary background pixels, not merely the current
raster row. Because this game has an immutable arena, startup also expands the
same row stream into a scanline-major exact RGB332 cache in SPI RAM at 0x6000.
The cache is 352 * 264 = 92,928 bytes. Foreground sprite preparation reads only
the source pixel rows actually touched by each 8-line raster run.

SPI usage for the exact background ends at 0x1CB00 (117,504 bytes), fitting the
128 KiB device declared by this project. Future music/SFX can use a larger SPI
RAM profile or a separate region once the exact video path is proven.

## HUD

The one-tile-high HUD shares the same row dictionary. Score changes patch only
the 16-bit row pointers for the affected two digit cells; no background pixel
cache rewrite is required.

## Validation

`make validate` reconstructs every source row from the generated data and
compares it pixel-for-pixel with `bg.png` after RGB332 conversion. It also
independently confirms the 820 exact source tiles and checks the SPI footprint.

The artifact environment has no AVR-GCC, so linked flash usage and hardware
raster timing remain authoritative on the user's normal Uzebox toolchain.

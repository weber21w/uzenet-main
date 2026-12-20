# Pass150 - supplied 1024x1024 racetrack graphics

The supplied PNG is exactly 1024x1024 pixels, i.e. a 128x128 grid of 8x8 cells.
Exact tile deduplication finds 195 unique 8x8 tiles in the source image.  After
quantization to Uzebox BBGGGRRR (3-bit red, 3-bit green, 2-bit blue), the tile
count remains exactly 195, so every map cell still fits in one byte.

Generated assets:

- `assets/track_source1.png` - supplied source image.
- `assets/track_assets.c/.h` - 12,480 bytes of direct-color tile pixels plus a
  16,384-byte row-major tile map in PROGMEM.
- `tools/build_track_assets.py` - optional regeneration utility.

At startup the 16K tile map is copied to SPI RAM at address 0.  The 195 direct-
color tiles remain in AVR flash.  Pass149's proven 240x224, six-cycle/pixel,
one-pixel X/Y fine-scroll renderer is unchanged except that its map-row stride
is now 128 cells instead of the old 64-cell synthetic test map.

D-pad scrolls one pixel per frame. START resets to the upper-left corner.

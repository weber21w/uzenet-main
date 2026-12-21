Video Mode 14 sprite map-step optimization pass
================================================

This package continues from videoMode14_shift_right_fixed_spritecache.zip.

Changes
-------

1. Hoisted vertical destination mapping out of the inner pixel loop.
   - screen Y -> map Y
   - map Y -> tile row
   - map Y -> pixel row within the tile
   - VRAM row-base multiplication

   These values are now computed once for each visible sprite source row,
   rather than once for every opaque pixel in that row.

2. Replaced per-pixel horizontal scroll/wrap recalculation with a map-step.
   - The clipped leftmost destination map X is resolved once per sprite.
   - Each inner-loop iteration advances map X by one pixel.
   - The advance still occurs for transparent pixels, so later opaque pixels
     retain exactly the same destination coordinates.
   - VRAM widths below 32 tiles wrap explicitly at VRAM_TILES_H * 8.
   - A 32-tile map keeps the existing natural 8-bit wrap behavior.

3. Retained the existing one-entry prepared destination tile cache.
   - A four-entry cache was prototyped, but an AVR backend comparison showed
     that it increased code size and stack use enough to be a poor default
     tradeoff without cycle measurements from the real avr-gcc build.

Compatibility
-------------

No public API, sprite structure, flag, tile format, mask format, foreground
behavior, scrolling behavior, or 16x16 metasprite ordering changed.

Validation performed
--------------------

- Host GCC syntax checks passed for:
    FG_AUTO_PROCESS=0, SPRITE_RAM_ENABLE=0
    FG_AUTO_PROCESS=1, SPRITE_RAM_ENABLE=0
    FG_AUTO_PROCESS=0, SPRITE_RAM_ENABLE=1
    FG_AUTO_PROCESS=1, SPRITE_RAM_ENABLE=1
    SCROLLING=0
    VM14_SPRITE_INLINE_MASK=0

- Exhaustive horizontal coordinate comparison passed for:
    every unsigned sprite X coordinate
    every clipped source X position
    VRAM widths 20 through 32 tiles
    every valid coarse horizontal scroll position

- Clang AVR backend, atmega644p, -Os, default sprite feature mix:
    previous C object text: 1310 bytes
    new C object text:      1294 bytes
    change:                  -16 bytes

  The generated BlitSprite frame allocation remained 17 bytes and one fewer
  call-saved register was pushed in this configuration.

Important limitation
--------------------

avr-gcc / avr-libc were not installed in the working environment. The Clang
AVR result is useful as a comparative check, but the final project should still
be built with the normal Uzebox avr-gcc toolchain and tested on hardware or in
an emulator.

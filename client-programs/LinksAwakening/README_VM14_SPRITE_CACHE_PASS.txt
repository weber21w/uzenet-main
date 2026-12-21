Mode 14 sprite destination-cache pass
=====================================

Baseline:
  videoMode14_shift_right_fixed_spriteclip.zip

Purpose:
  Reduce repeated work in the C sprite compositor after the sprite clipping pass.

Changes:
  1. Added a one-entry destination RAM tile cache inside BlitSprite().
     While a sprite is drawing pixels that land in the same destination VRAM
     cell, the compositor now reuses the already-prepared RAM tile instead of
     repeatedly calling Vm14PrepareSpriteRamTile() for each opaque pixel.

  2. When FG_AUTO_PROCESS is enabled, the foreground classification result is
     cached with the destination tile too. This avoids re-classifying the same
     background tile for every sprite pixel within that cell.

  3. With VM14_SPRITE_INLINE_MASK enabled, ROM sprite pixels are now rejected
     by the inline mask before the 2bpp color fetch. RAM sprites keep the
     existing color-key transparency path.

Expected effect:
  - Best improvement on large solid sprite areas or 16x16 metasprites.
  - Smaller but still useful improvement on masked sprites, especially where
    several opaque pixels hit the same 8x8 destination tile.
  - No sprite struct or asset format changes.

Semantics preserved:
  - unsigned wrapped coordinates for offscreen left/top clipping
  - coarse X scrolling and fine Y scrolling behavior
  - ROM sprite inline masks
  - RAM sprite color-key transparency
  - foreground overlap/occlusion handling
  - BlitSprite16() quadrant behavior

Validation performed:
  - Host syntax-checked videoMode14.c with lightweight stubs for:
      FG_AUTO_PROCESS=0, SPRITE_RAM_ENABLE=0
      FG_AUTO_PROCESS=1, SPRITE_RAM_ENABLE=1
  - avr-gcc was not available in this sandbox, so this was not a full AVR link.

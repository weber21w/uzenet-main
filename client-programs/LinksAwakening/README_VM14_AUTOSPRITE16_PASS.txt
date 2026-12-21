Mode 14 continuation pass: automatic 16x16 sprite entries
==========================================================

Changes in this package:

1. Added SPRITE_SIZE_16 / SPRITE_SIZE_8 flags
   - SPRITE_SIZE_16 uses flag bit 5 (value 32).
   - Bits 6..7 remain the sprite bank select bits.
   - Existing 8x8 sprites are unchanged because SPRITE_SIZE_8 is zero.

2. ProcessSprites() now supports automatic 16x16 metasprites
   - If sprites[i].flags has SPRITE_SIZE_16 set, ProcessSprites() calls
     BlitSprite16().
   - Otherwise it keeps calling BlitSprite() exactly as before.

3. Public header notes added
   - videoMode14.h now documents the automatic 16x16 flag behavior and
     provides guarded SPRITE_SIZE_16 / SPRITE_SIZE_8 definitions for game code.

Usage example:

    sprites[0].x = x;
    sprites[0].y = y;
    sprites[0].tileIndex = 0;
    sprites[0].flags = SPRITE_BANK0 | SPRITE_SIZE_16;

Tile layout for the 16x16 sprite remains the same as the manual helper:

    tileIndex + 0   tileIndex + 1
    tileIndex + 2   tileIndex + 3

Flip flags still work:

    sprites[0].flags = SPRITE_BANK0 | SPRITE_SIZE_16 | SPRITE_FLIP_X;

Notes:

- This does not change SpriteStruct size; it remains 4 bytes.
- This intentionally consumes bit 5, which was previously only reserved for a
  future foreground layer 2. The current foreground implementation only supports
  SPRITE_FG_LAYER1.
- The next useful pass would be a small metasprite helper API or a sprite-list
  clipping/visibility pass to reduce per-frame work.

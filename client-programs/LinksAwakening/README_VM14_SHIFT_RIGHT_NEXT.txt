Mode 14 shift-right snapshot: continuation pass
===============================================

Changes in this package:

1. Fixed a compile-breaking duplicated fragment in videoMode14.c
   - A stale block of sprite compositing code had been left after BlitSprite().
   - Removed it so Scroll()/SetScrolling() follow the sprite code cleanly.

2. Fixed the broken comment in videoMode14.def.h
   - The VM14_ACTIVE_SHIFT_RIGHT comment had a nested /* that accidentally
     swallowed the palette comment.

3. Added BlitSprite16()
   - Public prototype added to videoMode14.h.
   - Implementation added to videoMode14.c.
   - Draws a 16x16 metasprite from four consecutive 8x8 sprite tiles:

         sprindex + 0   sprindex + 1
         sprindex + 2   sprindex + 3

   - Preserves existing flags and behavior:
       * SPRITE_FLIP_X / SPRITE_FLIP_Y
       * SPRITE_OFF
       * SPRITE_RAM when enabled
       * sprite bank selection in flags bits 6..7
       * inline sprite masks
       * foreground overlap/occlusion processing
       * scrolling-space sprite compositing

Usage example:

    BlitSprite16(SPRITE_BANK0, 0, x, y);
    BlitSprite16(SPRITE_BANK1 | SPRITE_FLIP_X, 4, x, y);

Notes:

- This does not change the 4-byte SpriteStruct or the automatic ProcessSprites()
  layout. It is a manual helper for game code or for a later metasprite-aware
  auto sprite list.
- The next logical pass would be either metasprite-aware ProcessSprites() support
  or dirty RAM tile restoration tracking.

Video Mode 14 sprite clipping pass
===================================

Baseline
--------
This package continues from videoMode14_shift_right_fixed_autosprite16.zip.

Changes
-------
1. Added Vm14ClipSpriteRange() in videoMode14.c.
   - Computes visible source-pixel ranges before the sprite pixel loops.
   - Preserves the existing unsigned coordinate behavior used for left/top
     wrapped clipping.
   - Rejects fully offscreen sprites before touching sprite tile data or RAM
     tile allocation.

2. Updated BlitSprite().
   - The nested loops now iterate only over visible source pixels.
   - Removed the per-pixel screen-X/screen-Y clipping branches.
   - Transparency, inline masks, flip flags, scrolling, foreground overlap,
     and RAM/ROM sprite paths are unchanged.

3. Updated BlitSprite16().
   - Adds a fast 16x16 visibility reject before issuing the four 8x8 blits.
   - Keeps the existing quadrant ordering and flip handling from the previous
     autosprite16 pass.

4. Added the missing public SetTile() prototype to videoMode14.h.

Coordinate behavior
-------------------
8x8 sprites remain visible when x/y is in either of these ranges:

    0..screen_limit-1       normal visible region
    249..255                negative wrapped range for an 8-pixel sprite

16x16 metasprites remain visible when x/y is in either of these ranges:

    0..screen_limit-1       normal visible region
    241..255                negative wrapped range for a 16-pixel sprite

This matches the old per-pixel behavior, but avoids testing all pixels when
only a thin edge is visible or the sprite is fully outside the screen.

Files touched
-------------
- videoMode14.c
- videoMode14.h
- videoMode14.def.h

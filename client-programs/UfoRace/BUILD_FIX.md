# Video Mode 23 conversion

The original UFO Race Makefile selected legacy `VIDEO_MODE=22`, which current
Uzebox kernels reject. This project now selects custom mode 0 and supplies the
attached Mode 23 implementation locally:

```make
-DVIDEO_MODE=0 -DVIDEO_MODE_PATH=UfoRaceMode23 -DVM23_ENABLE_TEXT=0
```

`UfoRaceMode23/` is the 128x64, 1bpp Arduboy-native vertical-page renderer. It
owns two 1024-byte buffers:

- `sBuffer`: the C draw buffer;
- `front_buffer`: the scanout buffer.

UFO Race draws directly into `sBuffer` with this address layout:

```c
index = x + ((y >> 3) * 128);
mask  = 1 << (y & 7);
```

After each completed frame, the game calls `Display()` to copy `sBuffer` to the
front buffer. This avoids tearing while the video ISR scans the previous frame.

The sixteen 16x16 track graphics in `UfoRaceData.inc` were converted from the
old horizontal row-major format to native Mode 23 pages. The game uses a
column/page blitter at every camera alignment, including partially visible edge
tiles. Clipping is performed by source columns and destination pages; gameplay
never falls back to per-pixel tile rendering.

## Frame pacing fix

The first Mode 23 conversion used a per-pixel fallback for partially visible
edge tiles. Depending on camera alignment, the screen contains 32 to 45 tiles,
with as many as 24 tiles crossing an edge. The old fallback performed 256 bit
tests per clipped tile and called the checked pixel routine once for every set
source bit. Dense wall tiles therefore took substantially longer to render than
sparse road tiles and could make the game miss VSyncs in map-dependent places.

`UfBlitTileBits()` now clips and shifts native page bytes for top, bottom, left,
and right edges. Its work depends mainly on the number of visible columns, not
the number of black pixels in a tile. No gameplay or network physics constants
were changed.

Mode 23's optional built-in text support is disabled. UFO Race retains its
smaller game-local 5x7 font, so no `gfx.inc` is required.


## Inline mixer requirement

The local Mode 23 build uses `-DSOUND_MIXER=1`. The current kernel defaults to
the VSync mixer, which allocates and initializes `mix_buf`, `mix_pos`, and
`mix_bank`. This project does not use that ring-buffer mixer; Mode 23 has enough
HSYNC time for the inline mixer, matching the Catacombs reference build. Channel
5 is disabled because UFO Race does not use PCM audio.

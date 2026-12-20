# Pass 163 - 24-tile-high / 192-line raster

Pass162 restored correct one-pixel horizontal scrolling.  The remaining hardware symptoms
(HSync instability and an occasionally incomplete 16x16 RAM-tile sprite) are consistent
with the single-buffer frame compositor running too close to the next active raster.

This pass deliberately reduces the visible height from 28 tiles / 224 lines to 24 tiles /
192 lines while leaving the horizontal 240-pixel, six-clocks-per-pixel renderer unchanged.
The custom raster therefore returns 32 scanlines earlier every frame, giving foreground
RAM-tile rebuild / hot-row preparation roughly 32 additional scanlines of non-active time
before the next raster.

Geometry changes:

- visible viewport: 240x192 pixels (30x24 tiles)
- source scan rows: 25 (24 visible plus one for fine Y)
- FIRST_RENDER_LINE: 36, keeping the shorter picture vertically centered relative to the
  previous 224-line raster
- sprite Y bounds automatically become 0..176 for the 16x16 test car
- vertical camera limit is automatically recomputed from the 192-pixel viewport

The horizontal fine-scroll/SPI pipeline from pass162 is unchanged.  The RAM-tile design is
still single-buffered: old sprite coordinates are never restored or adjusted; user code
supplies current coordinates and each frame is rebuilt from scratch.

The descriptor finalizer is reduced from 29 to 25 hot rows.  Horizontal constants of 29
full tiles are intentionally unchanged; those belong to the 240-pixel scanline renderer.

This is also a useful diagnostic split: if HSync and the missing lower-right sprite cell
become stable here, the remaining pass162 problem was frame-preparation headroom rather
than per-scanline pixel timing.

# Pass147 direct coarse-camera scalar

Hardware result from pass146: input and foreground RAM writes occur on BTN_RIGHT,
but the image does not move.

Pass147 bypasses the row-address table entirely for the active diagnostic raster.
Foreground publishes a single 16-bit map-cell base:

`camera_base = (camera_y >> 3) * 64 + (camera_x >> 3)`

The assembly renderer loads this scalar every scanline and adds
`(visible_line >> 3) * 64`.  The setup is padded to the same 21-cycle budget as
the pass142-pass146 row-table lookup, preserving first-pixel phase and line timing.

The test map now varies tile ID every column to make one-tile horizontal movement
unambiguous.

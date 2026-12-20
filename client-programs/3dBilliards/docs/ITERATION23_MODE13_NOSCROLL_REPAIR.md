# Iteration 23: repaired Mode 13 non-scrolling path

This build returns to `SCROLLING=0` using a local corrected copy of Mode 13 in
`Uze8Ball/videoMode13/`. The standard kernel directory does not have to be
modified to test the repair.

Corrections in the local mode:

- The assembly renderer now reads tightly packed linear VRAM, matching
  `SetTile()`, `GetTile()`, and `ProcessSprites()`.
- The tile-row transition now takes the same 14 cycles as an ordinary scanline
  transition, removing the one-cycle HSync step every eighth scanline.
- The renderer and `CopyTileToRam()` use `tile_table_hi` rather than undefined
  `tile_bank` / `screen_tile_bank` compatibility symbols.
- `InitializeVideoMode()` clears only the configured VRAM size.
- A one-byte guard follows non-scrolling VRAM because the pipelined renderer
  prefetches one tile after the final visible row.
- `overlay_vram` now has a real symbol and optional allocation.

The game profile is 24x17 tiles with linear 408-byte VRAM, saving 103 bytes net
relative to the 32x16 interleaved scrolling workaround.

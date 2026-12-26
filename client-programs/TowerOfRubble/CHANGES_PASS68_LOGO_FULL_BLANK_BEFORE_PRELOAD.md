# Pass 68 - Logo full-screen blank before title preload

Pass 67 avoided wiping the D3thAdd3r logo RAM tiles, but the screen could still
show garbage after the logo because the title preload and SD title-map path reuse
`ram_tiles[]` while the old logo VRAM indices can still be visible.

The fix is deliberately blunt and low-risk:

1. fade out the completed logo,
2. fill all visible VRAM cells with a ROM blank tile,
3. wait one frame,
4. then run the blocking title-cache/preload work that may overwrite `ram_tiles[]`.

This is safer than clearing only the logo rectangle because Mode 3 tile indices
below `RAM_TILES_COUNT` are mutable RAM tiles. A normal `ClearVram()` can leave
visible cells pointing at RAM tile 0, so the EX path uses `TorClearScreenToRomBlank()`
instead.

No persistent SRAM or audio changes were added.

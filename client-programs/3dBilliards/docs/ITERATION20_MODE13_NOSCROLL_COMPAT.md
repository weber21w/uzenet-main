# Iteration 20: Mode 13 non-scrolling linker compatibility

## Root cause

The generic `uzeboxVideoEngineCore.s` correctly includes Mode 13 when built
with `VIDEO_MODE=13`. Renaming its object file does not change which symbols
the included Mode 13 core requires.

The current upstream `videoMode13/videoMode13core.s` non-scrolling branch
references these symbols without allocating them:

- `overlay_tile_table` (16-bit pointer)
- `tile_bank` (tile-table high byte)
- `screen_tile_bank` (tile-table high byte used by `CopyTileToRam`)

This is why iteration 19 still failed after proving that `sub_video_mode13` was
present in the object.

## Fix

`mode13_noscroll_compat.c` supplies the missing symbols and binds them to
`PoolTableTiles` during `GameInit()`.

The non-scrolling renderer addresses ROM background tiles using only the high
byte of the table pointer, so `PoolTableTiles` is explicitly aligned to a
256-byte flash boundary. The Makefile verifies that alignment after linking.

This keeps the 24x18 linear, non-scrolling VRAM layout and avoids the extra RAM
and interleaved-address changes required by enabling scrolling merely as a
linker workaround.

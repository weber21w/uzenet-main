# Pass161 - single-buffer RAM tiles / rebuild from scratch

Pass161 removes the pass155 two-bank sprite architecture. The mode now has one
`ram_tiles[]` scratch pool, one compact `ram_tiles_list[]` (16-bit source-cell
entry per active RAM tile), one row stream, and one hot-row descriptor table.
There is no restore list and no retained old sprite position.

Each frame user code supplies the current sprite coordinates. `RcProAmVmResetRamTiles()`
sets the active count to zero, the compositor copies the currently covered
background tiles, draws the current sprite image into them, and rebuilds the
row stream/hot descriptors. Scrolling does not rewrite any previous sprite
coordinate; a game that wants a sprite to move with or against the camera does
that in its own coordinate update.

The pass160 block compositor and sparse hot-row builder are retained. The
visible renderer now addresses the single RAM/hot tables directly. Replacing
the old two `LDS` pointer loads with `LDI` plus padding keeps the established
raster timing unchanged.

`RCPROAM_VM_RAM_TILES` is configurable again. The default demo uses 24 tiles.
The compact row-stream format supports 45 RAM tiles without a format change, so
a game with sufficient remaining SRAM can build with
`-DRCPROAM_VM_RAM_TILES=45`. A 16x16 sprite still needs at most nine tiles.

Compared with pass160's 12+12 banks, the default 24-tile build still uses
1536 bytes for tile pixels. After accounting for the larger 24-entry list and
24-tile stream, removing the duplicate hot-row/stream banks and bank-pointer
state saves about 475 bytes of the mode's fixed SRAM bookkeeping.

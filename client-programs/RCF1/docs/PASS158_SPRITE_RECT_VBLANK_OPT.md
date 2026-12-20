# Pass158 - sprite rectangle / VBlank optimization

Hardware pass157 showed two issues: the moving 16x16 car could lose its
bottom-right 8x8 cell, and horizontal camera movement became choppy.

Changes:

- Allocate the complete 2x2/3x3 source-cell rectangle touched by the 16x16
  sprite in strict row-major order.  At most 9 of the 12 tiles in the inactive
  bank are used, and the lower-right cell is guaranteed to exist.
- Composite through direct rectangle indices instead of calling
  `RcProAmVmFindRamTile()` for every opaque sprite pixel.
- Add `RcProAmVmBuildRamTileStreamSorted()`, which walks the row-major override
  list once instead of rescanning all entries for all 29 rows.
- Cache coarse camera tile X/Y.  `RcProAmVmBuildRowAddresses()` and the 58
  `row_head` map reads now run only when the camera crosses an 8-pixel tile
  boundary; fine X/Y still update every frame.
- Add `RcProAmVmCommitPreparedHeadsFast()` to avoid the redundant second row
  address rebuild that pass157 performed on every sprite frame.

The visible renderer, six-cycle pixel cadence, HSync waits, SPI stream, and
stock VSYNC mixer are unchanged from pass157.

# Pass159 - frame-preparation speed pass

Hardware result from pass158: sprite overlay was stable, but fine horizontal camera scrolling became visibly choppy. The visible six-cycle raster remained stable, so this pass only reduces foreground frame-preparation cost.

Changes:

- Replace the two-pass sprite compositor (copy complete background tiles, then overwrite sprite pixels) with a one-pass compositor. Each RAM-tile byte is written once: opaque sprite pixels come from the metasprite and all other pixels come from the underlying track tile.
- Allocate the known 2x2/3x2/2x3/3x3 sprite rectangle directly in row-major order instead of calling the generic duplicate-search allocator.
- Publish the contiguous source-row range touched by the sprite.
- `RcProAmVmBuildHotRows()` now uses a straight-line pure-ROM descriptor path for the other 26-27 rows and parses RAM-override streams only for the 2-3 sprite rows.
- Compile only the foreground/frame-preparation C modules with `-O2`; the rest of the project remains `-Os`.

No visible-raster assembly, HSync timing, SPI cadence, pixel cadence, mixer, or bank-swap timing is changed.

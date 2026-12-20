# Pass 167 - explicit custom ProcessSprites / paired SPI map reads

Pass 167 keeps the pass 162 smooth-X fix, pass 164 HSync cadence fix, pass 165
RAM-chain fix, 30x24 / 240x192 raster, and the 36-tile stress-test pool.

## Why WaitVsync is retained

This mode raises `SYNC_FLAG_VSYNC` at `.Lrcp_frame_done`, immediately after the
192-line active raster. Therefore `WaitVsync(1)` is not throwing away the useful
post-raster sprite window: its return is the synchronization point that says the
single RAM-tile/hot-row scratch set is safe to rebuild.

The loop is reorganized so controller reading and game-state movement happen
*before* `WaitVsync(1)`. After the wait returns, the first substantial foreground
work is now camera publication followed by `ProcessSpritesCustom()`. This gives
the compositor the maximum safe time before the next active raster.

No sprite processing occurs in `VideoModeVsync()`, and the Makefile explicitly
keeps `MAX_SPRITES=0`, `RAM_TILES_COUNT=0`, and `SPRITES_AUTO_PROCESS=0`.
There is no stock Mode-3 `user_ram_tiles` allocation or restore path in this
custom mode.

## Four-car allocation rewrite

Pass 166 found the union of four sprite rectangles by scanning the complete
bounding rectangle between the most distant cars. With cars distributed around
the playfield this inspected hundreds of untouched source cells every frame.
It also linearly searched the RAM-tile list while building every car's local
3x3 mapping.

Pass 167 instead:

1. visits only the <=9 touched cells of each 16x16 car;
2. inserts those cells into `ram_tiles_list[]` in sorted row-major order while
   deduplicating overlaps;
3. initializes only the resulting <=36 cells;
4. uses binary lookup for each car's local tile mapping;
5. sends the already-sorted list directly to the fast row-stream builder.

`RcProAmVmResetRamTiles()` also no longer clears all 25 `row_start[]` bytes,
because both stream builders overwrite every entry before it is consumed.

## SPI map reads

Sprite background acquisition now uses the actual SPI-RAM map rather than the
demo's flash copy. Consecutive horizontal source cells are read in one open
transaction with `SpiRamSeqReadStart()`, multiple `SpiRamSeqReadU8()` calls, and
one `SpiRamSeqReadEnd()`.

The chunk size is up to three cells because fine-X can make one 16x16 sprite
span three source tiles horizontally. Thus a normal two-tile span pays the READ
command + 24-bit address setup once instead of twice, and a three-tile span pays
it once instead of three times. The first two cached map IDs for each scan row
are also fetched as one sequential pair whenever the camera crosses a coarse
8-pixel boundary.

The single-buffer rule is unchanged: old sprite coordinates are never restored
or adjusted. User code supplies the current coordinates and explicitly invokes
the compositor.

# Iteration 52 status

Iteration 52 adds a compact sprite-row command builder for the 160x192 Mode-3-like renderer.

New API:

```c
typedef struct JoustVideoMode3LikeScanlineSpriteRow {
	u8 sprite_index;
	u8 screen_x;
	u8 local_x;
	u8 local_y;
	u8 pixel_count;
	u8 tile;
	u8 tile_bank;
	u8 flags;
} JoustVideoMode3LikeScanlineSpriteRow;

u8 JoustVideoMode3Like_BuildScanlineSpriteRows(u8 scanline, JoustVideoMode3LikeScanlineSpriteRow *out_rows, u8 max_rows);
const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer(u8 scanline);
const JoustVideoMode3LikeScanlineSpriteRow *JoustVideoMode3Like_GetScanlineSpriteRowBuffer(void);
u8 JoustVideoMode3Like_GetScanlineSpriteRowCount(void);
```

The existing scanline sprite lists still store sorted sprite indexes per scanline. The new row builder converts those indexes into renderer-friendly, already-clipped row commands containing:

- source sprite index
- screen X for the first visible pixel
- local sprite X/Y
- visible pixel count
- tile, tile bank, and flags

`JoustVideoMode3Like_RenderScanlinePackedDirect()` now builds the row command buffer and renders from those commands instead of doing sprite-index lookup and clipping inside the draw loop. This keeps the packed 80-byte scanline path closer to the intended AVR renderer shape:

1. copy 80 bytes of packed 4bpp background data
2. walk a small list of visible sprite rows
3. patch only non-transparent sprite pixels

Behavior preserved:

- sorted draw order
- right-edge clipping
- sprite transparency
- horizontal flip
- invalid packed scanline clearing

Regression coverage added:

- validates generated row commands for every scanline against the source scanline sprite-index lists
- verifies internal row-buffer pointer/count behavior
- verifies invalid row-builder requests return/clear zero rows
- keeps the direct packed scanline output matched against the unpacked-render-plus-pack reference path

Build harness fix:

- the top-level desktop `uzebox-port-check` target now force-rebuilds `joust_uzebox_port_stub` for the selected `UZEBOX_USE_MODE24_RLE` value
- this prevents stale object files from a prior Mode-24-RLE run from breaking or contaminating the default Mode-3-like check

Validation performed:

```sh
make test
make uzebox-port-check
make -B uzebox-port-check UZEBOX_USE_MODE24_RLE=1
(cd default && make -n)
```

All passed.

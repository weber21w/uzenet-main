# Pass 170 - Video Mode 18 generic row-local sprite allocator

Pass 170 removes the game-specific car/list lookup from the sprite compositor and
turns the current implementation into a reusable Video Mode 18 sprite path.

## Public tuning options

All video-mode tuning switches now use the `M18_` prefix:

- `M18_RAM_TILES` - custom single-buffer RAM-tile pool size (demo: 36)
- `M18_MAX_SPRITES` - maximum descriptors accepted by one manual processing call
- `M18_MAX_SPRITE_WIDTH` / `M18_MAX_SPRITE_HEIGHT` - generic sprite bounds
- `M18_DIRECT_ROW_STREAM` - emit the raster override stream while allocating rows
- `M18_KEEP_RAM_TILES_LIST` - retain the old 16-bit `[row,col]` list for debugging/
  legacy allocation APIs; default is 0 in the demo
- `M18_SPRITE_MASKS` - compile support for 1-bit-per-pixel transparency masks

`RAM_TILES_COUNT=0` still refers only to the stock Uzebox Mode-3 pool. Mode 18's
pool is `M18_RAM_TILES` and is independent.

## Generic sprite descriptor

`M18Sprite` uses current-frame screen coordinates, runtime width/height, optional
pixel/mask row strides, a flash pixel pointer and an optional flash mask pointer.
A null mask means fully opaque. The mode never keeps old sprite coordinates and
never compensates sprite positions for scrolling.

## Row-local allocation

For each of the 25 source tile rows the generic processor:

1. scans all current sprite rectangles and forms a 31-bit touched-column mask;
2. allocates touched columns left-to-right;
3. writes `row_tile_index[31]`, a temporary direct `column -> RAM tile` table;
4. emits `[gap,ramTile]` renderer stream entries immediately when
   `M18_DIRECT_ROW_STREAM=1`;
5. groups adjacent columns into one sequential SPI map-ID read;
6. copies the corresponding 8x8 background graphics from the flash tile table;
7. composites every sprite fragment intersecting that row using O(1)
   `row_tile_index[column]` lookup;
8. discards the 31-byte lookup before processing the next row.

This supports small projectiles, 16x16 cars, tall/wide objects and other runtime
rectangles without a 16x16 fast-path assumption.

With direct stream generation and `M18_KEEP_RAM_TILES_LIST=0`, the old
`ram_tiles_list[]` is not allocated at all, saving `2 * M18_RAM_TILES` bytes of
static SRAM (72 bytes at the demo's 36-tile setting).

## Camera preparation

`M18PrepareCamera()` is also mode-owned now. Fine X/Y state is published every
call, while row addresses and the first two cached map IDs per source row are
updated only when coarse tile X/Y changes. The two neighboring IDs are read in
one sequential SPI transaction.

## Scheduling

The demo retains the fresh-VSync recovery rule from pass 169:

```
WaitFreshVsync();
ReadControllers();
GameLogic();
M18PrepareCamera(camera_x,camera_y);
M18ProcessSprites(sprites,count);
```

No VSync wait is inserted between game logic and sprite processing.

The pass 162 scrolling pipeline, pass 164 HSync cadence and pass 165 index-4+
RAM-chain fix are unchanged.

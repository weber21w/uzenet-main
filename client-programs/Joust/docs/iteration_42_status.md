# Iteration 42 status

This iteration pivots the Uzebox-facing default target back to the intended 160x192 Mode-3-like renderer.

## Added / changed

- Mode-3-like is now the default Uzebox runtime path.
- `default/Makefile` now defaults to `VIDEO_MODE=3` and compiles `joust_video_mode3like.c`.
- The Video Mode 24 RLE bridge remains buildable with `UZEBOX_USE_MODE24_RLE=1`.
- Added generated 4bpp tile-bank fetch helpers to `joust_video_mode3like.c/.h`:
  - `JoustVideoMode3Like_GetGeneratedTileCount()`
  - `JoustVideoMode3Like_ReadTilePackedByte()`
  - `JoustVideoMode3Like_ReadTilePixel()`
  - `JoustVideoMode3Like_ReadSpritePixel()`
- The Mode-3-like layer now reads from `generated/joust_uzebox_asset_banks.h` instead of only carrying tile IDs.
- Desktop `make test` now regenerates the asset bank header before compiling `joust_video_mode3like.o`.
- Added regression tests for generated tile fetch, sprite pixel fetch, horizontal flip, and default Mode-3-like runtime frame build.

## Verified

```sh
make clean && make test
make assets
make preview
make uzebox-port-check
make && ./joust7800_port
make -C default -n
make clean && make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make -C default -n UZEBOX_USE_MODE24_RLE=1
```

## Notes

This is still not the final custom scanline renderer. It is the correct boundary for it:

```text
gameplay RAM -> neutral view -> 20x24 tilemap + 8x8 sprite cells -> generated 4bpp tile fetch
```

The later AVR video mode can now draw scanlines from the same tile/sprite structures without knowing anything about Atari 7800 MARIA display lists.

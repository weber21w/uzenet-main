# Iteration 45 status

This iteration adds the first scanline renderer stub for the 160x192 Mode-3-like Uzebox path.

## Added

- `JoustVideoMode3Like_ReadBackgroundPixel(x, y)`
  - Converts screen pixel coordinates to a tilemap cell.
  - Fetches the pixel from the generated BG tile bank.

- `JoustVideoMode3Like_RenderScanline(scanline, out_pixels)`
  - Produces one 160-pixel scanline as 8-bit color indexes.
  - First fills from the tilemap/background bank.
  - Then overlays sprite cells from the already-built per-scanline sprite list.
  - Treats sprite color index 0 as transparent.
  - Draws in sorted back-to-front order so higher-priority cells land later.

- `JoustVideoMode3Like_RenderScanlineToInternalBuffer(scanline)`
  - Convenience helper for a static internal 160-byte scanline buffer.

- `JoustVideoMode3Like_GetScanlinePixelBuffer()`
  - Exposes that internal buffer for a future platform presenter or test path.

## Why this matters

The renderer now has the shape the eventual AVR scanline routine will need:

```text
for each visible scanline:
    fetch 160 background pixels from 20x24 tile VRAM
    walk this line's sprite-cell list
    overlay nonzero sprite pixels
    hand 160 color indexes to the video kernel path
```

This is still desktop/C code. It is intentionally simple and readable so the later AVR path can replace the inner loops with optimized scanline code.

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

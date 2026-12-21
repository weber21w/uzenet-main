# Iteration 51 status

Iteration 51 removes one desktop-only step from the Mode-3-like scanline path by adding direct packed 4bpp scanline rendering.

New API:

```c
void JoustVideoMode3Like_RenderScanlinePackedDirect(u8 scanline, u8 *out_packed);
const u8 *JoustVideoMode3Like_RenderScanlinePackedDirectToInternalBuffer(u8 scanline);
```

The previous packed path rendered a 160-byte unpacked scanline first, then packed it down to 80 bytes. That is useful for validation, but it is not the right shape for an AVR scanline renderer. The new direct path:

- copies 20 background tile rows directly from the generated 4bpp tile banks into the 80-byte scanline buffer
- overlays scanline-visible sprite cells by patching only the affected high/low nibbles
- keeps the same sorted per-scanline sprite ordering, transparency behavior, and clipping rules as the unpacked renderer
- clears invalid scanline requests to zero, matching the older packed API behavior

`JoustVideoMode3Like_RenderScanlinePacked()` now routes through this direct implementation. The unpacked `JoustVideoMode3Like_RenderScanline()` and `JoustVideoMode3Like_PackPixels4bpp()` helpers remain available as independent debug/reference paths.

Regression coverage added:

- compares direct packed output against the unpacked-render-plus-pack reference path
- verifies the direct internal packed buffer accessor
- verifies invalid direct scanline requests clear the packed buffer

Validation performed:

```sh
make test
make uzebox-port-check
make -B uzebox-port-check UZEBOX_USE_MODE24_RLE=1
(cd default && make -n)
```

All passed.

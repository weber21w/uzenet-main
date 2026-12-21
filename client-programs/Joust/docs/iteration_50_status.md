# Iteration 50 status

Iteration 50 adds a packed 4bpp scanline output path to the 160x192 Mode-3-like renderer.

New API:

```c
#define JOUST_VM3LIKE_SCANLINE_PACKED_BYTE_COUNT (JOUST_VM3LIKE_SCANLINE_PIXEL_COUNT / 2u)

void JoustVideoMode3Like_PackPixels4bpp(const u8 *pixels, u8 *out_packed);
void JoustVideoMode3Like_RenderScanlinePacked(u8 scanline, u8 *out_packed);
const u8 *JoustVideoMode3Like_RenderScanlinePackedToInternalBuffer(u8 scanline);
const u8 *JoustVideoMode3Like_GetScanlinePackedBuffer(void);
```

The existing scanline renderer still emits one byte per pixel for desktop/debug validation. The new packed path converts those 160 color-index pixels into 80 bytes, with the left pixel in the high nibble and the right pixel in the low nibble. This is the format the future AVR renderer is more likely to consume directly.

The frame-level cost estimate and runtime stats now also expose:

- `packed_scanline_bytes`
- `packed_frame_bytes`

For the current 160x192 target, those values are 80 bytes per scanline and 15360 bytes per full frame. The packed full-frame value is not a RAM allocation requirement; it is a renderer bandwidth/accounting figure. The intended path remains scanline-at-a-time generation.

Regression coverage added:

- verifies packed high/low nibbles against the existing unpacked scanline output
- verifies the internal packed scanline buffer accessor
- verifies invalid scanline packing clears to zero
- verifies packed byte counts are mirrored through cost estimate and stats

Validation performed:

```sh
make clean
make test
make uzebox-port-check
make -B uzebox-port-check UZEBOX_USE_MODE24_RLE=1
(cd default && make -n)
```

All passed.

# Iteration 53 status

Iteration 53 moves the Mode-3-like renderer another step toward an AVR scanline implementation by converting each clipped sprite row into a masked packed-byte span before compositing.

Changes made:

- Added `JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES`, currently 5 bytes for an 8-pixel sprite row that may start on an odd 4bpp pixel boundary.
- Added `JoustVideoMode3LikeScanlineSpriteSpan` with:
  - destination packed byte offset
  - byte count
  - packed 4bpp data bytes
  - packed 4bpp mask bytes
- Added `JoustVideoMode3Like_BuildScanlineSpriteSpan()`.
- Added `JoustVideoMode3Like_ApplyScanlineSpriteSpan()`.
- Updated the direct packed scanline renderer so sprite rows are composited by masked packed-byte patching instead of one pixel at a time.
- Preserved the existing background direct-copy path, sprite row builder, sorting, transparency, horizontal flip, and right-edge clipping behavior.
- Added regression coverage for span generation and span application across generated scanline rows.

Why this matters:

- The packed renderer now models the byte-oriented work a real Uzebox scanline loop needs to do.
- Sprite transparency is represented as a nibble mask, so later AVR assembly can patch packed bytes with simple mask/data operations.
- Odd X positions and clipped rows are represented without needing to unpack the whole scanline.

Validation performed:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
(cd default && make -n)
```

All passed.

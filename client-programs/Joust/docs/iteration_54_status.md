# Iteration 54 status

Iteration 54 moves the Mode-3-like packed renderer one step closer to the real AVR scanline routine by turning per-row sprite span construction into an explicit per-scanline command list.

## Implemented

- Added `JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE`, currently tied to `JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE`.
- Added an internal `JoustVideoMode3LikeScanlineSpriteSpan` command buffer and span count.
- Added:
  - `JoustVideoMode3Like_BuildScanlineSpriteSpans()`
  - `JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer()`
  - `JoustVideoMode3Like_GetScanlineSpriteSpanBuffer()`
  - `JoustVideoMode3Like_GetScanlineSpriteSpanCount()`
- Updated `JoustVideoMode3Like_RenderScanlinePackedDirect()` so it now:
  - copies the 80 packed background bytes for the scanline
  - builds the compact span command list for that scanline
  - applies only masked span commands with visible sprite pixels
- Skips all-transparent sprite-row spans so the eventual AVR scanline loop does not waste command slots on no-op rows.
- Preserves the existing row builder, single-row span builder, span applier, unpacked renderer, and packer as reference/debug paths.

## Validation

- Added regression coverage for the new per-scanline span command list.
- Tests verify command counts, screen byte positions, byte counts, masks, data bytes, internal-buffer accessors, invalid-scanline behavior, and non-empty command generation.
- Existing packed scanline regression still compares the direct packed renderer against the unpacked render-plus-pack reference.

## Result

The renderer now has a clean three-stage model suitable for AVR work:

1. Copy packed background bytes.
2. Build visible sprite-row span commands.
3. Apply byte-level `data/mask` sprite patches.

This is still desktop C, but the inner renderer contract is now close to what the final custom scanline assembly/C hybrid should consume.

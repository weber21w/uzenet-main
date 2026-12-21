# Iteration 58 Status

Focus: add a compact variable-length sprite-span byte stream for the 160x192 Mode-3-like renderer.

## Implemented

- Added compact sprite-span encoding:
  - `screen_byte`
  - `byte_count`
  - packed sprite `data` bytes
  - packed sprite `mask` bytes
- Added compact stream constants:
  - `JOUST_VM3LIKE_COMPACT_SPRITE_SPAN_HEADER_BYTES`
  - `JOUST_VM3LIKE_MAX_COMPACT_SPRITE_SPAN_BYTES`
  - `JOUST_VM3LIKE_SCANLINE_COMPACT_SPAN_RANGE_BYTES`
  - `JOUST_VM3LIKE_FRAME_COMPACT_SPAN_STREAM_CAPACITY`
- Added `JoustVideoMode3LikeScanlineCompactSpanRange`.
- Added compact span encode/decode helpers:
  - `JoustVideoMode3Like_WriteCompactSpriteSpan()`
  - `JoustVideoMode3Like_ReadCompactSpriteSpan()`
- Added desktop frame compact byte-stream support:
  - `JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBuffer()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanByteStreamBytesUsed()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanByteStreamOverflowCount()`
  - `JoustVideoMode3Like_GetScanlineSpriteSpanByteRange()`
- Added `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()`.
- Updated `JoustVideoMode3Like_RenderScanlinePacked()` to consume the compact frame byte stream when frame-span streaming is enabled.
- Preserved the fixed span-struct stream and direct per-scanline builder as reference/fallback paths.
- Kept AVR builds guarded from reserving the desktop frame stream by default through `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM`.

## Accounting added

- Per-scanline compact span byte count.
- Whole-frame compact span byte count.
- Compact range-table byte count.
- Total compact frame stream byte count.
- Compact byte-stream bytes used.
- Compact byte-stream overflow count.
- Busiest compact-span scanline.
- Desktop Mode-3-like sanity failure on compact byte-stream overflow.

## Regression coverage added

- Compact span encode/decode round-trip tests.
- Per-scanline compact byte-range validation.
- Full compact byte-stream byte comparison against independently encoded spans.
- Compact stream decoding checks against the fixed span-struct stream.
- Packed scanline rendering from compact frame spans compared against the unpacked scanline reference.
- Cost/stats checks for compact byte-stream fields.

## Why this matters

The renderer is now closer to the real Uzebox contract. A future AVR scanline loop can consume compact byte commands from a staged buffer or SPI RAM source instead of walking large C structs or rebuilding sprite rows during the hot path.

The compact format is variable length: `2 + 2 * byte_count` bytes. Current spans have a maximum of 12 bytes, but short clipped spans use less.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream.o
cd default && make -n
```

# Iteration 62 Status

Focus: split the compact sprite-span byte-stream metadata into a slim renderer range table and a larger diagnostic range table.

## Implemented

- Added `JOUST_VM3LIKE_SCANLINE_COMPACT_BYTE_RANGE_BYTES`, currently 4 bytes per scanline.
- Added `JoustVideoMode3LikeScanlineCompactByteRange`:

```c
u16 start;
u16 byte_count;
```

- Added `JoustVideoMode3Like_GetScanlineSpriteCompactByteRange()`.
- Added an internal `s_scanline_sprite_compact_byte_ranges[]` table when frame span streaming is enabled.
- Updated `JoustVideoMode3Like_RebuildFrameSpriteSpanByteStream()` to fill both:
  - the existing diagnostic `JoustVideoMode3LikeScanlineCompactSpanRange`, with start, byte count, span count, and overflow count
  - the new hot-path `JoustVideoMode3LikeScanlineCompactByteRange`, with only start and byte count
- Updated `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()` to use the slim byte-range table.
- Added compact render stream accounting:
  - `scanline_compact_byte_range_bytes`
  - `frame_compact_render_stream_bytes`
- Mirrored the new accounting into `JoustVideoMode3LikeStats`.

## Why this matters

The compact byte stream renderer no longer needs span count or overflow metadata to draw a scanline. The hot renderer only needs two values: where this scanline's compact commands start and how many bytes to consume.

That trims the future AVR-facing per-scanline range table from 6 bytes to 4 bytes. Across 192 scanlines, the hot-path table drops from 1152 bytes to 768 bytes. The larger diagnostic range table remains useful on desktop for validating span counts and overflow behavior, but the renderer path now uses the smaller contract.

## Regression coverage added

- Verifies invalid slim compact byte-range access returns `NULL`.
- Verifies every slim range start matches the compact byte-stream offset generated for that scanline.
- Verifies every slim range byte count matches the diagnostic compact range byte count.
- Verifies cost/stats accounting for the slim table and compact render stream total.
- Existing packed scanline tests still compare compact-frame rendering against the unpacked scanline reference.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream_iter62.o
cd default && make -n
```

# Iteration 61 Status

Focus: make compact sprite-span scanline rendering consume a raw byte range without requiring a parallel span count.

## Implemented

- Added `JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes()`.
- Added a shared compact byte-stream renderer helper used by both compact-stream public entry points.
- Updated `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()` so the desktop frame-stream path now renders from only the scanline byte range after range lookup/clamping.
- Kept `JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans()` as a span-count-limited debug/reference path.
- Preserved malformed compact-command behavior: rendering stops if a command is short or invalid.
- Preserved invalid-scanline clearing and background-only rendering when the byte range is empty.

## Why this matters

The eventual AVR scanline loop should not need both a byte range and a span count. A byte-count-only stream is a cleaner contract for staging compact commands from a per-line buffer, SPI RAM, or another producer: copy 80 packed background bytes, then consume compact span commands until the line's byte range is exhausted.

This also reduces coupling between the frame-stream range table and the hot renderer. The range table still records span count for diagnostics, but the packed renderer no longer needs it for the normal compact frame-stream path.

## Regression coverage added

- Builds a compact byte stream from generated span commands.
- Renders through `JoustVideoMode3Like_RenderScanlinePackedFromCompactBytes()` and verifies byte-for-byte parity with the unpacked reference scanline.
- Verifies invalid-scanline clearing for the byte-count-only compact stream API.
- Existing tests still compare direct, fixed-span, frame-span, compact-span, and compact-frame-span renderers against the unpacked reference path.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream_iter61.o
cd default && make -n
```

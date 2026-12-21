# Iteration 60 Status

Focus: make the compact sprite-span renderer accept a caller-supplied compact byte stream, not only the internally rebuilt frame stream.

## Implemented

- Added `JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans()`.
- The new helper renders one packed 4bpp scanline from:
  - the existing direct packed background row copy
  - an external compact sprite-span byte stream
  - a caller-supplied byte count and span count
- Updated `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()` so it only locates the scanline byte range in the internal frame stream, clamps it against the actual stream length, and delegates to the new caller-supplied compact-stream renderer.
- Preserved the fixed span-struct renderer, internal compact frame-stream renderer, and direct per-scanline builder/reference path.
- Preserved invalid scanline clearing and malformed/short compact-command stop behavior.

## Why this matters

The packed renderer now has a clean boundary for data supplied outside the internal desktop frame-stream arrays. That is closer to the eventual Uzebox path where a scanline can load a compact span byte range from staged RAM/SPI RAM, then apply those bytes without depending on desktop-only global frame buffers.

This also makes the desktop renderer model more modular: command generation, command storage, and command consumption are now separately testable.

## Regression coverage added

- Builds a per-scanline compact byte stream from generated span structs.
- Renders through `JoustVideoMode3Like_RenderScanlinePackedFromCompactSpans()` and verifies byte-for-byte parity with the unpacked reference scanline.
- Verifies invalid scanline clearing for the new caller-supplied compact stream API.
- Existing tests continue to compare direct, fixed-span, frame-span, and compact-frame-span renderers against the unpacked reference path.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream_iter60.o
cd default && make -n
```

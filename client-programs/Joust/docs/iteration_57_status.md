# Iteration 57 Status

Focus: build a frame-level sprite-span command stream for the 160x192 Mode-3-like renderer.

Changes:
- Added `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM`.
  - Desktop builds enable the stream by default.
  - AVR builds disable it by default so the model does not reserve a large SRAM buffer on Uzebox.
- Added `JOUST_VM3LIKE_MAX_FRAME_SPRITE_SPANS` and `JOUST_VM3LIKE_SCANLINE_SPAN_RANGE_BYTES`.
- Added `JoustVideoMode3LikeScanlineSpanRange` with per-scanline `start`, `count`, and `overflow_count` fields.
- Added a desktop frame-span command buffer and per-scanline range table.
- Added:
  - `JoustVideoMode3Like_RebuildFrameSpriteSpanCommands()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanBuffer()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanCount()`
  - `JoustVideoMode3Like_GetFrameSpriteSpanOverflowCount()`
  - `JoustVideoMode3Like_GetScanlineSpriteSpanRange()`
  - `JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans()`
- Updated `JoustVideoMode3Like_RenderScanlinePacked()` so desktop builds render from the prebuilt frame-span stream.
- Kept `JoustVideoMode3Like_RenderScanlinePackedDirect()` as the per-scanline builder fallback/reference path.
- Added frame-span stream accounting to `JoustVideoMode3LikeCostEstimate` and `JoustVideoMode3LikeStats`:
  - frame span count
  - frame span overflow count
  - frame span command bytes
  - scanline range-table bytes
  - total frame span stream bytes
- Updated the desktop Mode-3-like port sanity check to fail on frame-span stream overflow.

Why this matters:
- This is the next split toward an AVR renderer contract: prepare all sprite span commands for the frame, then let the hot scanline routine fetch only the range for the current scanline.
- The desktop path now models the command stream shape we will likely want in SPI RAM or another non-SRAM staging area.
- AVR builds deliberately fall back to the direct per-scanline path unless `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM` is explicitly enabled.

Validation:
- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- `cc ... -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c`
- `default/Makefile` AVR dry-run with `make -n`

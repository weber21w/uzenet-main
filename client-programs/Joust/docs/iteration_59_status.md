# Iteration 59 Status

Focus: make the compact sprite-span byte-stream renderer consume encoded commands directly instead of decoding each command into a temporary C span struct.

## Implemented

- Added `JoustVideoMode3Like_ApplyCompactSpriteSpan()`.
- The helper consumes the compact command format directly:
  - `screen_byte`
  - `byte_count`
  - packed sprite `data` bytes
  - packed sprite `mask` bytes
- Updated `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()` so the hot compact-stream renderer path applies encoded commands directly from `s_frame_sprite_span_byte_stream`.
- Kept `JoustVideoMode3Like_ReadCompactSpriteSpan()` as a reference/debug decode API.
- Preserved the existing fixed span-struct render path and direct per-scanline builder path.
- Preserved invalid scanline clearing and malformed/short compact command rejection.

## Why this matters

The Mode-3-like renderer is now closer to the AVR scanline loop we want. The packed scanline path can patch bytes from compact stream commands without stack-allocating and filling a temporary `JoustVideoMode3LikeScanlineSpriteSpan` for every sprite row.

That keeps the desktop model deterministic while reducing the gap between the model and a future hand-written or tightly optimized Uzebox renderer.

## Regression coverage added

- Compact command direct-apply tests for individual generated sprite-row spans.
- Short compact command rejection test for the direct apply helper.
- Frame compact-stream tests comparing direct compact-byte application against fixed span-struct application.
- Existing packed scanline tests continue to compare compact frame-span rendering against the unpacked reference renderer.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream_iter59.o
cd default && make -n
```

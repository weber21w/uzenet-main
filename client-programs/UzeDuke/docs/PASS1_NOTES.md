# Pass 1 engineering notes

The supplied renderer's packed static level data is approximately 34 KiB before
AVR-specific repacking, so the final target remains SPI RAM for geometry. Pass 1
uses no SPI RAM because the purpose is to isolate video/input first.

The original fixed-point renderer is 256x160. The generated fixture maps X by
`x >> 1` and Y by rounded `y * 2 / 5`, producing native 128x64 coordinates.
No 256x160 framebuffer exists on the AVR.

The reference pass intentionally keeps the general Mode 23 `ArduboyDrawLine`
routine. Once runtime geometry is active, line rasterisation and projection are
the first hot paths to profile for AVR-assembly specialization.

Pointer-flip Mode 23 consumes exactly 2048 bytes for its two framebuffers. The
runtime engine therefore needs to keep its active span state and traversal
workspace compact; the BBC vertex/projection frame caches should not be copied
as-is.


## Inline mixer compatibility fix

The initial Pass 1 Makefile inherited the kernel default VSYNC mixer selection.
On newer kernels this can leave `uzeboxCore.o` expecting `mix_buf`, `mix_pos`, and
`mix_bank` while the selected Mode 23/audio objects do not provide that ABI.
The project now explicitly selects the stock inline mixer:

```make
-DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0 -DUART=0
```

`SOUND_MIXER=1` is `MIXER_TYPE_INLINE`. Channel 5 is disabled for the cheaper
4-channel inline path; it can be re-enabled later if a PCM channel is needed.

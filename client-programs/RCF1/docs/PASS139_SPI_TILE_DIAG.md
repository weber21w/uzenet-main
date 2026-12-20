# Pass 139 - sequential SPI tile-ID raster

Hardware results through pass138 established a stable conventional custom-mode
frame shell, stock VSYNC mixer, and 240-pixel six-clock raster.  This pass keeps
all three unchanged and reconnects only SPI-RAM map reads.

The default raster reads 30 tile IDs sequentially from the 64x64 test map for
each group of eight scanlines.  Each tile ID is transformed into a diagnostic
BBGGGRRR color and held for eight pixels.  There are no flash-tile fetches,
RAM-tile overrides, fine-X/fine-Y scrolling, or ADPCM4 SPI transactions in this
pass.

Timing:

- pass138 pre-render wait: 146 clocks after CLR r1
- pass139 SPI pre-arm: 107 clocks
- pass139 remaining pad: 39 clocks
- renderer entry to first pixel: unchanged 17 clocks
- active raster: 240 * 6 = 1440 clocks
- SPI renderer blanking epilogue: 8 clocks, two more than pass138
- post-render wait: 34 clocks, two fewer than pass138

So the first-pixel phase and HSync-to-HSync cadence are unchanged from the
hardware-stable pass138 control.

`make control240` restores the pass138 solid-white 240-pixel control.
`make spi-tiles` explicitly selects the pass139 default.

The ready gate grew by one cycle to use an RJMP trampoline; entry WAIT is therefore 1344 instead of 1345 so the first-HSync phase is unchanged.

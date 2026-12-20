# Pass 220 — fused ADPCM + SPI-VRAM, 224x192

Pass 220 returns to the MegaBomber scanline-audio architecture, but does not
reintroduce the failed private/full-frame raster takeover from the earlier
audio experiments.

The conventional Mode-18 frame shell remains in charge. On each of the 192
visible lines it starts HSync normally, then calls the private visible-line
`update_sound_rcproam` ABI. That fixed 224-cycle mixer performs the 15,180 Hz
4-bit music / 2-bit SFX work first, releases audio SPI, starts the SPI-RAM VRAM
READ, and uses the three mandatory address-transfer waits to advance the
precomputed video-row state. It returns with logical tile 1 already in flight.
The six-clock tile renderer then consumes the stream.

The first bring-up deliberately renders 224 pixels (28 tiles) instead of 240.
The missing 16 pixels buy 96 CPU clocks per scanline. One clock pays for the absolute renderer CALL required by the current code size;
the remaining 95 clocks are used as a fixed left-side porch between the fused mixer/VRAM setup and the first
visible pixel. They are not made available to foreground sprite processing.
This keeps audio/video sharing deterministic by cycle position. The old linked
Pass-123 fused-raster audit proved the 240-pixel line at exactly 1820 clocks;
replacing 96 pixel clocks with a 95-clock porch plus the one extra CALL clock
preserves that same steady-state line period exactly.

Runtime foreground sprite preparation no longer reads the immutable test-track
map from SPI RAM. Map IDs are taken from the existing flash copy, while the
visible raster still streams them from SPI RAM. This removes the scroll-time
SPI ownership race entirely for this diagnostic game.

The former 524-byte PCM ring is gone. A 400-byte cache holds the two already
composited left-edge pixels for each of the 25 source rows x 8 pixel rows. The
fused mixer consumes these pixels during its VRAM address windows.

Audio is restored to the original quality/profile: 15,180 Hz music using the
MegaBomber-derived 4-bit adaptive codec, with 2-bit skid SFX. The generated
`audio/title.ad4` is 944,128 bytes, sector-aligned, and is appended after the
normal fixed 121-sector UZE record. Audio begins at SPI-RAM bank 2.

Startup bulk loading uses zero active video lines while `rcproam_vm_ready==0`.
The kernel sync interrupt continues to run, but the video mode does not repeat a
short diagnostic raster. There is no `WaitVsync()` throttle in the loader.

Default build:

    cd RCProAm/default
    make clean && make

The Makefile still prints the standard AVR-LibC memory summary:

    avr-size -C --mcu=atmega644 RcProAm.elf

`make video-only` retains the stock-VSYNC, no-audio fallback.

Hardware checkpoints for this pass:

1. Bulk loading should be black/off rather than repeated blue bands and should
   be materially faster than the PCM build.
2. HSync should remain locked through loading and gameplay.
3. Full-quality music should play at normal speed and loop.
4. Four one-color 8bpp cars should remain stable.
5. Continuous fine scrolling in all directions is the critical stress test.
6. A/B exercise short/long skid effects while scrolling.

The final AVR link/size and actual HSync phase must be verified in the user's
Uzebox checkout; this environment does not provide avr-gcc.

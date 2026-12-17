# videoModeApple2 / Oregon Trail HGR mode

This directory now contains the first **actual custom Uzebox video-mode source**, not only a timing sketch.

## Files used by the hardware test

- `videoMode.def.h` — `VIDEO_MODE=0` custom-mode definitions.
- `videoModeCore.s` — 280x192 frame driver and SPI-RAM scanline renderer.
- `videoMode.c` / `videoMode.h` — kernel callbacks and framebuffer-base API.
- `a2hgr_codelets.inc` — generated fixed-time renderer codelets: 512 x 44 bytes = 22,528 bytes of flash.

`tools/gen_a2hgr_codelets.py` regenerates the codelets. Every codelet expands one original HGR byte into seven Uzebox BBGGGRRR pixels while the next source byte is shifted from SPI RAM.

## Renderer contract

- 280 x 192 visible pixels.
- 4 AVR clocks per visible pixel.
- 40 HGR source bytes per scanline.
- 7,680-byte live screen plus two safe read-ahead bytes.
- One SPI-RAM sequential READ transaction per scanline.
- SD/filesystem code is never called during active display.
- Framebuffer must remain inside one 64 KiB SPI-RAM bank for this first implementation.

The codelet renderer deliberately matches the existing **fast HGR** host renderer: it handles white adjacency inside each 7-pixel HGR byte but does not yet turn a bit-6/bit-0 pair spanning adjacent source bytes into white. Real L0-L17 scene comparisons put that difference at roughly 0.55-2.76% of pixels.

## Hardware status

The source-level timing verifier confirms:

- 22 words per codelet;
- pixel OUT instructions at cycles 0,4,8,12,16,20,24;
- 28 cycles per seven-pixel cell;
- 1,120 active cycles for 280 pixels;
- 1,510-cycle renderer and exactly 1,820 clocks HSYNC-to-HSYNC;
- at least 17 cycles for the tightest SPI transfer in the pipeline.

Run:

```sh
python3 tools/verify_a2hgr_timing.py
```

This is **not yet a substitute for AVR disassembly or hardware testing**. The next validation is `make clean && make` in `default/`, inspect the `.lss`, then run on CUzeBox/hardware. The first build embeds the real decoded `L0.hgr` in flash solely to remove SD filesystem/resource-loading variables from the video timing test; it still initializes SD before SPI RAM as required by the Uzebox SPI-RAM driver.

## Reference/prototype files

- `a2hgr_lut_fast.inc` — older 4 KiB LUT representation, retained for comparison/host work. The current scanline core does not use it.
- `framebuffer_api_proto.c/.h` — earlier generic high-level framebuffer helper scaffold. It is not linked into the first hardware test and can be adapted later for drawing/overlay operations.

## Codelet object separation

`a2hgr_codelets.S` wraps the generated `a2hgr_codelets.inc` in its own object file. Do not include the 22.5 KiB generated block directly from `videoModeCore.s`: `uzeboxVideoEngineCore.s` defines `hsync_pulse` after the selected mode source, and a textual insertion this large can exceed AVR `RCALL` range.


## Pass 9 boundary-HSYNC calibration

The 192 ordinary rendered scanlines remain fixed at 1820 CPU clocks. Two
small compile-time knobs affect only the frame-boundary manual sync pulses:

- `ENTRY_TRIM` advances the initial alignment/wasted-line HSYNC. Its time is
  paid back immediately after that pulse, so the first visible scanline does
  not move.
- `FINAL_DELAY` delays only the terminal manual HSYNC after line 192.

Pass-9 defaults are 8 clocks each, based on the pass-8 CUzeBox capture. They
can be tuned without editing source, for example:

```sh
make clean && make ENTRY_TRIM=6 FINAL_DELAY=10
```

Use small changes (normally 2 clocks at a time). Neither knob changes the
4-cycle/pixel renderer, SPI pipeline, scene position, or ordinary scanline
cadence.

## Pass 10 mixed text renderer

The mode now supports the UI split needed by the travel/status screens. This is
not Apple II hardware text emulation; it is an Oregon-Trail-specific optimization.
The original BASIC uses a 7-pixel horizontal text/grid unit, so the text renderer
is 40 columns x 7 pixels = the same 280-pixel width as HGR, with 8 scanlines per
glyph.

The lower text region is sourced from a 960-byte SRAM tilemap rather than SPI
RAM. One style bit in each tile selects between two foreground/background pairs
for that text row. This is enough for the game's green fields, normal panels,
and inverse prompt/banner text without adding per-pixel color storage.

Build the mixed bring-up test:

```sh
make clean && make
```

Defaults are:

```text
SCENE=STATUS
MIXED=1
TEXT_SPLIT=60
ENTRY_TRIM=8
FINAL_DELAY=8
```

Full-HGR remains available, for example:

```sh
make clean && make MIXED=0 SCENE=L0
```

The mixed split can be moved without changing assembly:

```sh
make clean && make TEXT_SPLIT=56
make clean && make TEXT_SPLIT=64
```

The generated `a2text_codelets.o` is kept separate for the same RCALL-range
reason as the HGR codelets. The committed 2 KiB bring-up font can later be
replaced with a closer Apple/MECC glyph design without changing renderer timing.

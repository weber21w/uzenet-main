# Pass 21 - exact-row edge cache / first-pixel phase repair

Pass 20 proved that the Pass-19 runtime decompressor was the wrong trade: the
fast Pass-18 exact background plus Pass-20 material sprites is substantially
faster.  Hardware then exposed three independent defects in the exact-row
left-edge path that the source-only tests had not caught.

## 1. 16-bit edge-cache indexing

`m18_exact_edge_ptrs` is 168 scanlines * 4 bytes/scanline = 672 bytes.  The
Pass-18 raster calculated `visible_line * 4` in an 8-bit register, so the cache
index wrapped at scanlines 64 and 128.  Pass 21 uses AVR `MUL` by four and adds
the full r1:r0 result to the cache base.

## 2. No X/destination overlap

Pass 18 also used `LD r26,X+` / `LD r27,X+` while X itself is r27:r26.  AVR
post-increment loads whose destination overlaps the pointer register are
undefined.  Pass 21 loads tile0 through r6:r7, loads tile1 through r14:r15, and
only then copies r6:r7 into r26:r27.  The complete high-address-transfer window
remains exactly 17 clocks.

## 3. Restore Pass-16 first-pixel phase

Pass 18 added two eight-clock active-raster RAM-edge selectors where the stable
8-bit renderer had only a two-clock SPI launch.  Reducing the *post*-render wait
by 14 clocks kept HSync-to-HSync length constant, but it still moved every first
visible pixel 14 clocks later.

Pass 21 moves those RAM selections into foreground preparation.  The exact edge
cache starts as the background row cache before VSync; while hot runs are built,
any tile0/tile1 RAM override patches the corresponding cache entries to the
correct RAM-tile row start.  Active video therefore needs only two NOPs at that
point, matching the two clocks occupied by Pass 16's tile1 launch.  The original
23-clock post-render wait is restored as well.

The six-clock full-tile exact-row loops, 168-line raster, full-detail bg.png,
shared-material rabbits, sparse compositor, and overrun guard are unchanged.

`make validate` includes a new Pass-21 check for the 16-bit cache index, the
forbidden X/destination overlap, the foreground RAM-edge patch, and restored
Pass-16 phase.

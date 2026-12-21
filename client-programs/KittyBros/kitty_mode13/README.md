# KittyBros Mode 13 renderer

Non-scrolling Mode 13 displays 30x26 tiles (240x208). The simulation remains
256 pixels wide: drawing subtracts eight from world X and clips both edges.
Only rows 0 through 25 are rendered; row 25 is the floor. Collision coordinates,
timers and wrap behavior are unchanged by the viewport migration.

Assets use 15 opaque colors. Sprite pixels are packed nibbles with index 15
transparent; background and RAM tiles use Mode 13's extended-palette pair
encoding. The asset generator deduplicates the logical background/font/logo
tiles into 87 of the 128 available ROM tile entries.

`core.s` and `paletteTable.h` originate from the shared Uzebox Mode 13 kernel
and preserve their license notices. Local changes integrate manual sprite
preparation/repair, correct ROM tile helper offsets, align conversion tables,
and avoid unused sprite storage. The scanout prolog retains the original ROM
reference recorded at allocation, even if a frame is repeated. The foreground
resets the allocation count after repair, before drawing the next frame.
Static scenery is redrawn only on screen/phase changes. HUD scores, lives and
labels are cached, avoiding unchanged decimal conversions and text work each
frame. Decimal formatting uses flash place values and bounded subtraction instead
of one 32-bit division per digit. Bell cells still repair each frame because
moving hazards can cross them.

Ice changes repair only the changed segment. Bump cleanup visits the segments
on its row instead of testing every screen column against every platform.
Screen transitions copy a prebuilt 780-byte arena map from flash to VRAM, then
apply current ice. The host renderer checks that every map cell agrees with
the scenery rules. These optimizations add no static SRAM.

`span_avr.h` adapts Joust's `tools/native_mode13_span_avr.h`; `video.c` adapts
the packed-pair span approach from `tools/native_mode13_blit.c`. Whole opaque
pairs avoid per-pixel work, and partial pairs preserve background nibbles.
The local compositor adds signed viewport clipping, both flip axes and bounded
allocation. Whole-frame preparation deadlines are measured by
`tools/frame_timing_test.py`; the optimized span has no separate cycle benchmark.

There are 56 RAM tiles (1792 bytes), 256 palette bytes, 780 VRAM bytes and a
168-byte restore list. Link checks require RAM tiles at SRAM 0x0100, the ROM
tile bank at flash 0x0100 and page-aligned conversion lookup tables. Removing
section tail padding leaves room for HUD caches and 516 bytes for stack/runtime.
This free space is a linker budget, not an observed peak stack measurement.

`test.ps1` checks the production compositor's portable counterpart against a
pixel oracle (36,864 offset/flip/transparency/edge cases), allocation exhaustion,
repair, and persistent-background rendering. The AVR build compiles the actual
inline assembly. CUzeBox captures cover two local cats, jumping, movement, pause
and consecutive movement frames. Temporary phase/pulse samples confirmed sprite
preparation completed during blanking in that sequence after HUD caching and
row-loop specialization; this is not an exhaustive worst-case timing test.
Optional real-AVR smoke capture:

```
python tools/emulator_smoke.py C:/path/to/cuzebox.exe
```

This requires a CUzeBox build with the headless command API and its adjacent
`tools/cuzebox_api.py`. Captures and diagnostics stay in `build/mode13-emulator/`.

For the full AVR frame-budget test, run:

```
python tools/frame_timing_test.py C:/path/to/cuzebox.exe
```

The test loads the unchanged release UZE/ELF and reads its listing to locate the
main-loop and scanout breakpoints. It measures controller/gameplay work,
rendering and sound updates from return of `WaitVsync` through completion of
the foreground step. A scanout breakpoint detects any frame still incomplete
at the next video interrupt. Pauses and SRAM fixture writes consume no guest
cycles; no timing probes, register writes or timer changes are added to the ROM.

Cases include natural two-player input, six disjoint actors over all 64 pixel
alignments and four flip states, changing scores, simultaneous ice/bump/two
hazard overlays, bonus rounds and full arena rebuilds. Fixture layouts use the
current AVR `Cat`/`Enemy` structs; update the script if those structs change.
Results include per-frame cycles, spare time, coverage and the ROM SHA-256 in
`build/frame-timing/results.json`. A missed deadline fails the test; use
`--allow-misses` when measuring an older baseline. This measures local play with
the UART-enabled build; it does not verify physical hardware or live Uzenet.

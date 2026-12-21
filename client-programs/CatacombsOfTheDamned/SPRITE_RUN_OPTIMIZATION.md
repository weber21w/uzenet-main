# Cached sprite row spans and finished outline masks

This is the next optimization after `WALL_LINE_STRESS.md`. Both default ROMs
are rebuilt with the same artwork, SRAM front buffers, music and game rules.

## Implementation

`SpriteOutline.inc` computes clipped vertical row spans once per sprite, then
expands opaque source rows with byte masks rather than resampling each output
pixel for every source column. A 17-byte temporary array records span endpoints.
The seventeenth span preserves an existing edge case: some large sizes sample
row zero of the next scale-LUT entry at the bottom. The original renderer's
pixels, including that wrap, are retained.

Each cached column is converted into its final fill and centre-clear masks
once. Repeated output columns only combine those masks with the neighbouring
fill masks. This removes repeated shifts and carry calculations from the inner
output loop without expanding the existing three 16-byte column buffers.

## Validation

- `python3 Tools/test_sprite_outline_c.py`: 30,000 randomized actual-C
  comparisons with the original renderer pass, including sparse sprites,
  inversion, clipping, occlusion and framebuffer guards.
- **All 1,188 AVR framebuffer hashes match** the immediately preceding ROM,
  across the original suite and both later-floor stress suites. Fixtures,
  map hashes and active-enemy counts also match.
- Both default builds succeed. Static SRAM is unchanged; the new span array
  uses 17 temporary stack bytes. Observed whole-program minimum stack gaps
  remain 123–154 bytes in the benchmark captures.
- The two-emulator regression passes: 181 synchronized states, recovery from
  an injected lost reply, zero reported UART overruns, and 125 bytes of stack
  headroom on each emulator. This uses the modeled peer transport, not the
  deployed Internet server. Physical hardware has not been tested here.

## Repeated measurements

The original 636-frame suite remains near 30 FPS throughout, with no frames
over 34 ms. The broader tests preserve the previous fixture definitions:
generated floors 5 and 10, 19 enemies, four projectiles, four particle systems,
and the normal eight-drawable queue. The remote-player fixture adds its render
path only; it is not a full crowded multiplayer simulation.

| Scenario | Before average FPS | After average FPS | Before worst ms | After worst ms |
|---|---:|---:|---:|---:|
| Floor 5 crowded | 25.97 | 28.26 | 62.39 | 50.48 |
| Floor 5 crowded + remote sprite | 24.64 | 27.45 | 64.97 | 59.45 |
| Floor 10 crowded | 25.93 | 28.26 | 60.28 | 49.20 |
| Floor 10 crowded + remote sprite | 25.07 | 27.83 | 61.62 | 49.67 |
| Floor 10 ordinary camera sweep | 30.03 | 30.03 | 35.78 | 33.52 |

Crowded-sweep frames above 34 ms fall from 65 to 54 of 128. The two misses in
the floor-10 ordinary camera sweep are also eliminated at that threshold.
All 1,060 non-crowded sampled updates are below 34 ms. Small excursions above
33.333 ms remain; this is not a universal locked-30 guarantee.

The previously worst exact frame (floor 5, crowded remote-player fixture 0)
improves from 64.972 to 51.774 ms. Its exclusive sprite-column expansion plus
outline code falls from 431,399 to 311,900 cycles: **27.7% less CPU work**, or
15.065 to 10.892 ms, excluding generic copy/clear helpers and interrupts.
Another frame now determines the suite maximum of 59.449 ms. Scanout/audio
interrupt timing means elapsed-frame changes need not scale linearly with the
foreground cycle saving.

## Build size and reproducibility

The optimization adds 264 flash bytes per variant. Standard now has only 44
bytes remaining below the 61,440-byte application limit; further changes must
account for that constraint.

| Variant | Flash | Static SRAM | ROM SHA-256 |
|---|---:|---:|---|
| Standard | 61,396 | 3,698 | `2dc93bfcc436ed26d7ed513abb1dd34533de41ff12004d1558acf2787ad88cdd` |
| EX | 61,242 | 3,728 | `eed103c94ed9e93f1122d453ef1abfd1a5a74d43bd2f5e21a2872c087ab1def3` |

Captures and comparisons are in `default/frame-budget-sprite-runs/`:
`validation.json`, `summary.json`, `focus-worst/`, `seed-*`, `stress-after-*`,
and `two-emulator.log`. Build output is `default/sprite-runs-build.log`.
The previous source and matching ROM/ELF are in `default/sprite-runs-baseline/`.

Reproduce the comparison with:

```sh
python3 Tools/summarize_wall_line_stress.py default/frame-budget-sprite-runs default/frame-budget-lines
```

Capture commands and fixture/environment controls are documented in
`WALL_LINE_STRESS.md`. Measurements count emulated AVR cycles, not host runtime.


## AVR assembly follow-up (2026-10-27)

`SpriteOutlineAvr.S` now implements the two hot byte kernels: expanding source
columns into page masks and blending three outline columns into the work
framebuffer. C retains clipping, sampling, cache rotation and a portable reference.
The assembly rotates the 16 source bits so the legacy seventeenth run still
samples bit zero, and uses carry propagation for adjacent-page outline masks.
Both kernels follow the AVR-GCC register ABI, preserve r1 as zero, leave
interrupts enabled and do not access SPI RAM.

The surrounding Draw C code now shares AVR prologues. The combined renderer
change saves 442 flash bytes in both variants. The current shared UART client
has independently grown since the saved baseline by 378 flash bytes and one
static SRAM byte; this explains the smaller net EX reduction. Standard uses
58,822 flash / 3,698 static SRAM bytes; EX uses 61,360 / 3,747. EX has 80 flash
bytes remaining below the application limit. The renderer adds no static SRAM.

Actual AVR kernels pass 4,096 differential cases (12,288 expanded columns),
including clipping runs, the wrapped final source bit, empty page ranges and
column/framebuffer guards. The portable C path also passes the existing 30,000
randomized comparisons. All 1,188 complete AVR framebuffer hashes match the
saved pre-conversion ROM, with identical map/fixture/enemy data.

| Scenario | Before FPS | After FPS | Before worst ms | After worst ms |
|---|---:|---:|---:|---:|
| Floor 5 crowded | 28.26 | 29.12 | 50.53 | 46.98 |
| Floor 5 crowded + remote sprite | 27.45 | 29.12 | 59.50 | 48.08 |
| Floor 10 crowded | 28.26 | 30.03 | 49.26 | 46.25 |
| Floor 10 crowded + remote sprite | 27.83 | 30.03 | 49.70 | 46.61 |

Crowded-sweep frames above 34 ms fall from 54 to 34 of 128. Ordinary scene
pacing stays around 30 FPS. These crowded averages still include individual
frames over budget; this is not a universal locked-30 result. Tests use emulated
AVR cycles, excluding debugger wall time; physical hardware remains untested.
Measured stack gaps in the five scene suites are 106–137 bytes, accounting for
the extra UART static byte. The two-emulator prediction regression also
passes: 180 matching gameplay states, lost-reply recovery, zero UART overruns
and 77 bytes of measured stack headroom on each console. This uses actual
AVR ROMs and ESP endpoint code with modeled peer transport, not the deployed
Internet server.

Artifacts are in `default/frame-budget-assembly/validation.json`, with paired
`before-*` / `after-*` captures. The original ROM/ELF and source are preserved in
`default/assembly-baseline/`. Recheck with `python3 Tools/test_sprite_assembly.py`
and `python3 Tools/summarize_sprite_assembly.py` under WSL. The assembly test
builds its own AVR harness and runs it on CUzeBox.


## Vertical spans and fixed-point multiplication follow-up

`ScreenAvr.S` replaces the inclusive, signed-Y-clipped vertical-span writer.
It derives top/bottom masks from the existing bit-mask LUT, removing 80 bytes
of redundant span tables. `Renderer_MulShift8` now uses AVR MUL/MULS/MULSU
instructions to retain only product bits 8..23, preserving the original signed
32-bit multiplication and arithmetic-shift result exactly. Both routines leave
interrupts enabled; multiplication restores the ABI zero register before return.
Portable C references remain available for testing and non-AVR builds.

`Tools/test_raster_assembly.py` executes the actual AVR code against the C
references: 66,560 vertical spans (every signed pair of Y endpoints, all X values,
patterns, clipping and buffer guards), and 1,114,112 signed products. Products
include every 16-bit input against sixteen representative/boundary multipliers,
plus 65,536 arbitrary pairs. All pass. All 1,188 complete benchmark framebuffer
hashes also match the preceding assembly pass, including fixture/map/enemy data.

The speed gain is modest. Floor-5 crowded + remote-sprite worst time falls
48.082 to 47.906 ms; floor 10 falls 46.612 to 46.453 ms. Scene averages and
34-ms miss counts are effectively unchanged. This improves headroom without
establishing locked 30 FPS for the crowded fixtures.

Both ROMs rebuild. This pass saves another 114 flash bytes per variant with
no static SRAM change: Standard 58,708 flash / 3,698 SRAM; EX 61,246 / 3,747.
EX now has 194 flash bytes free. Tests and cycle measurements use the emulator;
physical hardware has not been tested. Artifacts are in
`default/frame-budget-assembly2/validation.json`; regenerate the comparison with
`python3 Tools/summarize_raster_assembly.py`. The pre-pass binaries and source
are preserved in `default/assembly2-baseline/`.

The rebuilt EX ROM also passes the two-emulator prediction regression: 180
matching gameplay states, recovery from a dropped reply, zero UART overruns,
wall-collision checks and 77 bytes of measured stack headroom per console.
This uses real AVR/endpoint code with modeled peer transport, not an Internet
server test. The interrupted WSL jobs were rerun; completed artifact hashes
match the final rebuilt ROMs.


## Transparent and black-column assembly fast paths

`SpriteOutline_ExpandAvr` now returns the already-cleared buffer immediately
for fully transparent source columns. Sources with no white bits use a shorter
opaque-mask shift loop, leaving their already-zero white masks intact. The
normal coloured path, source-bit wrap and clipping behavior are unchanged.
The actual AVR differential harness now explicitly exercises zero-white sources
in addition to transparent and fully opaque ones: all 4,096 cases / 12,288
expanded columns and column/framebuffer guards pass.

A separate copy-reuse trial was discarded: avoiding copies once three rotating
columns agree saved less than 1% of the C sprite loop while costing 32 bytes
and adding state. The original C column-copy logic is retained.

All 1,188 complete framebuffer hashes still match the preceding pass. Crowded
sprite-column expansion uses 9.1–10.0% fewer exclusive AVR cycles. The overall
frame gains are smaller: floor-5 crowded + remote-sprite maximum 47.906 to
47.643 ms; floor 10 46.453 to 46.232 ms. Crowded averages remain approximately
29.12 and 30.03 FPS respectively; this does not secure a universal 30 FPS.
Across all four crowded sweeps, 34-ms misses fall from 34 to 32 of 128.

Both variants rebuild. The fast paths cost 30 flash bytes, add no static SRAM
and leave measured scene-stack gaps unchanged (106–137 bytes). Standard uses
58,738 flash / 3,698 static SRAM; EX uses 61,276 / 3,747, leaving 164 application
flash bytes free. Physical hardware has not been tested.

Accepted captures and validation are in
`default/frame-budget-assembly3-fastpath-v2/validation.json`. Reproduce with
`python3 Tools/test_sprite_assembly.py` and
`python3 Tools/summarize_sprite_fastpaths.py`; the latter compares against the
previous raster-pass captures. Pre-pass source and binaries are retained in
`default/assembly3-baseline/`.

The gameplay-stall regression was strengthened during this pass. The old
transport-frame trigger could fire during admission because drop-in resets that
frame to 64. Fault injection now requires an actual INPUT transaction after
simulation step 45, holds its reply for 24 fields, and supplies multiple turn
changes. Both the previous ROM and the optimized ROM pass the corrected test:
180 matching gameplay states each, responsive local camera changes during the
hold, unchanged shared state, wall-collision checks, lost-reply recovery and
zero UART overruns. Both retain 77 bytes of measured stack headroom. These are
actual AVR/ESP endpoint tests with modeled peer transport, not Internet or
physical-hardware tests. Earlier drop-in fault-injection results should not be
interpreted as an explicit delay of a gameplay grant.


## Once-per-sprite vertical-run preparation

The AVR path now computes each clipped row's page bounds and top/bottom masks
once per sprite, then reuses them for all source columns. Seventeen original
end positions are expanded backward in-place into seventeen three-byte records;
backward conversion preserves every end that is still needed. Empty records
have an explicit skip flag. The legacy seventeenth source-bit wrap is retained.
`SpriteOutline_PrepareRunsAvr` and the expansion consumer are both assembly;
`Tools/reference/sprite_runs.c` provides the independent C preparation reference.

The sprite's temporary array grows from 17 to 51 bytes (+34 stack bytes), with
no static SRAM or SPI allocation. Rendering-only profiling of the preceding ROM
found 138 bytes free before taking this tradeoff. The new five scene suites
leave at least 104 bytes free; the complete two-console prediction run still leaves 77
bytes free per console, including startup/load paths.

The actual AVR harness checks 4,096 preparations byte-for-byte against C, with
input/output guards, and compares 12,288 expanded columns plus blended guarded
framebuffers against the original end-position calculation. All pass. All 1,188
complete scene framebuffer hashes, fixture/map data and active-enemy counts match.
The two-emulator test passes 180 matching gameplay states, a deliberately held
24-field gameplay reply, local prediction, collision checks, lost-reply recovery
and zero UART overruns. Network tests use modeled peer transport, not the Internet;
physical hardware remains untested.

| Scenario | Before worst ms | After worst ms | After average FPS |
|---|---:|---:|---:|
| Floor 5 crowded | 46.542 | 46.153 | 29.12 |
| Floor 5 crowded + remote sprite | 47.643 | 47.168 | 29.12 |
| Floor 10 crowded | 45.971 | 45.628 | 30.03 |
| Floor 10 crowded + remote sprite | 46.232 | 45.897 | 30.03 |

Including the new preparation cost, crowded column-expansion work falls a further
5.5–6.9% in exclusive AVR cycles. Overall pacing averages stay effectively
unchanged; crowded 34-ms misses fall from 32 to 27 of 128. This does not establish
locked 30 FPS in the stress scenes. Ordinary scenes remain around 30 FPS.

Both variants rebuild. Standard uses 58,830 flash / 3,698 static SRAM bytes;
EX uses 61,368 / 3,747. The change adds 92 flash bytes per variant, leaving 72
application bytes free in EX. Artifacts and validation are in
`default/frame-budget-assembly4-final/validation.json`; recreate the comparison
with `python3 Tools/summarize_sprite_runs_cache.py`. The original source/binaries
are in `default/assembly4-baseline/`. `COTD_RENDER_STACK_ONLY=1` optionally clears
the profiler's stack probe after level loading for rendering diagnostics; normal
capture runs retain whole-run stack telemetry.


## Single-column wall-line shortcut

Wall texture segments with equal projected X endpoints now bypass the
Bresenham Y-stepping loop and pass the inclusive endpoint span to the existing
clipped vertical writer. All original clipping, tilt offsets and endpoint rules
remain in place; nonvertical segments retain their original stepping.

The independent wall-line reference comparison passes 50,000 randomized cases
and all 36,864 endpoint pairs in -64..127 for a visible vertical column, with
varying horizon offsets, colours and guarded framebuffers. All 1,188 complete
benchmark framebuffer hashes, map/fixture data and enemy counts match. The
corrected two-emulator test also passes 180 synchronized gameplay states,
24-field gameplay reply holds, responsive prediction, collision checks,
lost-reply recovery and zero UART overruns; measured stack headroom is 77 bytes
on each console. Peer transport is modeled; physical hardware is untested.

Crowded wall-line CPU work falls 6.0–6.7%. Overall gains remain small: the
floor-5 crowded + remote-sprite maximum is 47.168 to 47.068 ms; floor 10 is
45.897 to 45.782 ms. Average FPS is effectively unchanged. Across the four
crowded sweeps, frames over 34 ms fall from 27 to 26 of 128; this still does
not establish locked 30 FPS.

The change costs eight flash bytes per variant and no additional RAM. Standard
uses 58,838 flash / 3,698 static SRAM; EX uses 61,376 / 3,747, leaving 64
application flash bytes free. Scene stack gaps are unchanged. Source/binaries
before the change are in `default/assembly5-baseline/`; accepted captures and
results are in `default/frame-budget-assembly5/validation.json`. Reproduce with
`python3 Tools/test_wall_line_c.py` and
`python3 Tools/summarize_vertical_wall_fastpath.py`.


## Clip and address small sprites by row

`Screen_DrawSprite` now clips the source-column range once per sprite and
computes vertical clipping, shifts, and the initial destination once per page.
The inner loop advances source and destination pointers rather than rebuilding
indexes for every byte. The mask/colour blending and split-page rules remain
unchanged. This C loop restructuring reduces generated AVR code by 20 bytes.

An independent copy of the preceding renderer passes 50,000 native differential
cases covering dimensions, clipping, frame selection, and framebuffer guards.
An additional 4,096 differential cases execute both versions on the AVR emulator
with flash-resident bitmaps and guarded buffers. All 1,188 full benchmark
framebuffer hashes, map/fixture data, and enemy counts match. Scene stack
headroom remains 104–105 bytes.

In the crowded scenes, exclusive small-sprite cycles drop about 31% (for example,
240,198 to 166,300 cycles across 32 floor-5 remote-sprite frames). The worst
floor-5 crowded + remote-sprite frame falls from 47.068 to 46.885 ms; floor 10
falls from 45.782 to 45.588 ms. Across four crowded sweeps, frames over 34 ms
fall from 26 to 23 of 128. Average FPS remains effectively unchanged; these
stress scenes still do not establish locked 30 FPS.

Standard uses 58,818 flash / 3,698 static SRAM bytes; EX uses 61,356 / 3,747,
leaving 84 application flash bytes free. No static SRAM is added. Both ROMs
rebuild; the final EX binary matches the benchmarked snapshot. Source/binaries
before this change are in `default/assembly6-baseline/`; accepted results are
in `default/frame-budget-assembly6/validation.json`. Reproduce with
`Tools/test_screen_sprite_c.py`, `Tools/test_screen_sprite_avr.py`, and
`Tools/summarize_screen_sprite_rows.py`. Physical hardware is untested.

The two-emulator prediction regression passes 180 matching gameplay states,
24-field gameplay reply holds, responsive local drawing on both consoles,
wall collision checks, lost-reply recovery, and zero UART overruns. Whole-run
stack headroom remains 77 bytes on both consoles. This uses real AVR ROMs and
ESP endpoint code with modeled peer transport, rather than the Internet server.


## Outline blend register allocation

`SpriteOutline_BlendAvr` now copies its first-page and count arguments into
call-clobbered registers and uses scratch registers for the mask and white byte.
The callee-saved r14, r16, and r17 remain untouched, eliminating three pushes and
three pops; two register moves replace them. Y remains saved, r1 stays zero,
and interrupt handling and SPI access are unchanged. Each call saves ten AVR
cycles and three temporary stack bytes. The function is eight flash bytes smaller.

The actual AVR differential harness passes 4,096 cases, 12,288 expanded columns,
and guarded framebuffer blends against the C reference. All 1,188 complete
benchmark framebuffer hashes, maps, fixtures, and active-enemy counts match.
Crowded outline blending costs about 5% fewer exclusive cycles. Worst crowded
floor-5 remote-sprite time falls from 46.885 to 46.776 ms; floor 10 falls from
45.588 to 45.508 ms. Average FPS is effectively unchanged and crowded frames
above 34 ms remain 23 of 128; this does not establish locked 30 FPS.

Both variants rebuild. Standard uses 58,810 flash / 3,698 static SRAM bytes;
EX uses 61,348 / 3,747, leaving 92 application flash bytes free. No static SRAM
is added. Minimum stack headroom across the scene suites is 105 bytes, compared with 104 before.
Source/binaries before the change are in `default/assembly7-baseline/` and the
accepted comparison is `default/frame-budget-assembly7/validation.json`.
Reproduce with `Tools/test_sprite_assembly.py` and
`Tools/summarize_outline_blend_registers.py`. Physical hardware is untested.

The two-emulator prediction regression passes 180 matching gameplay states,
24-field held gameplay replies, responsive drawing on both consoles, collision
checks, lost-reply recovery, and zero UART overruns. Whole-run stack headroom
remains 77 bytes on both consoles. The test uses actual AVR ROMs and real ESP
endpoint code with modeled peer transport, rather than the Internet server.

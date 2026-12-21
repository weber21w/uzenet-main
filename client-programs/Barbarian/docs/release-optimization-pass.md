# Final local optimization pass and scene reload correction

ROM SHA-256: `c0c81806133071183bf29f04f6cc4d0af3e6566c429e60525129ab00d2d0aca1`.
Baseline: `59a50362794bcbef576744159e7a91ed74571ed67fea61101517f295fa66eacd`,
preserved under `build/release-opt-before`.

## Bounded pose lookup and span address reuse

The assembly pose loader previously summed sizes from pose zero on every cache
miss. Ten generated 16-bit checkpoints now supply the prefix for each group of
eight poses, leaving at most seven size additions. They are regenerated from
the current PNG-derived directory on every normal build. Pose contents, cache
assignments, bank splits and bounded 80-byte reads remain identical.

Across 2,400 independent actor-setup cases, modeled CPU cost falls from
2,429,047 to 1,766,067 clocks, about 27.3%. Memory, palette results and all 5,203
pose transfers match the baseline. The fixed checkpoint cost makes 112 early-pose
cases slightly slower; this is an aggregate setup saving, not a whole-game FPS
percentage.

The span painter saves its background address on the stack and reuses it for
the final framebuffer write. This removes a second row multiplication and saves
exactly seven clocks in each of 4,800 linked span cases. Aggregate cost falls
from 1,760,671 to 1,727,071 clocks; pixels, whole memory and SPI transactions
match. Two temporary stack bytes are live during the span. Row preparation is
unchanged at 1,169,532 clocks over 1,800 cases.

Three redundant audio-side busy-flag clears were removed. The private stock SPI
functions already release the flag after raising chip select. The transfer
loops retain their proven 18-clock minimum write spacing and 17-clock read
spacing; raster, SPI payload and audio samples remain unchanged.

## Return-to-title display glitch

`LoadBG` intentionally blanks framebuffer drawing while it overwrites the
background and both framebuffers. HSYNC, VSYNC and audio interrupts continue.
The kernel may invoke the video routine on every visible scanline while it is
blanked. Restoring `walk_ready` in the middle of that region could therefore
start the full 128-line picture too late.

At the end of a live scene reload, `LoadBG` now waits for VSYNC while servicing
audio, then restores `walk_ready`. Initial boot still leaves it disabled until
startup is ready. This is the common reload path for ending acknowledgement,
Quit, controls Back and UzeNet cancellation. A brief blank during SD loading
remains; there is no loading progress bar.

The native regression fixture reproduced late starts in six of eight baseline
reloads (for example, pulse 83 instead of 184). All eight corrected reloads
return in VSYNC and start on pulse 184, with clean 1,820/910-clock sync periods
and no music or effect underruns. Evidence is under `build/release-opt-scene`
and `build/release-opt-scene-before-corrected`.

## Frame timing

These matched 24-evaluation native profiles include real raster interruptions,
music and both looping SFX lanes, and stop at the verified render return.
Cached framebuffer swaps are excluded from composition means.

| Workload | Baseline mean | Current mean | Baseline max | Current max | Over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.104 ms | 18.865 ms | 19.544 ms | 27.259 ms | 0 to 1 / 14 |
| Sword wound | 16.051 ms | 15.661 ms | 28.117 ms | 27.418 ms | 3 to 2 / 24 |
| Moving with camera offsets | 18.010 ms | 18.073 ms | 19.535 ms | 19.473 ms | 0 to 0 / 14 |
| Changing poses | 22.161 ms | 21.677 ms | 30.254 ms | 28.745 ms | 12 to 9 / 24 |

The CPU savings are exact, but the frame-time result is mixed. The scene-resume
correction changes raster phase; a call may encounter an additional scanout.
There is no claim of improved frame time in every workload or a constant 20 ms
deadline. All four samples have zero music or effect underruns.

## Resources and verification

Flash is 61,430 / 61,440 bytes; static SRAM is 3,603 / 4,096. SPI reservations
remain 130,986 / 131,072 bytes. All 107 source PNGs and the complete appended
graphics/sound/music payload are byte-for-byte unchanged from the baseline.
B and Y remain ordinary action buttons; the boss shortcut stays removed.

Current-ROM evidence is collected by `tools/summarize_release_optimization.py`
in `build/release-opt-summary.json`, including native gameplay, menus/endings,
sound waveforms, pause, online synchronization, stack watermark, resident assets,
independent assembly/pixel checks, physical SYNC traces and SPI timing audits.
All 113 native gameplay fixtures and all 24 complete sound-effect waveforms
pass. Offline pause restoration and three settled two-console checkpoints,
including synchronized Back/Quit, pass. The observed unused stack margin is
190 bytes offline and 217 bytes on each online console.
The final local ROM has not been published to uzenet.us by this task.

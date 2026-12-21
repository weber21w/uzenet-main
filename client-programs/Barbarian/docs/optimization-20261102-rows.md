# Cached row preparation — 2 November 2026

Current local ROM: `default/BARBARIN.UZE`, SHA-256 `c55681b398ceae844e747ec890d79c2757885c6c9ae78f78ad7a3ef50cc379a0`.
This continues the [pair-loop pass](optimization-20261102-pairs.md). Baseline
`af3f0e69374628deda89ffb95005195fba72b04088fa4b7337f22cdc91c695a3` is preserved in
`build/optimization-20261102-rows/before/` with sources, ELF, disassembly and
symbols. Nothing was published.

## Row layout and measured CPU saving

`BarbPrepareRows` now places its first-header/cache-base setup out of the cached
row path. A nonzero cursor falls directly into the unchanged header decoder,
removing a two-clock jump for each cached source row. Header geometry, clipping,
damage, cursor commits and all register saves are unchanged. A first uncached
row that must skip leading headers incurs a two-clock jump back to the decoder;
an uncached row starting at source row zero keeps its direct conditional branch.
There are no SPI, audio, interrupt-mask, artwork or gameplay changes.

The sequential-history comparison passes 38,912 row calls over
all poses, both facings/buffers, signed y and history changes. Total linked CPU
cost falls from 15,835,817 to 15,766,029 clocks,
0.44%
less in this row-preparation workload. Complete memory, row geometry, damage,
cursors, ABI and saved-register stack bytes match baseline. Integrated
source-pixel/span checks also pass, including 4,800 span cases and 1,800 row
preparation cases. This is a small local saving; it is not a whole-game FPS claim.

## Budgets and verification

Flash uses 61,418 / 61,440 bytes (22 free); static SRAM remains
3,603 / 4,096 bytes and SPI reservations 130,986 / 131,072 bytes. SRAM symbols,
mixer LUT/code addresses, all 107 editable PNGs and appended SD assets match
the preceding baseline. No memory allocation or stack prologue was added.

All eight jobs pass: sequential linked histories, independent compositor pixels,
foreground SPI, raster/SYNC audit, controls and active/paused bells, native
pause/resume, native SYNC capture and the new render profile. Commands, exact
hashes and emulator identity are recorded in
`build/optimization-20261102-rows/summary.json`; logs/artifacts are in `evidence/`.
Foreground and raster audits still require **18 CPU clocks between SPDR writes**
and **17 before read sampling**, with the 258-clock HSYNC wrapper intact.
Native tests use 128 KiB SPI RAM and report zero music/effect underruns.

## Matched native render profile

Each workload has 24 evaluations with music and both looping effect lanes.
Timing ends at the verified render return; composed means exclude cached swaps
and retained front images. The before profile is the exact preceding ROM's
record from the same emulator/configuration. Full records are retained.

| Workload | Before mean ms | After mean ms | Before max ms | After max ms | Over 20 ms before/after |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 18.187 | 18.174 | 19.280 | 19.279 | 0 / 0 |
| wound | 15.625 | 15.971 | 27.960 | 27.938 | 3 / 3 |
| camera | 27.733 | 29.615 | 65.892 | 65.740 | 9 / 12 |
| poses | 21.928 | 21.613 | 29.471 | 30.081 | 10 / 9 |

Raster phase and scheduler interactions affect these whole-call timings; they
must not be interpreted as a direct percentage speedup from the two-clock jump.
Fresh draws still sometimes exceed 20 ms. This pass does not establish new
hardware, long-campaign or live Internet behavior.

Continue from this ROM and preserved independent references. Rendering toward a
consistent 20 ms, remaining Linux launcher migration, 128 KiB two-console tests,
board testing, long campaigns and Internet loss/jitter checks remain unfinished.

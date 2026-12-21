# Two-pixel history margins (local)

The old-pose cache still uses one byte per source row, two fighters and two
framebuffers: 320 bytes total. It now stores left and right margins in units of
two pixels, each capped at 30 pixels. Decoding rounds outward, so the cached
interval always covers the original source and steel-blade pixels. A few narrow
rows near a canvas edge become wider when a margin reaches the cap; the scheme
does not promise that every row shrinks.

`0xff` marks an empty row. It cannot represent a nonempty interval when canvas
width is at most 60: both margins would have to be at least 30. The asset encoder
and independent tests retain the width/height limits of 60/80. Empty rows and
padding through row 79 are explicitly written with this sentinel.

The assembly writer reads each actor's width once and keeps it in r0 through
the row loop. The build checks that the 76 width entries immediately precede
the height entries, allowing a small pointer adjustment for this lookup. The
repair reader also reuses its decoded width for mirrored rows. Current sprites,
same-pose row-header reuse, wound-band canvas fallback, clipping and merge
threshold remain unchanged. Bounds are committed after old rows are consumed.

Across the 76 real source poses, summed cached source widths fall from 49,188
to 43,511 pixels, about 11.5%. The actual history fixture, including current/old
unions, signed clipping, removed actors and wound fallback, falls from 77,468
to 74,244 repair bytes over 38,912 rows, about 4.2%.

The linked row-preparation matrix uses 1,169,416 cycles versus 1,170,743. Its
1,800 cases include all four cache-validity masks and 206 cached repairs. Row
descriptors, source cursors and other memory match the preceding assembly;
the intentionally different cache encoding and damage intervals are checked
against an independent source-pixel oracle. Of 5,040 actor intervals in this
matrix, 65 shrink, four grow and 4,971 are unchanged. The 4,800 span/blade pixel
comparisons and all 760 cache commits also pass.

Matched 48-evaluation traces include interrupts, SPI waits and audio. They stop
at the verified render return. Means below count actual compositions; movement
and camera have 26 compositions plus 22 cached swaps, while the other workloads
compose all 48 calls.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Movement | 19.019 ms | 19.037 ms | 27.181 ms | 27.168 ms | 1 to 1 / 26 |
| Wound | 16.376 ms | 16.376 ms | 31.416 ms | 31.416 ms | 7 to 7 / 48 |
| Movement with camera offsets | 18.954 ms | 18.954 ms | 27.226 ms | 27.219 ms | 1 to 1 / 26 |
| Pose changes | 23.588 ms | 23.250 ms | 30.316 ms | 30.265 ms | 31 to 28 / 48 |

Pose-changing means improve by about 1.4%, with three fewer calls over 20 ms.
The other workloads are essentially unchanged, with a small movement-mean
increase. **20 ms on every changed frame remains unfinished.** Simulation
remains 50 Hz.

The profiler now counts entries into the linked SPI RAM byte loops. These are
foreground bulk-helper payload bytes inside the timed render, including pose
loads and audio queues. Scanout and SD-card transfers are excluded. In the
pose trace, reads fall from 103,005 to 99,281 bytes and writes from 58,961 to
55,138, a combined 161,966 to 154,419 bytes, about 4.7% less. Read transactions
fall from 7,305 to 7,299 and writes from 6,445 to 6,444. Both builds execute
exactly 6,432 composition spans; some transaction differences are audio-phase
effects. Movement/wound/camera payload totals are effectively unchanged.

The separate SID-plus-two-looping-effects trace has zero audio underruns and a
9.069 ms maximum service gap. Its timing is a stepped emulator trace, not a bound
on physical SD latency. Ordinary matched runs also have zero audio underruns.

The native suite passes all 113 gameplay/render fixtures, all eight enemy
palettes, both endings, smooth dragging and both debug-decapitation directions.
All 24 complete SFX waveforms match actual DAC output. All five stages match
their expected pixels in both framebuffers at three camera anchors. Local Back
restores the exact frozen battle, and two consoles pass five settled rollback
checks plus synchronized Back/Quit. Native stack margin remains 175 bytes, with
320 observed used; both online consoles retain 202 bytes. Raster misses are zero.
These fixtures do not establish full-match fidelity or physical-hardware timing.

Flash grows by 12 bytes to 61,440 / 61,440. Static SRAM stays at 3,601 / 4,096;
SPI reservations remain 130,928 / 131,072. Graphics, sound banks, music streams,
the audio producer and original `Barbarian.c` are unchanged. Public build 19 is
unchanged. Evidence is frozen by `tools/summarize_margin_bounds.py` under
`build/asm-margin-evidence` and summarized in `build/asm-margin-summary.json`.

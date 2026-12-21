# Reusing source-row bounds (local, unpublished)

When an actor keeps the same pose and vertical position, the current cached
source-row header also describes its old silhouette. The AVR repair path now
uses those raw bounds, translated to the old x position and old facing, instead
of restoring the entire old canvas width. Raw source bounds remain valid even
when the current actor is clipped or completely off screen.

Pose changes, vertical changes and removed actors retain the conservative
canvas repair. Rows inside the sword-blood band retain its extra repair width;
outside the band, a wounded actor can also reuse its source header. A height
check prevents reading an unprepared header where a short sprite's wound range
extends beyond its canvas. Steel-mask points are checked against source-row
bounds by the instruction oracle. No sprite cache or memory allocation was added.

The packed blitter's crossing-byte path now joins two adjacent source bytes
with two carry-linked shifts, saving three cycles per crossing pair. Its
24-pair instruction test maximum falls from 759 to 723 cycles.

The SID build also omits the unused ADPCM4 music lookup tables. Its foreground
synth already feeds PCM4, so these 512 flash bytes were unused. Both active
ADPCM2 planes remain exact and aligned. The optional non-SID build still
includes all original ADPCM4/ADPCM2 tables, verified by compiling that variant
and comparing its complete lookup section.

Matched 48-call traces after two warmups; only calls that actually enter
`ComposeSpan` contribute to the composition means:

| Workload | Previous composition mean | Current composition mean | Current maximum | Composed / cached swaps |
| --- | ---: | ---: | ---: | ---: |
| Moving fighters | 29.37 ms | 23.13 ms | 30.59 ms | 26 / 22 |
| Living fighters with camera offsets | 27.85 ms | 24.07 ms | 30.60 ms | 26 / 22 |
| Sword wound | 24.44 ms | 23.17 ms | 31.22 ms | 48 / 0 |

This uses a longer trace than the previous 12-call measurements, so the
before/after columns above should be compared with each other. Raster phase
affects the measured durations. The profiler records presentation, retention
and actual span-entry counts separately; no firmware instrumentation is used.
Times include interrupts, audio and raster waits inside rendering, stopping at
the verified caller return address before the following scheduler wait.

**Fresh 50 Hz drawing is still unachieved.** Ordinary composition remains above
20 ms, and maxima exceed 30 ms. Cached-buffer swaps are useful reuse, but their
cost does not stand in for drawing new spans. The canonical simulation rate is
a separate measure.

Flash is 60,996/61,440 bytes (444 free), 396 bytes smaller than the preceding
build. Static SRAM remains 3,603/4,096 bytes. SPI reservations remain
130,441/131,072 bytes (631 free). All poses remain resident and no animation-time
SD reads were introduced. Graphics, sound and music payloads are unchanged;
physical hardware remains untested.

The linked compositor checks cover 4,800 spans, 1,800 row repairs (including
254 eligible source-row repairs) and 2,400 signed range cases. Host sanitizer
checks retain the 8,640 wound-history matrix. The blitter checks cover 2,000
cases / 24,936 pairs, and the mixer checks cover 864 paths with its exact
240-cycle HSync body and all 90 auxiliary decoder states.

The final ROM passes all 113 native gameplay cases, all five stages at three
camera anchors, menus, endings, smooth dragging and both debug decapitation
orientations. All 24 complete effect waveforms match on both playback lanes.
Two consoles match five settled checks over 320 updates. No music/effect
underruns or raster deadline misses were observed. The native stack watermark
leaves 165 untouched bytes (328 observed stack bytes within 493 bytes of static
headroom). The complete appended asset payload matches the preceding build.

`tools/summarize_row_shape_render.py` collects matching-ROM evidence in
`build/row-shape-render-summary.json` and the current `build/render50-summary.json`.
The earlier measurement correction is described in
[rendering-wounds.md](rendering-wounds.md).

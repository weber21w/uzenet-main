# Narrow wound repairs and corrected draw measurements (local, unpublished)

Ordinary sword masks occupy body-relative rows 32..59 at either attachment
height. The assembly compositor now adds its 12-pixel horizontal blood margin
only on those rows. Other rows use normal sprite repairs. Current/old visible
bounds are enlarged to include the blood band when their wound-owner bit is
set, including poses whose opaque pixels fall outside that band. Both target
buffers retain the previous owner/position needed to clear expired droplets.

The private flash-bound reader is shared between range selection and old-row
repair. Full death/head/gnome cleanup keeps its existing full-row path. The
asset builder checks the band against every expanded sword-mask row at both
attachment heights, so an asset edit extending it fails the build. Blood
pixels, their timing and the packed graphics/audio/music payload are unchanged.

## Measurement correction

Earlier reported render-return averages combined real composition with swaps
to an already prepared backbuffer. In the ordinary 12-call workload, eight
calls compose new spans and four swap without composition. All 12 present;
none retain the front image. Thus 18.64 ms was the average of all evaluations,
not the average cost of drawing new spans. It must not be used as evidence
that ordinary drawing is below the 20 ms budget.

The profiler now records actual `ComposeSpan` entry hits using emulator PC
counters, presentation/retention counter deltas and raster phase per call.
It separately reports composed calls, cached-buffer swaps and front-image
retention. No firmware instrumentation was added. The measurement starts at
render entry and stops at the verified caller return; it includes interrupts,
audio work and raster waits inside rendering, and excludes the following
scheduler wait.

Matched composed-call measurements, after two warmups:

| Workload | Previous composition mean | Current composition mean | Current maximum | Composed calls |
| --- | ---: | ---: | ---: | ---: |
| Moving fighters | 27.78 ms | 27.82 ms | 30.72 ms | 8/12 |
| Living fighters with camera offsets | 26.48 ms | 27.68 ms | 30.68 ms | 8/12 |
| Sword wound | 30.45 ms | 25.70 ms | 31.61 ms | 12/12 |

The wound average improves about 15.6%; its measured maximum falls from
42.35 to 31.61 ms. Ordinary composition is not improved by this pass. Raster
entry phase is recorded because these end-to-end times are sensitive to it.
The all-evaluation moving mean is 18.68 ms; it includes four cheap cached
swaps and is kept separate from the 27.82 ms composition mean.

**Fresh 50 Hz drawing remains unachieved.** Both ordinary and wound composition
exceed the 20 ms budget. These are controlled workload measurements, not a
guaranteed frame rate or an exhaustive worst-case bound. The canonical 50 Hz
simulation and reuse of prepared pictures are separate measures.

Flash is 61,392/61,440 bytes (48 free), six bytes smaller than the preceding
build. Static SRAM remains 3,603/4,096 bytes; SPI reservations remain
130,441/131,072 bytes (631 free). All poses remain resident, with no new caches
or animation-time SD reads. Physical hardware is untested.

Linked-instruction checks cover 4,800 spans, 1,800 row repairs and 2,400 signed
range cases. Host sanitizer checks cover 8,640 wound histories across six
poses and six vertical positions, including clipping, ownership changes,
removal and expiry in both buffers. Independent blood-painter tests cover the
unchanged sword, head, bounce, dragging and pool pixels.

The final ROM passes all 113 native gameplay cases, five stages at three
camera anchors, menus, endings, smooth dragging and both debug decapitation
orientations. All 24 complete effect DAC waveforms match on both lanes; two
consoles match five settled checks over 320 updates. No music/effect underruns
or raster deadline misses were observed. The native stack watermark leaves
175 untouched bytes, with 318 observed stack bytes within 493 bytes of static
headroom. The appended asset payload is byte-identical to the preceding build.

`tools/summarize_wound_render.py` collects matching-ROM evidence in
`build/wound-render-summary.json` and the current `build/render50-summary.json`.
The previous row traversal work is described in [rendering-rows.md](rendering-rows.md).

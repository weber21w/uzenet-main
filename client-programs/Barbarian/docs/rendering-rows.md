# Bounded row traversal and row audio service (local, unpublished)

**Timing correction:** the means below include cached-backbuffer swaps and
are historical all-evaluation averages, not composition-only costs. See
[corrected draw measurements](rendering-wounds.md) before assessing the 20 ms target.

The compositor previously visited all 128 rows, even above and below both
fighters. `BarbRowRange` now computes the union of current and old sprite
visible bounds in assembly, clamps them to the screen, and limits row traversal
to that range. Including old sprites preserves repairs after motion, removal
and pose changes. On its first visit, each sprite's row decoder advances any
unconsumed leading headers, including when traversal begins below screen row
0. Empty top rows no longer require full row preparation. Negative-y sprites
still get their clipped source headers consumed before their first visible row.

Ending transitions and full death/blood cleanup keep their original full-row
path. Wound owners retain full current/old canvas bounds. The full-blood
condition is calculated once per composition rather than on every row.

Identical assembly register-restoration tails are shared. The new 126-byte
range helper occupies the existing alignment gap at flash 0x057e..0x05fb,
before the mixer tables at 0x0600. The build links the compositor input before
the mixer input to use that space; the mixer table addresses are unchanged.
A private flash-bound reader stays in ordinary text outside the gap.
Span merging uses byte arithmetic because its greatest possible row offset is
107 and its six-byte merge margin cannot overflow a byte.

Audio is serviced once per row rather than once per damaged span. Sorted,
merged spans are disjoint and cover at most 107 bytes total, bounding the row's
background reads and writes. Every SPI operation retains its original raster
guard; general SPI transfers retain their existing audio service. Decoder
formats, gains, ring sizes and assets are unchanged.

Matched 12-snapshot measurements after two warmups per workload, stopping at
the verified render return address:

| Workload | Previous all-call mean | This all-call mean | Maximum this pass |
| --- | ---: | ---: | ---: |
| Moving fighters | 21.74 ms | 18.64 ms | 30.68 ms |
| Living fighters with camera offsets | 21.70 ms | 17.77 ms | 30.68 ms |
| Sword wound | 34.32 ms | 30.45 ms | 42.35 ms |

These times include audio work, interrupts and raster waits inside rendering.
They exclude the scheduler wait after returning. **Fresh 50 Hz presentation
is still not achieved.** The corrected moving composition mean for this build
is 27.78 ms; 18.64 ms includes cached swaps. Ordinary maximum times remain
above 30 ms, and wound means exceed 30 ms. The canonical 50 Hz simulation and
reuse of prepared pictures are separate measures.

Flash is 61,398/61,440 bytes (42 free), 12 bytes larger than the preceding
pass. Static SRAM remains 3,603/4,096 bytes; SPI reservations remain
130,441/131,072 bytes (631 free). All poses remain resident. No animation-time
SD reads or additional sprite caches were introduced. Physical hardware is
untested.

Linked-instruction checks cover 4,800 span cases, 1,800 row preparation cases
and 2,400 row-range cases. Range cases include both histories, zero through
four current/old actors, all poses and signed coordinates spanning the full
16-bit range. Host sanitizer checks compare sprite pixels, blades, foreground
occlusion, wound ownership and current/old buffer histories with independent
pixel oracles.

The final ROM passes all 113 native gameplay cases, all five stages at three
camera anchors, menus, endings, motion consistency, dragging and both debug
decapitation orientations. All 24 complete effect DAC waveforms match on both
playback lanes. Two consoles match five settled checks over 320 updates.
No music/effect underruns or raster deadline misses were observed. The native
stack watermark leaves 165 untouched bytes (328 observed stack bytes within
493 bytes of static headroom). The entire appended asset payload matches the
preceding build.

`tools/summarize_row_render.py` collects matching-ROM evidence into
`build/row-render-summary.json` and the current `build/render50-summary.json`.
The preceding pass is described in [rendering-interior.md](rendering-interior.md).

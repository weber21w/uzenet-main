# Foreground and blade assembly fast paths (local, unpublished)

The means below include evaluations that only swap prepared buffers. They
are not composition-only costs; see [corrected measurements](rendering-wounds.md).

The packed foreground format guarantees that the left column ends at or before
world x=39 and the right column begins at or after x=176. A damaged span wholly
inside those limits needs no foreground-mask read. `ComposeSpan` now checks
those bounds before issuing the guarded one-byte SPI transaction. Boundary
spans still load the exact per-row contour, preserving foreground occlusion.
The asset builder checks that editable masks fit those limits.

`BarbBladeRow` also checks for an exhausted mask before saving its callee
registers. Remaining steel and blood pixels use the same row decoder, palette,
clipping and drawing order. No prepared sprite cache was added. All poses
remain resident, with no animation-time SD reads.

Matched 12-snapshot measurements after two warmups, stopping at the verified
render return address:

| Workload | Previous pass | This pass | Maximum this pass |
| --- | ---: | ---: | ---: |
| Moving fighters | 23.31 ms | 21.74 ms | 32.89 ms |
| Living fighters with camera offsets | 23.46 ms | 21.70 ms | 32.84 ms |
| Sword wound | 37.71 ms | 34.32 ms | 44.56 ms |

These durations include interrupts, audio servicing and raster exclusion waits
inside rendering. They exclude the following scheduler wait. **Fresh 50 Hz
presentation is still not achieved:** even the ordinary moving average exceeds
the 20 ms budget, and the maximum is higher. Canonical simulation frequency and
retained pictures are separate from these renderer measurements.

Flash is 61,386/61,440 bytes (54 free). Static SRAM remains 3,603/4,096 bytes;
SPI reservations remain 130,441/131,072 bytes (631 free). Graphics, runtime,
sound and music payload bytes are unchanged. Physical hardware is untested.

The linked-instruction oracle checks 4,800 span cases and 1,800 row preparation
cases, both facings, four blade blood levels, signed clipping, repeated spans
and the original foreground GIF contours. It also asserts the exact number of
SPI reads and checks that empty blade cursors return within 25 instruction
cycles while preserving the ABI. Host sanitizer checks cover sprite pixels,
blades, foreground, wound ownership and buffer histories.

The final ROM also passes all 113 native gameplay cases, all five stages at
three camera anchors, menus, endings, motion consistency, dragging and both
debug decapitation orientations. All 24 complete sound-effect DAC waveforms
match in both playback lanes. No music/effect underruns or raster deadline
misses were observed. The native stack watermark remains 155 untouched bytes.

`tools/summarize_interior_render.py` collects matching-ROM timing, native
gameplay, complete effect playback and instruction evidence into
`build/interior-render-summary.json` and the current `build/render50-summary.json`.
The preceding pass remains documented in [rendering-traffic.md](rendering-traffic.md).

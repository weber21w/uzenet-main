# Bounded repairs and retained HUD (local, unpublished)

The historical means below combine composition and buffer reuse. See
[corrected draw measurements](rendering-wounds.md) for composition-only costs.

The assembly renderer still restored the entire old sprite canvas on every
movement. A standing fighter occupies rows 18–79 of its 80-row canvas; the final
headless body occupies only rows 68–79. Restoring the transparent rows wastes
background reads, writes and span setup work.

The asset builder now generates conservative vertical bounds from both source
pixels and steel overlays. Old-picture repairs use those bounds. Source
canvases, source pixels, collision coordinates, animations and interpolation
are unchanged. The 152-byte bounds table lives in flash after ordinary text;
placing it before the mixer's aligned program-memory tables would consume an
additional 512-byte alignment page. No SRAM or SPI allocation was added.

Ordinary blood repairs retain the full-height, 12-pixel horizontal margin, but
apply it to the wounded fighter. Active emitter bits identify head/A/B, and
sprite flag bit 1 records body-wound ownership in each buffer's history. Dirty
bit 1 requests the expanded repair. The union of old and new ownership clears
expired droplets and handles movement/removal. Death/head/gnome blood keeps
its existing conservative full-row cleanup. Palette lookup caching now depends
on pose, player colour and facing, avoiding rebuilds for wound/stain flags.

Life bars are drawn only when the target buffer's health differs or its ending
text must be replaced. Loading a background invalidates both health tags, so
bars are rebuilt on scene/menu transitions even when health is unchanged.

## Timing endpoints

Historical measurements ran from render entry to the next input entry. That
includes the scheduler wait following rendering. They remain available for
comparison, but a new `--pure-render` option stops at the caller return address.
The profiler reads the return address from the paused AVR stack and verifies
the originating CALL/RCALL against the ROM before using it. No instrumentation
or rendering changes are needed. Raster waits, interrupts and audio servicing
inside the renderer are still included.

Matched 12-snapshot measurements at the verified return endpoint:

| Workload | Assembly baseline | This pass |
| --- | ---: | ---: |
| Moving fighters | 29.51 ms | 23.31 ms |
| Live fighters with camera offsets | 28.02 ms | 23.46 ms |
| Sword wound | 47.15 ms | 37.71 ms |

The `camera-live` fixture retains living fighters and normal camera following.
The historical `camera` fixture uses state 82 to freeze following and is kept
separate. Through the historical next-input endpoint, moving fighters improve
29.91→27.06 ms and wounds 50.33→38.63 ms.

**50 Hz presentation is still not achieved.** The pure moving workload peaks
at 34.08 ms. These fixtures do not represent a guaranteed frame rate; unchanged
pictures may be retained and the canonical simulation continues at 50 Hz.

## Validation and memory

All 113 native gameplay fixtures, five stages at three camera anchors on both
buffers, life-bar cases, endings, blood expiry/rewind, and smooth dragging pass.
All 24 complete effect waveforms match actual AVR playback, with no music/SFX
underruns or raster deadline misses. Two consoles match five checkpoints over
320 updates. The independent linked-instruction checks cover 4800 span cases
and 1800 row/damage cases; the host renderer checks 240 wound-owner histories.
Source-painter tests verify the exact A/B emitter bits as well as blood pixels.
The entire appended graphics/runtime/audio/music payload matches the baseline.

Flash: 61366/61440 bytes (74 free). Static SRAM: 3603/4096 bytes. Native stack
watermark: 155 untouched bytes. SPI: 130441/131072 bytes, 631 free across gaps.
All poses remain resident; no animation-time SD reads were added.

`build/traffic-render-summary.json` records the final ROM hash, raw measurement
paths and matching-ROM validation. Regenerate it with
`tools/summarize_traffic_render.py`. Physical hardware has not been tested.
This backend remains local and unpublished.

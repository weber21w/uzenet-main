# Reusing decoded row headers (build 17)

Frame preparation now checks whether the target framebuffer's actor history has
the same source pose and vertical position as the current actor once per frame.
The existing damage byte carries that result: 0 means unchanged, 1 means the
pose/y match with some other sprite-field change, and 3 means the pose/y or
actor presence changed.
`BarbPrepareRows` uses that flag before doing a second flash Y-bounds lookup.
A register flag records whether this row's source
header was decoded. If it was not, the old actor is outside the source height;
an empty header rejects a transparent row. Otherwise, the raw source bounds
already describe both silhouettes, including different facing directions and
horizontal positions. World clipping still happens independently for each.

The changed-pose, changed-y and removed-actor paths retain the original flash
bound checks and conservative canvas repair. An asset assertion proves that
every nonempty source header lies inside its pose's flash Y bounds. This is
required for empty headers to replace that lookup safely.

Two smaller changes accompany the shortcut: forward-facing and empty current
rows skip width lookups, and cursor offsets are committed through X while Z
retains the source header. The latter removes two pointer pushes and pops,
saving six cycles per decoded header. The zero register stays clear; no SPI
transfers, buffers or interrupt exclusions were added.

The independent instruction oracle passes 1,800 mixed row-preparation cases,
including up to four actors, clipping, removal, changed poses/y, both buffers
and both facings. Its optional `--baseline-dir` comparison verifies exact row,
cursor and damage memory against the preceding linked AVR binary. Cycle totals:

| Mixed instruction workload | Cases | Previous cycles | Current cycles |
| --- | ---: | ---: | ---: |
| All row cases | 1,800 | 1,275,093 | 1,231,235 |
| Cases exercising same-pose repair | 203 | 274,060 | 253,682 |

These improve about 3.4% and 7.4%, respectively. The existing 4,800 span/pixel
cases, 2,400 range checks, and 2,400 blood-bound checks also pass.

`tests/check_prepare_history.py` additionally compares 304 complete two-actor
histories: all 76 poses, both facings, both target buffers, flipped old histories
and clipped actors. Across 38,912 sequential row calls, complete row/cursor/
damage memory and the AVR ABI match the previous binary exactly. Total kernel
cycles fall from 19,365,549 to 15,944,845, about 17.7%. This CPU measurement
excludes the once-per-frame damage classification and is not a frame-rate claim.
Saved-register stack usage falls from 20 to 18 bytes; the instruction model's
counter excludes return addresses. Total live stack is checked separately in
the native emulator.

Matched actual-AVR traces contain 48 render calls after two warmups in the
same workload order as the preceding ROM. Means below include only calls
that execute `ComposeSpan`; cached backbuffer swaps are excluded:

| Workload | Previous mean | Current mean | Composed / cached swaps |
| --- | ---: | ---: | ---: |
| Moving fighters | 23.505 ms | 21.173 ms | 26 / 22 |
| Sword wound | 19.751 ms | 18.906 ms | 48 / 0 |
| Living fighters with camera offsets | 23.810 ms | 21.087 ms | 26 / 22 |
| Controlled pose changes | 29.057 ms | 28.598 ms | 48 / 0 |

Moving and camera traces improve about 10% and 11.4%; wound and pose-changing
traces improve about 4.3% and 1.6%. Durations include interrupts, audio, raster/SPI
guards and publication waits; fewer CPU cycles can also change raster phase.
These are controlled render workloads, not a steady gameplay frame-rate claim.
Fresh 50 Hz drawing remains unfinished.

Flash falls four bytes to 61,384 / 61,440, leaving 56. Static SRAM remains
3,620 / 4,096; SPI reservations remain 130,441 / 131,072. Packed assets and
canonical gameplay are unchanged. These changes are included in build 17.

Final matching-ROM evidence is collected in `build/asm-prepare-render-summary.json`
by `tools/summarize_asm_prepare.py`.

The final ROM passes 113 actual-AVR gameplay cases, all five stage pixel
comparisons, menus/HUD, endings, head/gnome/drag/blood cleanup and the physical
decapitation shortcut in both orientations. All 24 complete effect waveforms
match across both lanes; five settled two-console network checks and 864 mixer
paths pass. The host renderer also passes its sanitizer checks, including
8,640 wound histories with two, three and four actors.

No raster deadline misses or music/effect underruns were observed. The native
stack watermark improves from 330 bytes used / 146 untouched to 328 / 148.
Physical hardware was not tested.

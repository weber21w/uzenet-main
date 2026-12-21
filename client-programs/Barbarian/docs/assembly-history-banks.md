# History-bank and span assembly pass (local)

The history bank and validity of each old fighter silhouette are resolved once
in `BarbComposeActors`. Row preparation reads those two pointers instead of
repeatedly identifying the buffer from the history address and looking up its
validity. A null pointer retains the conservative canvas fallback. Wound bands,
removed actors, effects and the existing four-pixel outward bounds are unchanged.
The pointers occupy four bytes of the ten-byte alignment gap before the pair
tables, so static SRAM remains 3,569 bytes. They are compositor scratch and do
not belong in rollback snapshots. Every composition prepares them before its
row loop; the independent row fixtures explicitly supply the same context.

`ComposeSpan` retains facing in the AVR T flag through single pixels and the
private pair kernel. Raster/audio interrupts already preserve SREG. This removes
one saved register and some direction-branch instructions. `BarbComposeSpans`
retains its unchanged rows argument in r16:r17, removing two more register saves,
and bypasses the general selection sort for two already ordered fighter spans.
The general sort, exact array ordering, empty intervals and six-byte merge gap
remain available for every other case. Its epilogue shares the existing restore
sequence to stay inside the application flash boundary.

Independent linked-instruction checks show:

- Span composition: 382.411 to 377.313 cycles on average over 4,800 calls.
- Row preparation: 1,176,044 to 1,170,743 cycles over 1,800 cases, with identical
  damage, descriptors, source cursors and memory outside the scratch context.
- Span sorting/merging: 2,209,598 to 2,146,112 cycles over 12,000 cases, about
  2.87% fewer than the preceding assembly. Sorted arrays and ordered paint calls
  match the retained C algorithm exactly, including five spans and empty spans.
- Actor setup: 2,400 whole-memory comparisons, including all four old-bound
  validity masks, both buffers, every pose, cache assignment and palette.
- History repair: 38,912 row comparisons, with the same 77,468 repair bytes.

Matched whole-render measurements and final validation are recorded below.
The measurements include raster interrupts, SPI guards and sound production;
they stop at the verified render return. Composition means exclude cached swaps.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Movement | 19.427 ms | 19.292 ms | 27.335 ms | 26.528 ms | 3 to 2 / 26 |
| Wound | 16.483 ms | 16.456 ms | 28.804 ms | 28.915 ms | 11 to 8 / 48 |
| Movement with camera offsets | 19.750 ms | 19.652 ms | 27.267 ms | 27.170 ms | 3 to 2 / 26 |
| Pose changes | 24.604 ms | 23.882 ms | 30.603 ms | 33.032 ms | 35 to 28 / 48 |

All four composition means improve and fewer calls exceed 20 ms, but the
pose maximum increases to 33.032 ms and the wound maximum increases slightly.
The trace has not established a lower worst-case bound. Raster/music-service
alignment changes as the code speeds up; maxima include those waits.
**20 ms on every frame is still unfinished.** Game simulation remains 50 Hz.

The movement trace also has more time in cached swaps (0.161 to 0.566 ms on
average), so its mean across all 48 evaluations increases from 10.597 to
10.709 ms. Its actual changed-frame composition mean improves. Camera-offset
evaluations improve from 10.772 to 10.719 ms. These distinctions are retained
in the machine-readable results instead of counting cached swaps as new draws.

The separate pose trace with SID and both real effect lanes looping measures a
9.051 ms maximum audio-service gap and zero music/effect underruns. It is a
stepped emulator stress trace, not a bound on physical SD-card latency.

The native suite passes all 113 gameplay/render fixtures, menus, both endings,
smooth dragging, both debug-decapitation directions, and all eight enemy palettes.
All 24 complete effect waveforms match actual DAC output, with neutral tails.
Both framebuffers match the expected stage pixels at three camera anchors on
all five stages. Audio underruns and raster misses are zero. Local Back restores
the exact frozen battle, and two consoles pass five settled rollback checks plus
synchronized Back/Quit. The native stack watermark leaves 207 bytes untouched,
with 320 bytes observed used. The host sanitizer suite also passes all 8,640
wound histories and 16,416 sprite placements. These fixtures do not establish
full-match fidelity or real-hardware timing.

Flash remains 61,436 / 61,440 bytes; static SRAM is 3,569 / 4,096; SPI reservations
remain 130,928 / 131,072 bytes. Packed assets and the original `Barbarian.c` are
unchanged. Public build 19 is unchanged. The exact-ROM evidence is frozen by
`tools/summarize_bound_banks.py` in `build/asm-bank-final-evidence` and summarized
in `build/asm-bank-summary.json`. Hardware and Internet conditions remain untested.

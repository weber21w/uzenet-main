# Row cursors and span assembly after build 19

The local renderer now retains the next SRAM row-header address in each
temporary cursor. Previously it stored an offset and reconstructed the cache
base and address on every row. The first visible row still selects the correct
fighter/head/gnome cache and skips clipped leading headers. The cache remains
fixed for the complete composition call. The host C oracle retains offsets;
instruction tests compare equivalent cursors and identical row/damage data.
No allocation, compressed asset, SPI transaction or game field changes.

`BarbComposeSpans` replaces the remaining C selection sort and interval merge.
It preserves sorted arrays, empty entries, the six-byte gap limit and the exact
ordered calls to `ComposeSpan`. It handles up to five spans: four actors plus
blood. Audio remains serviced once per damaged row, and every transfer retains
its original raster exclusion guard. Interrupts remain enabled. The C
implementation remains the host reference.

The cursor kernel passes 1,800 mixed cases and 38,912 sequential row calls over
all 76 poses, both buffers, clipping and facing changes. Sequential kernel
cycles fall from 15,944,845 to 15,627,645, about 2.0%. The mixed fixture improves
about 7.5%; it exercises more first-row and cache-selection paths.

Span ordering/merging passes 12,000 instruction cases against independent
Python expectations and a separately compiled retained C algorithm. Sorted
arrays, exact paint-call order, register preservation, page crossings, empty
spans and gaps around six bytes are checked. This standalone C comparison
improves about 13% with two spans, 20% with three, 24% with four and 26% with
five. One-span calls are slightly slower. Those are kernel costs, not frame
rates or the cost of the former inlined C call site.

Matched native traces contain 48 render evaluations after two warmups, in the
same workload order. Only evaluations that execute span composition enter the
means; cached buffer swaps are excluded. Durations include actual interrupts,
audio and raster/SPI waits, ending at the verified render caller return.

| Workload | Build 19 | Local assembly |
| --- | ---: | ---: |
| Moving fighters | 20.761 ms | 20.760 ms |
| Sword wound | 18.251 ms | 17.767 ms |
| Living fighters with camera offsets | 20.282 ms | 20.443 ms |
| Controlled pose changes | 27.256 ms | 27.198 ms |

The useful measured improvement is about 2.7% for wounds. Movement is unchanged,
and the camera and pose effects are small and mixed. Raster-phase changes can
absorb or amplify foreground cycle savings. Sustained 50 Hz drawing remains
unfinished; these are controlled workloads, not a whole-match FPS guarantee.

Instruction profiling now enables its counters only inside each timed call.
Older profiles also included intervening scheduler/audio waits. The new
12-call pose profile's instruction cycles sum exactly to its 9,410,373 timed
cycles. The existing render durations were already measured at the proper
entry/return boundaries; this fixes attribution of function costs.

Flash uses 61,382 / 61,440 bytes; static SRAM remains 3,621 / 4,096. SPI
reservations remain 130,928 / 131,072 bytes, with 144 free. Packed assets and
canonical game source remain byte-identical to build 19. The final ROM passes
113 gameplay/render fixtures, all five stage pixel comparisons, menus, both
endings, blood/dragging, exact pause restoration and two-console shared
Back/Quit. The native stack watermark leaves 169 bytes untouched, with zero
raster misses and music/effect underruns in these fixtures. Public build 19 is
unchanged. `build/asm-span-cursor-summary.json` collects exact-ROM validation,
timings and the native stack watermark. Physical hardware is untested.

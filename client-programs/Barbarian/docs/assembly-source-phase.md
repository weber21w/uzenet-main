# Prepared source phase and transparent pairs

The local AVR row descriptor now carries the source offset at its clipped left
edge in bits 0..5 and horizontal facing in bit 7 of its existing fifth byte.
The blitter adds the subsequent clip distance, avoiding repeated sprite-position,
flag and flash-width reads. Preparation derives the offset from the decoded
source row and handles negative world positions before clipping. The compressed
row pointer, bounds and descriptor size stay unchanged. The asset builder now
rejects source canvases wider than 64 pixels. Existing canvases are at most 48.

`ComposeSpan` no longer needs an actor pointer and saves sixteen registers
instead of eighteen. Its shorter epilogue shares the appropriate tail of the
existing restore code; row preparation and blade rendering retain their own
register contracts. All interrupts remain enabled and SPI guards are unchanged.

The pair decoder also skips table lookup and destination read/modify/write for
two transparent source pixels. Its preceding source-mask instruction already
sets the zero flag. The fast path advances the destination and count normally;
palette slot zero must remain zero, as guaranteed by the production palette
setup. Nonzero pairs pay one conditional branch. Phase blocks were reordered
to keep AVR short branches in range without lengthening those paths.

The retained C painter remains the independent host reference. Tests compare
equivalent descriptors rather than identical encodings. Source offsets/facing
are checked for visible rows; the fifth byte is unused on empty rows and may
retain an earlier descriptor outside the source height. Row geometry, source
data pointers, damage, cursors and pixels still agree with the preceding ROM.

Instruction validation includes 4,800 source-pixel span cases, 1,800 mixed
preparation cases and 38,912 sequential row calls across all 76 poses, both
facings, both buffers and clipping. Preparation alone uses about 1.3% more CPU
because it now does work previously repeated by each span. The source-pixel
span fixture uses about 4.1% fewer cycles. No SPI transactions or image buffers
are added or removed.

The real-row/transparent-run blitter fixture passes 24,926 cases and 139,672
pairs with independent pixel expectations and exact whole-memory comparison.
All four source phases and both directions are covered. Aggregate cycles fall
from 4,085,238 to 3,961,606, about 3.0%. The separate 2,000-case uniform-random
fixture remains pixel exact but uses about 1.5% more cycles: opaque-heavy data
pays the new branch more often than it benefits from transparent pairs.

Matched native traces measure 48 render evaluations after two warmups, in the
same workload order. Means exclude cached buffer swaps and include interrupts,
audio and raster/SPI waits through the verified render return.

| Workload | Previous local assembly | This pass |
| --- | ---: | ---: |
| Moving fighters | 20.760 ms | 20.318 ms |
| Sword wound | 17.767 ms | 17.354 ms |
| Living fighters with camera offsets | 20.443 ms | 19.838 ms |
| Controlled pose changes | 27.198 ms | 27.045 ms |

These improve about 2.1%, 2.3%, 3.0% and 0.6%. The camera mean is below 20 ms,
but movement and pose changes still exceed that budget, and individual calls
can take longer. Sustained 50 Hz drawing remains unfinished. These fixtures
do not establish a complete-match frame rate or physical-hardware timing.

Flash uses 61,414 / 61,440 bytes; static SRAM remains 3,621 / 4,096. SPI
reservations remain 130,928 / 131,072 bytes, with 144 free. Five-byte row
descriptors reuse their existing stack storage. Packed assets, original game
source, music and networking rules are unchanged. Public build 19 remains
unchanged. The final ROM passes 113 gameplay/render fixtures, all five stage
pixel comparisons, both endings, blood/dragging, menus, exact pause restoration
and two-console shared Back/Quit. These fixtures report zero raster misses
and music/effect underruns; the stack watermark leaves 169 bytes untouched.
Exact-ROM reports, timings and the native stack watermark are
collected in `build/asm-phase-summary.json` by `tools/summarize_phase_render.py`.

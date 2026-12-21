# Span tails and fighter-only blades (rejected experiment)

This candidate is archived, not used by the active ROM. It passed correctness
checks and reduced isolated CPU work, but three of four matched frame means
regressed and late compositions rose from 33 to 37 / 148. The previous
palette-cursor firmware was restored. The measurements below describe the
rejected candidate.

After an optional leading pixel, the pair blitter starts on an even destination
coordinate. An even exclusive end therefore needs no trailing pixel. The span
painter now goes directly to blade handling in that case, leaving unused source
positions alone. An odd end keeps the original source-position arithmetic and
reloads the row base for its final pixel. When there were no pairs, Y already
holds that base, so a single pixel avoids the redundant reload.

Complete-pair endings save seven or eight cycles depending on facing; lone
trailing pixels without pairs save three. Paired tails and fully consumed
leading pixels retain their previous costs. The test matrix explicitly covers
821 complete-pair endings, 709 paired tails, 52 lone pixels and 20 leading-only
cases. Its independent pixel oracle, whole-memory and SPI comparisons pass.

Only fighter slots zero and one have blade masks. The span painter now checks
the actor before setting up the call, and uses a private fighter entry for valid
slots. This saves one caller-plus-callee cycle for fighters and twelve for heads
and the goblin. The general `BarbBladeRow` entry retains its guard and ABI.

The blade decoder also derives the fighter descriptor's low address byte from
its existing mask-cursor address, avoiding another multiply. Both six-byte
fighter descriptors must fit in one SRAM page; the build checks this explicitly.
The derivation uses modulo-byte arithmetic, so the mask cursor itself may cross
a page. Entering the full blade decoder saves two cycles; deferred and empty
mask paths are unchanged.

Across 4,800 linked span calls, total CPU cost falls from 1,758,553 to 1,744,895
cycles, **0.78%**. Means fall from 366.365 to 363.520 cycles, with no tested call
slower. Pixels, whole memory, SPI reads and writes are identical. The separate
blade suite compares 91,088 calls per ROM over all 76 poses, both facings and
visible-only/all-row histories. Pixels, cursors and ABI match, including deferred
paths with no stack saves. Row preparation is unchanged at 1,169,416 cycles over
1,800 cases. These CPU counts exclude real bus waits and interrupts.

Matched 48-evaluation native traces include raster interruptions, music and
SPI waits, stopping at the verified render return. Movement/camera each have
26 compositions plus 22 cached swaps; the other workloads compose all 48 calls.
Composition means exclude cached swaps. Graphics transfer geometry is unchanged;
foreground payload counters also include audio refills, which depend on timing.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 18.869 ms | 19.206 ms | 26.996 ms | 27.003 ms | 1 to 2 / 26 |
| wound | 15.926 ms | 16.203 ms | 31.374 ms | 28.413 ms | 4 to 4 / 48 |
| camera-live | 19.289 ms | 18.876 ms | 30.681 ms | 27.006 ms | 2 to 1 / 26 |
| poses | 22.569 ms | 22.968 ms | 30.065 ms | 31.942 ms | 26 to 30 / 48 |

The candidate's worst measured call also rises from 31.374 to 31.942 ms.
The isolated saving did not establish an improvement in the frame deadline.
In the pose profile, the painter/blitter/blade routines together save only
about 0.017 ms per render. Scanout entries rise from 65 to 67 across the 48
renders; named scanout routines already occupy about 42% of the baseline's
instruction cycles. This small painter change cannot establish the required
frame-time improvement against those raster-phase effects.

**Every changed frame within 20 ms remains unfinished.** Finite emulator traces
do not establish a physical-hardware deadline or bound SD-card latency.

Candidate flash grows by ten bytes to 61,426 / 61,440, leaving fourteen bytes.
Static SRAM remains 3,601 / 4,096; SPI reservations stay at 130,928 / 131,072.
Graphics, sound/music data, SID producer, original `Barbarian.c`, gameplay,
rollback state, controls and pair-blitter instructions are unchanged.
Public build 19 remains unchanged. The restored active ROM uses 61,416 flash
bytes, with 24 free, and retains the palette-cursor optimization.

Exact-ROM validation is frozen by `tools/summarize_span_tails.py` under
`build/asm-tail-evidence` and summarized in `build/asm-tail-summary.json`.
`tools/verify_span_tail_restore.py` verifies the rejected artifact and the
restored active firmware, recording `build/asm-tail-restoration.json`.

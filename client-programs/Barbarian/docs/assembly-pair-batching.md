# Pair blending and audio service batches (local)

The four 32-byte palette-pair tables now have 32-byte alignment. The build
checks their linked address. This lets the pair kernel OR an entry offset
into the low address byte without a carry calculation. Y retains the source
pointer and ZH retains the table page through all four source phases.

`BarbBlendPairsRaw` has a private assembly ABI: it may change Y, which ends at
the source byte containing the last pair. `ComposeSpan` already preserves Y
around the complete span. It reloads the original source-row pointer only
for an unpaired final pixel. There are no C callers of the private kernel.
The partial-pair helper uses a two-byte return address; no general registers
are pushed by the pair kernel itself.

Fully transparent pairs keep the previous skip path. Fully opaque pairs now
write their palette byte directly, without reading the destination. Partly
transparent pairs share a short masked-write helper. Across real source rows,
about 89% of nontransparent pairs are opaque. The independent real-row suite
uses 3,670,558 cycles versus 3,961,606, about 7.35% fewer, with every pixel
unchanged. Its 24,926 cases cover 139,672 pairs, all 76 poses, four source
phases, both directions, transparent runs and page boundaries. The uniform
random suite remains pixel exact but uses about 0.8% more aggregate cycles.

The span compositor also delays source-pointer loads until an actor actually
intersects its span. The independent 4,800-span fixture falls from 395.096 to
382.411 cycles on average, about 3.2%. Bounds preparation itself is unchanged.
The row matrix now checks all four old-bound validity masks, including 206
cached-bound repairs and both buffers.

The compositor checks audio queues every four world rows. Every individual
SPI transfer retains its raster exclusion guard. Pose loads, persistent blood
writes, presentation, network waits and the main loop keep their existing audio
service points. Native breakpoint traces measure entry-to-entry gaps, including
interrupts and disk callbacks, without adding firmware instrumentation:

| Trace | Longest measured audio-service gap | Underruns |
| --- | ---: | ---: |
| Pose changes | 8.955 ms | 0 |
| Sword wound | 9.071 ms | 0 |
| Bloody blades | 8.975 ms | 0 |
| Head, corpse and gnome | 9.068 ms | 0 |
| Pose changes with both real SFX lanes looping | 10.914 ms | 0 |

The effect-stress trace starts the real linked `AudioPlay` at original game
sound events, then requests looping decapitation/fire effects. Both effect
lanes remain active through every sampled render, with SID music also running.
These are measured emulator gaps, not a bound on physical SD-card latency.

Matched 48-evaluation traces use the same profiler for the preceding ROM and
this one, stop at the verified render return, and exclude cached swaps from
composition means:

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Movement | 20.135 ms | 19.427 ms | 27.737 ms | 27.335 ms | 4 to 3 / 26 |
| Wound | 17.056 ms | 16.483 ms | 30.173 ms | 28.804 ms | 19 to 11 / 48 |
| Movement with camera offsets | 19.776 ms | 19.750 ms | 27.654 ms | 27.267 ms | 3 to 3 / 26 |
| Pose changes | 25.159 ms | 24.604 ms | 31.590 ms | 30.603 ms | 38 to 35 / 48 |

All four means and maxima improve in these matched traces, but **20 ms on
every changed frame is still not achieved**. The separate two-effect audio
stress trace contains a 32.890 ms render. Its stepped trace is not used for the
matched frame-performance comparison. Game simulation remains at 50 Hz.

Flash is 61,436 / 61,440 bytes, two fewer than the preceding build. Table
alignment adds ten static SRAM bytes: 3,569 / 4,096. SPI reservations remain
130,928 / 131,072 bytes. Graphics, effects, music and original game rules are
unchanged; public build 19 is unchanged.
The full native run leaves 207 stack bytes untouched, with 320 observed used.

Validation includes the independent pixel/pair/bounds/frame-setup suites,
sanitizer-backed host rendering and wound histories, linked mixer and pause
checks, native gameplay and all 24 complete effect waveforms on alternating
lanes, exact scanout timing and two-console shared Back/Quit. Exact-ROM results
are collected in `build/asm-batch-summary.json` by
`tools/summarize_pair_batch.py`. Physical hardware remains untested.

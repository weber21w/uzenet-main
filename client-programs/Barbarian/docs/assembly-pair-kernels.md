# Assembly pair kernels (local, unpublished)

`BarbBuildPairs` now generates the 16 transparency/colour lookup pairs in AVR
assembly. A four-by-four loop reuses each high nibble across four low nibbles.
Facing swaps both result bytes' nibbles. The routine is a leaf, touches no SPI,
preserves the AVR ABI and zero register, and leaves interrupts enabled.

The packed-pixel blitter also keeps its source byte in a call-clobbered register
between its even source phases. Forward and reverse traversal reuse it on
opposite halves of the cycle. Crossing-byte odd phases retain their existing
path. No SRAM allocation or SPI reservation was added.

The instruction oracle checks 2,400 palette/flag cases, including page-crossing
addresses, all caller-preserved registers and destination sentinels. The assembly
builder's maximum is 366 cycles versus 865 for the same algorithm compiled as a
standalone C function. That C microbenchmark is not the cost of the old inlined
firmware site. In 2,000 matched blitter cases (24,936 pixel pairs), even phases
save 4,678 cycles in total; odd phases are unchanged. The overall worst batch
remains 723 cycles.

Matched actual-AVR render traces count 48 calls after two warmups. Composition
means include only calls entering `ComposeSpan`, excluding cached swaps:

| Workload | Previous mean | Current mean | Current maximum | Composed / cached swaps |
| --- | ---: | ---: | ---: | ---: |
| Moving fighters | 23.177 ms | 23.179 ms | 30.746 ms | 26 / 22 |
| Sword wound | 19.777 ms | 19.775 ms | 31.446 ms | 48 / 0 |
| Living fighters with camera offsets | 23.849 ms | 23.844 ms | 30.667 ms | 26 / 22 |
| Controlled pose changes | 29.252 ms | 29.347 ms | 33.180 ms | 48 / 0 |

The workload order here is moving, wound, camera, then pose changes. The
preceding blood-bounds report ran wounds first; raster-entry phase affects the
absolute means, so comparisons should use the matched before/after traces.

The CPU kernels improve, but these traces show no meaningful whole-render
improvement. Their duration includes raster, audio, IRQ and publication waits;
the pose-changing workload is synthetic, not a gameplay frame-rate claim.
Steady fresh 50 Hz drawing is still not achieved.

A generic assembly span dispatcher was also tested. It did not improve total
render time enough to retain, so the existing C sort/merge path remains.

Flash is 61,360 / 61,440 bytes (80 free), 20 bytes smaller than the starting
build. Static SRAM remains 3,620 / 4,096, and SPI reservations remain
130,441 / 131,072. Assets and original gameplay are unchanged. The public ROM
has not been updated. Final evidence is in `build/asm-pixels-render-summary.json`.

The final ROM passes 113 actual-AVR gameplay cases, menus/HUD/stage pixel
checks, all 24 complete effect waveforms across both lanes, five settled
two-console network checks, and 864 mixer instruction paths. The stack
watermark remains 330 bytes used and 146 bytes untouched. No raster deadline
misses or music/effect underruns were observed. Physical hardware was not tested.

# One-page palette cursor (local)

The four 32-byte compositor pair tables occupy SRAM `0x0860` through `0x08df`.
`ComposeSpan` now keeps only their low address byte, in r17, and advances it by
32 with one instruction. The pair blitter supplies the fixed high byte itself.
This removes a saved register, pointer setup and carry arithmetic from every
span. A build assertion checks both 32-byte alignment and that all four tables
fit inside one 256-byte SRAM page. A future incompatible layout stops the build.

The single-pixel path uses the same cursor. Its two-bit color code multiplied
by ten is at most 30, so the multiply's high byte is already zero and the palette
entry cannot cross the checked page. The pair blitter also returns directly
after its last iteration, saving two cycles per call. Source phases, transparent
pixels, palettes, foreground clipping, blade overlays, damage bounds, merge
threshold and SPI operations retain their previous behavior.

The private `BarbBlendPairsRaw` assembly entry now accepts the table's low byte
in r20. r21 is ignored. It still clobbers Y and returns the final source-byte
cursor, preserves r2 through r17, and leaves r1 zero. It has one production
caller, `ComposeSpan`; the host C implementation retains its normal pointer
interface. Tests deliberately poison the ignored high byte and exercise every
aligned table slot on the fixed page, including the last slot.

The linked span comparison covers 4,800 calls with independent source-pixel and
foreground oracles, both facings, signed clipping, all poses, repeated/narrowed
spans, and up to four actors. Whole memory, SPI reads and written pixels match
the preceding assembly. Every tested call is at least as fast. Total CPU cost
falls from 1,811,100 to 1,758,553 cycles, **2.90%**, with means of 377.313 and
366.365 cycles. These costs exclude real SPI waits and interrupt execution.

Another 24,926 real-pose cases cover 139,672 pixel pairs; all pixels, memory and
source cursors match. Their cost falls by exactly two cycles per batch. All
2,000 random cases also match, including partial transparency and page-boundary
source/destination pointers. The row-preparation matrix is unchanged at
1,169,416 cycles over 1,800 cases. This optimization changes drawing overhead,
not the amount of graphics data transferred.

Matched 48-evaluation native traces include raster interruptions, bus waits,
music and effects. Timings stop at the verified render return. Movement/camera
have 26 actual compositions plus 22 cached swaps; the other workloads compose
all 48 calls. Composition means exclude cached swaps.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 19.292 ms | 18.869 ms | 27.079 ms | 26.996 ms | 2 to 1 / 26 |
| wound | 16.080 ms | 15.926 ms | 27.312 ms | 31.374 ms | 3 to 4 / 48 |
| camera-live | 18.644 ms | 19.289 ms | 19.937 ms | 30.681 ms | 0 to 2 / 26 |
| poses | 23.169 ms | 22.569 ms | 30.207 ms | 30.065 ms | 28 to 26 / 48 |

Movement and pose-changing means improve, but the camera workload regresses
and the wound maximum rises. The combined number of late compositions remains
33 / 148. The 2.90% instruction saving is repeatable in the isolated span
matrix; the native results remain mixed as calls cross raster interruptions.

**Rendering every changed frame within 20 ms remains unfinished.** Raster
phase and audio servicing affect individual calls, so these finite emulator
traces do not establish a hardware deadline guarantee. Simulation remains
nominally 50 Hz.

Flash falls by 16 bytes to 61,416 / 61,440, leaving 24 application bytes free.
Static SRAM remains 3,601 / 4,096; SPI reservations remain 130,928 / 131,072.
Native validation passes all 113 gameplay/render fixtures, all 24 complete SFX
DAC comparisons and all five stages in both buffers at three camera anchors.
Music/effect underruns and raster misses are zero. The separate 12-composition
music-plus-two-looping-effects trace has an 8.951 ms maximum service gap, with
no underruns; this does not bound physical SD latency. All 56 scanout cases
retain exact SPI and DAC timing. Five settled rollback checks and synchronized
Back/Quit pass; local Back restores the exact battle and blood. Native stack
margin remains 175 bytes (320 used), and both online consoles retain 202 bytes
(293 used). These fixtures do not establish full-match fidelity or hardware
timing.

Graphics, sound/music banks, SID producer, original `Barbarian.c`, gameplay
rules and rollback state are unchanged. Public build 19 is unchanged.

Exact-ROM validation, stack observations, audio stress and rollback evidence
are frozen by `tools/summarize_palette_cursor.py` under
`build/asm-palette-evidence` and summarized in `build/asm-palette-summary.json`.

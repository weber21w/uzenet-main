# Buffered SD read window (local)

Buffered reads now call `AudioBusWait(768)` instead of reserving 2,048 byte
units. The guard blocks through sync pulse 198 rather than 218, admitting
commands twenty scanlines later in the pre-render blanking interval, about
1.27 ms. Null-buffer forwarding retains the old 2,048-unit guard.

The independent late-token test is unchanged: a token received during pulses
61 through 197 is rejected before copying the sector. Commands that start too
late therefore still abort, deselect the card, service audio and retry. The
eight-attempt limit, full-sector drain, SPI clock, raster guard implementation,
interrupt behavior and file data are unchanged. This changes command admission,
not which late data packets are accepted.

The linked SD model passes 228 reads against the previous ROM, including
512-byte transfers, offsets through 511, delayed tokens, command errors and
retry exhaustion. It models 17-cycle SPI completion, synthetic 500-cycle HSync
interrupts and 128-line scanout stalls. Both ROMs produce exact requested bytes,
drain complete sectors and preserve the AVR ABI, with no raster collisions.
Another 100 linked prefix cases verify both guard arguments, including the
unchanged null-buffer policy. This synthetic timing test supplements native
tests; it does not prove all physical card timings.

Real emulator probes pause at a music-file read and normalize only sync phase
and pulse at its SD guard. All six positions return exact file bytes with no
raster misses. These are controlled transaction measurements, not FPS tests.

| Starting pulse | Previous guard time | Current guard time |
| --- | ---: | ---: |
| 208, newly available window | 9.706 ms | 0.001 ms |
| 199, newly available window | 9.126 ms | 0.001 ms |
| 198, still excluded | 9.070 ms | 9.070 ms |
| 219 / 55 / 252, already available | about 0.001 ms | about 0.001 ms |

The matched 48-evaluation render traces include raster interruptions, music and
bus waits, and stop at the verified render return. Movement/camera each have
26 compositions plus 22 cached swaps; wound and pose changes compose all 48.
Composition means exclude cached swaps.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.869 ms | 18.890 ms | 26.996 ms | 25.990 ms | 1 to 1 / 26 |
| Wound | 15.926 ms | 16.217 ms | 31.374 ms | 28.276 ms | 4 to 4 / 48 |
| Camera offsets | 19.289 ms | 18.534 ms | 30.681 ms | 19.777 ms | 2 to 0 / 26 |
| Pose changes | 22.569 ms | 22.923 ms | 30.065 ms | 30.578 ms | 26 to 29 / 48 |

The largest measured call falls from 31.374 to 30.578 ms and camera rendering
improves, while wound/pose means regress. Late compositions total 34 / 148
versus 33 / 148. The controlled probe establishes the removed SD wait; the
whole-frame result remains mixed. **Every changed frame within 20 ms remains
unfinished.** Simulation remains nominally 50 Hz.

Native validation passes all 113 gameplay/render fixtures and all 24 complete
SFX DAC comparisons. All five stages match in both buffers at three camera
anchors. Music/effect underruns and raster misses are zero. The separate
12-composition music-plus-two-effects trace has a 9.021 ms maximum audio service
gap with zero underruns. Five settled rollback checks and synchronized Back/Quit
pass, and local Back restores the exact battle and blood. All 56 scanout cases
retain the previous SPI and DAC timing. These tests do not establish full-match
fidelity or a physical SD-card latency bound.

The conditional guard uses 24 additional flash bytes: 61,440 / 61,440, with no
application flash left. Static SRAM stays at 3,601 / 4,096; SPI reservations stay
130,928 / 131,072. The SD function's stack frame grows by two bytes; native stack
margin is 173 bytes, with 322 observed used. Online observations are frozen in
the summary. Graphics, sounds, SID synthesis, original `Barbarian.c`, controls
and rollback state are unchanged. Public build 19 remains unchanged.

Exact-ROM proofs and source fingerprints are collected by
`tools/summarize_sd_window.py` in `build/sd-window-summary.json`, with frozen
reports under `build/sd-window-evidence` and the candidate under
`build/sd-window-artifacts`.

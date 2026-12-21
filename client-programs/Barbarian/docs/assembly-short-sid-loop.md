# Short SID sample loop (local)

`SidRender` keeps its pulse path in the sample loop and places triangle/saw
arithmetic in a separate assembler subsection. A high pulse falls directly into
the next voice instead of jumping over the other waveforms. The smaller loop
also permits one conditional backward branch in place of a conditional exit
plus an unconditional jump. Triangle/saw scaling adds the doubled multiply-high
byte directly from r1, then clears r1, removing a redundant register move.
Interrupts remain enabled, and the existing interrupt prologues preserve r1.

The independent linked-instruction suite checks 10,800 cases and 252,004
samples, including arbitrary waveform control bits, volume/frequency edges,
500 split batches and 1,600 states from each complete catalog score. Output
bytes, all six phase bytes, pending half-nibbles, untouched memory and the AVR
calling convention remain exact. The three catalog groups use 7.78%, 7.88% and
7.85% fewer modeled cycles. Random pulse cases improve 7.33%; random mixed
waveforms regress 0.77% because their cold paths need a return jump. These are
synthesis costs, not percentages of total frame time. The model omits the final
RET equally from both versions.

The six-byte repair-span threshold remains unchanged. A ten-byte trial produced
identical timed render cycles and payload counts in all four matched workloads.
An eighteen-byte trial reduced wound spans from 3,488 to 3,176 but increased
combined foreground SPI payload from 78,516 to 88,700 bytes, about 13%. Its wound
mean rose from 16.376 to 16.399 ms, with eight calls over 20 ms instead of seven.
Its lower pose mean came without fewer composition spans and does not establish
a useful pose optimization. Both trials are preserved under `build/asm-merge-*`;
neither threshold change is in the final firmware. The span fixture now derives
the current threshold from the retained C reference and accepts a separate
baseline threshold, comparing each binary against its own independent oracle.

The final matched render measurements below include interrupts, raster waits
and music refill. They stop at the verified render return. Cached framebuffer
swaps are excluded from composition means. Layout and scheduling changes can
move individual calls across a raster interruption; these finite traces are
not worst-case hardware guarantees. **Changed-frame rendering within 20 ms
every time remains unfinished.**

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 19.037 ms | 19.292 ms | 27.168 ms | 27.079 ms | 1 to 2 / 26 |
| wound | 16.376 ms | 16.080 ms | 31.416 ms | 27.312 ms | 7 to 3 / 48 |
| camera-live | 18.954 ms | 18.644 ms | 27.219 ms | 19.937 ms | 1 to 0 / 26 |
| poses | 23.250 ms | 23.169 ms | 30.265 ms | 30.207 ms | 28 to 28 / 48 |

Wound/camera means improve in these traces; movement becomes slower. Pose
changes improve only 0.35%, with a small maximum reduction. The unchanged drawing
work and varying raster interruptions make this a mixed frame-time result.

The separate 12-call stress trace runs music plus both real looping ADPCM effect
lanes. It has zero music/effect underruns and a maximum audio service gap of
9.116 ms. This does not bound physical SD-card latency. Scanout still matches
the preceding ROM's SPI and DAC timing in all 56 cases. The six-byte merge
routine passes 12,000 cases with identical paint calls and CPU costs to the
preceding assembly.

Flash falls from 61,440 to 61,432 bytes, leaving eight application bytes free.
Static SRAM remains 3,601 / 4,096 and SPI reservations 130,928 / 131,072.
The native suite passes all 113 gameplay/render fixtures and all 24 complete
SFX DAC comparisons, with zero music/effect underruns and raster misses.
Native stack margin remains 175 bytes (320 observed used); both online consoles
retain 202 bytes (293 used). Five settled rollback checks and synchronized
Back/Quit pass, and local Back restores the exact frozen battle and blood.
These fixtures do not establish full-match fidelity or hardware timing.
The exact-ROM evidence is collected by `tools/summarize_shortloop.py` in
`build/asm-shortloop-summary.json` and `build/asm-shortloop-evidence`.
Packed graphics, sound/music assets, original `Barbarian.c`, compositor geometry,
rollback state and controls are unchanged. Public build 19 remains unchanged.

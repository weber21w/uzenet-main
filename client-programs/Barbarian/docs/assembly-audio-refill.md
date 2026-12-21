# Assembly audio refilling (local, unpublished)

The compressed effect FIFO producer now runs in `platform/audio_refill.s`.
Calls with no pending effect bytes check music readiness without saving any
registers. Calls that fill effect buffers save ten registers and allocate no
local stack frame. The preceding C routine saved eighteen registers and an
eight-byte local frame before determining whether work was needed.

The producer preserves both 96-byte lanes, the 32-byte free-space threshold,
32-byte maximum bursts, wraparound, repeats and EOF ordering. It fills bytes
before publishing each new head. Every transfer still calls `AudioBusWait`
and uses `walk_busy`; the new assembly introduces no interrupt exclusions.
The shared producer state has explicit C linkage so compiler optimizations
preserve writes that the assembly reads. The host C implementation remains
the independent producer reference.

SID readiness checks use the original enabled/busy/fault and 160-byte queued
PCM threshold. Work tail-calls the existing C music refiller. The packet reader,
synthesizer, mixer, gains, effect bank and all packed assets are unchanged.
The mixer still meets its 240-cycle HSync budget.

`tests/check_audio_refill_asm.py` compares the actual linked new instructions
against the previous linked AVR C and an independent FIFO oracle. Its 10,624
cases include all 9,216 head/tail combinations, short looping clips, EOF,
both lanes, 384 simulated consumer interleavings and 640 SID readiness cases.
All memory, SPI bursts, wait sizes, head publication and music-work handoffs
match; the AVR ABI is preserved. SPI-call stubs clobber caller-saved registers.
The test model additionally supports physical stack writes for the old GCC
prologue/epilogue.

Returning idle calls take about 22 instruction cycles instead of 293 in that
fixture. The mixed pending-effect workload uses about 15% fewer producer cycles.
These include the outer `RET`; actual SPI/raster/IRQ execution and the 65 SID
work handoffs are excluded from unit timing. The slow SID body is verified
separately by native playback and music-underrun checks.

Matched actual-AVR traces contain 48 render calls after two warmups, in the
same workload order as build 17. Actual `ComposeSpan` entries identify fresh
composition; cached swaps are excluded from means:

| Workload | Build 17 mean | Current mean | Composed / cached swaps |
| --- | ---: | ---: | ---: |
| Moving fighters | 21.173 ms | 20.481 ms | 26 / 22 |
| Sword wound | 18.906 ms | 18.523 ms | 48 / 0 |
| Living fighters with camera offsets | 21.087 ms | 20.387 ms | 26 / 22 |
| Controlled pose changes | 28.598 ms | 27.732 ms | 48 / 0 |

These improve about 2–3.3%. Durations include interrupts, audio, raster/SPI
guards and publication waits. They do not establish steady fresh 50 Hz drawing.

Flash grows 32 bytes to 61,416 / 61,440, leaving 24. Static SRAM remains
3,620 / 4,096, and SPI reservations remain 130,441 / 131,072. No buffers were
added. The public build 17 ROM has not been changed.

Final matching-ROM evidence is collected in `build/asm-refill-render-summary.json`
by `tools/summarize_asm_refill.py`.

The final ROM passes 113 actual-AVR gameplay cases, menus/HUD, all five stage
pixel comparisons, deaths/head/gnome/drag/endings and blood cleanup. All 24
complete DAC waveforms match across both effect lanes. Five settled two-console
checks and 864 mixer paths pass. The host producer reproduces all 202,436 decoded
effect samples; the compositor passes its 4,800 instruction/pixel cases.

The native stack watermark improves from 328 bytes used / 148 untouched to
299 / 177. No raster misses or music/effect underruns were observed. The linked
headroom check covers 34,560 sampled paths and proves a 24..229 DAC bound across
all 16,777,216 production input triples, with saturation under deliberate
overdrive. Physical hardware was not tested.

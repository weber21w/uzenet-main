# SID production assembly pass (local)

`SidRender` now computes the negative sum of the three voice levels once per
batch. Each pulse voice adds twice its level only above the pulse threshold;
triangle and saw voices add their scaled contribution to the same baseline.
The arithmetic and rounding match the previous per-voice subtraction exactly.
The AVR T flag retains the pending-nibble state, removing the per-sample test
of a separate register. The raster/audio interrupt preserves SREG. Frequencies,
waveforms, sample rate, gains, mixer saturation and score data are unchanged.

The SID control-byte reader is now assembly. An SRAM-buffer hit is a leaf with
no saved registers. Refill uses its existing count and tail state across
ABI-clobbering bus calls, retaining the exact 32-byte burst limit, ring-end
clamp, empty-buffer fault behavior and tail publication order. The build checks
that the 1,024-byte SPI control ring fits one bank. Raster exclusion and SD
retry rules are unchanged. The C reader remains the independent host oracle.

The SD staging buffer grows from 64 to 96 bytes. Its refill threshold and burst
limit use the same buffer size, reducing repeated sector reads without borrowing
from either live sprite cache. This costs 32 additional static SRAM bytes. In
matched 96-render pose traces against the intermediate 64-byte assembly build,
`SidDiskRead` calls fall from 44 to 32 and actual `disk_readp` entries from 50 to
38. Pose mean improves from 23.607 to 23.469 ms in this separate trace, while
its maximum increases from 30.785 to 32.915 ms and 67 calls exceed 20 ms in both.
Those results demonstrate less SD work, not a lower worst-case bound.

The linked-instruction checks cover:

- 10,800 synth cases and 252,004 samples, with whole-memory and ABI comparisons
  against arithmetic and the preceding AVR kernel. These include all waveform
  combinations, volume extremes, full 16-bit phase increments, page crossings,
  and 500 split batches with odd/even nibble carry. Sampled real states from all
  three scores use about 10.9% fewer modeled synth cycles.
- 9,744 reader cases, including every ring tail, all buffered positions,
  page/ring boundaries and empty reads. Memory, SPI bursts and publication order
  match the preceding AVR C exactly. Buffered entry through RET is 38 to 19
  cycles, excluding caller CALL and interrupts. The raw model counters report
  34 to 15 because their stop omits the final RET; the reduction is 19 cycles.
- All three complete control streams through two loops each: 394,988 packet
  comparisons, including a simulated 100 ms SD outage, ring wrap, temporary
  disk-busy responses and FAT callback reentry. This is a host producer check;
  the separate linked synth/reader checks verify the new assembly.

Matched 48-evaluation traces include real interrupts, audio production and SPI
waits, and stop at the verified render return. Composition means exclude cached
swaps; movement/camera have 26 compositions and 22 cached swaps, while wound and
pose changes compose all 48 calls.

| Workload | Before mean | Current mean | Before maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Movement | 19.292 ms | 19.019 ms | 26.528 ms | 27.181 ms | 2 to 1 / 26 |
| Wound | 16.456 ms | 16.376 ms | 28.915 ms | 31.416 ms | 8 to 7 / 48 |
| Movement with camera offsets | 19.652 ms | 18.954 ms | 27.170 ms | 27.226 ms | 2 to 1 / 26 |
| Pose changes | 23.882 ms | 23.588 ms | 33.032 ms | 30.316 ms | 28 to 31 / 48 |

All four composition means improve. The pose maximum falls, but its count of
calls over 20 ms increases. Movement, wound and camera maxima also rise.
**20 ms on every changed frame remains unfinished.** Simulation remains 50 Hz.

`tools/profile_render.py --capture-evaluation poses:46` also records a single
render's instruction costs without resetting aggregate counters. It subtracts
paused before/after counter snapshots and checks that their sum equals the
entire timed call. The previous 33.032 ms spike takes 21.275 ms in this build.
The previous call spans two scanouts (369,152 cycles in the pixel kernel); the
new call spans one (184,576 pixel cycles). The previous call also spends
55,603 cycles in `AudioBusWait` and 26,948 in `disk_readp`, plus synthesis and
the rest of scanout/audio. The newer call has a different queue/raster phase.
Its improvement is not all direct assembly-cycle savings, and it does not
establish a hardware worst-case bound.

The separate pose stress trace runs SID with both real effect lanes looping.
It measures a 9.061 ms maximum audio-service gap and zero music/effect
underruns. Its maximum render is 29.324 ms. It is a stepped emulator measurement,
not a bound on physical SD latency.

The full native suite passes 113 gameplay/render fixtures, menus, all eight enemy
palettes, both endings, smooth dragging and both debug-decapitation directions.
All 24 complete SFX waveforms match actual DAC output, with neutral tails. All
five stages match expected framebuffer pixels at three camera anchors. Raster
misses and audio underruns are zero. Local Back restores the exact frozen frame;
two consoles pass five settled rollback checks and synchronized Back/Quit.
The native stack watermark leaves 175 bytes untouched (320 observed used).
The online watermark leaves 202 bytes on both consoles (293 observed used).
These tests do not establish full-match fidelity or physical-hardware timing.

Flash falls from 61,436 to 61,428 / 61,440 bytes. Static SRAM grows from 3,569 to
3,601 / 4,096, and SPI reservations remain 130,928 / 131,072. No sprite/compositor, gameplay,
packed graphics, sound-bank or music-stream data changes are included. Public
build 19 is unchanged. Exact-ROM evidence is collected by
`tools/summarize_sid_assembly.py` in `build/asm-sid-summary.json` and frozen under
`build/asm-sid-final-evidence`. Hardware and Internet conditions remain untested.

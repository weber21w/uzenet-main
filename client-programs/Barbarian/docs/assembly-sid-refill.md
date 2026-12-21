# Assembly SID foreground producer (local)

The complete AVR SID refill routine now runs in `platform/sid_refill.s`.
It replaces the remaining C SD staging, control-packet application and PCM
queue management. `platform/sid.inc` retains the host C reference. The existing
SID sample renderer, interrupt mixer, gains and music data are unchanged.

The producer keeps the original 96-byte disk staging buffer, 1,024-byte SPI
control ring, 32-byte control read buffer, 192-byte PCM ring, 160-byte low-water
threshold and 32-sample synthesis limit. It preserves loop markers, parameter
masks, partial nibbles, file/ring wrap, read-failure behavior and busy gates.
Each chunk is complete before its queue head is published. Raster waits and
the SD late-token cutoff are unchanged. No graphics scratch is borrowed.

Idle gates now return before saving registers. Active work saves eight
registers, allocates no local frame and retains byte-sized PCM counters across
calls. Packet masks and parameter cursors remain in preserved registers, and
four-byte file arithmetic is limited to the SD path. The assembly adds no
interrupt masking. Its linked routine is 774 bytes versus 852 for the old C;
including linker relaxation, the complete application frees 84 flash bytes.

`tests/check_sid_refill_asm.py` executes both linked implementations against an
independent state/PCM oracle. All 1,744 cases match application SRAM, SPI data,
call order and PCM output. Coverage includes PCM/ring boundaries, short and odd
batches, empty control data, read failures, loop markers, ignored mask bit 15,
counter wrap, consumer progress and 35 real nested producer calls during
blocking disk callbacks. Eighty cases execute the real linked sample renderer
as well. Bus callbacks clobber every caller-saved register; the AVR ABI holds.

The 1,200-case mixed workload uses 2,017,065 foreground instruction cycles
versus 2,225,477, a 9.36% reduction. None of the 1,744 cases is slower. Bus and
IRQ time are excluded; most sample-render calls are modeled separately, so
this is a producer-control result, not a complete audio or frame speedup.
The host C stream reference also passes 394,988 catalog packet comparisons,
two complete loops per score, simulated 100 ms SD outages and callback reentry.

Matched emulator traces stop at the verified render return, after two warmups
and 48 evaluations per workload. Means exclude cached back-buffer swaps.

| Workload | Previous mean | Assembly mean | Previous maximum | Assembly maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.890 ms | 18.592 ms | 25.990 ms | 19.807 ms | 1 to 0 / 26 |
| Wound | 16.217 ms | 16.201 ms | 28.276 ms | 28.223 ms | 4 to 4 / 48 |
| Camera offsets | 18.534 ms | 18.560 ms | 19.777 ms | 19.791 ms | 0 to 0 / 26 |
| Pose changes | 22.923 ms | 22.941 ms | 30.578 ms | 30.380 ms | 29 to 29 / 48 |

Late compositions fall from 34 to 33 / 148. Movement improves while the other
means change little; raster and SD phase still dominate some calls.
**Every changed frame within 20 ms remains unfinished.** Simulation remains
nominally 50 Hz. These emulator traces do not establish hardware card latency.

Native validation passes all 113 gameplay/render fixtures and 24 full SFX DAC
comparisons, with no music/effect underruns or raster misses. All five stages
match in both buffers at three camera anchors. Menus, endings, dragging,
enemy palettes, decapitation and motion checks pass. Five settled online
rollback checks and synchronized Back/Quit pass; local Back preserves the
exact battle image and blood. All 56 scanout comparisons retain exact SPI/DAC
timing. The separate 12-composition music-plus-two-effects run has a 9.040 ms
maximum audio service gap and no underruns.

Flash is 61,356 / 61,440, leaving 84 bytes. Static SRAM remains 3,601 / 4,096;
SPI reservations remain 130,928 / 131,072. Both online observations retain
200 bytes of untouched stack margin. Native margin remains 173 bytes, with
322 observed stack bytes used. Canonical `Barbarian.c`, gameplay and packed assets
are unchanged. This build is local; public build 19 remains unchanged.

`tools/summarize_sid_refill.py` records source hashes and freezes the reports
under `build/asm-sid-refill-evidence`, with a complete candidate snapshot under
`build/asm-sid-refill-artifacts`. The summary is
`build/asm-sid-refill-summary.json`.

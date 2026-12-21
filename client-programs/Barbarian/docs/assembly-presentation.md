# Assembly projection, smoothing and sprite submission (local)

`platform/presentation.s` replaces the AVR C coordinate projection,
horizontal/axis smoothing and sprite submission helpers. All four are leaves:
they save no registers on the stack, call no other functions, and use no IO,
SPI or interrupt exclusions. Shared clamp/store code keeps the motion routines
compact. Host C implementations remain available as readable references.

Projection preserves the preceding AVR binary's signed 16-bit wrapping and
division toward zero. An exact reciprocal multiplication replaces general
division by three. Walking uses exact byte division by five, bounded 16-bit
steps and the original snap/group rules. Axis smoothing retains the 512-unit
threshold; walking retains 256. Sprite submission preserves the previous edge,
height, frame-index and four-actor tests, including its existing unsigned-y
comparison. No gameplay coordinates, collisions or snapshot fields change.

The state shared with assembly has explicit external C linkage, with zero
initializers preserving its existing SRAM placement. This keeps compiler
optimization aware of external reads/writes. The initial candidate used static
linkage; correcting it leaves generated instructions and RAM addresses
unchanged. Only four compatibility identity bytes and four ROM checksum bytes
change. Initial artifacts and reports remain archived; final checks use the
corrected ROM.

`tests/check_presentation_asm.py` passes 94,728 linked cases. Every one of the
65,536 projection inputs matches the preceding AVR C and independent integer
math. Another 7,000 axis, 8,192 walking and 14,000 sprite cases cover thresholds,
signed wrap, all walking-state bytes, both players, zero/large tick counts,
page boundaries, edge clipping and sprite capacity. All results, complete SRAM
and the AVR ABI match. Execution auditing rejects stack operations, calls,
interrupt exclusions and IO in the new leaves. No tested helper case is slower.

| Helper workload | Cases | Previous cycles | Assembly cycles |
| --- | ---: | ---: | ---: |
| Coordinate projection | 65,536 | 16,733,648 | 2,883,584 |
| Axis smoothing | 7,000 | 610,858 | 374,252 |
| Walking, standalone C reference | 8,192 | 1,703,148 | 540,764 |
| Sprite submission | 14,000 | 396,000 | 147,364 |

The walk reference is compiled from the saved original function because that
routine was previously inlined. Its cycle total is not the old renderer's
inlined cost. These focused totals exclude IRQs and the final RET equally.

Matched real-emulator instruction profiles also show a saving at the actual
call sites. Across 48 pose evaluations, the render entry, four helpers and
8/16-bit division routines use 70,579 cycles versus 119,814, about 0.036 ms
saved per evaluation. This grouping excludes other callees, shared stack
prologues/epilogues and IRQ work. It does not establish complete frame savings.

Whole-render traces stop at the verified render return after two warmups and
48 evaluations per workload. Composition means exclude cached swaps.

| Workload | Previous mean | Assembly mean | Previous maximum | Assembly maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.856 ms | 18.753 ms | 26.768 ms | 26.818 ms | 1 to 1 / 26 |
| Wound | 16.146 ms | 16.091 ms | 28.157 ms | 28.115 ms | 4 to 4 / 48 |
| Camera offsets | 18.836 ms | 18.795 ms | 26.782 ms | 26.809 ms | 1 to 1 / 26 |
| Pose changes | 22.335 ms | 22.818 ms | 30.281 ms | 30.316 ms | 26 to 28 / 48 |

The first three means improve slightly, while pose changes become slower and
late compositions rise from 32 to 34 / 148. The pose trace crosses 67 scanouts
versus 64; the other counts are unchanged. The CPU improvement is retained,
but raster/SD phase still dominates complete calls. **Consistent 20 ms drawing
remains unfinished.** Simulation remains nominally 50 Hz. No physical-card
latency bound or complete-match timing guarantee is claimed.

Native checks pass 113 gameplay/render cases and all 24 complete SFX DAC
comparisons. Five stages match in both buffers at three camera anchors; menus,
endings, motion, blood, dragging, palettes and decapitation pass. No raster
misses or music/effect underruns occur. Five settled rollback checks and shared
Back/Quit pass, and local Back preserves the battle and blood. All 56 scanout
cases retain exact SPI/DAC timing. The music-plus-two-effects stress trace has
a 9.044 ms maximum audio service gap with no underruns. Native stack margin
remains 184 bytes (311 observed used); both online margins remain 211 bytes.

The host motion harness was stale after prior HUD/scrolling additions; its
missing globals and graphics stub are repaired. It passes 21,046 immutable
gameplay-state renders with sanitizer checks. The four helper bodies in the
host reference are unchanged.

Flash uses two additional bytes: 61,258 / 61,440, leaving 182. Static SRAM stays
3,601 / 4,096 and SPI reservations stay 130,928 / 131,072. Packed assets and
canonical `Barbarian.c` remain unchanged. This build is local; public build 19
remains unchanged.

`tools/summarize_presentation.py` freezes exact-ROM evidence and source hashes
in `build/asm-presentation-summary.json` and `build/asm-presentation-evidence`,
with the ROM, changed sources and standalone C reference under
`build/asm-presentation-artifacts`.

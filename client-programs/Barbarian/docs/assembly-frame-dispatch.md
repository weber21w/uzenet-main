# Assembly frame compositor dispatch (local)

`platform/compose_frame.s` replaces the remaining AVR C `Compose` routine.
It controls frame retention, cache selection, damage setup, row iteration and
history commit. The existing row decoder, span sorter, pixel/blade painter,
SPI guards and audio producer are unchanged. The complete host C compositor
remains available in `platform/compositor.inc` as the reference.

The assembly retains the row buffers and several helper arguments across
calls, avoiding repeated pointer construction. It initializes cursor storage
after the retained-frame return, and copies at most 24 history bytes directly.
It keeps the same helper call order, four-row audio cadence, HUD skips,
six-byte merge gap and full/partial blood repair decisions.

Both implementations use GCC's shared register/stack prologue and epilogue.
The standard brief stack-pointer guard is retained; no additional interrupt
exclusions are introduced. Local storage falls from 53 to 42 bytes. Including
18 saved registers, the focused model observes 71 versus 60 explicit stack
bytes; return addresses and called helpers are measured separately natively.
The linked routine shrinks from 636 to 562 bytes. Including linker relaxation,
the application frees another 100 flash bytes, leaving 184.

`tests/check_compose_frame.py` compares both linked implementations against an
independent frame-control oracle. All 2,000 cases and 116,540 row calls match
helper arguments/order, cursor progress, application SRAM, returns and the
AVR ABI. Cases cover both buffers, zero through four actors, clamped excess
counts, cache-size changes, retained/no-change returns, empty/reversed ranges,
all HUD rows, partial blood and full blood repair, scrolling and endings.
Callbacks clobber all caller-saved registers, and stack addresses cross pages.

| Control-only workload | Cases | Previous cycles | Assembly cycles |
| --- | ---: | ---: | ---: |
| Retained frame | 118 | 22,370 | 16,824 |
| No row dispatch | 647 | 262,534 | 240,987 |
| Row dispatch | 1,235 | 9,044,284 | 6,956,684 |

Row-dispatch overhead falls about 23.08%; no case is slower. Helpers, SPI and
interrupt work are stubbed in this test, so this percentage does not describe
the complete renderer.

Matched emulator traces include interrupts, audio and raster/SD waits and stop
at the verified render return. Each workload has 48 evaluations after two
warmups. Composition means exclude cached back-buffer swaps.

| Workload | Previous mean | Assembly mean | Previous maximum | Assembly maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.592 ms | 18.856 ms | 19.807 ms | 26.768 ms | 0 to 1 / 26 |
| Wound | 16.201 ms | 16.146 ms | 28.223 ms | 28.157 ms | 4 to 4 / 48 |
| Camera offsets | 18.560 ms | 18.836 ms | 19.791 ms | 26.782 ms | 0 to 1 / 26 |
| Pose changes | 22.941 ms | 22.335 ms | 30.380 ms | 30.281 ms | 29 to 26 / 48 |

Pose-changing means improve about 2.64% and late compositions total 32 / 148
versus 33 / 148. The pose trace crosses 64 scanouts versus 67; movement and
camera each cross 27 versus 26. Movement and camera both gain a roughly
26.8 ms outlier, so the result is mixed. This pass is retained for lower
dispatch cost, smaller stack/flash use and better heavy-pose timing.
**Consistent 20 ms drawing remains
unfinished.** Simulation remains nominally 50 Hz.

Native verification passes 113 gameplay/render cases, 24 complete SFX DAC
comparisons, all five stages in both buffers at three camera anchors, menus,
endings, motion, dragging, palettes, blood and decapitation. Music/effect
underruns and raster misses are zero. Five settled rollback checks and
synchronized Back/Quit pass, and local Back preserves the exact battle and
blood. All 56 scanout cases retain exact SPI/DAC timing. A separate 12-frame
music-plus-two-effects run has a maximum 9.073 ms audio service gap with no
underruns. Two initial Windows emulator checks timed out during startup around
a long host/tool stall; their logs are preserved and subsequent runs pass.

The host C reference passes sanitizer checks over 16,416 sprite cases, 2,736
blade cases, 600 foreground cases and 8,640 wound histories. Static SRAM stays
3,601 / 4,096 and SPI reservations stay 130,928 / 131,072. Online stack margins
improve from 200 to 211 bytes. Native margin improves from 173 to 184 bytes,
with 311 observed stack bytes used versus 322.
Packed assets and canonical `Barbarian.c` remain byte-identical to the prior
build. This build is local; public build 19 remains unchanged.

`tools/summarize_compose_frame.py` freezes exact-ROM reports and source hashes
in `build/asm-frame-summary.json` and `build/asm-frame-evidence`, with the
complete candidate and changed sources in `build/asm-frame-artifacts`.

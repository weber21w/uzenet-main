# Iteration 49: motion timing and stable presentation

Build 2 used one aligned sprite tile per ball and waited for a peer input grant
before every physics step. Its eight-pixel visual grid and 60 Hz simulation
assumption made motion visibly coarse and slow. Redrawing ordinary rail/felt
tiles before replacing them with the pocket tiles also exposed intermediate
backgrounds on video fields crossed by game work.

The regular balanced and Uzenet profiles now allocate 32 internal RAM tiles.
The cue and moving balls receive first admission at integer pixel positions.
When a crowded table exceeds that budget, a stable admission order aligns one
axis, then both if necessary, to keep balls visible. This avoids the former
global eight-pixel snapping; crowded breaks can still need alignment. The same
seven-pixel artwork and eight stripe/four spot appearances remain in use.

Sprite descriptors are staged separately and committed in the pre-VSync
callback. The stock Mode 13 compositor rebuilds RAM tiles only after a completed
frame is committed, preserving the previous image during long game work.
The game supplies that VSync scheduling wrapper; shared kernel files are
unchanged. A bitset makes RAM-cell occupancy checks constant time. The table
map writes each cell's final tile directly, including every pocket assembly.

Physics uses a capped 30 Hz timestep, with elapsed video fields credited toward
the next deadline. Online physics advances in bounded blocks of eight ticks
using agreed input levels, with no repeated button edges or predicted input.
Setup and pause transitions still use peer grants, and a checksum fences every
64 simulation ticks, including the remaining block length.

The fixed square root uses exact 32-bit digit arithmetic instead of 64-bit
operations. Bounded vector division also matches the original fixed-point
quotient exactly. Resting pairs and resting-ball damping skip unnecessary work.
Ordinary rolling texture rotation uses Q2.13 arithmetic with a full-precision
fallback for large angular displacements; this visual state does not drive
collisions. Tests compare it with the original rotation routine.

Controller-only AVR benchmarks, measured in emulated 60 Hz video fields:

| Local break | Build 2 | Iteration 49 |
| --- | ---: | ---: |
| Power 70 | 628 fields / 10.47 s | 308 fields / 5.13 s |
| Power 220 | 1,460 fields / 24.33 s | 600 fields / 10.00 s |

The benchmark samples completion in 16-field blocks, so timing resolution is
about 0.27 seconds. These are cycle-based emulator results, not a physical
hardware or Internet-latency benchmark. The motion clip samples two video
fields per frame and plays at 30 fps without speeding up the captured action.
All six pocket-core regions stayed unchanged across the weak-break recording.

The online build uses 59,098 program bytes and 3,660 static SRAM bytes, leaving
a 436-byte stack/headroom ceiling. A write watch guards 64 bytes immediately
above static data after cartridge startup. All assets remain in one padded
61,992-byte `.uze`, including its 40-byte packrom dependency manifest.

The full guarded online run completed 78 controller-driven shots in the same
two AVR processes on `uzenet.us`. Both peers agreed on rack scores 0–1, 0–2,
then 0–3 with the match-over flag set. The first rack ended legally on the
called eight; the next ended on an early eight, and the final rack ended with
a foul on the eight. No network error or guard write occurred. Controller
planner updates reattached to the existing sessions without resetting either
cartridge. Deliberate fouls and placement searches exercised rule transitions;
the driver never wrote ball positions, scores or game state.
The two final screenshots are pixel-identical outside the P1/P2 footer glyph.

See the [complete receipt](validation/iteration49_uzenet_full_match.json),
[P1 result](previews/iteration49_full_match_p1.png),
[P2 result](previews/iteration49_full_match_p2.png), and
[motion clip](previews/iteration49_motion.mp4). Host physics/rules/rendering,
exact-math and rotation tests, network/block/pause-edge tests and packaging
checks passed. The local balanced profile also passed a guarded full-power
break (53,388 program bytes, 3,415 static SRAM bytes).

Tested online cartridge SHA-256:
`fd69052f1f2e9d34a44741170daf6b739bdc249415dd6251feeaa1a5862fcebe`.

Build 3 is [published on uzenet.us](https://uzenet.us/roms.html#uze8ball).
The [catalog download](https://uzenet.us/api/roms/43/download), static ROM,
receipt, timing data, images and motion clip were fetched over HTTPS and
matched their staged hashes. Earlier releases remain in history and unrelated
download cards are unchanged. Temporary recovered test keys were deleted;
the existing development slots were not changed or revoked.

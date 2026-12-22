# Local build 108: player entry and menu transitions in assembly

`tools/native_frontend_lifecycle_avr.S` now implements score-recording guards,
score clearing, return to the title, attract-menu entry, normal game startup,
solo-network game-over restart, two-seat player initialization, and late join.
These paths use the ordinary AVR ABI and preserve the original callback order.
The C bodies remain available for host builds and behind
`JOUST_C_FRONTEND_LIFECYCLE_REFERENCE` for comparison.

The assembly entry helper accepts the same two internal seat values, zero and
one. It records the previous score before replacing the seat, initializes lives,
death state, score and bonus thresholds, spawns the bird, clears fire debounce,
then updates score/life displays. Compile-time checks protect the shared score
and bonus layout and the upload-phase value used by late join. Pause timers
are restored before admitting a drop-in during upload. A solo network restart
keeps the existing room endpoint and starts a new game; a two-seat game ends
the network run before returning to the menu.

The eight assembly entry points occupy 400 bytes altogether; `AttractModeMain`
shares the title-return implementation. No permanent RAM is added. Compared
with build 107, the linked application recovers 134 bytes: 61,286 program
bytes, leaving 154 application flash bytes. The game retains 56 RAM tiles,
2,128 fixed SRAM bytes, and a 176-byte stack reserve. The appended audio and
SD high-score sectors are unchanged.

`tools/check_frontend_lifecycle_assembly.py` extracts all eight retained C
functions and compares their composed behavior against assembly on AVR.
It runs 8,192 cases with networking enabled and 8,192 without: 16,384 total.
Comparisons include all gameplay RAM, modes, menu options, input edges, network
state, return values, and callback arguments/order. Callbacks clobber caller
registers and deliberately alter timers, mode, debounce and score flags.
The worst online reference case falls from 519 to 494 cycles; the worst
offline case falls from 399 to 374. These include synthetic callback work,
not real SD/network transfer time.

The host frontend regression covers menus, late join, both-seat re-entry,
pause and two-player wave-20 attract at all four skills. Actual-ROM tests
exercise attract/high-score transitions, ordinary wave-one startup, paired
networking with late join and both-seat re-entry, BACK/QUIT, player names,
prediction isolation, SD sample loading and the synthesized fallback. The
video suite includes all 56 destination slots with both audio backends and
independent source-pixel checks. A separate complete offline ROM build also
passes. Stack canaries begin at application `main`, before SD/audio loading.

All 9,220 video fields pass with no sync failures, compositor overruns,
cadence misses, retained-image failures or source-pixel mismatches. Worst
preparation is 79,291 cycles; worst composition is 100,973. Peak stack remains
150 bytes with 26 untouched. The paired test matches 138 completed states at
178 steps per peer, passes both-seat re-entry and BACK/QUIT, and preserves
prediction isolation. Both peers retain the same 26-byte stack margin; UART
errors are zero and maximum scanline deviation is two cycles.

Evidence is recorded in `default/native/iteration238-verification.json` and
`default/native/iteration238-build108`. Menu painting, boot setup, score I/O
wrappers and the networking pump remain C. Shared kernel and firmware are
untouched. This is local build 108; published build remains 106. Physical
hardware has not been tested for this iteration.

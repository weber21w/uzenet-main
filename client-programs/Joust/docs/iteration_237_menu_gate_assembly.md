# Local build 107: menu state gate in standalone assembly

`FrontendFrameGate` now lives in `tools/native_frontend_gate_avr.S`. The C
implementation remains available on the host and behind
`JOUST_C_FRONTEND_GATE_REFERENCE` for comparison. The assembly handles title
controls and palette animation, high-score dismissal and initials input,
attract timeout, network lobby initialization, the late-join waiting countdown,
seat-specific re-entry, network quit, pause/resume, and the two-tick game pace.
The optional future leaderboard screen and offline compilation are retained.

Only two call-preserved registers hold the original seat edges. All external
callbacks use the ordinary AVR ABI. State and timers are read again at the
same callback boundaries as in C. The gate adds no SRAM. The existing player
initialization helper is exposed as `JoustFrontendEnterPlayer` and remains C;
the menu painter, score I/O, boot setup and networking pump also remain C.

The assembly gate occupies 768 bytes versus the former 806-byte C body.
The whole linked program grows from 61,298 to 61,420 bytes because helper
materialization and compiler optimization elsewhere change as well. There
are 20 application flash bytes free. This is an assembly conversion, not an
overall flash saving. It retains 56 RAM tiles, 2,128 fixed SRAM bytes and
176 bytes of stack. Appended audio and SD score sectors are unchanged.

`tools/check_frontend_gate_assembly.py` extracts the retained C gate and
compares it against assembly on the AVR emulator. It runs 16,384 cases in
each combination of networking enabled/disabled and future leaderboard UI
enabled/disabled: 65,536 cases total. Tests compare every gameplay RAM byte,
frontend mode, title option, consumed button edges, boolean return and callback
trace. Callbacks deliberately clobber caller registers and change relevant
mode/timer state. Cases cover button combinations, dead-seat re-entry,
timer wraparound, palette countdown values, skills and wait countdowns.

With the shipped network configuration, the largest harness call costs 7,373
assembly cycles versus 7,375 for C. The optional network leaderboard profile
is equal at 7,378. Offline maximums are 283/288 assembly versus 278/281 C,
respectively: a five-to-seven-cycle increase in those menu-only profiles.
These measurements include synthetic callback work and are not a claim of
large whole-frame speed gains.

The host frontend suite covers title controls, late join, both-seat re-entry,
pause and two-player wave-20 attract at all four skills. Actual-ROM tests
exercise idle title/high-score/demo transitions, normal wave-one startup,
paired late join, both players' BACK/QUIT, both-seat re-entry and prediction
isolation. Stack canaries cover the application from `main`, including SD
sample loading and the synthesized fallback. The full video suite and synth
full-pool case verify all 56 tiles, source pixels, stable 60 Hz output and
30 Hz game/composition cadence. A separate complete offline ROM build checks
the non-network linkage as well.

All 9,220 video fields pass without sync, cadence, retained-image, source-pixel
or compositor-overrun failures. Worst preparation is 79,747 cycles; worst
composition is 101,075. Peak observed stack use remains 150 bytes, leaving 26
untouched. The paired test matches 138 completed states at 178 steps per peer;
both consoles successfully re-enter both seats, use BACK/QUIT and preserve the
host's progress through late join. Neither console reports UART errors.

Evidence is in `default/native/iteration237-verification.json` and
`default/native/iteration237-build107`. Shared kernel and firmware remain
untouched. Build 107 is local development; published build remains 106.
Physical hardware has not been tested for this iteration.

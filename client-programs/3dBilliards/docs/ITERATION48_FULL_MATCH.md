# Iteration 48: complete online match validation

The full-match test uses two independent AVR emulator processes connected to
`uzenet.us:34567` with verified server TLS and existing development client
certificates. The default race is three racks. The driver reads game state to
choose shots and sends normal controller input; it never writes SRAM,
registers, ball positions or scores. Credentials stay outside the repository
and release assets.

`tools/test_uzenet_live_match.py` runs the cartridge and records every shot,
rack score and final result, with screenshots from both players. Its optional
unthrottled mode removes the emulator's display limiter for functional testing;
it does not measure real-time Internet playability. The host-only
`tools/match_driver_planner.c` searches shots through the same physics and
rules, then expresses its choices through controller input.
Build that host helper with `sh tools/build_match_planner.sh /tmp/planner.so`.
The `--scenario-racks` option first plays a normal legal clearance, then uses
deliberate low-power misses and early-eight losses to cover ball-in-hand, foul
rack endings, alternating breakers, score updates and the race limit. These
are controller-driven rule scenarios, with no game-state injection.

The deeper test exposed two gameplay faults:

* A fixed friction impulse could overshoot zero slip and reverse it on every
  step, keeping balls active indefinitely. Sliding friction now stops at the
  rolling constraint, rolling resistance preserves that constraint, and cloth
  friction brings grounded side spin to rest in finite time.
* First-hit legality used the number of remaining group balls after the shot.
  Pocketing the last group ball therefore caused a foul and blocked the normal
  transition to the called 8-ball. Resolution now accounts for group balls
  pocketed during the current shot when determining whether the shooter began
  on the eight. Clearing the last group ball is legal; clearing it and the eight
  in the same shot remains an early-eight loss.

The host suite includes finite-settling and last-group/early-eight regressions.
The protocol and packaging suite also passes. The network build uses 57,120
bytes of program memory and 3,410 bytes of static SRAM, leaving a 686-byte
stack/headroom ceiling. The release remains one 61,992-byte padded `.uze`,
including its 40-byte manifest through packrom's `dependency=` support.
The local balanced profile uses `-fno-tree-ter` with AVR-GCC 5.4 and fits in
60,370 bytes of program memory with its full sprite bank (3,166 bytes static
SRAM). The online profile's compiler options are unchanged.

The completed live run took 911.59 seconds with unthrottled emulation and
159,030 display fields. Both copies finished all 34 shots with no network
error and agreed on scores 1–0, 2–0, then 3–0 with the match-over flag set.
The first rack ended legally in the called bottom-left pocket after 29 shots;
the next two ended with the deliberate early-eight-loss scenarios. Periodic
checksum requests were observed in the receipt. Controller-driver updates
reattached to the same two emulator processes; neither cartridge was reset.

The [complete receipt](validation/iteration48_uzenet_full_match.json) contains
each shot and both final states. Final screenshots are saved for
[P1](previews/iteration48_full_match_p1.png) and
[P2](previews/iteration48_full_match_p2.png).

The exact tested cartridge SHA-256 is
`af44ef16bc51cd3bc34798433da4f247e2dddce5c659d84dc7d2763abafea567`.
Physical hardware timing and stack usage under interrupts still require a
hardware run. The elapsed time above is a functional test result, not a
real-time latency benchmark.

Build 2 is published at [uzenet.us](https://uzenet.us/roms.html#uze8ball).
Both the [catalog download](https://uzenet.us/api/roms/43/download) and the
[static download](https://uzenet.us/downloads/uze8ball-build2/UZE8BALL.UZE)
were fetched over HTTPS and matched the tested 61,992-byte cartridge exactly.
The [public receipt](https://uzenet.us/downloads/uze8ball-build2/validation.json)
matches the saved local evidence. Build 1 remains in catalog history and
unrelated download cards were verified unchanged. Temporary recovered CUEX
3/4 key copies were deleted after the test; the original development slots
were not changed or revoked.

# Iteration 173: object and bird dispatch assembly

Published v1 development build 44. Build 36 remains in release history for rollback.

`tools/native_object_dispatch_avr.S` replaces `UpdateAllGameObjects` and
`RunAllBirdsProcessing`, including the latter's private player-hit path.
The exact C bodies remain available for desktop/reference builds and testing.
The kernel, renderer, sprite packing, audio and shared firmware are unchanged.

The update order remains skid-sound check, pterry countdown, eggs 24..13,
pterodactyls 12..10, birds 9..0, then the troll. Bird dispatch preserves born
countdown wrap, invincibility return/reload semantics, player life/hit checks,
autopilot/input decisions, collision order, platform/airborne processing and
skid/footstep decisions. In particular, a dead player's state write returns
only from the private player-hit path; the outer bird processing still runs.

Dead birds return before saving registers. Active birds keep a saved base
pointer at their state byte, using short displacement loads/stores for nearby
state/alive fields. A cached state is reused only where no callback intervenes;
callback-sensitive values are read again. The builder checks compact spans,
the two-player life span, dead-state zero and original player skid aliases.
There is no new permanent scratch memory or emulated carry update.

## Comparison

54,784 AVR cases match all 1,213 RAM bytes and carry. Instrumented cases also
compare callback IDs, arguments, visible state/alive values, other field hashes,
and call counts. Callbacks mutate state and clobber AVR call-clobbered registers.

| Suite | Cases | ASM cycles | C cycles | Fewer cycles |
|---|---:|---:|---:|---:|
| All byte-valued states across ten bird slots | 10,240 | 23,327,673 | 23,656,061 | 1.4% |
| Independent state, slot and control flags | 20,480 | 29,875,112 | 30,370,136 | 1.6% |
| Every born countdown byte across ten slots | 2,560 | 128,000 | 188,160 | 32.0% |
| Complete object loop with traced callbacks | 1,024 | 27,564,156 | 27,827,040 | 0.9% |
| Isolated dispatch with minimal callbacks | 20,480 | 2,414,816 | 2,665,600 | 9.4% |

The traced suites deliberately include substantial callback instrumentation.
The isolated suite removes that instrumentation and mutation, retaining
call-clobbering stubs. These are dispatcher measurements, not whole-game gains.

## Final budget and verification

Program: 57,332 / 61,440 bytes, 14 fewer than build 43; 4,108 bytes free.
Fixed SRAM: 2,286 bytes. RAM tiles: 49. Stack: 242 bytes, reserve 240.
The single UZE remains 185,756 bytes including the unchanged 123,804-byte audio
pack. Both sample and synthesized audio backends remain supported.

All 13 actual-ROM video scenes pass pixel comparisons, 60 Hz cadence, sync,
compositor deadlines and stack checks. Paired ROMs pass 105 matching game
states, late join, solo restart, both-seat re-entry and quit, with samples on
one peer and synthesis on the other. Authenticated scores save under both
accounts. Local score upload, leaderboard navigation and cancellation also pass.

All 47 kernel files remain byte-identical. Hardware testing is not included.
Build 44 was published after verification; the score infrastructure rollout is pending. The exact report is `default/native/iteration173-verification.json`;
the tested ROM/ELF/HEX are archived under `default/native/iteration173-build44`.

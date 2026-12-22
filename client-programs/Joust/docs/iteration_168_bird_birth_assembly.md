# Iteration 168: standalone bird birth assembly

Local v1 development build 40; public build 36 remains unchanged.

`tools/native_bird_birth_avr.S` replaces BirdBorn1Processing,
BirdBorn2Processing, FinalizeBirdSpawnAndSetState and
AdvanceSpawnAnimationState. The original C bodies remain available for portable
builds and the independent test oracle, and are excluded from native gameplay.

The timed sequence preserves byte-underflow timing, the two animation tables,
the enemy spawning gate, player input exit, palette/sound callback order and
display-list scratch writes. Values held in C locals survive callbacks in
saved AVR registers. Values read after a callback remain fresh RAM reads.
The initialization path preserves life/pterry gates, safety-search failure,
spawn coordinates, velocity resets and the original born sound selection.
Existing palette and display-list helpers remain C for a later pass.

The differential fixture extracts the exact retained C bodies from game.c.
It compares return values, all 1,213 game RAM bytes, emulated CPU carry and
callback argument/order/state traces. Callback fixtures deliberately clobber
AVR call-clobbered registers and can mutate hunter index, current fire,
velocity, display-list scratch and carry. This tests saved locals and fresh
reads across the sound/palette/display callbacks. Spawn safety itself is a
recorded callback here; its full behavior was independently tested in build 39.

All 33,792 cases pass: 20,480 timed-animation cases, 8,192 spawn-setup cases,
2,560 finalization cases and 2,560 animation-step cases. Fixture cycle totals
include callback instrumentation and translated RAM access:

| Routine | ASM cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Timed birth animation | 22,797,660 | 24,024,148 | 5.1% |
| Spawn setup | 7,701,738 | 7,805,799 | 1.3% |
| Finalization | 3,686,912 | 3,804,672 | 3.1% |
| Advance animation | 100,880 | 162,600 | 38.0% |

These are routine benchmarks, not whole-frame speedup claims. Program size is
54,694 / 61,440 bytes, 184 bytes less than build 39, leaving 6,746 application
bytes. Permanent SRAM remains 2,284 bytes, with 49 RAM tiles and 244 stack bytes
against a 240-byte reserve. No permanent RAM or additional tile is claimed.
The single-file UZE remains 185,756 bytes, including the unchanged 123,804-byte
sound pack at offset 61,952.

All 13 actual-ROM scenes pass source-pixel comparison, sync, 60 Hz cadence,
retained-image stability, tile admission and compositor deadlines. Audio passes
both voices, replacement/state samples, exact SPI loading and silent no-BL5
startup. Paired lockstep evidence, stack measurements and exact hashes are
recorded in `default/native/iteration168-verification.json`. The tested ROM,
ELF and HEX are archived in `default/native/iteration168-build40`.

All 47 kernel files are byte-for-byte unchanged. Shared firmware is untouched.
Verification is in emulation; this build has not been tested on hardware or
published. Remaining game control includes SpawnNewBird initialization,
spawn palette/display helpers and player dispatch.

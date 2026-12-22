# Iteration 165: active event actions in standalone AVR assembly

Local v1 development compatibility build 37. Public build 36 remains unchanged.
Kernel sources are intentionally unchanged, per the user's scope correction.

tools/native_es_actions_avr.S replaces RunActiveESRoutine and its 25 private
C helpers: 430 retained source lines in src/wave.c. The native build excludes
those C bodies; portable/reference builds retain them. The entry takes the
original slot/index arguments and uses a flash dispatch table for indices
00..4E. Unknown indices cancel the selected slot, as before.

Converted behavior includes lava sparkle randomization/animation, three lava
rise phases, bridge-burning widths and graphics, left/right flame animation,
wave-start delay/message adapters, player-death state aliases, platform 4,
platforms 5/6 and platform 0 shake/dissolve particles, frame advancement and
cleanup. No new behavior or graphics assets are introduced.

The slot lives in ABI-preserved r16 across callbacks. Random sparkle stores
snapshot its pointer before the RNG call; RNG carry/scratch behavior remains
literal. Flame table indices clamp separately from decrementing the original
byte. Bridge/rise counters test bit 7 after byte wrapping. Scheduler timers
write before fresh index reads through the prior native adapters. Dissolve
cleanup clears all six flags in order. Wave initialization reads IsEggWave
after the callback, and death handlers retain SpawnPlatformDissolved1+slot
aliases into the player-death state bytes.

The builder derives compact sparkle pointers from the original flash tables
and checks four-byte spans, all 18 scheduler/death alias slots and the complete
18-byte dissolve flag/X/Y region. Added offsets are constants, not SRAM data.
Only one saved register is normally needed; the random-write path also saves
its two-byte pointer. Kernel source hashes are checked against the pre-change
snapshot. No shared firmware or sound-pack changes.

Verification uses exact C source bodies extracted into a private test header,
including the original RNG and scheduler, rather than manually copied action
models. tools/check_es_actions_assembly.py runs full compact-RAM/carry/trace
comparisons in AVR emulation, with absolute-cycle markers. Its grid covers all
256 indices, all 18 slots and callback mutation off/on. Random and directed
cases exercise counter/flame boundaries and every RNG seed. Full scheduler
cases include delayed entries and callbacks changing later dispatches.

High-level wave/message callbacks are recording stubs shared by both paths;
they mutate indices/timers, IsEggWave and carry, and clobber caller registers.
This verifies dispatch boundaries; it does not independently re-test each
previously converted wave routine. Timing includes compact RAM access and the
prior native scheduler/RNG, and is not a whole-game speedup measurement.

Actual-ROM rendering, audio and paired-network checks, final counts/timing,
kernel hashes and archive identity are recorded in
default/native/iteration165-verification.json.

The differential suite passes 23,552 cases with zero mismatches: 9,216 dispatch
grid cases, 8,192 random cases, 4,096 directed edge cases and 2,048 complete
scheduler cases. Fixture cycle reductions are 75.3%, 74.4%, 91.7% and 88.9%
respectively; these include prior native RNG/scheduler and compact RAM access,
and must not be interpreted as equivalent whole-frame speed improvements.

Program: 52,404 / 61,440 bytes, 386 fewer than build 36 (9,036 free).
Fixed SRAM remains 2,284 bytes; 49 RAM tiles; 244 stack bytes, minimum 240.
The single UZE remains 185,756 bytes with the unchanged 123,804-byte sound pack
appended at byte 61,952. No additional RAM tile is claimed.

All 13 actual-ROM scenes pass with zero source-pixel, sync, cadence, admission
or compositor errors. Audio passes dual voices, exact SD-to-SPI loading, all
replacement/state clips and no-BL5 silent startup. Paired networking passes
105 matching states, 64 late-join transfer fields, preserved host progress,
solo wave-one restart, both-seat re-entry and quit. UART errors are zero;
video is 60 Hz; audio/network retain a 48-byte watched stack guard.

Exact tested artifacts are archived in default/native/iteration165-build37.
ROM SHA-256: 72ecfca8c6ce48d26c683a5802c1272cab57754f391d5a84aee175cc767f7826.

No hardware test or public deployment is part of this iteration. Next work is
bird spawning and remaining game control; kernel C is explicitly excluded.

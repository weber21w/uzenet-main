# Iteration 161: event scheduler and delay helpers in assembly

Local v1 development build 33 adds tools/native_es_scheduler_avr.S, replacing
eight scalar delay/index helpers, three cancel/schedule adapters and
ESRoutineScheduler. Retained C bodies remain the oracle and are excluded from
the native runtime. RunActiveESRoutine is a named C boundary for the assembly
scheduler; its lava, fire, bridge and platform dissolve actions remain C.

The scheduler increments the RNG seed once before scanning slots 17 down to 0.
Cancelled slots leave timers untouched. Delayed indices decrement the timer as
a byte, including zero-to-255 wrap; on zero they decode the saved index but do
not dispatch until the next tick. Active dispatch receives the entry slot/index.
Changes to lower slots affect this tick; higher/current slot changes are not
rescanned. One saved slot register survives callbacks and pointer clobbering.
No scheduler/helper code changes the emulated carry byte.

Adapters write timer before reading/modifying routine index. Next-routine delay
complements the index; same-routine delay and decoding use byte negation, exactly
equivalent to the retained expressions. Zero/high-bit/255 indices preserve their
original wrapping behavior. Cancellation clears the routine without touching its
timer. All helper booleans remain exactly zero or one. Only the scheduler saves
a register, and none of these routines allocates permanent SRAM.

## Differential verification

    python3 tools/check_es_scheduler_assembly.py

Exact retained C bodies are extracted into a generated fixture header; no
hand-copied scheduler reimplementation acts as the oracle. Eight scalar results
are recorded for each helper input; adapter cases compare cancel, schedule-next
and schedule-again behavior for valid slots 0 through 17. Scheduler cases compare
all 1,213 packed RAM bytes, carry and ordered callback trace. The dispatch stub
changes current/lower/higher indices, delay timers, seed and carry while
clobbering call registers and pointers.

Integration uses the same C active handlers on both scheduler paths, with
reference C adapters inside those shared handlers. It covers indices 0..127
across all eighteen slots with external callback mutation off/on. Thus it tests
the new scan/dispatch boundary against the retained scheduler, without claiming
to independently port/verify every branch of the unchanged C actions. Display,
sound, AI, score/lives display, respawn/timer and bird spawn are recording
boundaries in that integration fixture. Production rendering/hazard scenarios
also exercise the C handlers calling the new assembly adapters.

Timings use absolute-cycle marker events and 64-bit host totals, preserving
measurements beyond Timer1's sixteen-bit range. Counts and marker order are
checked. Fixture timings include callbacks, shared C handlers and wrapper costs;
they are not production-LTO or whole-game speedups.

All 29,184 comparisons pass: 8,192 each for scalar helpers, adapters and
callback-driven scheduling, plus 4,608 shared-handler integration cases.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| helpers | 4,930,560 | 4,217,856 | 16.9% slower |
| adapters | 1,966,024 | 3,803,704 | 48.3% |
| scheduler | 106,492,672 | 139,516,893 | 23.7% |
| integrated | 3,832,642 | 12,326,404 | 68.9% |

The combined eight-scalar-helper fixture is slower. Production scheduler and
adapters perform those encodings directly; the adapter and scheduler fixtures
use fewer cycles. These measurements support those specific fixture paths.

## Build budget

Program size is 52,500 bytes, 626 fewer than build 32, with 8,940 application
flash bytes free. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244 bytes
reserved for stack (240 required). No additional RAM tile is claimed. The
single-file JOUST78.UZE remains 191,702 bytes including unchanged 129,750-byte
audio dependency.

## Runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches, sync/cadence
errors, admission errors or compositor overruns. Minimum rendering guard is
49 bytes. Audio passes both voices, supplemental effects, SD-to-SPI loading and
silent play without BL5 (48-byte watched guard, at most two-cycle line deviation).

Paired multiplayer passes 105 matching states, late join with host progress
retained (64 transfer fields), solo wave-one restart, both-seat re-entry and
quit. Both peers have sample audio enabled, zero UART errors and 60 Hz video.
ROM hashes match the verified artifact. Final results are recorded in
default/native/iteration161-verification.json.
Shared firmware is unchanged. Build 33 is local, unpublished and not hardware
tested. Next: active ES dispatch, lava/fire animation and platform dissolve
handlers.

ROM SHA-256: f5083c57e070d9414347e079ec50100c850f6f449d6fb557d5b33acd0cbb3422

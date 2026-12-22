# Iteration 155: pterry position selection, countdown and spawning

Local v1 development build 27 adds tools/native_pterry_spawn_avr.S. Five
standalone AVR entry points replace SetPterryInitialSpawnParameters,
DividePterryCountdownByTwo, InitializeNewPterryObject,
SpawnPterryFromCountdown and RunPterryCountdown. Portable C remains the oracle
and non-native implementation. Position selection also moved to assembly in
this pass, removing the intermediate C-call boundary.

Position selection preserves two carry-chained RNG calls per attempt, the
original four spawn tables, a snapshot of PlayerCount before writing object
fields, descending player checks and the 255-attempt bound. It retains the
source's distinct X and Y proximity metrics: negative subtraction results stay
unchanged; nonnegative X results are negated and nonnegative Y results are
complemented without adding one. No gameplay distance correction is introduced.
It clears coordinate fractions, animation delay and the defeated flag in the
original order. Three saved registers retain slot, attempt count and first RNG
index across calls; there is no permanent scratch allocation.

Initialization writes state, type, vertical velocity, animation, charge and AI
timer fields before selecting coordinates. Aggression flags are reread after
the picker clears its aliased defeated-flag byte. The slot-10/two-flags-equal-two
shortcut is retained; otherwise the existing respawn timer is generated and
logically halved. One saved register retains the slot across calls. Halving is
a leaf routine that preserves the emulated 6502 carry.

Spawning scans bird slots 9 down through 2 and delays the low timer byte if any
is in a blocking birth/invincibility state. Otherwise sound is scheduled before
incrementing the live count and scanning slots 10 through 12 for the first dead
slot. Reads after sound remain fresh. A full set of slots still retains the
original sound/count side effects. This routine has no saved registers.

Countdown returns only for beginner difficulty or live count exactly three.
It decrements the low byte, checks an already-negative high byte before borrow,
and otherwise decrements the high byte only on borrow. Expiry tails spawning.
This routine has no saved registers or persistent storage.

## Differential verification

    python3 tools/check_pterry_spawn_assembly.py

Five suites pass 8,192 cases each (40,960 total), in 4,096-case batches. Every
one of the 1,213 RAM bytes, return values, carry and callback traces matches C.
Position selection and RNG have independent C/native implementations. The
respawn timer endpoint is a recording stub here; the production timer itself
was verified separately and runs normally in the full-ROM tests.

The sound callback records count, countdown and object state before updates,
can change live count and free a slot, and clobbers r18/r22/r24/X/Z. Cases cover
both seats, all pterry slots, every RNG seed and both carry inputs, coordinate
selection, aggression aliases, timer borrow/expiry, low-byte/count wrap,
blocking states in all eight bird slots, first-free selection and no-free slots.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Position selection | 1,925,714 | 4,321,280 | 55.4% |
| Countdown halving | 212,992 | 221,184 | 3.7% |
| Initialization | 9,547,006 | 12,024,492 | 20.6% |
| Spawn dispatch | 8,134,916 | 10,423,637 | 22.0% |
| Countdown | 1,201,714 | 1,473,387 | 18.4% |

These isolated AVR -Os timings include dispatch, recording callbacks and prior
native callees; they are not whole-game or production-LTO measurements. The
first countdown batch, dominated by early returns, is 17.4% slower. The aggregate
countdown fixture is 18.4% faster. Evidence:
default/native/pterry-spawn-assembly-verification.json.

## Build budget

Program size is 53,488 bytes: 80 more than build 26, with 7,952 application flash
bytes free. Across builds 26 and 27 this is 204 bytes less than build 25. The
intermediate version with a C position-picker boundary used 53,684 bytes and
was discarded. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244 stack
bytes (240 required). Distribution is one 191,702-byte JOUST78.UZE with the
unchanged 129,750-byte embedded sound pack. No extra RAM tile is claimed.

## Final runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches and no sync,
cadence or compositor-overrun errors. Minimum rendering stack guard is 49
bytes. Audio runtime passes with both voices and without BL5, including silent
play (48-byte watched guard and at most two cycles of line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (63 transfer fields), both-seat re-entry and quit.
Both peers have sound enabled; UART errors are zero. Shared firmware is unchanged.
Verification: default/native/iteration155-verification.json. ROM SHA-256:
d83f951d9fa98269314290a9b39a1e4c23991d9234ac21ec1f5f81942a022dfc

Build 27 has not been published or hardware tested. Next: pterry platform
response, defeated visual and top-level processing, then troll logic.

# Iteration 160: egg-wave placement in standalone assembly

Local v1 development build 32 adds tools/native_egg_wave_avr.S, replacing
EggWaveCandidateLocationIsValid and SetupEggWave. Portable C remains the test
oracle and is excluded from native gameplay. Constant platform tables are
unchanged; public arithmetic/table adapters remain available for other paths.

Validation accepts egg slots 0 through 11, as used by the original placement
loop. It checks only higher, already-placed slots. The fifth other egg on the
same row rejects with emulated carry one, before spacing is tested. Wrapped
byte subtraction and sign-bit absolute value determine distance; distance below
five rejects with carry zero. Successful validation returns carry one and exact
boolean one. This leaf saves no registers and allocates no SRAM.

Placement clears enemy count, sets twelve eggs and starts slot eleven on
platform seven. The first RNG result is tried before rotating the platform;
each retry and every subsequent egg obtains a new random result before rotating.
Range rejection sets carry one; validation failure preserves its distinct
carry into the next RNG call. Slot eleven bypasses validation, preserving RNG
carry. Accepted eggs receive type/state before the difficulty timer; countdown
scratch and the six original motion/animation fields are copied or cleared
afterward. Only the egg slot and platform index use saved registers, with no
permanent SRAM. Existing native RNG/timer routines preserve both across calls.

## Differential verification

    python3 tools/check_egg_wave_assembly.py

Candidate tests compare all 1,213 RAM bytes, return values and emulated carry
against independent C. Cases include all valid slots, randomized prior layouts,
row crowding, exact spacing four/five, wrapped subtraction, distance 128 and
self-comparison exclusion.

Full-layout tests use independent C and native placement, RNG and difficulty
timers, sharing only original flash data. The grid covers all 256 seeds, both
entry carries and all four actual difficulties, with level and egg-type values
varying across all 256 bytes. Comparisons include positions, types, states,
countdowns, reset fields, seed, RNG/timer scratch and final carry. No recording
stubs replace the RNG or timer path.

The emulator's Timer1 model ignores prescaling. Early timer-based measurements
therefore overflowed in the C oracle despite matching RAM. Timing now uses
exact absolute-cycle memory-marker events in a private headless runner, with
64-bit host totals and checked marker order/counts. The game and emulator are
unchanged by this fixture fix. Existing critical fixtures retain their normal
runner interface; video/font/span checks exercise that interface as well.

All 8,192 candidate comparisons and 2,048 complete layouts pass (10,240
comparisons total, with 24,576 placed eggs). Marker sequences and counts pass.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| candidate | 1,373,758 | 20,551,993 | 93.3% |
| setup | 28,734,378 | 260,348,012 | 89.0% |

Maximum observed full-layout call is 21,371 native cycles versus 166,119 C
cycles. These isolated -Os timings include wrapper dispatch, marker boundaries
and the existing native RNG/timer conversions. They do not isolate the new
placement instructions or measure production-LTO/whole-game speedups.

## Build budget

Program size is 53,126 bytes, 596 fewer than build 31, with 8,314 application
flash bytes free. Fixed SRAM stays 2,284 bytes: 49 RAM tiles and 244 bytes for
stack (240 required). No additional RAM tile is claimed. JOUST78.UZE stays one
191,702-byte file with its unchanged 129,750-byte appended sound pack.

## Runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches, sync/cadence
errors, admission errors or compositor overruns. Minimum rendering guard is
49 bytes. Both standard critical-test entry paths (span/font) and the new
marker-based egg fixture pass with the updated headless harness.

Audio passes both voices, supplemental effects, SD-to-SPI loading and silent
play without BL5 (48-byte watched guard, maximum two-cycle line deviation).
Paired multiplayer passes 105 matching states, late join with host progress
retained (64 transfer fields), solo wave-one restart, both-seat re-entry and
quit. Both peers have sample audio enabled, zero UART errors and 60 Hz video.
ROM hashes match the verified artifact. Final results are recorded in
default/native/iteration160-verification.json.
Shared firmware is unchanged. Build 32 is local, unpublished and not hardware
tested. Next: ES scheduler, lava/fire animation and platform dissolve handlers.

ROM SHA-256: 05100fbde9eb979fb4e8bbf02afa6d5ed65a524d3a6dba929641b082278697c9

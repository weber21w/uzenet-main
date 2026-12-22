# Iteration 167: standalone spawn safety assembly

Local v1 development build 39; public build 36 remains unchanged.

`tools/native_spawn_safety_avr.S` replaces six routines: spawn-search start and
next platform, ignored object state, platform availability, object proximity,
and the complete safety search. The original C remains available for portable
builds and differential testing; it is excluded from the native runtime.

The search retains player ascending/enemy descending platform order, descending
object priority, the special invincible bird reservation, counter reset and
byte overflow, and Temp60 success/failure results. Proximity uses the original
wrapped eight-bit subtraction/absolute value, including the 128 edge case.
No extra persistent SRAM or carry-state storage is introduced. The builder
checks that every directly indexed RAM interval stays contiguous.

The retained C fixture compares returns, all 1,213 RAM bytes and CPU carry in
92,160 cases: 65,536 distance combinations, 10,240 state/object/platform cases,
8,192 full searches, 4,096 public helper cases and 4,096 input-boundary cases.
There are zero mismatches. The full-search fixture uses 4,536,952 assembly
cycles versus 7,564,921 C cycles, a 40.0% reduction. Proximity distance cases
use 35.2% fewer cycles. These are routine benchmarks including translated RAM
access, not whole-frame speedups. Tiny public helper calls collectively cost
3% more than their inlined C oracle; the complete search is faster.

Program size is 54,878 / 61,440 bytes, leaving 6,562 application bytes. This
is 64 bytes larger than build 38. Fixed SRAM remains 2,284 bytes, with 49 RAM
tiles and 244 stack bytes against a 240-byte reserve. No additional RAM tile
is claimed. The single-file UZE remains 185,756 bytes, with the unchanged
123,804-byte sound pack appended at offset 61,952.

All 13 actual-ROM rendering scenes pass pixel comparison, sync, cadence,
retained-image stability, atomic bird admission and compositor deadlines.
Minimum rendering stack guard is 74 bytes; the required guard remains 48.
Audio tests pass both voices, state/replacement samples, exact SD-to-SPI load
and silent startup without BL5. Paired networking evidence and exact ROM hash
are recorded in `default/native/iteration167-verification.json`.

All 47 kernel files are byte-for-byte unchanged. Shared firmware is untouched.
Verification is in emulation; hardware testing and publication are not part
of this iteration. The next coherent conversion is bird birth animation/setup.

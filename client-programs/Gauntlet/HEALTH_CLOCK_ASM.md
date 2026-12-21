# Shared clock and demon firing in assembly

The default build now runs HealthTick and DemonFire in AVR assembly. The
original C implementations remain in the TAS build. No gameplay rules,
actor/projectile limits, render policy, SPI waits or IRQ handling changed.

Flash falls from **61,406 to 61,310 / 61,440 bytes**, saving **96 bytes** and
leaving **130 free**. Static SRAM remains **3,883 bytes**, with the same
**213-byte stack reserve**. The single-file UZE remains **604,672 bytes**,
with the same nine embedded assets.

## Shared clock

HealthTick falls from 324 to 272 instruction bytes. The old C compiler had
already produced a stack-free leaf function; this conversion does not claim
to remove a clock stack frame. The improvements come from addressing the
second player's checked structure layout through Z, word arithmetic for
health, and keeping queue/clock values in registers during elapsed frames.

The routine retains health drain and arrival deferral, both teleport phases,
exit exclusions, repellent expiry and phase-eight cleanup, 16-bit frame
wrapping, animation countdown underflow/toggles, and the drawing queue's
five-entry limit and reset-frame suppression. It also preserves ring
normalization for noncanonical queue bytes and zero elapsed frames.

Eight real-firmware emulator cases compare state and return ABI. Normal
one-frame calls save **11 cycles**, health drain saves **16**, arrival and
teleport cases save **12**, and a 255-frame lag case saves **2,905**.
The zero-elapsed test costs five more cycles; native gameplay calls with one
elapsed frame. TAS playback retains its original C clock, including its
additional SPI mirror commit.

## Demon firing

DemonFire falls from 264 to 220 instruction bytes. Rejected kinds, range
tests and alignment tests return before creating a shot buffer. Only an
aligned demon saves registers and allocates the existing six-byte Shot.
Byte-sized absolute distances avoid the C integer-promotion work while
preserving -128 and the wrapped sum/range comparison.

The four demon shot slots are still read from slot three down to zero,
using the same complete FireballGet reads. The first free slot receives
the same coordinates, direction and owner, through the same small SPI write
helper used by the C implementation. A valid firing alignment still consumes
the actor action when all four slots are occupied. No cooldown, capacity,
collision, damage or projectile drawing limit was changed.

Eleven real-firmware emulator cases save:

| Path | Cycles saved |
| --- | ---: |
| Other actor kind | 62 |
| Too close / unaligned / diagonal miss | 69 / 76 / 71 |
| Successful axis / diagonal shot | 53 / 48 |
| Full shot pool | 6 |
| Signed/wrapped coordinate edge cases | 52..73 |

These call timings have interrupts disabled in the measurement fixture and
include the same four-cycle fixture RET on both sides. They use actual SPI
and production functions. The isolated untouched stack guard remains 136
bytes; this is not a whole-game stack bound.

## Short level-9 comparison

Two players walking/firing for sixty updates, initial game frame 64:

| Measurement | Before | After |
| --- | ---: | ---: |
| Average elapsed update cycles | 107,797.30 | 107,767.58 |
| Maximum elapsed cycles | 504,514 | 504,514 |
| Partial-frame misses | 3 | 3 |
| Black frames | 0 | 0 |

This workload improves by **29.72 cycles/update (0.028%)**. The clock saves
little per ordinary tick, and this short level-9 segment does not exercise
demon firing heavily. The larger isolated demon savings are not a claim
about every game update. Measurements include interrupts and display waits;
deadline misses are unchanged and remain an optimization target.

All **52 gameplay fields**, actor/NES/projectile hashes and **two complete
128 KiB SPI snapshots** match the previous firmware over those sixty updates.
The baseline is the immediately preceding `hot-asm-final` trace, whose firmware
hash matches the saved before build. No baseline rerun was necessary.

## Targeted verification

- 8,192 AVR clock comparisons cover all elapsed-frame byte values, reset and
  boundary clocks, health word edges, transition/teleport gates, repellent
  expiry, animation wrapping, arbitrary queue bytes and adjacent guards.
- 135,424 AVR demon comparisons cover all signed X/Y byte pairs with axis
  and diagonal tests, all direction and kind bytes, all sixteen four-slot
  occupancy patterns, owner-byte wrapping and ordered shot reads/writes.
- Eight clock and eleven demon cases run through the real firmware in
  CUzeBox, preserving callee registers, zero r1, SP and interrupt enable.
- Protected TAS C input sections are byte-identical: HealthTick 328,
  DemonFire 274, Move 1,252, MonstersTick 1,406 and FireballsTick 678 bytes.
- The firmware CRC and all nine bundled assets verify. Renderers and loaders
  were unchanged, so their exhaustive pixel and asset-decoder suites were
  not repeated. No full TAS movie or physical hardware run was performed.

Sources: `health-clock.S`, `enemy-fire.S`. Checks:
`tools/check_health_clock.py`, `tools/check_enemy_fire.py`,
`tools/check_health_clock_emulator.py`, `tools/check_health_clock_tas.py`.
Saved sources/objects/firmware and reports are under `build/health-clock/`;
the final gameplay trace is `build/monster-animation/health-clock-final/`.

All emulator fixtures reused default/cuzebox.exe; no executable copies were
created and no unrelated processes were stopped. This build is local;
uzenet.us was not updated. Player opacity allocation remains unchanged.

UZE SHA-256:
`ac224891822a34c8cc1450c02c844402f739721cf86826ae899290c76c2d166a`.

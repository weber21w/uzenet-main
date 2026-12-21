# Door-neighbor search assembly

Default builds now implement `DoorNeighbor` in `door-queue.S`. TAS builds
retain the original C. The search still examines up, right, down, then left,
decrementing the caller's direction before each attempt so a subsequent call
can continue finding the other end of the door chain.

The implementation saves only Y instead of twelve registers. The existing
assembly readers preserve X and r19-r21, which hold candidate coordinates,
the original slot, the current linked-list slot and its kind. Byte operations
replace promoted 16-bit coordinate comparisons, and conditional signed offsets
replace the two four-byte direction tables. No SPI or raster loops changed.

The original behavior is retained: source coordinates are reread in order for
each direction; coordinate addition wraps before division by four; terrain is
checked only at even/even tile coordinates; slots zero and one are skipped;
both Y and the kind-dependent X must match. A matching non-door stops that
direction's list, even if another door follows. Only kinds 13 and 14 qualify.
The direction input remains the existing caller contract of zero through four.

## Measurements

- `DoorNeighbor`: **226 -> 168 bytes**. Removing its tables and accounting for
  call-size changes saves **62 bytes** across the firmware.
- Flash: **61,124 / 61,440 bytes**, leaving **316 free**.
- Static SRAM: **3,899 bytes**, unchanged; 197 bytes gross stack space.
- Fifteen isolated real SPI/cache calls save **77-195 cycles** each. Their
  minimum untouched stack guard improves from **166 to 176 bytes**.
- The short two-player level 9 walk/fire fixture remains at **75,134.125 average
  cycles**, **117,561 maximum**, with zero missed, partial or black frames.
  This fixture does not exercise door opening, so no frame-time gain is claimed.

## Verification

15,872 AVR comparisons with the extracted original C check identical ordered
calls, results and updated directions. They cover coordinate edges, every
object kind, zero/one-slot skipping, wrong-coordinate nodes, blocking objects,
terrain gating, and randomized short lists.

Fifteen real calls test all directions, exhausted searches, blocked and odd
terrain coordinates, static and native actor blockers, off-axis actors, and
coordinate wrapping. Results, directions, entire SPI images and the cache
match the preceding firmware. Register/stack/r1 and interrupt-enable checks
pass. The existing queue-only oracle now omits the real search from its test
assembly input because it deliberately mocks that routine.

The two-player level 9 fixture has 120 matching state hashes and three matching
full SPI snapshots. Player two stays at its starting position. Protected TAS
input sections remain byte-identical; the full movie and long benchmarks were
not rerun. This is bounded verification, not an all-level timing guarantee.

The single-file UZE retains all nine assets, including PAUSE.DAT. Local build
only; the published development build 2 is unchanged.

Evidence: `build/door-neighbor-asm/summary.json`.

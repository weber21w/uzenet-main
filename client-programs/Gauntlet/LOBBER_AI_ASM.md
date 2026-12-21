# Lobber targeting and allocation assembly

Default builds implement `Lobber` in `lobber-ai.S`; TAS builds retain the
original inline C. No movement rules, aim tables, ranges, shot limits, timers
or allocation order change. The four existing targeting/velocity tables remain
byte-identical and reside at their previous flash addresses.

The far-target path has no saved-register frame. Close targets save only Y,
the monster-record pointer. Slot, loop index, aim and coordinates survive the
byte SPI calls in registers those helpers preserve. The table multiply saves
the slot byte briefly while using r0:r1 and restores the zero register before
any helper call. Queue dispatch retains the usual C register contract.

The signed byte-wrapped pursuit range and unsigned aim distance remain
separate calculations, preserving behavior across the map seam and the -128
absolute-value case. Throwing searches slots 3 through 0. The seven writes keep
their original order: life, both fractions, both coordinates, owner and aim.
Successful allocation sets due to 60. A full pool still changes facing and
queues a draw without replacing the existing due time. Ring holding, retreat
and cardinal fallback retain their original comparisons and queue behavior.

## Measurements

The previous inlined `Move` was 1,218 bytes. It is now 838 bytes, plus the
330-byte lobber routine. With surrounding call-size changes, the complete
build saves **48 flash bytes**, reaching **61,252 / 61,440** with **188 free**.
Static SRAM remains **3,899 bytes**, leaving 197 bytes gross stack space.

Sixteen real movement-dispatcher calls compare the complete SPI image,
simulation fields, cache and monster record with the preceding firmware.
With interrupts disabled for isolated timing, successful throws save 7-10
cycles; a full pool saves 35; retreat/ring/seam cases save 10-16. Sampled far
cases are unchanged or two cycles faster. No sampled case regresses. The
deepest sampled stack guard improves from 122 to 124 untouched bytes.

The first prototype saved flash but added small close-range costs. It was
reworked to use the SPI helpers' stronger register-preservation contract before
being retained. Kernel SPI timing, raster code and mixer are unchanged.

## Verification

- 153,856 AVR comparisons with the retained C cover all signed wrapped distance
  pairs at two origins, the unsigned world seam, four quadrants, all shot-slot
  occupancy patterns, complete records and ordered reads/writes. Every free
  mask/direction pair is tested on the far-target path.
- Sixteen real AVR/SPI dispatcher cases cover moving/blocked far targets,
  all throwing axes, diagonal aim, pool occupancy, retreat, ring holding,
  seam cases, -128 distance and range boundaries. ABI and interrupt-enable
  preservation checks pass.
- A short two-player level 9 walk/fire fixture has 120 matching state hashes
  and three matching full-SPI snapshots, with no partial or black frames.
  Player two stays at its initial position. Long fixtures were not rerun.
- Protected TAS input sections, including the original inlined `Move`, remain
  byte-identical. The complete movie was not rerun.

Evidence: `build/lobber-ai-asm/summary.json`. All nine embedded assets, including
PAUSE.DAT, remain in the single-file UZE. This is a local build; uzenet.us remains
on development build 2.

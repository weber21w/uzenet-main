# Door queue assembly

Default builds implement `EraseDoor`, `OpenKeyDoors` and `OpenNextDoor` in
`door-queue.S`. TAS builds retain the original C. Door limits, queue admission,
link traversal, redraw ordering and game state remain the same.

The key-door path handles the two queue ends directly. It processes end zero
first and reloads the second end and its peer afterward, preserving cases
where advancing the first end makes both ends equal. Equal ends leave the
first queued and clear only the second. Empty queues require no saved-register
frame. An active end uses two temporary stack bytes for its slot and direction
argument while calling the original neighbor search.

Triggered doors preserve the unsigned byte subtraction of draw head minus
tail. Differences of five or more reject work, including wraparound values;
rejection also leaves an exhausted group untouched. Admitted work reads the
next link before erasing the current door, then reloads the cursor before
deciding whether to clear the group. Removal precedes the wrapping door-count
increment as before.

## Measurements

| Routine | Previous linked bytes | Assembly bytes |
| --- | ---: | ---: |
| EraseDoor | 24 | 24 |
| OpenKeyDoors | 100 | 80 |
| OpenNextDoor | 58 | 56 |

Including caller and call-size changes, total flash falls by **24 bytes** to
**61,186 / 61,440**, leaving **254 free**. Static SRAM remains **3,899 bytes**,
with 197 bytes gross stack space.

Fourteen real world-update calls, with interrupts disabled for isolated
measurement, save **15-53 cycles** while producing identical state and SPI
images. Empty queues save 46 cycles. The deepest sampled stack guard remains
122 untouched bytes. These fixtures disable player control and actor scanning
to isolate the door queues within `MonstersTick`.

## Verification

- 196,864 AVR comparisons with the retained C cover every endpoint pair,
  every draw-head/tail pair, every queue-difference/cursor pair, duplicate ends
  after first-end advancement, counter wrap and the cursor reload after erase.
- Fourteen real cases include empty and duplicate ends, one or both active
  ends, merging/reversed ends, active/exhausted/throttled trigger chains, and
  both queues together. Full SPI, serialized state and cache hashes match.
  Register, stack, zero-register and interrupt-enable checks pass.
- A short two-player level 9 walk/fire run has 120 matching state hashes,
  three matching full-SPI snapshots and no partial or black frames. Player two
  stays at its initial position. Average elapsed cycles fall from 75,199.23 to
  75,134.13; maximum falls from 117,606 to 117,561. Elapsed figures include
  interrupt and frame-boundary effects.
- Protected TAS input sections remain byte-identical, including all three
  original door routines and `DoorNeighbor`. The full movie and long benchmark
  fixtures were not rerun this pass.

Raster, mixer, SPI timing loops and protocol are unchanged. The single-file
UZE retains all nine assets, including PAUSE.DAT. This is a local build;
uzenet.us remains on development build 2.

Evidence: `build/door-queue-asm/summary.json`.

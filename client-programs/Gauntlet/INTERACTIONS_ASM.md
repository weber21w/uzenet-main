# Pickup and chest dispatch assembly

Default builds implement `BumpObject` and `CollectAt` in `interactions.S`.
TAS builds retain the original C. This changes no collection footprints,
object ordering, health rules, inventory limits or melee timing.

Both wrappers use caller-clobbered registers and tail dispatch to the deeper
handlers. Neither allocates a local frame or saves callee-saved registers.
`BumpObject` retains slot and object ID in registers preserved by the byte SPI
reader. Non-chest kinds still go directly to `Touch`; chest kind 47 retains
the sequential work/attack/fire gates, attack count and key consumption order.
Contents initialization still receives seed zero.

`CollectAt` retains coordinates in X across the assembly `ContactAt` /
`MovingX` / byte-SPI chain. These routines preserve X. The dynamic NES reader
preserves r19 while it holds the found object ID. Ghost kinds still route to
`CollectGhost`, other found objects to `Touch`, and absent contacts fall back
to the native sack lookup. That lookup still dispatches sentinel zero to
`Touch`, which rejects it. It only accepts sack values zero through two.

The interaction map starts at row 185. Adding that row to y/4 before a
hardware multiply fits in one byte even for y=255. Adding x/4 afterward
cannot carry from the low byte: it adds at most 63 to a multiple of 64.
This preserves the full original address calculation without a shift loop.

## Measurements

| Routine | Previous linked bytes | Assembly bytes |
| --- | ---: | ---: |
| BumpObject | 132 | 116 |
| CollectAt | 94 | 68 |

Total flash falls by **42 bytes** to **61,210 / 61,440**, leaving **230 free**.
Static SRAM remains **3,899 bytes**, with 197 bytes gross stack space.

Seventeen real AVR/SPI cases save **19-46 cycles per call** with interrupts
disabled for isolated timing. Empty-cell and sack dispatch save 46; found
pickups/ghosts save 19; chest gates/contents save 19-20. The deepest sampled
stack guard improves from 87 to 93 untouched bytes, six bytes less stack use.

## Verification

- 204,544 AVR comparisons against the preceding C cover all object/kind byte
  pairs, all chest gate/key combinations at four object IDs, attack-counter
  wrap, every pickup-coordinate pair, ghost routing and ordered helper calls.
- Seventeen real cases match complete SPI images, serialized simulation
  fields and cache contents. Cases include native sacks, keys, treasure,
  protected and damaging ghosts, chest gates and several contents types.
  Register/stack/zero-register ABI and interrupt-enable checks pass.
- A short two-player level 9 walk/fire run has 120 matching simulation hashes,
  three matching full-SPI snapshots and no partial or black frames. Player two
  stays at its initial position. Average elapsed cycles fall from 75,306.34 to
  75,199.23; maximum falls from 117,698 to 117,606. These include interrupts
  and frame-boundary waits, rather than only foreground instruction time.
- Protected TAS input sections remain byte-identical, including both original
  wrappers and their C dispatch targets. The full movie and long benchmarks
  were not rerun this pass.

Raster, mixer, SPI timing loops and protocol are unchanged. All nine embedded
assets, including PAUSE.DAT, remain in the single-file UZE. This is a local
build; uzenet.us remains on development build 2.

Evidence: `build/interactions-asm/summary.json`.

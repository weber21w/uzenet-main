# Object removal assembly

Default builds implement `EraseObject` in `object-erase.S`. TAS builds retain
the original C. Gameplay rules, item footprints, list handling, connected-wall
redraws, transfer sizes and SPI timing loops are unchanged.

The assembly retains the two-byte zero buffer and advances a 16-bit SPI
address through the interaction, blocked, base-map and base-attribute layers.
The raw kernel writer preserves the address and source-pointer registers, so
each transfer avoids rebuilding wide addresses and moving arguments through
the C adapters. The second row advances by 64 cells, retaining word arithmetic
even for sack coordinates at byte boundaries.

Sacks still use two ordered coordinate reads and bypass object-list removal.
Other objects retain the same X and cached-Y lookups. Wall invalidation occurs
before the eight layer writes. Object freeing, kind/group clearing, restoration
and complete adjacent-wall redraws follow in their original order. The final
interaction flag is set after that work.

The object follows monsters.o in the link order so the existing short actor
calls to `QueueDraw` and `Remove` remain in range. The fixed raster call guard,
video kernel, mixer and SPI transfer loops are unchanged.

## Measurements

`EraseObject` falls from **378 to 284 linked bytes**. Including changes to
surrounding call sizes, total flash falls by **84 bytes** to
**61,300 / 61,440**, leaving **140 bytes**. Static SRAM remains **3,899 bytes**,
with 197 bytes gross stack space.

Twelve real AVR/SPI cases save **242-255 cycles per removal** with interrupts
disabled for isolated timing. The deepest sampled stack guard improves from
121 to 134 untouched bytes, a **13-byte** reduction in stack use. Cases include
both sacks, keys, treasure, doors, both special-wall kinds, all three breakable
wall kinds, an ordinary object and the last NES object slot. Real neighboring
wall bits exercise redraws as well as the layer writes.

## Verification

- 196,608 AVR comparisons against the preceding C cover every slot/kind byte,
  every pair of sack coordinate bytes, zero payloads, ordered layer writes and
  zero to three queued wall redraws.
- The twelve real calls preserve full SPI images, simulation fields and cache
  contents. Register, stack and zero-register ABI checks pass.
- Two-player level 9: 120 cardinal and 120 diagonal walk/fire updates retain
  matching simulation hashes and shared full-SPI snapshots, with no partial
  or black frames. Player two stays at its starting position in these fixtures.
- Protected TAS input sections, including `EraseObject`, remain byte-identical.
  The complete movie and long benchmark fixtures were not rerun this pass.

Evidence is in `build/object-erase-asm/summary.json`. The single-file UZE still
contains all nine assets, including PAUSE.DAT. This build is local; uzenet.us
remains on development build 2.

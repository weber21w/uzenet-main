# Iteration 37: non-scrolling Mode 13 ROM tile page

The emulator corruption was caused by the background ROM tile table no longer
being placed at flash byte `0x0100`.

The non-scrolling Mode 13 scanline loop and `CopyTileToRam()` use the same
`0x0100` page base for flash ROM tiles and SRAM RAM tiles.  Tile bit 7 selects
which address space is read.  This keeps the cycle-critical inner loop fast,
but means the normal background tile table must start at flash byte `0x0100`
and contain no more than 128 tiles.

Iteration 26 incorrectly removed this placement after the non-scrolling kernel
repair.  `SetTileTable()` stores a full pointer, but the cycle-critical render
and copy paths still intentionally use the fixed low byte/page arrangement.

## Repair

- `PoolTableTiles` now uses `.uze_progmem_origin` and 256-byte alignment.
- The stock Uzebox linker script places that section immediately after vectors,
  producing the required `0x0100` address.
- The post-link rule fails unless `PoolTableTiles` is exactly at `0x0100`.
- The post-link rule also rejects tile tables larger than 4096 bytes/128 tiles.
- `make verify-rom-page` prints the linked address and size.

The sprite banks remain normal full-address PROGMEM objects; only the background
ROM tile table needs this special placement.

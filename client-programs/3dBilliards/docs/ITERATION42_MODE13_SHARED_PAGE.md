# Iteration 42 — Mode 13 shared ROM/RAM page correction

## Symptom
CUzeBox showed a stable 24x17 active region and live gameplay, but every background tile contained unrelated flash data. Stable scan timing ruled out HSync as the primary fault.

## Root cause
The fixed non-scrolling assembly loads `tile_table_hi`, but the scanline loop still constructs the low byte solely from `tile_index * 32 + row_offset`. It also uses that same high byte for SRAM RAM-tile reads and forces bit 8 with `ori ...,1`. Therefore ROM and RAM tiles must share page `0x0100`.

Iteration 40 linked `PoolTableTiles` at an ordinary address such as `0x042d`, so the renderer fetched unrelated bytes.

## Fix
- Put `PoolTableTiles` in `.uze_progmem_origin`.
- Do not combine `PROGMEM` with the explicit section attribute.
- Add a zero-sized assembly section with `.balign 256` before the table.
- Continue using the stock `kernel/uzebox_linkscript.x`.
- Fail the AVR link unless `PoolTableTiles == 0x00000100`.

The alignment anchor has zero size, so it consumes no flash.

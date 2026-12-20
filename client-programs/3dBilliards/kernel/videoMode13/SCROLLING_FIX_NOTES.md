# Mode 13 scrolling fixes

This version corrects two independent scrolling-mode defects.

## Exact ROM tile-bank addressing

The original scrolling renderer forced bit 0 of `Screen.tileBank` with `ori ...,1` and then reused that same high address byte for RAM tiles. This could shift an even-page ROM table by 256 bytes and made sprite-composited RAM tiles read from the wrong SRAM page whenever the active ROM bank was not page `0x01`.

The renderer now selects the address high byte per tile:

- ROM tile: exact high byte supplied by `SetTileTable()` / `Screen.tileBank`.
- RAM tile: `hi8(ram_tiles)`.

`CopyTileToRam()` also uses the exact ROM bank. `SetTileTable()` updates the scrolling bank automatically.

ROM tile tables still need 256-byte alignment because the tile index supplies the lower 12 address bits.

## Vertical fine scrolling

`Screen.scrollY` now affects both:

- the initial interleaved VRAM tile row (`scrollY >> 3`), and
- the initial scanline within that row (`scrollY & 7`).

The renderer wraps the vertical VRAM ring after `VRAM_TILES_V` rows. With `OVERLAY_LINES == 0`, the scanline counter ends the frame so partial first and final rows are rendered without an early tile-row reset.

The Old Towers build uses `OVERLAY_LINES == 0`, `VRAM_TILES_H == 32`, and `VRAM_TILES_V == 32`.

## Validation scope

The vertical fine-scroll path was modeled for every `scrollY` value with
`VRAM_TILES_V=32`, and the source preprocesses for 16, 24, and 32 rows. The
steady-state ROM and RAM pixel paths remain six cycles per pixel.

Old Towers uses `OVERLAY_LINES=0`. Fine vertical scrolling with a separate
overlay section has not been cycle-validated in this patch. AVR assembly/link
and CUzeBox or hardware execution are still required to confirm final hsync
centering and timer displacement.


## Pass 17 AVR assembly corrections

Pass 16 used `andi r2,...` and `ldi r14,...`; both are illegal on AVR because
`ANDI` and `LDI` only target registers r16 through r31. The fine scanline
counter now uses r22. Temporary ROM/RAM bank selection uses r16/r17 while
preserving the original balanced instruction count.

The vertical page-end comparison is now relative to `hi8(vram)`, avoiding a
relocation-plus-constant immediate. The ordinary-row, page-boundary, and ring-
wrap transitions are all cycle-balanced. One cycle was moved from the common
post-render wait into the continuation paths, leaving the absolute scanline and
frame-end timing unchanged.

## Pass 18 short-branch correction

A complete LLVM AVR assembly check found that three `brts` instructions in the
scrolling pixel path exceeded AVR's signed 7-bit branch range. The instructions
were legal in isolation, so the earlier register-oriented static checks did not
catch them.

The first-complete-tile handlers are now placed between the two partial-tile
jump tables and the steady-state ROM/RAM loops. No instruction sequence or
pixel cadence changed; only block order changed. All conditional branches now
fit their architectural range.

`validation/validate_mode13_clang.py` assembles complete synthetic scrolling
variants with LLVM's AVR backend. It uses equivalent LLVM spellings only for
GNU program-memory relocation modifiers and one legacy immediate expression.
This check covers 16/24/32-row scrolling rings, 16/24 RAM-tile profiles, and the
unaffected non-scrolling path.

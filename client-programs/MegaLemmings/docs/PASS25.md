# Pass 25 - 608x200 world and 396-level conservative pack

Pass 25 is based on the hardware-running Pass 24 code. It expands world storage
without increasing the 60-lemming AVR render pool or the 96x64 visible
framebuffer.

## World size

The maximum half-scale canvas changes from 512x192 to 608x200. The visual world
still lives entirely in SPI-RAM bank 1; solidity, steel, hazards, repeat
framebuffer, and the 600-byte full lemming store fit in bank 0.

```text
Bank 0
0000-0BFF  3072-byte video repeat framebuffer
0C00-475F  608x200 1bpp solid map       15200 bytes
4760-82BF  608x200 1bpp steel map       15200 bytes
82C0-F97F  608x200 2bpp hazard map      30400 bytes
F980-FDA7  free                          1064 bytes
FDA8-FFFF  60 x 10-byte full LemState     600 bytes

Bank 1
0000-ED7F  608x200 4bpp visual world    60800 bytes
ED80-FFFF  free                          4736 bytes
```

Per-frame rendering remains 96x64. Width therefore does not increase viewport
render cost. Collision columns grow from 24 to 25 bytes because height grows
from 192 to 200, a roughly 4% increase for routines that fetch a complete
column. Level reconstruction/load work increases because the fixed canvas is
larger.

## 10-bit compact render X

The Pass 21 compact render record remains exactly four bytes. Pass 25 borrows
one unused bit in `LemRender.visual` as X bit 9, while the existing pose bit
continues to hold X bit 8. Compact render positions therefore cover 0..1023
without adding AVR SRAM. The new pack's widest accepted map is 600 pixels.

## Level pack

The same 874 tutorial/single Lix sources are scanned with the same conservative
mechanics policy. The larger canvas changes the result from 94 to 396 accepted
solo levels:

- 396 accepted
- 478 rejected
- 302 newly admitted relative to Pass 24
- 32 accepted maps are wider than 512
- 296 accepted maps are taller than 192
- maximum accepted dimensions: 600x200
- 15 accepted solo levels use the full 60-lemming population

The first 94 selector positions are preserved from Pass 24. New levels are
appended in stable source-index order. `Invertislands` remains the hidden final
link entry, so UZLP contains 397 entries total.

The final dependency contains 1,588 compressed level streams plus the unchanged
19-song UZMU music bank. `MEGALEMM.DAT` is 6,051,846 bytes and the music bank begins
at byte 6,010,814 of the dependency.

## >99-level HUD

The gameplay HUD had only a 0..99 level tile. Pass 25 adds ten single-digit HUD
tiles and uses the previously blank neighboring cell for the hundreds digit.
For example level 396 renders as `L 3 96`. HUD graphics rise from 150 to 160
tiles (10,240 bytes of flash graphics) and use no additional HUD SRAM.

## Hardware note

Pass 24 was reported at 50,060 program bytes and 3,906 static data bytes on the
ATmega644 target. Pass 25 intentionally adds no persistent gameplay SRAM. The
larger `UL_SOLID_COL_BYTES` changes temporary stack buffers from 24 to 25 bytes,
so target `avr-size` and hardware timing should still be checked. Occasional
stray scanlines observed with roughly 50 active lemmings are more likely related
to peak physics/video scheduling than map dimensions; larger width itself does
not add per-frame work.

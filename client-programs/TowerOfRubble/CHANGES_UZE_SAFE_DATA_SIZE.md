Tower of Rubble - .uze-safe data-side flash reduction
=====================================================

This pass starts from the hardware-good scanline ADPCM / HSync build.
The custom mixer and its 2048-byte page LUT are unchanged.

Removed unsafe size flags
-------------------------
The prior EX-only -flto / -mcall-prologues experiment is not present.
No linker --relax is used.

Flash reductions
----------------
1. Removed star_map[960] and ground_map[960] from AVR program memory.
   These were raw VRAM background-restore visuals, not the logical collision
   map.  Their structural regions are now generated from the VRAM coordinate:
   moon cells, terrain bands, and 0xFF gap cells are preserved; decorative
   star/terrain variants are deterministic rather than stored in 1920 bytes.

2. Moved the 405-byte title_map RLE stream into TOWERUBL.DAT as resource 19.
   EX reads it through TorSpiRamReadWindowed(), using the scanline-safe SPI
   window, then RLE-decodes directly into Mode 3 VRAM.  BASE continues to use
   the flash title_map.

3. TorStarMapTile() and TorGroundMapTile() are noinline intentionally so avr-gcc
   cannot duplicate the procedural generators at their many call sites.

Validation
----------
make validate checks:
- no -flto, -mcall-prologues or --relax
- AUDIO_OUT_HSYNC_CYCLES=224 and AUDIO_OUT_VSYNC_CYCLES=82
- the hardware-proven 2048-byte page LUT remains selected
- no legacy star_map/ground_map table reads remain
- title_map is packed into TOWERUBL.DAT and read through safe SPI windows
- moon / terrain / hole structural regions are preserved

The exact final .text size must still be measured by avr-gcc 5.4.0 locally.

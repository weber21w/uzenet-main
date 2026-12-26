# Title SD cache + starfield fix

- Keeps `title_map` out of AVR flash. The 405-byte RLE resource remains in `TOWERUBL.DAT`.
- During initial SD setup, copies that resource once to `TOR_SPI_TITLE_MAP_ADDR` (126464), immediately after the sector-rounded level-audio cache.
- Title/menu redraws fetch the cached RLE map through the scanline-safe SPI window and decode the original 30x16 RLE format to Mode 3 VRAM.
- Fixes the previous bug that interpreted the SD resource sector number as an SPI-RAM byte address.
- Replaces the visibly repeating procedural star hash with a 90-byte occupancy mask preserving the original visible 30x24 star positions exactly.
- Keeps the original nine moon cells at their exact raw-VRAM offsets.
- Star cosmetic variants and the three visible ground variants are generated from a stronger coordinate hash; no obsolete 32-tile VRAM stride assumptions remain.
- Mixer source/LUT/timing are unchanged from the hardware-good 224/82-cycle build.

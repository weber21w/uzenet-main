# Iteration 21 SRAM fit

Mode 13 allocates 32 bytes of pixel data and three bytes of restore metadata
for each RAM tile. The measured 32-tile build exceeded the ATmega644 SRAM by
290 bytes before allowing any stack.

The default profile is now 16 RAM tiles and 24 sprites. Renderer overlays use
the unused tail of the kernel sprite array as their staging area. The ROM-only
ball path updates its ROM tile index directly and therefore no longer needs a
32-byte dirty cache. Break-rail bookkeeping uses one 16-bit mask.

Run `make ram-report` after the real AVR link to see the largest remaining SRAM
symbols. Do not use the 24-tile dense profile until the balanced profile has
been stable on hardware.

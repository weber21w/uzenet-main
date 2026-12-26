# EX flash-headroom recovery

This pass addresses the local AVR link failure reporting TOWRUBEX `.text`
overflowed by 528 bytes.

- The generic scanline ADPCM LUT is compact again: 195 reachable states x
  8 bytes/state = 1560 bytes instead of eight 256-byte pages (2048 bytes).
- The old compact-table bug is not restored. AVR `mul` computes the complete
  16-bit `state*8` offset, `code*2` selects the interleaved delta/next pair,
  and the complete linked LUT base is added with `subi/sbci`.
- Decode remains exactly 30 cycles/sample, so HSync remains 224 cycles and all
  established SPI transfer / SYNC timing points are unchanged.
- The compact lookup is one instruction shorter at each of the 24 expanded
  decoder sites, saving another 48 bytes. Mixer-side flash recovery is thus
  488 + 48 = 536 bytes before linker effects.
- D3thAdd3r frames are build-time fixed at 10x2 tiles and never reference a
  RAM-tile index above 19. The runtime renderer now uses those validated facts,
  eliminating width/height reads and highest-index scanning for additional
  flash margin. Logo graphics remain in TOWERUBL.DAT/SPI RAM and continue to
  use 32-byte scanline-safe foreground reads.

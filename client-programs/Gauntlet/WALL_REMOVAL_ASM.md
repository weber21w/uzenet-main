# Wall removal in assembly

LevelWallRemoved now runs in `foreground.S`. Its original C remains in
`tests/reference/wall_removed.c`. Normal and TAS builds share the equivalent
routine; there is no new compatibility flag or gameplay exception.

The routine reads the original bitmap address
`LEVEL_NES_RAM+0x300+(y>>1)*4+(x>>4)`, clears bit `((x>>1)&7)`, writes the
byte back even when already clear, then writes the three-byte redraw queue
`{x,y,8}`. Coordinates retain their full byte values: unlike WallPresent,
this function never clips them to even coordinates in 0..62. SPI operation
order, bank, addresses, payloads and queue replacement remain unchanged.

The hardware multiply and kernel byte-transfer register contracts avoid
generic address adapters and the separate bit-helper call. Three stack
bytes hold the queue; there is no saved-register frame. This replaces nine
saved registers plus three local bytes, saving nine stack bytes. Interrupts,
raster code, redraw scheduling and actor limits are unchanged.

## Results

Normal BL5 flash falls from 60,990 to **60,952 / 61,440 bytes**, recovering
38 bytes and leaving **488 free**. Static SRAM remains **3,881 bytes**, with
the same 215-byte stack reserve. The single-file UZE remains 38,704,128
bytes with all 114 bundled assets verified. SHA-256:
`5eb6dd180f3cfd1353b76f5489086c3ab0e5e110f93e0171231b0783e94a7f6b`.

- `tools/check_wall_removed.py`: **131,072 AVR comparisons** with retained
  C. Covers every coordinate byte pair and every bitmap byte at every X.
  The complete ordered read/modify/write/queue traces match, including raw
  coordinates, bit wrapping and writes of an already-clear bitmap byte.
- `tools/check_wall_removed_emulator.py`: **184 production comparisons**
  with real SPI RAM, including seams, vertical bounds, arbitrary coordinate
  bytes, all bitmap bit positions and neighboring sentinels. Return stack,
  preserved registers and the zero register pass. All **168 ISR-free calls
  save 106 cycles**; sixteen additional calls retain normal interrupts.
  Interrupt masking is confined to the timing fixture. The entire 128 KiB
  SPI image matches the expected result, with no changes outside the staged
  bitmap/queue writes, and matches the previous firmware. The fixture's
  minimum untouched stack guard improves from **189 to 198 bytes**; this
  is not a whole-game stack bound.
- A 300-update level-ten two-player walking/shooting run retains **zero
  missed frames**. Every health, monster-movement and actor-work sample
  matches the preceding build. Average measured time remains 85,418.58
  cycles, maximum 110,846; this path does not isolate wall-removal calls.
- The tested fixture matches the production UZE after undoing its
  drawing-entry redirect and firmware CRC. All 114 bundled assets match
  their source files.

Reports and prior firmware are in `build/wall-removed/`; the gameplay trace
is in `build/monster-animation/wall-removed-fire/`. Every emulator run reuses
`default/cuzebox.exe`. No full TAS replay or hardware timing certification
was performed for this equivalent conversion. The uzenet.us publication
is unchanged.

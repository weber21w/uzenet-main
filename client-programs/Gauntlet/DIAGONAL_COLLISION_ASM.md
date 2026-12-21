# Diagonal collision in assembly

DiagonalTarget now runs in `actor-probes.S`, shared by normal and TAS builds.
Its original C remains in `tests/reference/diagonal_target.c`. There is no
new compatibility exception or gameplay tradeoff.

The routine retains three ascending wrapped actor columns followed by the
same three terrain columns. Reserved, empty, ghost and walkover records
retain their filtering and helper-call order. Terrain still probes five
descending rows per column, including the original byte truncation at the
vertical boundaries. The two clearance components retain strictly-smaller
replacement, list-order priority, and the final Y-component tie preference.
Solid actors, melee targets and chests retain their original return encoding.

Cached list heads, next links and Y coordinates are addressed directly.
Coordinate calculations use the original word wrapping and byte truncation,
without repeated generic cache lookups. MovingX, Walkover, TerrainAt and
DiagonalClearance remain the production helpers. No probes, actors, limits
or updates are removed. The renderer and SPI protocol are unchanged.

The routine saves the same eighteen registers as the C version and needs
no local frame. Y holds two loop bytes; the shared epilogue reloads the
actual stack pointer before restoring registers. The direct-call emulator
test caught and corrected an omitted reload during development.

## Results

Normal BL5 flash falls from 61,222 to **61,148 / 61,440 bytes**, recovering
74 bytes and leaving 292 free. Static SRAM remains **3,881 bytes**, with
215 bytes available for the stack. The single-file UZE remains 38,704,128
bytes with all 114 runtime assets. SHA-256:
`7f4394a72d92f58c4c77dc9e6d107aa916ef8f9fb6c5a6e15bd0f780f6427f94`.

- `tools/check_diagonal_target.py`: **180,224 AVR comparisons** with retained
  C, including ordered SPI/helper traces. Covers all player coordinate words,
  every signed-byte direction pair, every kind byte, slots 0/1/2/63/64/65/126/127,
  reserved and ignored records, multi-actor lists, wrapped terrain rows,
  clearance replacement and component ties.
- `tools/check_diagonal_target_emulator.py`: **816 production comparisons**
  on actual level-ten data. Checks the real collision helpers, seams, fine
  offsets, vertical boundaries, all four directions, varying keys, return
  values, preserved registers, stack pointer and zero register. The complete
  SPI world remains unchanged by these read-only calls. All 800 ISR-free
  calls are faster: **641..1,760 cycles saved, averaging 1,183.77**. Sixteen
  additional calls retain normal interrupts. Interrupt masking is confined
  to the timing fixture. Both versions leave the same 180-byte untouched
  stack-guard prefix in that fixture; this is not a whole-game stack bound.
- A 300-update two-player diagonal walking/shooting run matches all 52
  serialized state fields plus actor/NES/projectile hashes on every update,
  and six complete 128 KiB SPI snapshots. Both versions have zero missed
  frames. `tools/check_level10_render.py --diagonal` adds this repeatable
  input pattern to the existing walking benchmark.
- Three more 300-update tests on the final firmware retain zero missed
  frames: single-player walking, two-player walking, and two-player
  walking/shooting. Their health, monster movement and work samples match
  the previous build on every update. These paths have unchanged measured
  update times; the direct-call measurements above isolate this routine's
  savings when diagonal contact resolution is needed.
- All 114 bundled assets verify against their sources. The production UZE
  matches the tested emulator fixture after undoing its drawing-entry jump
  and firmware CRC.

Reports and prior firmware are in `build/diagonal-target/`. The diagonal
state traces are in `build/monster-animation/diagonal-state-{before,after}/`.
Every emulator run reuses `default/cuzebox.exe`. No full TAS replay or
hardware timing certification was performed for this equivalent conversion.
The uzenet.us publication is unchanged.

Follow-up: the default build rejects ignored kinds before reading X. See
COLLISION_CULL_ASM.md. The TAS build retains this document's original probe
order; check_diagonal_target.py selects it.

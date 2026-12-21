# Actor removal and passability assembly

The normal build now uses `actor-retire.S` for `Remove` and `Walkover`.
TAS and C-reference builds retain the original implementations. No collision
rules, actor limits, damage rules or scheduler behavior change.

Removal keeps the actor pointer in Y and the slot in one saved register. It
only enters the separate C dragon-cleanup helper when removing a dragon;
ordinary removals no longer allocate a six-byte shot buffer or the extra
register-save frame needed by that helper. Dragon cleanup still clears the
matching head and its projectiles across all six native fireball slots.

Destroyed generators still clear the two adjacent bytes in each permanent
floor layer, row by row, before restoring the visible background. The assembly
computes the first address once and advances it through the same four writes.
The existing fixed kernel `SpiRamWriteU16` sends each zero pair directly,
avoiding the temporary array and bulk-copy setup. Its preserved argument
registers are an explicit dependency; scanline/SPI assembly was not modified.

Passability uses the same ten-byte table, returns the actual key count for
doors, and retains the original 0/128 table result rather than normalizing it.

| Resource | Before | After |
| --- | ---: | ---: |
| Application flash | 61,326 | 61,292 |
| Free application flash | 114 | 148 |
| Static SRAM | 3,895 | 3,895 |
| Stack reserve | 201 | 201 |

Actual AVR calls with real SPI/list/render helpers save 66 cycles per ordinary
removal, 214 per generator removal and 8 for dragon removal. Table passability
saves one cycle; keyed-door and out-of-range checks are unchanged. The minimum
untouched stack guard in this fixture improves from 134 to 147 bytes. These
are local measurements, not a new whole-frame or multiplayer benchmark.

Validation:

- `tools/check_actor_retire.py`: 8,192 ordered removal comparisons against
  retained C, including coordinates and counters wrapping; all 65,536
  kind/key-count combinations for passability. Tests reject C-reference drift.
- `tools/check_actor_retire_native.py`: 12 before/after removal cases match
  records, active count, cached NES state and full 128-KiB SPI hashes, including
  dragon head/shot cleanup. Return ABI and stack guards pass.
- All 16,176 protected raster/mixer/SPI bytes match except relocation operands.
- The isolated TAS build is byte-identical to the preceding TAS UZE, at
  65,188 bytes. No full replay was needed or run for this conversion.

Artifacts and measurements are in `build/remove-asm/`; the playable artifact
is `default/Gauntlet.uze`. Nothing was published. The reported overlap/shooting
issue remains deferred pending the user's reproduction details.

# TAS flash recovery (2026-10-28)

This recovery pass's loose-file/password/diagnostic TAS firmware uses **65,374 bytes**,
down from the unexecutable 66,986-byte baseline: **1,612 bytes recovered**,
with 162 bytes left in physical 64 KiB flash. The normal single-file BL5 build
uses **61,422 / 61,440 bytes**, with 3,915 static SRAM bytes and 181 bytes left
for stack. TAS static SRAM is 3,901 bytes, leaving 195 for stack.

## Changes

- Both modes share equivalent assembly for dragon logic, pursuit, object
  creation and the ten-slot projectile update. `GAUNTLET_C_REFERENCE` retains
  the readable implementations for comparisons without bloating TAS firmware.
- TAS keeps its full actor writes and cache rules. Diagnostic hit counts are
  updated before the hurt voice call, matching the original C side effects.
- A dedicated TAS linker layout groups foreground calls for AVR relaxation.
  The protected raster/mixer/kernel code remains together in its original order.
- A misplaced teleporter conditional previously excluded relocation and later
  phases from normal builds. Those phases now execute in both modes. Ray
  blocking reads the existing shot-property table instead of a duplicate bitmap.
- `tools/build_tas.py` builds into `build/tas-firmware`, preserving the playable
  normal firmware and reusing `default/cuzebox.exe` without executable copies.

No actor limits, health rules or per-update TAS adjustments were introduced.
The normal build grew 114 bytes versus the previous 61,308-byte build because
the missing teleporter behavior is now compiled in; it has only 18 bytes spare.

## Focused validation

- `tools/check_fireball_tick.py`: 2,048 AVR assembly/C cases in each mode,
  including both players, dragon fractions, four lobber slots, diagnostics and
  hurt-voice ordering.
- `tools/check_teleporter_phases.py`: 69 original-ROM scenarios in each mode;
  minimum measured stack guards 91 normal and 103 TAS in this fixture.
- `tools/check_fixed_raster.py build/tas-recovery/before/default`: 16,222
  protected bytes pass for the normal build. This is not a new frame benchmark.
- `tools/check_tas.py --firmware-dir build/tas-firmware --ticks 300
  --allow-frame-overruns --output-dir build/tas-recovery/replay`: matching
  compared gameplay state through update 300 and matching first route arrival.
  Frame misses remain recorded. This run did not enable the optional detailed
  actor-state audit and does not establish full TAS or two-player correctness.

Build and replay reports are under `build/tas-firmware` and
`build/tas-recovery`. The static ending, missing ending choreography/credits,
dragon explosion presentation and orb hint presentation remain as documented
in `OBJECT_COVERAGE.md`.

The subsequent `SLIME_ASM.md` conversion reduces normal flash to 61,376 bytes
and TAS flash to 65,330 bytes. The figures above describe this recovery pass.

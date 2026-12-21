# Monster damage assembly

Default builds now implement `Damage` in `combat-helpers.S`. The TAS build
retains the original C function. This conversion changes no gameplay rules,
damage amounts, enemy limits, sound dispatch, or ordering of storage effects.

Ordinary surviving enemies update their health and tail-call `Put` without
saving registers. Immune and lethal paths also avoid a register-save frame.
Only surviving generators save their slot and record pointer while calling
the existing generator-family lookup, permanent redraw and draw-queue helpers.
The frame is restored before the final `Put` tail call.

Push blocks and Death remain immune. Kind 26 dies even from zero damage.
Kind 22 masks the visibility bit only for the health comparison; subtraction
still uses the original byte. Both generator ranges retain their family and
remaining-health calculation. Removal precedes the wrapping kill increment.

## Measurements

The linked damage function falls from 144 to 128 bytes. The complete linked
build saves 18 bytes. Overall flash is
**61,384 / 61,440 bytes**, leaving **56 bytes**. Static SRAM remains **3,899
bytes**, leaving 197 bytes gross stack space.

Eleven real AVR/SPI calls match the preceding local build's full SPI image,
simulation fields, cache and modified monster record. With interrupts disabled
for isolated measurement, each call saves 12 to 28 cycles: 28 for an ordinary
survivor, 20 for an ordinary kill, 13 for immunity and 12 for generator damage.
The deepest sampled path is still a generator redraw; its stack guard is
unchanged at 124 bytes.

## Verification

- 98,304 AVR comparisons against the preceding C function cover every kind
  and health byte, boundary damage amounts, immunity, visibility flags,
  generator degradation, ordered effects, full record bytes and kill wrap.
- Level 9: 720 cardinal and 120 diagonal two-player updates retain identical
  simulation hashes and shared full-SPI snapshot hashes. No partial or black
  frames occur in these fixtures.
- Protected TAS input sections, including `Damage`, remain byte-identical.
  The complete NES movie was not rerun.

These two-player fixtures drive player one while player two stays at its
starting position. They do not establish worst-case timing for every level.
The single-file UZE still contains all nine assets, including PAUSE.DAT.
This build is local; uzenet.us remains on development build 2.

Evidence: `build/combat-asm/summary.json`.

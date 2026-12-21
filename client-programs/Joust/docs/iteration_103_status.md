# Iteration 103 Status

Focus: replace the accidental 4-bit colour masking with an explicit Uzebox Video Mode 13 asset pipeline.

## Changed

- Added `tools/mode13_palette.py` with the final 15-colour global Joust palette and semantic three-shade ramps for:
  - platforms, bridge, and lava,
  - both players,
  - bounders, hunters, and shadow lords,
  - eggs, pterry, troll, effects, and HUD art.
- Reworked `tools/emit_uzebox_assets_from_png.py` so source MARIA palette indices are deliberately remapped instead of packed with `pixel & 0x0F`.
- Background tiles are now emitted in Mode 13's 15-colour extended pair encoding.
- Sprite-source tiles are now emitted in standard low-nibble-first 4bpp form with nibble `0xF` reserved for transparency.
- Added generated Mode 13 metadata and lookup data:
  - `JoustUzeboxMode13Palette`,
  - `JoustUzeboxMode13ExtendedToStandard`,
  - colour-count, transparency, and encoding macros.
- Corrected the desktop Mode-3-like reader and debug preview renderer to decode the real Mode 13 formats while retaining their existing internal pixel/packed-scanline contracts.
- Corrected HUD/message background tile manifest entries to reference the background bank.
- Added `tools/test_mode13_assets.py` and `make mode13-assets-check` with exhaustive 225-pair encoding round-trip coverage plus generated-bank validation.
- Added pure-standard-library PPM-to-PNG conversion and generated:
  - `generated/joust_uzebox_preview.png`,
  - `generated/joust_mode13_palette.png`,
  - `generated/joust_mode13_palette.txt`.

## Measured generated colour use

- Global palette capacity: 15 logical colours (`0..14`).
- Background tiles currently use logical colours: `0,1,2,3,4,5,6,12`.
- Sprite banks currently use logical colours: `1..14`.
- Player 0 first-cell ramp: `1,2,3`.
- Player 1 first-cell ramp: `7,8,9`.
- Generated sprite-source transparency pixels use nibble `0xF`.

## Validation

- `python3 -m py_compile tools/*.py`
- `make assets`
- `make mode13-assets-check`
- `make test`
- `make preview`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Hardware integration note

This pass proves the art/palette side of Mode 13, but does not yet switch the AVR target to a native Mode 13 presenter. The current flat translated RAM image is `0x2800` bytes (10,240 bytes), which by itself exceeds the ATmega644's SRAM. The next hardware-readiness task should compact or replace that sparse virtual RAM map before adding Mode 13's VRAM, palette, sprite, and RAM-tile storage.

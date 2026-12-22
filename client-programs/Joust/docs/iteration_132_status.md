# Iteration 132: reclaim rendering RAM

Published as v1 development, compatibility build 4. Build 3 remains in release history.

The normal UzeNet plus two-voice ADPCM ROM now fits 49 RAM tiles (previously
48). It uses 61,424 of 61,440 application flash bytes and leaves 244 bytes for
stack. The local audio profile fits 52 tiles with 243 stack bytes. Each tile
contains 32 bytes of 4bpp pixels. Scanout remains 160 x 184 at 60 Hz with 30 Hz
gameplay/composition; crowded scenes retain rotating sprite admission.

## Changes

- Place input, rotation, tile index and pending audio requests in unused palette
  page bytes. Local audio also places two enable flags there.
- Reuse startup audio status as the later sprite rotation byte, admission bitmap
  storage as the compositor loop index, and the invisible prefetch guard as the
  controller connection status byte. Each alias has a distinct lifetime or
  compatible value range; no visible palette entries are reused.
- Reduce the TX FIFO from eight to four bytes; keep RX at 32 bytes.
- Remove an unused stock mixer byte. Save four registers instead of six in the
  scanline mixer while retaining its exact timing and UART service.
- Return sprite descriptors in AVR registers, removing a four-byte temporary
  from the rendering stack. Check all 256 sprite IDs against independent data.
- Explicitly locate BSS after data even when data is empty, and assert that the
  aliased compositor index resolves inside BSS. Mark its backing bitmap visible
  to the linker so LTO cannot internalize it.

## Storage decisions

EEPROM scores remain unchanged while persistence is undecided. They already
borrow sprite commands for temporary storage; there is no permanent internal
SRAM table to reclaim by moving scores to SPI RAM. Such a change could save
flash but needs safe arbitration with sample playback. UzeNet score submission
is not implemented in this iteration.

SD loading already borrows the first 512 tile bytes, sprite commands for its
23-byte FAT descriptor, and upper tile memory for its startup stack. Rendering
reuses that storage after loading. BL5 absence still displays the short notice
and permits silent gameplay.

## Verification

The exact packaged network ROM passes 13 video cases (5,420 fields), including
crowded scenes, hazards, menu and priority handling. No sync errors, compositor
overruns, cadence failures or reference pixel mismatches; minimum measured
guard is 49 bytes. Deferred birds remain permitted in crowded cases.

Host gameplay/font tests, 19,200-frame compact/flat parity, AVR critical assembly
comparisons, and 3,456 mixer cases pass. Normal mixer paths remain 242 cycles;
sync edges remain at 62/129 cycles. Actual-ROM tests cover BL5 playback, missing
BL5 silent startup, title choices, joining, re-entry EEPROM persistence and menus.
Paired network results and final artifact hashes are recorded in
`default/iteration132-verification.json`. Hardware has not been tested.

Build using AVR GCC 7.3 and the usual `default/Makefile`; it runs avr-size and
places `JOUST78.UZE` and `JOUST.SFX` directly in `default/`. Published to uzenet.us; official ROM, catalog and all six packaged downloads were fetched and hash-verified. Publication evidence is in `default/deploy-v1-build4/`.

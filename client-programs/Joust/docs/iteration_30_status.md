# Iteration 30 status

This pass starts the Uzebox backend stub without committing to AVR-specific code yet.

## Added

- `uzebox/joust_uzebox_backend.h`
- `uzebox/joust_uzebox_backend.c`
- `JoustUzeboxFrame`, with:
  - 20 x 24 8x8 tilemap
  - split 8x8 sprite command list
  - overflow count
  - highest-priority summary
  - source view sprite count/overflow mirrors
- View tile to Uzebox tile ID mapping.
- View sprite tile to Uzebox sprite tile mapping.
- View sprite splitting into 8x8 cells, including 16x16 bird sprites and 24x16 pterry sprites.
- Priority-ordered sprite emission.
- Source `sprite_id` and `object_index` preservation in every Uzebox sprite cell.
- Regression tests for direct `JoustViewFrame` mapping and full gameplay-RAM-to-Uzebox-frame mapping.

## Intent

The gameplay core should not know about Mode 3, MARIA, or AVR details. The neutral `JoustViewFrame` remains the boundary. The Uzebox stub converts that boundary into the kind of 8x8 tilemap/sprite command data a later 160-wide Mode-3-like renderer can consume.

## Not done yet

- No AVR-specific VRAM pointer handling.
- No real Uzebox kernel integration.
- No sprite asset conversion.
- No custom video mode assembly.
- No 4-color palette packing.

# Iteration 32 status

Adds a manifest-driven placeholder asset export path for the future Uzebox backend.

## Added

- `tools/emit_uzebox_assets.c`
  - validates the Uzebox asset manifest before emitting anything
  - computes required tile-bank extents from both static tile assets and sprite asset ranges
  - emits a C header: `generated/joust_uzebox_asset_banks.h`
  - emits an AVR/GAS-style include: `generated/joust_uzebox_asset_banks.inc`
- `make assets`
  - builds the desktop asset emitter
  - regenerates both placeholder asset-bank files

## Output format

The generated files currently contain deterministic placeholder graphics, not final art.
Each 8x8 tile reserves 32 bytes, matching a 4bpp Mode-3-like tile assumption for the planned 160-pixel-wide Uzebox renderer.

The important part for now is not visual quality. The important part is stable allocation:

- background bank
- actor bank
- rider/egg bank
- large/effect bank
- HUD bank

This lets later graphics conversion replace placeholder data without changing gameplay state, view IDs, or the backend sprite/tile mapper.

## Verified

- `make clean && make test`
- `make assets`
- `make && ./joust7800_port`

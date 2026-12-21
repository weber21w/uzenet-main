# Iteration 104 status

## Focus

Correct the failed Mode 13 preview from iteration 103. The previous image was not a trustworthy representation of the game: unmapped sprite cells used visible diagnostics, generic HUD/message tiles were repeated across rows, narrow sprites were placed at tile rather than pixel granularity, and several ROM-ripped fragments were treated as complete standalone tiles.

## Changes

- Unmapped sprite-bank cells now use Mode 13 transparency (`0xF`) instead of visible diagnostic patterns.
- Background semantic tiles now use deliberately generated repeatable platform, bridge, lava, and spawn patterns rather than arbitrary ROM fragments.
- Generic HUD/message semantic tiles remain blank until actual glyph mapping is implemented, preventing repeated white bars.
- Frame placement now operates at pixel granularity and centers narrow source sprites inside their destination cells before 8x8 packing.
- Mounted and standing riders use readable mixed-color fallback silhouettes with actor body colors and neutral helmet colors.
- Pterry view frames now use complete source frames instead of incomplete fragments.
- The preview driver advances into an active wave with deterministic input instead of capturing the initial idle/spawn state.
- Added a nearest-neighbor 4x PNG preview target for easier visual inspection.

No gameplay rules, physics, collision, AI, or scoring behavior were changed.

## Validation

- `python3 -m py_compile tools/*.py`
- `make test`
- `make mode13-assets-check`
- `make preview`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Remaining visual work

- Replace fallback rider silhouettes with exact decoded source artwork once the original rider composition is fully understood.
- Map real HUD/message glyphs instead of leaving generic semantic tiles blank.
- Confirm exact platform and bridge artwork from the original display data.
- Integrate and verify the generated banks in the native AVR Mode 13 target.

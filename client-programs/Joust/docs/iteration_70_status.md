# Iteration 70 status

Focus: non-graphics player input semantics and remaining obvious non-graphics name cleanup.

Graphics work remains intentionally paused. This pass makes the player-input path easier to verify by exposing the original SWCHA normalization, active-low left/right tests, fire-edge semantics, and ground joystick delay behavior as named helpers.

Implemented:

- Added public/testable player input helpers:
  - `NormalizePlayerJoy()`
  - `PlayerJoyRightPressed()`
  - `PlayerJoyLeftPressed()`
  - `PlayerFireSampleChanged()`
  - `PlayerFirePressed()`
  - `GetPlayerJoyDelayReload()`
  - `PlayerGroundJoyDelayBlocksInput()`
- Updated `ProcessPlayerInput()` to use those helpers while preserving existing behavior:
  - P0 uses the high SWCHA nibble unchanged.
  - P1 uses the low SWCHA nibble shifted into the same normalized bit positions.
  - right still has priority when both left/right decode active.
  - fire remains active-low by bit 7.
  - ground joystick delay still reloads to `4` and blocks input while nonzero.
  - flap, skid clear, skid start, and footstep side effects remain in the original code path.
- Renamed the non-graphics RAM backing array from `joust_ram` to `ram`.
- Renamed `JOUST_SFX_COUNT` to `SFX_COUNT`.
- Added regression coverage for P0/P1 joystick normalization, active-low direction tests, fire sample helpers, and ground joystick delay helper semantics.
- Updated `docs/routine_index.md` around the player-input routine group.

Naming note:

- Non-graphics function/type cleanup from iteration 67 remains in place.
- This pass removes the remaining obvious non-graphics variable/macro prefixes from the RAM backing array and SFX table count.
- Graphics/view/backend symbols remain prefixed for now because graphics work is still paused.

Validation:

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile check passed with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run passed with `make -n`.

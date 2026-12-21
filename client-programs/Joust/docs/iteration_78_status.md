# Iteration 78 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around the frontend/menu input path and option-display data.

## Implemented

- Added public/testable frontend/menu helpers:
  - `GetMenuDebounceReloadValue()`
  - `GetMenuResetTimerTarget()`
  - `ConsoleSwitchPressed()`
  - `ConsoleSwitchPressedFlag()`
  - `MenuFireStartsGame()`
  - `MenuJoyIsNeutral()`
  - `MenuJoyRightPressed()`
  - `MenuJoyLeftPressed()`
  - `MenuJoyOnePlayerPressed()`
  - `MenuJoyTwoPlayersPressed()`
  - `GetMenuDifficultyAfterSelect()`
  - `MenuDifficultySelectTogglesPlayerCount()`
  - `GetMenuTwoPlayerTextXCoordinate()`
  - `GetMenuOnePlayerTextXCoordinate()`
  - `GetMenuDifficultyTextXCoordinate()`
  - `GetMenuDifficultyTextChar()`

- Updated frontend/menu code to consume the helpers for:
  - active-low Reset/Select/Pause decoding
  - active-low fire-to-start behavior
  - high-nibble menu joystick neutral/right/left/one-player/two-player decoding
  - menu debounce reload value `$20`
  - menu reset timer target `TimerHi - 1`
  - difficulty Select wrap behavior and player-count toggle
  - option text X positions and difficulty text character selection

## Preserved semantics

- Select is active low and repeats only after the existing debounce counter underflows.
- Reset, Select, and Pause pressed flags preserve the original active-low mask values.
- P0 fire starts a game when bit 7 is clear.
- Menu joystick uses only SWCHA high-nibble P0 input.
- Menu difficulty cycles `0 -> 1 -> 2 -> 3 -> 0`.
- Difficulty wrap from expert back to beginner toggles one-player/two-player mode.
- Menu debounce reload remains `$20`.
- Menu reset timeout target remains `TimerHi - 1`.
- One-player/two-player text X coordinates and difficulty text X coordinates match the old LUTs.

## Regression coverage

- Verifies active-low console switch helpers and mask-preserving pressed-flag behavior.
- Verifies menu fire and joystick direction helpers.
- Verifies difficulty wrap/toggle helpers.
- Verifies option text X coordinate helpers.
- Verifies difficulty text character lookup and masking behavior.
- Verifies `SetupGameOptionsText()` writes RAM values matching the new helpers.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.
